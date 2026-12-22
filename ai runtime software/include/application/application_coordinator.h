#pragma once

#include "contracts/hand_raise_result.h"

#include <QObject>
#include <QString>

class CameraService;
class HandRaiseService;
class YoloService;

class ApplicationCoordinator final : public QObject {
    Q_OBJECT

public:
    ApplicationCoordinator(CameraService &camera, YoloService &yolo,
                           QObject *parent = nullptr);

    bool startYolo(const QString &onnxModelPath);
    void stopYolo();

signals:
    void operationFailed(const QString &message);
    void handRaiseResultReady(const contracts::HandRaiseResult &result);

private:
    CameraService &camera_;
    YoloService &yolo_;
    HandRaiseService *handRaise_ = nullptr;
};
