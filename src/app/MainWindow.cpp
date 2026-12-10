#include "app/MainWindow.h"

#include "app/IconFactory.h"
#include "io/MjcfParser.h"
#include "io/ParseResult.h"
#include "io/PathUtils.h"
#include "io/UrdfParser.h"
#include "render/SceneRenderer.h"

#include <QAction>
#include <QApplication>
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
#include <QPalette>
#include <QSize>
#include <QStatusBar>
#include <QToolBar>
#include <QUrl>
#include <QVTKOpenGLNativeWidget.h>

#include <vtkNew.h>
#include <vtkPNGWriter.h>
#include <vtkRenderWindow.h>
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

    createActions();
    createMenus();
    createToolBar();

    statusLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(statusLabel_);
    statusLabel_->setText(tr("就绪 — 打开 URDF 或 OBJ 开始"));
}

MainWindow::~MainWindow() = default;

void MainWindow::createActions() {
    const QColor iconColor = palette().color(QPalette::ButtonText);

    openUrdfAction_ = new QAction(IconFactory::document(iconColor), tr("打开 URDF…"), this);
    openUrdfAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+U")));
    openUrdfAction_->setStatusTip(tr("打开 URDF 模型文件"));
    openUrdfAction_->setToolTip(tr("打开 URDF 模型文件 (Ctrl+U)"));
    connect(openUrdfAction_, &QAction::triggered, this, &MainWindow::openUrdfDialog);

    openMjcfAction_ = new QAction(IconFactory::robot(iconColor), tr("打开 MJCF…"), this);
    openMjcfAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+M")));
    openMjcfAction_->setStatusTip(tr("打开 MuJoCo MJCF 模型文件"));
    openMjcfAction_->setToolTip(tr("打开 MuJoCo MJCF 模型文件 (Ctrl+M)"));
    connect(openMjcfAction_, &QAction::triggered, this, &MainWindow::openMjcfDialog);

    openObjAction_ = new QAction(IconFactory::mesh(iconColor), tr("打开 OBJ / STL…"), this);
    openObjAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+O")));
    openObjAction_->setStatusTip(tr("打开 OBJ 或 STL 网格文件"));
    openObjAction_->setToolTip(tr("打开 OBJ 或 STL 网格文件 (Ctrl+O)"));
    connect(openObjAction_, &QAction::triggered, this, &MainWindow::openObjDialog);

    fitAction_ = new QAction(IconFactory::fit(iconColor), tr("适配视图"), this);
    fitAction_->setShortcut(QKeySequence(QStringLiteral("R")));
    fitAction_->setStatusTip(tr("缩放到当前模型"));
    fitAction_->setToolTip(tr("适配视图 (R)"));
    connect(fitAction_, &QAction::triggered, this, &MainWindow::fitView);

    auto makeViewAction = [&](const QString& text, const QString& tip, proto::ViewPreset preset,
                              const QString& shortcut) {
        auto* action = new QAction(IconFactory::view(preset, iconColor), text, this);
        action->setStatusTip(tip);
        action->setToolTip(tip);
        action->setShortcut(QKeySequence(shortcut));
        connect(action, &QAction::triggered, this, [this, preset] { applyView(preset); });
        return action;
    };

    frontAction_ = makeViewAction(tr("前视"), tr("从 +X 方向观察（模型前方）"), proto::ViewPreset::Front,
                                  QStringLiteral("Ctrl+1"));
    backAction_ = makeViewAction(tr("后视"), tr("从 -X 方向观察"), proto::ViewPreset::Back,
                                 QStringLiteral("Ctrl+2"));
    leftAction_ = makeViewAction(tr("左视"), tr("从 +Y 方向观察"), proto::ViewPreset::Left,
                                 QStringLiteral("Ctrl+3"));
    rightAction_ = makeViewAction(tr("右视"), tr("从 -Y 方向观察"), proto::ViewPreset::Right,
                                  QStringLiteral("Ctrl+4"));
    topAction_ = makeViewAction(tr("顶视"), tr("从 +Z 方向观察"), proto::ViewPreset::Top,
                                QStringLiteral("Ctrl+5"));
    bottomAction_ = makeViewAction(tr("底视"), tr("从 -Z 方向观察"), proto::ViewPreset::Bottom,
                                   QStringLiteral("Ctrl+6"));
    isometricAction_ = makeViewAction(tr("等轴测"), tr("等轴测视角"), proto::ViewPreset::Isometric,
                                      QStringLiteral("Ctrl+7"));

    gridAction_ = new QAction(IconFactory::grid(iconColor), tr("显示网格"), this);
    gridAction_->setCheckable(true);
    gridAction_->setChecked(true);
    gridAction_->setShortcut(QKeySequence(QStringLiteral("G")));
    gridAction_->setStatusTip(tr("显示或隐藏地面网格"));
    gridAction_->setToolTip(tr("显示/隐藏地面网格 (G)"));
    connect(gridAction_, &QAction::toggled, this, [this](bool visible) {
        scene_->setGridVisible(visible);
        updateView();
    });

    axesAction_ = new QAction(IconFactory::axes(iconColor), tr("显示坐标轴"), this);
    axesAction_->setCheckable(true);
    axesAction_->setChecked(true);
    axesAction_->setShortcut(QKeySequence(QStringLiteral("A")));
    axesAction_->setStatusTip(tr("显示或隐藏世界坐标轴"));
    axesAction_->setToolTip(tr("显示/隐藏世界坐标轴 (A)"));
    connect(axesAction_, &QAction::toggled, this, [this](bool visible) {
        scene_->setAxesVisible(visible);
        updateView();
    });
}

void MainWindow::createMenus() {
    QMenu* fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    fileMenu->addAction(openUrdfAction_);
    fileMenu->addAction(openMjcfAction_);
    fileMenu->addAction(openObjAction_);
    fileMenu->addSeparator();

    auto* quit = new QAction(tr("退出"), this);
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(quit);

    QMenu* viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    viewMenu->addAction(fitAction_);
    viewMenu->addSeparator();
    viewMenu->addAction(frontAction_);
    viewMenu->addAction(backAction_);
    viewMenu->addAction(leftAction_);
    viewMenu->addAction(rightAction_);
    viewMenu->addAction(topAction_);
    viewMenu->addAction(bottomAction_);
    viewMenu->addAction(isometricAction_);
    viewMenu->addSeparator();
    viewMenu->addAction(gridAction_);
    viewMenu->addAction(axesAction_);

    QMenu* helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    auto* about = new QAction(tr("关于 Proto"), this);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, tr("关于 Proto"),
                           tr("<h3>Proto %1</h3>"
                              "<p>多体系统动力学求解器的实时模型显示与后处理平台。</p>"
                              "<p>当前版本：URDF / OBJ / STL 静态模型查看。</p>")
                               .arg(QApplication::applicationVersion()));
    });
    helpMenu->addAction(about);
}

void MainWindow::createToolBar() {
    QToolBar* toolbar = addToolBar(tr("主工具栏"));
    toolbar->setObjectName(QStringLiteral("MainToolBar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setIconSize(QSize(22, 22));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

    toolbar->addAction(openUrdfAction_);
    toolbar->addAction(openMjcfAction_);
    toolbar->addAction(openObjAction_);
    toolbar->addSeparator();
    toolbar->addAction(fitAction_);
    toolbar->addSeparator();

    auto* viewLabel = new QLabel(tr("视图"), toolbar);
    viewLabel->setContentsMargins(4, 0, 6, 0);
    toolbar->addWidget(viewLabel);

    toolbar->addAction(frontAction_);
    toolbar->addAction(backAction_);
    toolbar->addAction(leftAction_);
    toolbar->addAction(rightAction_);
    toolbar->addAction(topAction_);
    toolbar->addAction(bottomAction_);
    toolbar->addAction(isometricAction_);
    toolbar->addSeparator();
    toolbar->addAction(gridAction_);
    toolbar->addAction(axesAction_);
}

void MainWindow::openUrdfDialog() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开 URDF"), lastDirectory_, tr("URDF 文件 (*.urdf);;所有文件 (*)"));
    if (!path.isEmpty()) {
        lastDirectory_ = QFileInfo(path).absolutePath();
        loadUrdf(path);
    }
}

void MainWindow::openMjcfDialog() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开 MJCF"), lastDirectory_, tr("MJCF 文件 (*.xml *.mjcf);;所有文件 (*)"));
    if (!path.isEmpty()) {
        lastDirectory_ = QFileInfo(path).absolutePath();
        loadMjcf(path);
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
    if (suffix == QStringLiteral("mjcf") || suffix == QStringLiteral("xml")) {
        loadMjcf(path);
        return true;
    }
    if (suffix == QStringLiteral("obj") || suffix == QStringLiteral("stl")) {
        loadObj(path);
        return true;
    }

    QMessageBox::warning(this, tr("不支持的格式"),
                         tr("当前仅支持 .urdf、.xml/.mjcf、.obj、.stl 文件：\n%1").arg(path));
    return false;
}

void MainWindow::loadUrdf(const QString& path) {
    finishLoad(proto::parseUrdf(proto::pathFromUtf8(path.toStdString())));
}

void MainWindow::loadMjcf(const QString& path) {
    finishLoad(proto::parseMjcf(proto::pathFromUtf8(path.toStdString())));
}

void MainWindow::finishLoad(const proto::ParseResult& result) {
    if (!result.ok) {
        QMessageBox::critical(this, tr("加载失败"), QString::fromStdString(result.error));
        return;
    }

    if (!scene_->addModel(result.model)) {
        QMessageBox::critical(this, tr("装配失败"), QString::fromStdString(scene_->lastError()));
        return;
    }

    scene_->setView(proto::ViewPreset::Isometric);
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
    if (!scene_->addSingleMesh(proto::pathFromUtf8(path.toStdString()))) {
        QMessageBox::critical(this, tr("加载失败"), QString::fromStdString(scene_->lastError()));
        return;
    }

    scene_->setView(proto::ViewPreset::Isometric);
    updateView();

    statusLabel_->setText(tr("已加载网格 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::fitView() {
    scene_->fitCamera();
    updateView();
}

void MainWindow::applyView(proto::ViewPreset preset) {
    scene_->setView(preset);
    updateView();
}

bool MainWindow::setViewByName(const QString& name) {
    const QString key = name.trimmed().toLower();
    if (key == QStringLiteral("front")) {
        applyView(proto::ViewPreset::Front);
    } else if (key == QStringLiteral("back")) {
        applyView(proto::ViewPreset::Back);
    } else if (key == QStringLiteral("left")) {
        applyView(proto::ViewPreset::Left);
    } else if (key == QStringLiteral("right")) {
        applyView(proto::ViewPreset::Right);
    } else if (key == QStringLiteral("top")) {
        applyView(proto::ViewPreset::Top);
    } else if (key == QStringLiteral("bottom")) {
        applyView(proto::ViewPreset::Bottom);
    } else if (key == QStringLiteral("iso") || key == QStringLiteral("isometric")) {
        applyView(proto::ViewPreset::Isometric);
    } else {
        return false;
    }
    return true;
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
    if (suffix == QStringLiteral("urdf") || suffix == QStringLiteral("mjcf") ||
        suffix == QStringLiteral("xml") || suffix == QStringLiteral("obj") ||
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
