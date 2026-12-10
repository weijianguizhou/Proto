#include "render/SceneRenderer.h"

#include "io/MeshLoader.h"
#include "io/PathUtils.h"

#include <vtkAxesActor.h>
#include <vtkCamera.h>
#include <vtkCellArray.h>
#include <vtkCubeSource.h>
#include <vtkCylinderSource.h>
#include <vtkLight.h>
#include <vtkMatrix4x4.h>
#include <vtkNew.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderer.h>
#include <vtkSphereSource.h>
#include <vtkTransform.h>
#include <vtkTransformPolyDataFilter.h>
#include <vtkVersion.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace proto {
namespace {

vtkSmartPointer<vtkActor> makeActor(const vtkSmartPointer<vtkPolyData>& polyData,
                                    const Material& material) {
    vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(polyData);
    mapper->ScalarVisibilityOff();

    vtkSmartPointer<vtkActor> actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(material.rgba[0], material.rgba[1], material.rgba[2]);
    actor->GetProperty()->SetOpacity(material.rgba[3]);
    actor->GetProperty()->SetInterpolationToPhong();
    actor->GetProperty()->SetSpecular(0.25);
    actor->GetProperty()->SetSpecularPower(30.0);
    return actor;
}

void applyTransform(vtkActor* actor, const Transform& transform, const Vec3& scale) {
    const std::array<double, 16> values = transform.toMatrix(scale);
    vtkNew<vtkMatrix4x4> matrix;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            matrix->SetElement(row, column, values[static_cast<std::size_t>(row * 4 + column)]);
        }
    }
    actor->SetUserMatrix(matrix);
}

} // namespace

SceneRenderer::SceneRenderer() : meshLoader_(std::make_unique<MeshLoader>()) {
    renderer_ = vtkSmartPointer<vtkRenderer>::New();
    setupScene();
}

SceneRenderer::~SceneRenderer() = default;

vtkRenderer* SceneRenderer::renderer() const { return renderer_; }

void SceneRenderer::setupScene() {
    renderer_->SetBackground(0.10, 0.11, 0.13);
    renderer_->GradientBackgroundOn();
    renderer_->SetBackground2(0.20, 0.22, 0.26);

    // Key + fill + camera headlight.
    vtkNew<vtkLight> key;
    key->SetPosition(2.0, -2.0, 3.0);
    key->SetFocalPoint(0.0, 0.0, 0.0);
    key->SetIntensity(0.85);
    renderer_->AddLight(key);

    vtkNew<vtkLight> fill;
    fill->SetPosition(-2.0, 2.0, 1.0);
    fill->SetFocalPoint(0.0, 0.0, 0.0);
    fill->SetIntensity(0.35);
    renderer_->AddLight(fill);

    vtkNew<vtkLight> headlight;
    headlight->SetLightTypeToCameraLight();
    headlight->SetIntensity(0.45);
    renderer_->AddLight(headlight);

    // Ground grid on z = 0.
    constexpr double halfExtent = 2.5;
    constexpr int divisions = 20;
    constexpr double step = (2.0 * halfExtent) / divisions;

    vtkNew<vtkPoints> points;
    vtkNew<vtkCellArray> lines;
    for (int i = 0; i <= divisions; ++i) {
        const double value = -halfExtent + i * step;
        const vtkIdType a = points->InsertNextPoint(-halfExtent, value, 0.0);
        const vtkIdType b = points->InsertNextPoint(halfExtent, value, 0.0);
        lines->InsertNextCell(2);
        lines->InsertCellPoint(a);
        lines->InsertCellPoint(b);

        const vtkIdType c = points->InsertNextPoint(value, -halfExtent, 0.0);
        const vtkIdType d = points->InsertNextPoint(value, halfExtent, 0.0);
        lines->InsertNextCell(2);
        lines->InsertCellPoint(c);
        lines->InsertCellPoint(d);
    }

    vtkNew<vtkPolyData> gridData;
    gridData->SetPoints(points);
    gridData->SetLines(lines);

    vtkNew<vtkPolyDataMapper> gridMapper;
    gridMapper->SetInputData(gridData);

    gridActor_ = vtkSmartPointer<vtkActor>::New();
    gridActor_->SetMapper(gridMapper);
    gridActor_->GetProperty()->SetColor(0.32, 0.34, 0.38);
    gridActor_->GetProperty()->SetLineWidth(1.0);
    gridActor_->PickableOff();
    renderer_->AddActor(gridActor_);

    axesActor_ = vtkSmartPointer<vtkAxesActor>::New();
    axesActor_->SetTotalLength(0.3, 0.3, 0.3);
    axesActor_->SetPosition(0.0, 0.0, 0.001);
    // The default 3D captions are sized for much larger models; keep the
    // colored shafts/tips and drop the giant X/Y/Z labels.
    axesActor_->SetXAxisLabelText("");
    axesActor_->SetYAxisLabelText("");
    axesActor_->SetZAxisLabelText("");
    axesActor_->PickableOff();
    renderer_->AddActor(axesActor_);
}

void SceneRenderer::attachTo(vtkRenderWindow* window) {
    window_ = window;
    if (window_ != nullptr) {
        window_->AddRenderer(renderer_);
        window_->Render();
    }
}

vtkSmartPointer<vtkPolyData> SceneRenderer::makePrimitive(const Geometry& geometry) {
    if (geometry.type == GeometryType::Box) {
        vtkNew<vtkCubeSource> source;
        source->SetXLength(std::max(geometry.size.x, 1e-6));
        source->SetYLength(std::max(geometry.size.y, 1e-6));
        source->SetZLength(std::max(geometry.size.z, 1e-6));
        source->Update();
        return source->GetOutput();
    }

    if (geometry.type == GeometryType::Sphere) {
        vtkNew<vtkSphereSource> source;
        source->SetRadius(std::max(geometry.radius, 1e-6));
        source->SetThetaResolution(32);
        source->SetPhiResolution(24);
        source->Update();
        return source->GetOutput();
    }

    if (geometry.type == GeometryType::Cylinder || geometry.type == GeometryType::Capsule) {
        vtkNew<vtkCylinderSource> source;
        source->SetRadius(std::max(geometry.radius, 1e-6));
        source->SetHeight(std::max(geometry.length, 1e-6));
        source->SetResolution(48);
        source->CappingOn();
        if (geometry.type == GeometryType::Capsule) {
#if VTK_VERSION_NUMBER >= VTK_VERSION_CHECK(9, 3, 0)
            source->SetCapsuleCap(true);
#endif
        }
        source->Update();

        // VTK cylinders are aligned with +Y; URDF cylinders are aligned with +Z.
        vtkNew<vtkTransform> transform;
        transform->RotateX(90.0);
        vtkNew<vtkTransformPolyDataFilter> filter;
        filter->SetInputConnection(source->GetOutputPort());
        filter->SetTransform(transform);
        filter->Update();
        return filter->GetOutput();
    }

    return nullptr;
}

bool SceneRenderer::addModel(const Model& model) {
    lastError_.clear();
    clear();

    std::vector<Transform> worldTransforms;
    if (!assembleRestPose(model, worldTransforms)) {
        lastError_ = "无法装配模型：关节树包含未知 link 或存在环路。";
        return false;
    }

    int skipped = 0;
    for (std::size_t linkIndex = 0; linkIndex < model.links.size(); ++linkIndex) {
        const Link& link = model.links[linkIndex];
        const Transform& linkWorld = worldTransforms[linkIndex];

        for (const Visual& visual : link.visuals) {
            vtkSmartPointer<vtkPolyData> polyData;
            if (visual.geometry.type == GeometryType::Mesh) {
                if (visual.geometry.meshPath.empty()) {
                    ++skipped;
                    continue;
                }
                polyData = meshLoader_->load(pathFromUtf8(visual.geometry.meshPath));
                if (polyData == nullptr) {
                    ++skipped;
                    if (!meshLoader_->lastError().empty()) {
                        lastError_ = meshLoader_->lastError();
                    }
                    continue;
                }
            } else {
                polyData = makePrimitive(visual.geometry);
                if (polyData == nullptr) {
                    ++skipped;
                    continue;
                }
            }

            vtkSmartPointer<vtkActor> actor = makeActor(polyData, visual.material);
            const Transform finalTransform = linkWorld * visual.origin;
            applyTransform(actor, finalTransform, visual.geometry.scale);
            renderer_->AddActor(actor);
            actors_.push_back(actor);
        }
    }

    if (skipped > 0) {
        if (!lastError_.empty()) {
            lastError_ += " ";
        }
        lastError_ += "有 " + std::to_string(skipped) + " 个 visual 未能加载。";
    }

    return true;
}

bool SceneRenderer::addSingleMesh(const std::filesystem::path& meshPath) {
    lastError_.clear();
    clear();

    const auto polyData = meshLoader_->load(meshPath);
    if (polyData == nullptr) {
        lastError_ = meshLoader_->lastError();
        return false;
    }

    Material material;
    material.rgba = {0.78, 0.80, 0.84, 1.0};
    vtkSmartPointer<vtkActor> actor = makeActor(polyData, material);
    renderer_->AddActor(actor);
    actors_.push_back(actor);
    return true;
}

void SceneRenderer::clear() {
    for (const auto& actor : actors_) {
        renderer_->RemoveActor(actor);
    }
    actors_.clear();
    lastError_.clear();
}

bool SceneRenderer::computeModelBounds(double center[3], double& diagonal) const {
    if (actors_.empty()) {
        center[0] = 0.0;
        center[1] = 0.0;
        center[2] = 0.0;
        diagonal = 1.0;
        return false;
    }

    constexpr double inf = std::numeric_limits<double>::infinity();
    double bounds[6] = {inf, -inf, inf, -inf, inf, -inf};
    for (const auto& actor : actors_) {
        double actorBounds[6];
        actor->GetBounds(actorBounds);
        bounds[0] = std::min(bounds[0], actorBounds[0]);
        bounds[1] = std::max(bounds[1], actorBounds[1]);
        bounds[2] = std::min(bounds[2], actorBounds[2]);
        bounds[3] = std::max(bounds[3], actorBounds[3]);
        bounds[4] = std::min(bounds[4], actorBounds[4]);
        bounds[5] = std::max(bounds[5], actorBounds[5]);
    }

    center[0] = (bounds[0] + bounds[1]) * 0.5;
    center[1] = (bounds[2] + bounds[3]) * 0.5;
    center[2] = (bounds[4] + bounds[5]) * 0.5;

    const double dx = bounds[1] - bounds[0];
    const double dy = bounds[3] - bounds[2];
    const double dz = bounds[5] - bounds[4];
    diagonal = std::sqrt(dx * dx + dy * dy + dz * dz);
    return true;
}

void SceneRenderer::fitCamera() {
    double center[3];
    double diagonal = 0.0;
    computeModelBounds(center, diagonal);
    const double distance = std::max(diagonal * 2.0, 1.2);

    vtkCamera* camera = renderer_->GetActiveCamera();
    double direction[3] = {0.0, 0.0, -1.0};
    camera->GetDirectionOfProjection(direction);

    camera->SetFocalPoint(center[0], center[1], center[2]);
    camera->SetPosition(center[0] - direction[0] * distance, center[1] - direction[1] * distance,
                        center[2] - direction[2] * distance);
    renderer_->ResetCameraClippingRange();
}

void SceneRenderer::setView(ViewPreset preset) {
    double center[3];
    double diagonal = 0.0;
    computeModelBounds(center, diagonal);
    const double distance = std::max(diagonal * 2.0, 1.2);

    double direction[3] = {0.75, -0.95, 0.65};
    double up[3] = {0.0, 0.0, 1.0};

    switch (preset) {
    case ViewPreset::Front:
        direction[0] = 1.0;
        direction[1] = 0.0;
        direction[2] = 0.0;
        break;
    case ViewPreset::Back:
        direction[0] = -1.0;
        direction[1] = 0.0;
        direction[2] = 0.0;
        break;
    case ViewPreset::Left:
        direction[0] = 0.0;
        direction[1] = 1.0;
        direction[2] = 0.0;
        break;
    case ViewPreset::Right:
        direction[0] = 0.0;
        direction[1] = -1.0;
        direction[2] = 0.0;
        break;
    case ViewPreset::Top:
        direction[0] = 0.0;
        direction[1] = 0.0;
        direction[2] = 1.0;
        up[0] = 0.0;
        up[1] = 1.0;
        up[2] = 0.0;
        break;
    case ViewPreset::Bottom:
        direction[0] = 0.0;
        direction[1] = 0.0;
        direction[2] = -1.0;
        up[0] = 0.0;
        up[1] = -1.0;
        up[2] = 0.0;
        break;
    case ViewPreset::Isometric:
        break;
    }

    const double length = std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] +
                                    direction[2] * direction[2]);
    if (length > 1e-9) {
        direction[0] /= length;
        direction[1] /= length;
        direction[2] /= length;
    }

    vtkCamera* camera = renderer_->GetActiveCamera();
    camera->SetFocalPoint(center[0], center[1], center[2]);
    camera->SetPosition(center[0] + direction[0] * distance, center[1] + direction[1] * distance,
                        center[2] + direction[2] * distance);
    camera->SetViewUp(up[0], up[1], up[2]);
    renderer_->ResetCameraClippingRange();
}

void SceneRenderer::setGridVisible(bool visible) {
    if (gridActor_ != nullptr) {
        gridActor_->SetVisibility(visible ? 1 : 0);
    }
}

void SceneRenderer::setAxesVisible(bool visible) {
    if (axesActor_ != nullptr) {
        axesActor_->SetVisibility(visible ? 1 : 0);
    }
}

} // namespace proto
