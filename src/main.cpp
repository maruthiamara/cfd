#include "ui/LoadingPage.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include <QApplication>
#include <QSettings>
#include <QStyleFactory>
#include <QSurfaceFormat>
#include <memory>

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

    nstl::cfd::Theme::apply(QSettings().value("ui/darkMode", false).toBool());

    std::unique_ptr<nstl::cfd::MainWindow> win;
    auto* splash = new nstl::cfd::LoadingPage();
    QObject::connect(splash, &nstl::cfd::LoadingPage::prepareWorkbench, [&]() {
        if (!win) win = std::make_unique<nstl::cfd::MainWindow>();
    });
    QObject::connect(splash, &nstl::cfd::LoadingPage::readyToLaunch, [&]() {
        if (!win) win = std::make_unique<nstl::cfd::MainWindow>();
        win->show();
        splash->close();
        splash->deleteLater();
    });
    splash->start();

    return app.exec();
}
