#include "app/MainWindow.h"

#include "io/UrdfParser.h"
#include "render/SceneRenderer.h"

#include <QAction>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QStatusBar>
#include <QUrl>
#include <QVTKOpenGLNativeWidget.h>

#include <vtkRenderWindow.h>
#include <vtkNew.h>
#include <vtkPNGWriter.h>
#include <vtkWindowToImageFilter.h>

#include <filesystem>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("Proto"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/proto.png")));
    resize(1280, 800);
    setAcceptDrops(true);

    vtkWidget_ = new QVTKOpenGLNativeWidget(this);
    setCentralWidget(vtkWidget_);

    scene_ = std::make_unique<proto::SceneRenderer>();
    scene_->attachTo(vtkWidget_->renderWindow());

    createMenus();

    statusLabel_ = new QLabel(this);
    statusBar()->addWidget(statusLabel_);
    statusLabel_->setText(tr("就绪 — 打开 URDF 或 OBJ 开始"));
}

MainWindow::~MainWindow() = default;

void MainWindow::createMenus() {
    QMenu* fileMenu = menuBar()->addMenu(tr("文件(&F)"));

    auto* openUrdf = new QAction(tr("打开 URDF…"), this);
    openUrdf->setShortcut(QKeySequence(QStringLiteral("Ctrl+U")));
    connect(openUrdf, &QAction::triggered, this, &MainWindow::openUrdfDialog);
    fileMenu->addAction(openUrdf);

    auto* openObj = new QAction(tr("打开 OBJ / STL…"), this);
    openObj->setShortcut(QKeySequence(QStringLiteral("Ctrl+O")));
    connect(openObj, &QAction::triggered, this, &MainWindow::openObjDialog);
    fileMenu->addAction(openObj);

    fileMenu->addSeparator();

    auto* quit = new QAction(tr("退出"), this);
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(quit);

    QMenu* viewMenu = menuBar()->addMenu(tr("视图(&V)"));

    auto* fit = new QAction(tr("适配视图"), this);
    fit->setShortcut(QKeySequence(QStringLiteral("R")));
    connect(fit, &QAction::triggered, this, &MainWindow::fitView);
    viewMenu->addAction(fit);

    viewMenu->addSeparator();

    auto* grid = new QAction(tr("显示网格"), this);
    grid->setCheckable(true);
    grid->setChecked(true);
    grid->setShortcut(QKeySequence(QStringLiteral("G")));
    connect(grid, &QAction::toggled, this, [this](bool visible) {
        scene_->setGridVisible(visible);
        updateView();
    });
    viewMenu->addAction(grid);

    auto* axes = new QAction(tr("显示坐标轴"), this);
    axes->setCheckable(true);
    axes->setChecked(true);
    axes->setShortcut(QKeySequence(QStringLiteral("A")));
    connect(axes, &QAction::toggled, this, [this](bool visible) {
        scene_->setAxesVisible(visible);
        updateView();
    });
    viewMenu->addAction(axes);

    QMenu* helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    auto* about = new QAction(tr("关于 Proto"), this);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, tr("关于 Proto"),
                           tr("<h3>Proto %1</h3>"
                              "<p>多体系统动力学求解器的实时模型显示与后处理平台。</p>"
                              "<p>当前版本：URDF / OBJ / STL 静态模型查看。</p>")
                               .arg(QStringLiteral("0.1.0")));
    });
    helpMenu->addAction(about);
}

void MainWindow::openUrdfDialog() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开 URDF"), lastDirectory_, tr("URDF 文件 (*.urdf);;所有文件 (*)"));
    if (!path.isEmpty()) {
        lastDirectory_ = QFileInfo(path).absolutePath();
        loadUrdf(path);
    }
}

void MainWindow::openObjDialog() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开网格"), lastDirectory_, tr("网格文件 (*.obj *.stl);;所有文件 (*)"));
    if (!path.isEmpty()) {
        lastDirectory_ = QFileInfo(path).absolutePath();
        loadObj(path);
    }
}

bool MainWindow::openFile(const QString& path) {
    const QString suffix = QFileInfo(path).suffix().toLower();

    if (suffix == QStringLiteral("urdf")) {
        loadUrdf(path);
        return true;
    }
    if (suffix == QStringLiteral("obj") || suffix == QStringLiteral("stl")) {
        loadObj(path);
        return true;
    }

    QMessageBox::warning(this, tr("不支持的格式"),
                         tr("当前仅支持 .urdf、.obj、.stl 文件：\n%1").arg(path));
    return false;
}

void MainWindow::loadUrdf(const QString& path) {
    const proto::UrdfParseResult result =
        proto::parseUrdf(std::filesystem::path(path.toStdString()));

    if (!result.ok) {
        QMessageBox::critical(this, tr("加载失败"), QString::fromStdString(result.error));
        return;
    }

    if (!scene_->addModel(result.model)) {
        QMessageBox::critical(this, tr("装配失败"), QString::fromStdString(scene_->lastError()));
        return;
    }

    scene_->fitCamera();
    updateView();

    statusLabel_->setText(tr("已加载 %1 — %2 个 link，%3 个 visual")
                              .arg(QString::fromStdString(result.model.name))
                              .arg(result.model.links.size())
                              .arg(scene_->actorCount()));

    QStringList warnings;
    warnings.reserve(static_cast<int>(result.model.warnings.size()) + 1);
    for (const std::string& warning : result.model.warnings) {
        warnings << QString::fromStdString(warning);
    }
    if (!scene_->lastError().empty()) {
        warnings << QString::fromStdString(scene_->lastError());
    }
    if (!warnings.isEmpty()) {
        showWarnings(warnings);
    }
}

void MainWindow::loadObj(const QString& path) {
    if (!scene_->addSingleMesh(std::filesystem::path(path.toStdString()))) {
        QMessageBox::critical(this, tr("加载失败"), QString::fromStdString(scene_->lastError()));
        return;
    }

    scene_->fitCamera();
    updateView();

    statusLabel_->setText(tr("已加载网格 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::fitView() {
    scene_->fitCamera();
    updateView();
}

void MainWindow::updateView() {
    if (vtkWidget_ != nullptr && vtkWidget_->renderWindow() != nullptr) {
        vtkWidget_->renderWindow()->Render();
    }
}

void MainWindow::saveScreenshot(const QString& path) {
    if (vtkWidget_ == nullptr || vtkWidget_->renderWindow() == nullptr) {
        return;
    }

    vtkWidget_->renderWindow()->Render();

    vtkNew<vtkWindowToImageFilter> filter;
    filter->SetInput(vtkWidget_->renderWindow());
    filter->SetInputBufferTypeToRGBA();
    filter->ReadFrontBufferOff();
    filter->Update();

    vtkNew<vtkPNGWriter> writer;
    writer->SetFileName(path.toStdString().c_str());
    writer->SetInputConnection(filter->GetOutputPort());
    writer->Write();
}

void MainWindow::saveWindowScreenshot(const QString& path) {
    grab().save(path);
}

void MainWindow::showWarnings(const QStringList& warnings) {
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("部分内容未能加载"));
    box.setText(tr("模型已显示，但有 %1 条警告。").arg(warnings.size()));
    box.setDetailedText(warnings.join(QLatin1Char('\n')));
    box.exec();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (!event->mimeData()->hasUrls() || event->mimeData()->urls().isEmpty()) {
        event->ignore();
        return;
    }

    const QString suffix = QFileInfo(event->mimeData()->urls().first().toLocalFile()).suffix().toLower();
    if (suffix == QStringLiteral("urdf") || suffix == QStringLiteral("obj") ||
        suffix == QStringLiteral("stl")) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    if (!event->mimeData()->hasUrls() || event->mimeData()->urls().isEmpty()) {
        event->ignore();
        return;
    }
    openFile(event->mimeData()->urls().first().toLocalFile());
    event->acceptProposedAction();
}
