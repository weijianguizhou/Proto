#include "app/MainWindow.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVTKOpenGLNativeWidget.h>

namespace {

// Pick an installed CJK-capable family so the Chinese UI does not turn into
// tofu boxes on minimal Debian/WSL installs.
void applyUIFont() {
    const QStringList preferred = {
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("WenQuanYi Micro Hei"),
        QStringLiteral("WenQuanYi Zen Hei"),
        QStringLiteral("Source Han Sans SC"),
        QStringLiteral("SimHei"),
    };

    const QStringList families = QFontDatabase::families();
    for (const QString& family : preferred) {
        if (families.contains(family)) {
            QFont font = QApplication::font();
            font.setFamily(family);
            QApplication::setFont(font);
            return;
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Proto"));
    QApplication::setOrganizationName(QStringLiteral("Proto"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/proto.png")));
    applyUIFont();

    QString screenshotPath;
    QString windowScreenshotPath;
    QString viewName;
    QStringList files;
    // QCoreApplication::arguments() is decoded from GetCommandLineW on Windows,
    // so Chinese/Unicode paths survive; raw argv is in the ANSI code page there.
    const QStringList arguments = QCoreApplication::arguments();
    for (int i = 1; i < arguments.size(); ++i) {
        const QString& argument = arguments.at(i);
        if (argument == QStringLiteral("--screenshot") && i + 1 < arguments.size()) {
            screenshotPath = arguments.at(++i);
        } else if (argument == QStringLiteral("--screenshot-window") && i + 1 < arguments.size()) {
            windowScreenshotPath = arguments.at(++i);
        } else if (argument == QStringLiteral("--view") && i + 1 < arguments.size()) {
            viewName = arguments.at(++i);
        } else {
            files.append(argument);
        }
    }

    MainWindow window;
    window.show();

    if (!files.isEmpty()) {
        window.openFile(files.first());
    }
    if (!viewName.isEmpty()) {
        window.setViewByName(viewName);
    }

    if (!screenshotPath.isEmpty() || !windowScreenshotPath.isEmpty()) {
        QTimer::singleShot(1500, &app, [&window, &app, screenshotPath, windowScreenshotPath]() {
            if (!screenshotPath.isEmpty()) {
                window.saveScreenshot(screenshotPath);
            }
            if (!windowScreenshotPath.isEmpty()) {
                window.saveWindowScreenshot(windowScreenshotPath);
            }
            app.quit();
        });
    }

    return app.exec();
}
