#pragma once

#include <QMainWindow>

#include <memory>

class QLabel;
class QVTKOpenGLNativeWidget;
class QDragEnterEvent;
class QDropEvent;

namespace proto {
class SceneRenderer;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    bool openFile(const QString& path);
    void saveScreenshot(const QString& path);
    void saveWindowScreenshot(const QString& path);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void createMenus();
    void openUrdfDialog();
    void openObjDialog();
    void loadUrdf(const QString& path);
    void loadObj(const QString& path);
    void fitView();
    void showWarnings(const QStringList& warnings);
    void updateView();

    QVTKOpenGLNativeWidget* vtkWidget_{nullptr};
    std::unique_ptr<proto::SceneRenderer> scene_;
    QLabel* statusLabel_{nullptr};
    QString lastDirectory_;
};
