#pragma once

#include "core/ViewPreset.h"

#include <QMainWindow>
#include <QStringList>

#include <memory>

class QAction;
class QLabel;
class QToolBar;
class QVTKOpenGLNativeWidget;
class QDragEnterEvent;
class QDropEvent;

namespace proto {
class SceneRenderer;
struct ParseResult;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    bool openFile(const QString& path);
    bool setViewByName(const QString& name);
    void saveScreenshot(const QString& path);
    void saveWindowScreenshot(const QString& path);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void openUrdfDialog();
    void openMjcfDialog();
    void openObjDialog();
    void loadUrdf(const QString& path);
    void loadMjcf(const QString& path);
    void loadObj(const QString& path);
    void finishLoad(const proto::ParseResult& result);
    void fitView();
    void applyView(proto::ViewPreset preset);
    void showWarnings(const QStringList& warnings);
    void updateView();

    QVTKOpenGLNativeWidget* vtkWidget_{nullptr};
    std::unique_ptr<proto::SceneRenderer> scene_;
    QLabel* statusLabel_{nullptr};
    QString lastDirectory_;

    QAction* openUrdfAction_{nullptr};
    QAction* openMjcfAction_{nullptr};
    QAction* openObjAction_{nullptr};
    QAction* fitAction_{nullptr};
    QAction* gridAction_{nullptr};
    QAction* axesAction_{nullptr};
    QAction* frontAction_{nullptr};
    QAction* backAction_{nullptr};
    QAction* leftAction_{nullptr};
    QAction* rightAction_{nullptr};
    QAction* topAction_{nullptr};
    QAction* bottomAction_{nullptr};
    QAction* isometricAction_{nullptr};
};
