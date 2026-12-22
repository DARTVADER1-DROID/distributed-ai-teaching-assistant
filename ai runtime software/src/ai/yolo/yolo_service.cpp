#include "ai/yolo/yolo_service.h"
#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
constexpr int INPUT_SIZE=640;
constexpr float CONFIDENCE=0.25F;
constexpr float NMS_THRESHOLD=0.45F;
struct LetterboxInfo{float scale=1.0F;int padX=0;int padY=0;};
const std::vector<std::string>& cocoNames(){
    static const std::vector<std::string> names={"person","bicycle","car","motorcycle","airplane","bus","train","truck","boat","traffic light","fire hydrant","stop sign","parking meter","bench","bird","cat","dog","horse","sheep","cow","elephant","bear","zebra","giraffe","backpack","umbrella","handbag","tie","suitcase","frisbee","skis","snowboard","sports ball","kite","baseball bat","baseball glove","skateboard","surfboard","tennis racket","bottle","wine glass","cup","fork","knife","spoon","bowl","banana","apple","sandwich","orange","broccoli","carrot","hot dog","pizza","donut","cake","chair","couch","potted plant","bed","dining table","toilet","tv","laptop","mouse","remote","keyboard","cell phone","microwave","oven","toaster","sink","refrigerator","book","clock","vase","scissors","teddy bear","hair drier","toothbrush"};
    return names;
}
std::string className(int id){
    const auto&names=cocoNames();
    return id>=0&&std::size_t(id)<names.size()?names[std::size_t(id)]:"class_"+std::to_string(id);
}
cv::Mat makeInput(const contracts::VideoFrame&frame,LetterboxInfo&info){
    cv::Mat source(int(frame.height),int(frame.width),CV_8UC3,const_cast<std::uint8_t*>(frame.data.data()),frame.stride);
    info.scale=std::min(float(INPUT_SIZE)/frame.width,float(INPUT_SIZE)/frame.height);
    const int w=int(std::round(frame.width*info.scale)),h=int(std::round(frame.height*info.scale));
    info.padX=(INPUT_SIZE-w)/2;info.padY=(INPUT_SIZE-h)/2;
    cv::Mat resized,canvas(INPUT_SIZE,INPUT_SIZE,CV_8UC3,cv::Scalar(114,114,114));
    cv::resize(source,resized,cv::Size(w,h));resized.copyTo(canvas(cv::Rect(info.padX,info.padY,w,h)));
    return canvas;
}
QString makeSummary(const std::vector<int>&ids,const std::vector<float>&scores){
    if(ids.empty())return QStringLiteral("YOLOv8: no detections");
    QStringList labels;const auto count=std::min<std::size_t>(ids.size(),5);
    for(std::size_t i=0;i<count;++i)labels.append(QStringLiteral("%1 %2%").arg(QString::fromStdString(className(ids[i]))).arg(int(scores[i]*100.0F)));
    if(ids.size()>count)labels.append(QStringLiteral("+%1 more").arg(ids.size()-count));
    return QStringLiteral("YOLOv8: %1 object(s) — %2").arg(ids.size()).arg(labels.join(", "));
}
}
YoloService::YoloService(QObject*parent):QObject(parent){}
YoloService::~YoloService(){stop();}
bool YoloService::start(const QString&path){
    std::lock_guard<std::mutex>lifecycleLock(lifecycleMutex_);
    if(path.trimmed().isEmpty())return false;
    {
        std::unique_lock<std::mutex>lock(mutex_);
        if(startingOrRunning_)return false;
        if(worker_.joinable()){lock.unlock();worker_.join();lock.lock();}
        stopRequested_=false;startingOrRunning_=true;
        worker_=std::thread(&YoloService::workerMain,this,path);
    }
    return true;
}
void YoloService::stop(){
    std::lock_guard<std::mutex>lifecycleLock(lifecycleMutex_);
    {
        std::lock_guard<std::mutex>lock(mutex_);
        if(!worker_.joinable()){startingOrRunning_=false;pendingFrame_.reset();return;}
        stopRequested_=true;pendingFrame_.reset();
    }
    condition_.notify_all();
    if(worker_.joinable())worker_.join();
    std::lock_guard<std::mutex>lock(mutex_);
    startingOrRunning_=false;stopRequested_=false;
}
void YoloService::submitFrame(contracts::VideoFramePtr frame){
    if(!frame||!frame->isValid())return;
    {std::lock_guard<std::mutex>lock(mutex_);if(!startingOrRunning_||stopRequested_)return;pendingFrame_=std::move(frame);}
    condition_.notify_one();
}
bool YoloService::isRunning()const noexcept{std::lock_guard<std::mutex>lock(mutex_);return startingOrRunning_;}
void YoloService::workerMain(QString modelPath){
    try{
        emit statusChanged(QStringLiteral("Loading YOLOv8 ONNX model…"));
        cv::dnn::Net net=cv::dnn::readNetFromONNX(modelPath.toStdString());
        if(net.empty())throw std::runtime_error("OpenCV could not load the ONNX model.");
        net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
        emit statusChanged(QStringLiteral("YOLOv8 ready — waiting for frames"));
        while(true){
            contracts::VideoFramePtr frame;
            {std::unique_lock<std::mutex>lock(mutex_);condition_.wait(lock,[this]{return stopRequested_||bool(pendingFrame_);});if(stopRequested_)break;frame=std::move(pendingFrame_);pendingFrame_.reset();}
            if(frame)processFrame(*frame,net);
        }
        emit statusChanged(QStringLiteral("YOLOv8 stopped"));
    }catch(const cv::Exception&e){emit inferenceError(QString::fromUtf8(e.what()));emit statusChanged(QStringLiteral("YOLOv8 failed"));}
    catch(const std::exception&e){emit inferenceError(QString::fromUtf8(e.what()));emit statusChanged(QStringLiteral("YOLOv8 failed"));}
    catch(...){emit inferenceError(QStringLiteral("Unknown error in YOLOv8 worker."));emit statusChanged(QStringLiteral("YOLOv8 failed"));}
    std::lock_guard<std::mutex>lock(mutex_);startingOrRunning_=false;pendingFrame_.reset();
}
void YoloService::processFrame(const contracts::VideoFrame&frame,cv::dnn::Net&net){
    LetterboxInfo lb;const cv::Mat image=makeInput(frame,lb);cv::Mat blob;
    cv::dnn::blobFromImage(image,blob,1.0/255.0,cv::Size(INPUT_SIZE,INPUT_SIZE),cv::Scalar(),false,false,CV_32F);
    net.setInput(blob);std::vector<cv::Mat>outputs;net.forward(outputs,net.getUnconnectedOutLayersNames());
    if(outputs.empty()||outputs[0].empty())throw std::runtime_error("YOLOv8 returned an empty output tensor.");
    const cv::Mat&raw=outputs[0];if(raw.dims!=3||raw.size[0]!=1)throw std::runtime_error("Unsupported YOLOv8 output tensor shape.");
    const int a=raw.size[1],b=raw.size[2];const bool channelsFirst=a<b;cv::Mat rows;
    if(channelsFirst){cv::Mat featureRows(a,b,CV_32F,const_cast<float*>(raw.ptr<float>()));rows=featureRows.t();}
    else{rows=cv::Mat(a,b,CV_32F,const_cast<float*>(raw.ptr<float>()));}
    if(rows.cols<5)throw std::runtime_error("YOLOv8 output contains too few feature columns.");
    const int classCount=rows.cols-4;std::vector<cv::Rect>boxes;std::vector<float>scores;std::vector<int>classIds;
    for(int r=0;r<rows.rows;++r){
        const float*v=rows.ptr<float>(r);int bestClass=0;float bestScore=0.0F;
        for(int c=0;c<classCount;++c)if(v[4+c]>bestScore){bestScore=v[4+c];bestClass=c;}
        if(bestScore<CONFIDENCE)continue;
        const float cx=(v[0]-lb.padX)/lb.scale,cy=(v[1]-lb.padY)/lb.scale,w=v[2]/lb.scale,h=v[3]/lb.scale;
        const int left=std::max(0,int(std::round(cx-w*0.5F))),top=std::max(0,int(std::round(cy-h*0.5F)));
        const int right=std::min(int(frame.width),int(std::round(cx+w*0.5F))),bottom=std::min(int(frame.height),int(std::round(cy+h*0.5F)));
        if(right<=left||bottom<=top)continue;
        boxes.emplace_back(left,top,right-left,bottom-top);scores.push_back(bestScore);classIds.push_back(bestClass);
    }
    std::vector<int>kept;
    for(int cls=0;cls<classCount;++cls){
        std::vector<cv::Rect>groupBoxes;std::vector<float>groupScores;std::vector<int>original;
        for(std::size_t i=0;i<classIds.size();++i)if(classIds[i]==cls){groupBoxes.push_back(boxes[i]);groupScores.push_back(scores[i]);original.push_back(int(i));}
        std::vector<int>local;cv::dnn::NMSBoxes(groupBoxes,groupScores,CONFIDENCE,NMS_THRESHOLD,local);
        for(int index:local)kept.push_back(original[std::size_t(index)]);
    }
    std::sort(kept.begin(),kept.end(),[&scores](int x,int y){return scores[x]>scores[y];});
    auto batch=std::make_shared<contracts::DetectionBatch>();
    batch->frameSequence=frame.sequence;batch->timestampNs=frame.timestampNs;
    batch->frameWidth=frame.width;batch->frameHeight=frame.height;
    std::vector<int>foundIds;std::vector<float>foundScores;
    for(int index:kept){
        const auto i=std::size_t(index);const auto&box=boxes[i];
        contracts::Detection detection;
        detection.classId=classIds[i];detection.className=className(classIds[i]);detection.confidence=scores[i];
        detection.bounds={float(box.x),float(box.y),float(box.width),float(box.height)};
        batch->detections.push_back(std::move(detection));
        foundIds.push_back(classIds[i]);foundScores.push_back(scores[i]);
    }
    emit detectionBatchReady(std::static_pointer_cast<const contracts::DetectionBatch>(batch));
    emit detectionsReady(makeSummary(foundIds,foundScores));
}
