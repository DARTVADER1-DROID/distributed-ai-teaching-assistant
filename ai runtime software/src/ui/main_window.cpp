#include "ui/main_window.h"

#include <QFont>
#include <QLabel>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("AI Teaching Assistant Runtime");
    resize(1100, 700);

    auto *centralWidget = new QWidget(this);
    auto *layout = new QVBoxLayout(centralWidget);

    auto *heading = new QLabel("AI Teaching Assistant", centralWidget);
    QFont headingFont = heading->font();
    headingFont.setPointSize(20);
    headingFont.setBold(true);
    heading->setFont(headingFont);

    auto *description = new QLabel(
        "Runtime workspace scaffold — services are not connected yet.",
        centralWidget
    );
    description->setWordWrap(true);

    layout->addWidget(heading);
    layout->addWidget(description);
    layout->addStretch();

    setCentralWidget(centralWidget);
    statusBar()->showMessage("Runtime ready");
}
