#pragma once
#include <QWidget>
class CameraService;
class QLabel;
class QPushButton;
class QImage;
class CameraPanel final : public QWidget {
    Q_OBJECT
public:
    explicit CameraPanel(CameraService &camera,QWidget *parent=nullptr);
private slots:
    void showPreview(const QImage &image);
    void updateCameraState(bool running);
private:
    CameraService &camera_;
    QLabel *previewLabel_=nullptr;
    QLabel *stateLabel_=nullptr;
    QPushButton *startButton_=nullptr;
    QPushButton *stopButton_=nullptr;
};
