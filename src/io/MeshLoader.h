#pragma once

#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

#include <filesystem>
#include <string>
#include <unordered_map>

namespace proto {

// Loads OBJ/STL meshes through VTK and caches them by absolute path. Visuals
// that share a mesh therefore share the same vtkPolyData instance.
class MeshLoader {
public:
    vtkSmartPointer<vtkPolyData> load(const std::filesystem::path& path);

    const std::string& lastError() const { return lastError_; }

private:
    std::unordered_map<std::string, vtkSmartPointer<vtkPolyData>> cache_;
    std::string lastError_;
};

} // namespace proto
