#pragma once
#include <QObject>
#include <QString>
class CameraService;
class YoloService;
class ApplicationCoordinator final : public QObject {
    Q_OBJECT
public:
    ApplicationCoordinator(CameraService &camera,YoloService &yolo,QObject *parent=nullptr);
    bool startYolo(const QString &onnxModelPath);
    void stopYolo();
signals:
    void operationFailed(const QString &message);
private:
    CameraService &camera_;
    YoloService &yolo_;
};
