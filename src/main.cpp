#include "ui/MainWindow.h"
#include <QApplication>
#include <QStyleFactory>
#include <QSurfaceFormat>

int main(int argc, char* argv[]) {
    // 4x anti-aliasing for the 3D scenes; must be set before QApplication.
    QSurfaceFormat fmt = QSurfaceFormat::defaultFormat();
    fmt.setSamples(4);
    fmt.setDepthBufferSize(24);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    app.setApplicationName("NSTL CFD");
    app.setOrganizationName("NSTL");
    app.setStyle(QStyleFactory::create("Fusion"));

    nstl::cfd::MainWindow win;
    win.show();
    return app.exec();
}
