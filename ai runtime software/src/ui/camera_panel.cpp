#include "ui/camera_panel.h"
#include "camera/camera_service.h"
#include <QFont>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>
CameraPanel::CameraPanel(CameraService&camera,QWidget*parent):QWidget(parent),camera_(camera){
    auto*layout=new QVBoxLayout(this);auto*heading=new QLabel(QStringLiteral("Camera"),this);
    QFont font=heading->font();font.setPointSize(14);font.setBold(true);heading->setFont(font);
    previewLabel_=new QLabel(QStringLiteral("Camera is off"),this);previewLabel_->setAlignment(Qt::AlignCenter);previewLabel_->setMinimumSize(480,270);
    previewLabel_->setStyleSheet("QLabel { background: #17191d; color: #c8cbd0; border: 1px solid #454950; }");
    stateLabel_=new QLabel(QStringLiteral("Camera off"),this);startButton_=new QPushButton(QStringLiteral("Camera ON"),this);
    stopButton_=new QPushButton(QStringLiteral("Camera OFF"),this);stopButton_->setEnabled(false);
    auto*controls=new QHBoxLayout();controls->addWidget(startButton_);controls->addWidget(stopButton_);controls->addStretch();
    layout->addWidget(heading);layout->addWidget(previewLabel_,1);layout->addWidget(stateLabel_);layout->addLayout(controls);
    connect(startButton_,&QPushButton::clicked,&camera_,&CameraService::start);
    connect(stopButton_,&QPushButton::clicked,&camera_,&CameraService::stop);
    connect(&camera_,&CameraService::previewReady,this,&CameraPanel::showPreview);
    connect(&camera_,&CameraService::runningChanged,this,&CameraPanel::updateCameraState);
    connect(&camera_,&CameraService::cameraError,this,[this](const QString&m){stateLabel_->setText(QStringLiteral("Camera error: %1").arg(m));});
}
void CameraPanel::showPreview(const QImage&image){previewLabel_->setPixmap(QPixmap::fromImage(image).scaled(previewLabel_->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));}
void CameraPanel::updateCameraState(bool running){
    startButton_->setEnabled(!running);stopButton_->setEnabled(running);stateLabel_->setText(running?QStringLiteral("Camera running"):QStringLiteral("Camera off"));
    if(!running){previewLabel_->clear();previewLabel_->setText(QStringLiteral("Camera is off"));}
}
