#include "camera/camera_service.h"
#include <QCameraDevice>
#include <QImage>
#include <QMediaDevices>
#include <QVideoFrame>
#include <algorithm>
#include <chrono>
#include <limits>
CameraService::CameraService(QObject *parent) : QObject(parent), captureSession_(this), videoSink_(this) {
    captureSession_.setVideoSink(&videoSink_);
    connect(&videoSink_, &QVideoSink::videoFrameChanged, this, &CameraService::handleVideoFrame);
}
CameraService::~CameraService() { stop(); }
bool CameraService::isRunning() const noexcept { return running_.load(); }
void CameraService::start() {
    if (running_.load() || camera_ != nullptr) return;
    const auto devices = QMediaDevices::videoInputs();
    if (devices.isEmpty()) { emit cameraError(QStringLiteral("No camera device was found.")); return; }
    camera_ = new QCamera(devices.front(), this);
    captureSession_.setCamera(camera_);
    connect(camera_, &QCamera::activeChanged, this, [this](bool active) {
        const bool previous = running_.exchange(active);
        if (previous != active) emit runningChanged(active);
    });
    connect(camera_, &QCamera::errorOccurred, this, [this](QCamera::Error error, const QString &message) {
        Q_UNUSED(error);
        emit cameraError(message.isEmpty() ? QStringLiteral("The camera reported an error.") : message);
    });
    camera_->start();
}
void CameraService::stop() {
    if (!camera_) return;
    camera_->stop();
    captureSession_.setCamera(nullptr);
    camera_->deleteLater();
    camera_ = nullptr;
    if (running_.exchange(false)) emit runningChanged(false);
}
void CameraService::handleVideoFrame(const QVideoFrame &videoFrame) {
    if (!videoFrame.isValid()) return;
    const QImage image = videoFrame.toImage().convertToFormat(QImage::Format_RGB888);
    if (image.isNull() || image.width() <= 0 || image.height() <= 0) return;
    const auto width = static_cast<std::uint32_t>(image.width());
    const auto height = static_cast<std::uint32_t>(image.height());
    if (width > std::numeric_limits<std::uint32_t>::max() / 3U) return;
    auto frame = std::make_shared<contracts::VideoFrame>();
    frame->width = width; frame->height = height; frame->stride = width * 3U;
    frame->format = contracts::PixelFormat::RGB24;
    frame->sequence = nextSequence_.fetch_add(1);
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    frame->timestampNs = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
    frame->data.resize(static_cast<std::size_t>(frame->stride) * height);
    for (int y = 0; y < image.height(); ++y) {
        const auto *src = image.constScanLine(y);
        auto *dst = frame->data.data() + static_cast<std::size_t>(y) * frame->stride;
        std::copy_n(src, frame->stride, dst);
    }
    emit previewReady(image);
    emit frameReady(std::static_pointer_cast<const contracts::VideoFrame>(frame));
}
