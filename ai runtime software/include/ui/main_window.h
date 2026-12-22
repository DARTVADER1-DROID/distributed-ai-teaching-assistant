#pragma once

#include <QMainWindow>

class ApplicationCoordinator;
class CameraPanel;
class CameraService;
class QLabel;
class QLineEdit;
class YoloService;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    CameraService *camera_ = nullptr;
    YoloService *yolo_ = nullptr;
    ApplicationCoordinator *coordinator_ = nullptr;
    CameraPanel *cameraPanel_ = nullptr;
    QLineEdit *modelPathEdit_ = nullptr;
    QLabel *yoloStatusLabel_ = nullptr;
    QLabel *handRaiseStatusLabel_ = nullptr;
};
