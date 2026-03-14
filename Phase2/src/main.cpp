#include <QApplication>
#include <QSurfaceFormat>
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char* argv[]) {
    // High-DPI support
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName("NexusDM");
    app.setApplicationVersion("0.2.0");
    app.setOrganizationName("Nexus");

    // Smooth rendering
    QSurfaceFormat fmt;
    fmt.setSamples(8);
    QSurfaceFormat::setDefaultFormat(fmt);

    // Global stylesheet
    app.setStyleSheet(Theme::stylesheet());

    // Font
    app.setFont(Theme::uiFont(13));

    MainWindow w;
    w.show();

    return app.exec();
}
