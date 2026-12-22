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
constexpr int INPUT_SIZE=640, KEYPOINT_COUNT=17, FEATURE_COUNT=5+KEYPOINT_COUNT*3;
constexpr float CONFIDENCE=0.25F, NMS_THRESHOLD=0.45F;
struct LetterboxInfo{float scale=1.0F;int padX=0;int padY=0;};
cv::Mat makeInput(const contracts::VideoFrame&frame,LetterboxInfo&info){
 cv::Mat source(int(frame.height),int(frame.width),CV_8UC3,const_cast<std::uint8_t*>(frame.data.data()),frame.stride);
 info.scale=std::min(float(INPUT_SIZE)/float(frame.width),float(INPUT_SIZE)/float(frame.height));
 const int w=int(std::round(float(frame.width)*info.scale)),h=int(std::round(float(frame.height)*info.scale));
 info.padX=(INPUT_SIZE-w)/2;info.padY=(INPUT_SIZE-h)/2;
 cv::Mat resized,canvas(INPUT_SIZE,INPUT_SIZE,CV_8UC3,cv::Scalar(114,114,114));
 cv::resize(source,resized,cv::Size(w,h));resized.copyTo(canvas(cv::Rect(info.padX,info.padY,w,h)));return canvas;
}
float clampCoord(float v,float max){return std::clamp(v,0.0F,max);}
QString makeSummary(const std::vector<float>&scores){
 if(scores.empty())return QStringLiteral("YOLOv8 Pose: no people detected");
 QStringList labels;const auto count=std::min<std::size_t>(scores.size(),5);
 for(std::size_t i=0;i<count;++i)labels.append(QStringLiteral("person %1%").arg(int(scores[i]*100.0F)));
 if(scores.size()>count)labels.append(QStringLiteral("+%1 more").arg(scores.size()-count));
 return QStringLiteral("YOLOv8 Pose: %1 person(s) — %2").arg(scores.size()).arg(labels.join(", "));
}
}
YoloService::YoloService(QObject*parent):QObject(parent){}
YoloService::~YoloService(){stop();}
bool YoloService::start(const QString&path){
 std::lock_guard<std::mutex>life(lifecycleMutex_);if(path.trimmed().isEmpty())return false;
 {std::unique_lock<std::mutex>lock(mutex_);if(startingOrRunning_)return false;
  if(worker_.joinable()){lock.unlock();worker_.join();lock.lock();}
  stopRequested_=false;startingOrRunning_=true;worker_=std::thread(&YoloService::workerMain,this,path);}
 return true;
}
void YoloService::stop(){
 std::lock_guard<std::mutex>life(lifecycleMutex_);
 {std::lock_guard<std::mutex>lock(mutex_);if(!worker_.joinable()){startingOrRunning_=false;pendingFrame_.reset();return;}stopRequested_=true;pendingFrame_.reset();}
 condition_.notify_all();if(worker_.joinable())worker_.join();
 std::lock_guard<std::mutex>lock(mutex_);startingOrRunning_=false;stopRequested_=false;
}
void YoloService::submitFrame(contracts::VideoFramePtr frame){
 if(!frame||!frame->isValid())return;
 {std::lock_guard<std::mutex>lock(mutex_);if(!startingOrRunning_||stopRequested_)return;pendingFrame_=std::move(frame);}condition_.notify_one();
}
bool YoloService::isRunning()const noexcept{std::lock_guard<std::mutex>lock(mutex_);return startingOrRunning_;}
void YoloService::workerMain(QString modelPath){
 try{
  emit statusChanged(QStringLiteral("Loading YOLOv8 Pose ONNX model…"));
  cv::dnn::Net net=cv::dnn::readNetFromONNX(modelPath.toStdString());
  if(net.empty())throw std::runtime_error("OpenCV could not load the ONNX model.");
  net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
  emit statusChanged(QStringLiteral("YOLOv8 Pose ready — waiting for frames"));
  while(true){contracts::VideoFramePtr frame;
   {std::unique_lock<std::mutex>lock(mutex_);condition_.wait(lock,[this]{return stopRequested_||bool(pendingFrame_);});
    if(stopRequested_)break;frame=std::move(pendingFrame_);pendingFrame_.reset();}
   if(frame)processFrame(*frame,net);
  }
  emit statusChanged(QStringLiteral("YOLOv8 Pose stopped"));
 }catch(const cv::Exception&e){emit inferenceError(QString::fromUtf8(e.what()));emit statusChanged(QStringLiteral("YOLOv8 Pose failed"));}
 catch(const std::exception&e){emit inferenceError(QString::fromUtf8(e.what()));emit statusChanged(QStringLiteral("YOLOv8 Pose failed"));}
 catch(...){emit inferenceError(QStringLiteral("Unknown error in YOLOv8 Pose worker."));emit statusChanged(QStringLiteral("YOLOv8 Pose failed"));}
 std::lock_guard<std::mutex>lock(mutex_);startingOrRunning_=false;pendingFrame_.reset();
}
void YoloService::processFrame(const contracts::VideoFrame&frame,cv::dnn::Net&net){
 LetterboxInfo lb;const cv::Mat image=makeInput(frame,lb);cv::Mat blob;
 cv::dnn::blobFromImage(image,blob,1.0/255.0,cv::Size(INPUT_SIZE,INPUT_SIZE),cv::Scalar(),false,false,CV_32F);
 net.setInput(blob);std::vector<cv::Mat>outputs;net.forward(outputs,net.getUnconnectedOutLayersNames());
 if(outputs.empty()||outputs[0].empty())throw std::runtime_error("YOLOv8 Pose returned an empty output tensor.");
 const cv::Mat&raw=outputs[0];if(raw.dims!=3||raw.size[0]!=1)throw std::runtime_error("Unsupported YOLOv8 Pose output tensor shape.");
 const int a=raw.size[1],b=raw.size[2];cv::Mat rows;
 if(a==FEATURE_COUNT){cv::Mat view(a,b,CV_32F,const_cast<float*>(raw.ptr<float>()));rows=view.t();}
 else if(b==FEATURE_COUNT)rows=cv::Mat(a,b,CV_32F,const_cast<float*>(raw.ptr<float>()));
 else throw std::runtime_error("Expected raw COCO pose output [1,56,N] or [1,N,56] (17 keypoints).");
 std::vector<cv::Rect>boxes;std::vector<float>scores;std::vector<std::vector<contracts::Keypoint>>points;
 for(int r=0;r<rows.rows;++r){const float*v=rows.ptr<float>(r);const float score=v[4];if(score<CONFIDENCE)continue;
  const float cx=(v[0]-lb.padX)/lb.scale,cy=(v[1]-lb.padY)/lb.scale,w=v[2]/lb.scale,h=v[3]/lb.scale;
  const int left=int(std::round(clampCoord(cx-w*.5F,float(frame.width))));
  const int top=int(std::round(clampCoord(cy-h*.5F,float(frame.height))));
  const int right=int(std::round(clampCoord(cx+w*.5F,float(frame.width))));
  const int bottom=int(std::round(clampCoord(cy+h*.5F,float(frame.height))));
  if(right<=left||bottom<=top)continue;
  std::vector<contracts::Keypoint>kp;kp.reserve(KEYPOINT_COUNT);
  for(int p=0;p<KEYPOINT_COUNT;++p){const int o=5+p*3;
   kp.push_back({clampCoord((v[o]-lb.padX)/lb.scale,float(frame.width)),
                 clampCoord((v[o+1]-lb.padY)/lb.scale,float(frame.height)),v[o+2]});}
  boxes.emplace_back(left,top,right-left,bottom-top);scores.push_back(score);points.push_back(std::move(kp));
 }
 std::vector<int>kept;cv::dnn::NMSBoxes(boxes,scores,CONFIDENCE,NMS_THRESHOLD,kept);
 std::sort(kept.begin(),kept.end(),[&scores](int x,int y){return scores[x]>scores[y];});
 auto batch=std::make_shared<contracts::DetectionBatch>();batch->frameSequence=frame.sequence;
 batch->timestampNs=frame.timestampNs;batch->frameWidth=frame.width;batch->frameHeight=frame.height;
 std::vector<float>found;
 for(int index:kept){const auto i=std::size_t(index);const auto&box=boxes[i];contracts::Detection d;
  d.classId=0;d.className="person";d.confidence=scores[i];
  d.bounds={float(box.x),float(box.y),float(box.width),float(box.height)};d.keypoints=points[i];
  batch->detections.push_back(std::move(d));found.push_back(scores[i]);}
 emit detectionBatchReady(std::static_pointer_cast<const contracts::DetectionBatch>(batch));
 emit detectionsReady(makeSummary(found));
}
