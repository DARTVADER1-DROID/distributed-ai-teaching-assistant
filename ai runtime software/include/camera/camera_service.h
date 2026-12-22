#pragma once
#include "contracts/video_frame.h"
#include <QObject>
#include <QCamera>
#include <QMediaCaptureSession>
#include <QVideoFrame>
#include <QVideoSink>
#include <atomic>
class QImage;
class CameraService final : public QObject {
    Q_OBJECT
public:
    explicit CameraService(QObject *parent = nullptr);
    ~CameraService() override;
    CameraService(const CameraService &) = delete;
    CameraService &operator=(const CameraService &) = delete;
    [[nodiscard]] bool isRunning() const noexcept;
public slots:
    void start();
    void stop();
signals:
    void frameReady(contracts::VideoFramePtr frame);
    void previewReady(const QImage &image);
    void runningChanged(bool running);
    void cameraError(const QString &message);
private slots:
    void handleVideoFrame(const QVideoFrame &frame);
private:
    QCamera *camera_ = nullptr;
    QMediaCaptureSession captureSession_;
    QVideoSink videoSink_;
    std::atomic_bool running_{false};
    std::atomic_uint64_t nextSequence_{1};
};
