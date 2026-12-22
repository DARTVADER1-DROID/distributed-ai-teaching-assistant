#include "ui/main_window.h"

#include "ai/yolo/yolo_service.h"
#include "application/application_coordinator.h"
#include "camera/camera_service.h"
#include "contracts/hand_raise_result.h"
#include "ui/camera_panel.h"

#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

namespace {
QString handRaiseMessage(const contracts::HandRaiseResult &result) {
    using contracts::HandRaiseStatus;
    switch (result.status) {
    case HandRaiseStatus::NoPerson:
        return QStringLiteral("No person detected");
    case HandRaiseStatus::MultiplePeople:
        return QStringLiteral("Only one person is allowed in the frame");
    case HandRaiseStatus::KeypointsUnavailable:
        return QStringLiteral("Unable to determine hand position");
    case HandRaiseStatus::NoHandRaised:
        return QStringLiteral("No hand raised");
    case HandRaiseStatus::MultipleHandsRaised:
        return QStringLiteral("Multiple hand raises are not allowed");
    case HandRaiseStatus::HandRaised:
        return result.handSide == contracts::HandSide::Left
            ? QStringLiteral("Left hand raised")
            : QStringLiteral("Right hand raised");
    }
    return QStringLiteral("Hand-raise status unavailable");
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      camera_(new CameraService(this)),
      yolo_(new YoloService(this)),
      coordinator_(new ApplicationCoordinator(*camera_, *yolo_, this)) {
    setWindowTitle(QStringLiteral("AI Teaching Assistant"));
    resize(1100, 760);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    auto *heading = new QLabel(QStringLiteral("AI Teaching Assistant"), central);
    QFont font = heading->font();
    font.setPointSize(20);
    font.setBold(true);
    heading->setFont(font);

    cameraPanel_ = new CameraPanel(*camera_, central);

    auto *modelHeading = new QLabel(QStringLiteral("YOLOv8 Pose ONNX model"), central);
    modelPathEdit_ = new QLineEdit(central);
    modelPathEdit_->setPlaceholderText(
        QStringLiteral("Select a YOLOv8 Pose model (.onnx)"));

    auto *browse = new QPushButton(QStringLiteral("Browse…"), central);
    auto *start = new QPushButton(QStringLiteral("Start YOLOv8 Pose"), central);
    auto *stop = new QPushButton(QStringLiteral("Stop YOLOv8 Pose"), central);
    stop->setEnabled(false);

    yoloStatusLabel_ = new QLabel(QStringLiteral("YOLOv8 Pose stopped"), central);
    handRaiseStatusLabel_ = new QLabel(
        QStringLiteral("Hand-raise detection waiting for pose results"), central);

    auto *pathRow = new QHBoxLayout();
    pathRow->addWidget(modelPathEdit_, 1);
    pathRow->addWidget(browse);

    auto *controls = new QHBoxLayout();
    controls->addWidget(start);
    controls->addWidget(stop);
    controls->addWidget(yoloStatusLabel_, 1);

    layout->addWidget(heading);
    layout->addWidget(cameraPanel_, 1);
    layout->addWidget(modelHeading);
    layout->addLayout(pathRow);
    layout->addLayout(controls);
    layout->addWidget(handRaiseStatusLabel_);

    setCentralWidget(central);
    statusBar()->showMessage(QStringLiteral("Ready"));

    connect(browse, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("Select YOLOv8 Pose ONNX model"),
            QString(),
            QStringLiteral("ONNX models (*.onnx)"));
        if (!path.isEmpty()) {
            modelPathEdit_->setText(path);
        }
    });

    connect(start, &QPushButton::clicked, this, [this, start, stop] {
        if (coordinator_->startYolo(modelPathEdit_->text())) {
            start->setEnabled(false);
            stop->setEnabled(true);
            handRaiseStatusLabel_->setText(
                QStringLiteral("Waiting for stable pose results…"));
        }
    });

    connect(stop, &QPushButton::clicked, this, [this, start, stop] {
        coordinator_->stopYolo();
        start->setEnabled(true);
        stop->setEnabled(false);
        handRaiseStatusLabel_->setText(
            QStringLiteral("Hand-raise detection stopped"));
    });

    connect(yolo_, &YoloService::statusChanged,
            yoloStatusLabel_, &QLabel::setText);
    connect(yolo_, &YoloService::detectionsReady,
            yoloStatusLabel_, &QLabel::setText);

    connect(coordinator_, &ApplicationCoordinator::handRaiseResultReady,
            this, [this](const contracts::HandRaiseResult &result) {
                handRaiseStatusLabel_->setText(handRaiseMessage(result));
            });

    connect(coordinator_, &ApplicationCoordinator::operationFailed,
            this, [this](const QString &message) {
                statusBar()->showMessage(message, 8000);
            });

    connect(yolo_, &YoloService::statusChanged, this,
            [this, start, stop](const QString &status) {
                if (status.contains(QStringLiteral("failed"), Qt::CaseInsensitive) ||
                    status.contains(QStringLiteral("stopped"), Qt::CaseInsensitive)) {
                    start->setEnabled(true);
                    stop->setEnabled(false);
                    handRaiseStatusLabel_->setText(
                        QStringLiteral("Hand-raise detection stopped"));
                }
            });
}

MainWindow::~MainWindow() {
    if (coordinator_) {
        coordinator_->stopYolo();
    }
}
