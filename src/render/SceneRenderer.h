#pragma once

#include "core/Model.h"
#include "core/ViewPreset.h"

#include <vtkActor.h>
#include <vtkSmartPointer.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class vtkRenderer;
class vtkRenderWindow;
class vtkAxesActor;
class vtkPolyData;

namespace proto {

class MeshLoader;

class SceneRenderer {
public:
    SceneRenderer();
    ~SceneRenderer();

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    void attachTo(vtkRenderWindow* window);

    bool addModel(const Model& model);
    bool addSingleMesh(const std::filesystem::path& meshPath);

    void clear();
    void fitCamera();
    void setView(ViewPreset preset);

    void setGridVisible(bool visible);
    void setAxesVisible(bool visible);

    int actorCount() const { return static_cast<int>(actors_.size()); }
    const std::string& lastError() const { return lastError_; }
    vtkRenderer* renderer() const;

private:
    void setupScene();
    vtkSmartPointer<vtkPolyData> makePrimitive(const Geometry& geometry);
    bool computeModelBounds(double center[3], double& diagonal) const;

    vtkSmartPointer<vtkRenderer> renderer_;
    vtkRenderWindow* window_{nullptr};
    std::vector<vtkSmartPointer<vtkActor>> actors_;

    vtkSmartPointer<vtkActor> gridActor_;
    vtkSmartPointer<vtkAxesActor> axesActor_;
    std::unique_ptr<MeshLoader> meshLoader_;
    std::string lastError_;
};

} // namespace proto
