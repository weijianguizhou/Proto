#include "app/MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVTKOpenGLNativeWidget.h>

int main(int argc, char** argv) {
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Proto"));
    QApplication::setOrganizationName(QStringLiteral("Proto"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/proto.png")));

    QString screenshotPath;
    QStringList files;
    for (int i = 1; i < argc; ++i) {
        const QString argument = QString::fromLocal8Bit(argv[i]);
        if (argument == QStringLiteral("--screenshot") && i + 1 < argc) {
            screenshotPath = QString::fromLocal8Bit(argv[++i]);
        } else {
            files.append(argument);
        }
    }

    MainWindow window;
    window.show();

    if (!files.isEmpty()) {
        window.openFile(files.first());
    }

    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(1500, &app, [&window, &app, screenshotPath]() {
            window.saveScreenshot(screenshotPath);
            app.quit();
        });
    }

    return app.exec();
}
