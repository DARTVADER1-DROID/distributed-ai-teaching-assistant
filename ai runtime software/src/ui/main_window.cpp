#include "ui/main_window.h"
#include "ai/yolo/yolo_service.h"
#include "application/application_coordinator.h"
#include "camera/camera_service.h"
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
MainWindow::MainWindow(QWidget *parent):QMainWindow(parent),
    camera_(new CameraService(this)),yolo_(new YoloService(this)),
    coordinator_(new ApplicationCoordinator(*camera_,*yolo_,this)) {
    setWindowTitle(QStringLiteral("AI Teaching Assistant")); resize(1100,760);
    auto *central=new QWidget(this); auto *layout=new QVBoxLayout(central);
    auto *heading=new QLabel(QStringLiteral("AI Teaching Assistant"),central);
    QFont font=heading->font();font.setPointSize(20);font.setBold(true);heading->setFont(font);
    cameraPanel_=new CameraPanel(*camera_,central);
    auto *modelHeading=new QLabel(QStringLiteral("YOLOv8 ONNX model"),central);
    modelPathEdit_=new QLineEdit(central);
    modelPathEdit_->setPlaceholderText(QStringLiteral("Select a YOLOv8 detection model (.onnx)"));
    auto *browse=new QPushButton(QStringLiteral("Browse…"),central);
    auto *start=new QPushButton(QStringLiteral("Start YOLOv8"),central);
    auto *stop=new QPushButton(QStringLiteral("Stop YOLOv8"),central);stop->setEnabled(false);
    yoloStatusLabel_=new QLabel(QStringLiteral("YOLOv8 stopped"),central);
    auto *pathRow=new QHBoxLayout();pathRow->addWidget(modelPathEdit_,1);pathRow->addWidget(browse);
    auto *controls=new QHBoxLayout();controls->addWidget(start);controls->addWidget(stop);controls->addWidget(yoloStatusLabel_,1);
    layout->addWidget(heading);layout->addWidget(cameraPanel_,1);layout->addWidget(modelHeading);layout->addLayout(pathRow);layout->addLayout(controls);
    setCentralWidget(central);statusBar()->showMessage(QStringLiteral("Ready"));
    connect(browse,&QPushButton::clicked,this,[this]{
        const QString path=QFileDialog::getOpenFileName(this,QStringLiteral("Select YOLOv8 ONNX model"),QString(),QStringLiteral("ONNX models (*.onnx)"));
        if(!path.isEmpty())modelPathEdit_->setText(path);
    });
    connect(start,&QPushButton::clicked,this,[this,start,stop]{
        if(coordinator_->startYolo(modelPathEdit_->text())){start->setEnabled(false);stop->setEnabled(true);}
    });
    connect(stop,&QPushButton::clicked,this,[this,start,stop]{
        coordinator_->stopYolo();start->setEnabled(true);stop->setEnabled(false);
    });
    connect(yolo_,&YoloService::statusChanged,yoloStatusLabel_,&QLabel::setText);
    connect(yolo_,&YoloService::detectionsReady,yoloStatusLabel_,&QLabel::setText);
    connect(coordinator_,&ApplicationCoordinator::operationFailed,this,[this](const QString &message){statusBar()->showMessage(message,8000);});
    connect(yolo_,&YoloService::statusChanged,this,[start,stop](const QString &status){
        if(status.contains(QStringLiteral("failed"),Qt::CaseInsensitive)||status.contains(QStringLiteral("stopped"),Qt::CaseInsensitive)){
            start->setEnabled(true);stop->setEnabled(false);
        }
    });
}
MainWindow::~MainWindow(){if(coordinator_)coordinator_->stopYolo();}
