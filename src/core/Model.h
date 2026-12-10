#pragma once

#include "core/Transform.h"

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace proto {

struct Material {
    std::string name;
    std::array<double, 4> rgba{0.8, 0.8, 0.8, 1.0};
};

enum class GeometryType {
    Mesh,
    Box,
    Cylinder,
    Capsule,
    Sphere,
};

struct Geometry {
    GeometryType type{GeometryType::Mesh};

    // Mesh
    std::string meshPath; // resolved absolute path
    Vec3 scale{1.0, 1.0, 1.0};

    // Box (full extents)
    Vec3 size{1.0, 1.0, 1.0};

    // Cylinder / sphere
    double radius{0.5};
    double length{1.0};
};

struct Visual {
    Transform origin;
    Geometry geometry;
    Material material;
};

struct Link {
    std::string name;
    std::vector<Visual> visuals;
};

struct Joint {
    std::string name;
    std::string type; // revolute, continuous, prismatic, fixed, ...
    std::string parent;
    std::string child;
    Transform origin;
    Vec3 axis{0.0, 0.0, 1.0};
    double lower{0.0};
    double upper{0.0};
};

struct Model {
    std::string name;
    std::vector<Link> links;
    std::vector<Joint> joints;
    std::unordered_map<std::string, int> linkIndex;
    std::vector<std::string> warnings;

    int findLink(const std::string& linkName) const;
};

// Compute the world transform of every link at the zero configuration
// (all joint displacements = 0). Returns false on an unknown link or a cycle.
bool assembleRestPose(const Model& model, std::vector<Transform>& worldTransforms);

} // namespace proto
