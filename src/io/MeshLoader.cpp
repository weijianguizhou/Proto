#include "io/MeshLoader.h"

#include "io/PathUtils.h"

#include <vtkNew.h>
#include <vtkOBJReader.h>
#include <vtkPointData.h>
#include <vtkPolyDataNormals.h>
#include <vtkSTLReader.h>

#include <algorithm>
#include <cctype>

namespace proto {
namespace {

std::string lowerExtension(const std::filesystem::path& path) {
    std::string extension = pathToUtf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

vtkSmartPointer<vtkPolyData> computeNormals(vtkPolyData* input) {
    vtkNew<vtkPolyDataNormals> normals;
    normals->SetInputData(input);
    normals->SplittingOff();
    normals->ConsistencyOn();
    normals->AutoOrientNormalsOn();
    normals->Update();

    vtkSmartPointer<vtkPolyData> output = normals->GetOutput();
    return output;
}

} // namespace

vtkSmartPointer<vtkPolyData> MeshLoader::load(const std::filesystem::path& path) {
    lastError_.clear();

    std::error_code error;
    const std::filesystem::path absolute = std::filesystem::absolute(path, error);
    const std::string key = pathToUtf8(error ? path : absolute);

    const auto cached = cache_.find(key);
    if (cached != cache_.end()) {
        return cached->second;
    }

    const std::string extension = lowerExtension(path);
    vtkSmartPointer<vtkPolyData> polyData;

    if (extension == ".obj") {
        vtkNew<vtkOBJReader> reader;
        reader->SetFileName(key.c_str());
        reader->Update();
        polyData = reader->GetOutput();
    } else if (extension == ".stl") {
        vtkNew<vtkSTLReader> reader;
        reader->SetFileName(key.c_str());
        reader->Update();
        polyData = reader->GetOutput();
    } else {
        if (extension == ".dae") {
            lastError_ = "暂不支持 DAE 网格，请转换为 OBJ/STL 或等待后续版本：" + key;
        } else {
            lastError_ = "不支持的网格格式：" + extension;
        }
        return nullptr;
    }

    if (polyData == nullptr || polyData->GetNumberOfPoints() == 0) {
        lastError_ = "网格为空或读取失败：" + key;
        return nullptr;
    }

    if (polyData->GetPointData() == nullptr || polyData->GetPointData()->GetNormals() == nullptr) {
        polyData = computeNormals(polyData);
    }

    cache_[key] = polyData;
    return polyData;
}

} // namespace proto
