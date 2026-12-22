#pragma once
#include "contracts/detection.h"
#include "contracts/video_frame.h"
#include <QObject>
#include <QString>
#include <condition_variable>
#include <mutex>
#include <thread>
namespace cv { namespace dnn { class Net; } }
class YoloService final : public QObject {
    Q_OBJECT
public:
    explicit YoloService(QObject *parent = nullptr);
    ~YoloService() override;
    YoloService(const YoloService &) = delete;
    YoloService &operator=(const YoloService &) = delete;
    bool start(const QString &onnxModelPath);
    void stop();
    void submitFrame(contracts::VideoFramePtr frame);
    [[nodiscard]] bool isRunning() const noexcept;
signals:
    void statusChanged(const QString &status);
    void detectionsReady(const QString &summary);
    void detectionBatchReady(contracts::DetectionBatchPtr batch);
    void inferenceError(const QString &message);
private:
    void workerMain(QString modelPath);
    void processFrame(const contracts::VideoFrame &frame, cv::dnn::Net &network);
    mutable std::mutex mutex_;
    std::mutex lifecycleMutex_;
    std::condition_variable condition_;
    std::thread worker_;
    contracts::VideoFramePtr pendingFrame_;
    bool stopRequested_ = false;
    bool startingOrRunning_ = false;
};
