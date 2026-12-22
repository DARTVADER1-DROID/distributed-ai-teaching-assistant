#include "application/application_coordinator.h"
#include "ai/yolo/yolo_service.h"
#include "camera/camera_service.h"
#include <utility>
ApplicationCoordinator::ApplicationCoordinator(CameraService &camera,YoloService &yolo,QObject *parent)
    : QObject(parent),camera_(camera),yolo_(yolo) {
    connect(&camera_,&CameraService::frameReady,this,[this](contracts::VideoFramePtr frame){
        yolo_.submitFrame(std::move(frame));
    },Qt::DirectConnection);
    connect(&camera_,&CameraService::cameraError,this,&ApplicationCoordinator::operationFailed);
    connect(&yolo_,&YoloService::inferenceError,this,&ApplicationCoordinator::operationFailed);
}
bool ApplicationCoordinator::startYolo(const QString &path) {
    if (!yolo_.start(path)) {
        emit operationFailed(QStringLiteral("YOLOv8 is already running or the ONNX model path is empty."));
        return false;
    }
    camera_.start();
    return true;
}
void ApplicationCoordinator::stopYolo() {
    yolo_.stop();
    camera_.stop();
}
