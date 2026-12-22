#include "ui/main_window.h"
#include "contracts/detection.h"
#include "contracts/hand_raise_result.h"
#include "contracts/video_frame.h"
#include <QApplication>
#include <QMetaType>
int main(int argc, char *argv[]) {
    QApplication application(argc, argv);
    QApplication::setApplicationName("Teaching Assistant");
    QApplication::setOrganizationName("DARTVADER1-DROID");
    qRegisterMetaType<contracts::VideoFramePtr>("contracts::VideoFramePtr");
    qRegisterMetaType<contracts::DetectionBatchPtr>("contracts::DetectionBatchPtr");
    qRegisterMetaType<contracts::HandRaiseResult>("contracts::HandRaiseResult");
    MainWindow window;
    window.show();
    return application.exec();
}
