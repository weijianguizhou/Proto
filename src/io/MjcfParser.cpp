#include "io/MjcfParser.h"

#include "io/PathResolver.h"

#include "io/PathUtils.h"

#include <tinyxml2.h>

#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>

namespace proto {
namespace {

using tinyxml2::XMLElement;

constexpr double kPi = 3.14159265358979323846;

std::string attribute(const XMLElement* element, const char* name, const std::string& fallback = {}) {
    if (element == nullptr) {
        return fallback;
    }
    const char* value = element->Attribute(name);
    return value == nullptr ? fallback : std::string(value);
}

Vec3 parseVec3(const char* text, const Vec3& fallback) {
    if (text == nullptr) {
        return fallback;
    }
    std::istringstream stream(text);
    Vec3 value = fallback;
    stream >> value.x >> value.y >> value.z;
    return stream.fail() ? fallback : value;
}

int parseInt(const std::string& text, int fallback) {
    if (text.empty()) {
        return fallback;
    }
    char* end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    return end == text.c_str() ? fallback : static_cast<int>(value);
}

std::array<double, 4> parseColor(const char* text) {
    std::array<double, 4> rgba{0.8, 0.8, 0.8, 1.0};
    if (text == nullptr) {
        return rgba;
    }
    std::istringstream stream(text);
    stream >> rgba[0] >> rgba[1] >> rgba[2] >> rgba[3];
    if (stream.fail()) {
        std::istringstream retry(text);
        rgba = {0.8, 0.8, 0.8, 1.0};
        retry >> rgba[0] >> rgba[1] >> rgba[2];
        rgba[3] = 1.0;
    }
    return rgba;
}

void addWarning(Model& model, const std::string& message) { model.warnings.push_back(message); }

struct ClassAttrs {
    std::unordered_map<std::string, std::string> values;
};

using ClassMap = std::unordered_map<std::string, ClassAttrs>;

void mergeAttributes(const XMLElement* element, ClassAttrs& attrs) {
    for (const tinyxml2::XMLAttribute* attr = element->FirstAttribute(); attr != nullptr;
         attr = attr->Next()) {
        attrs.values[attr->Name()] = attr->Value();
    }
}

void parseDefaults(const XMLElement* defaults, const std::string& parentClass, ClassMap& geomClasses,
                   ClassMap& jointClasses) {
    const std::string className = attribute(defaults, "class", parentClass);

    ClassAttrs geomAttrs;
    ClassAttrs jointAttrs;
    if (const auto it = geomClasses.find(parentClass); it != geomClasses.end()) {
        geomAttrs = it->second;
    }
    if (const auto it = jointClasses.find(parentClass); it != jointClasses.end()) {
        jointAttrs = it->second;
    }

    for (const XMLElement* child = defaults->FirstChildElement(); child != nullptr;
         child = child->NextSiblingElement()) {
        const std::string name = child->Name();
        if (name == "geom") {
            mergeAttributes(child, geomAttrs);
        } else if (name == "joint") {
            mergeAttributes(child, jointAttrs);
        }
    }

    geomClasses[className] = geomAttrs;
    jointClasses[className] = jointAttrs;

    for (const XMLElement* child = defaults->FirstChildElement("default"); child != nullptr;
         child = child->NextSiblingElement("default")) {
        parseDefaults(child, className, geomClasses, jointClasses);
    }
}

std::string classAttribute(const ClassMap& classes, const std::string& className, const char* name) {
    if (const auto it = classes.find(className); it != classes.end()) {
        if (const auto value = it->second.values.find(name); value != it->second.values.end()) {
            return value->second;
        }
    }
    if (!className.empty()) {
        if (const auto it = classes.find(""); it != classes.end()) {
            if (const auto value = it->second.values.find(name); value != it->second.values.end()) {
                return value->second;
            }
        }
    }
    return {};
}

Quat axisAngleQuat(char axis, double angle) {
    const double half = angle * 0.5;
    const double sine = std::sin(half);
    const double cosine = std::cos(half);
    if (axis == 'x') {
        return Quat{cosine, sine, 0.0, 0.0};
    }
    if (axis == 'y') {
        return Quat{cosine, 0.0, sine, 0.0};
    }
    if (axis == 'z') {
        return Quat{cosine, 0.0, 0.0, sine};
    }
    return Quat{};
}

// MuJoCo's default euler sequence is applied as intrinsic rotations in the
// order given by <compiler eulerseq> (default "xyz").
Quat quatFromEuler(const std::string& sequence, double first, double second, double third) {
    const double angles[3] = {first, second, third};
    Quat result;
    for (int i = 0; i < 3 && i < static_cast<int>(sequence.size()); ++i) {
        result = result * axisAngleQuat(sequence[static_cast<std::size_t>(i)], angles[i]);
    }
    return normalize(result);
}

Quat quatFromOrientation(const XMLElement* element, const std::string& eulerSequence,
                         double angleScale) {
    if (element == nullptr) {
        return Quat{};
    }

    if (const char* text = element->Attribute("quat")) {
        std::istringstream stream(text);
        double w = 1.0;
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        stream >> w >> x >> y >> z;
        if (!stream.fail()) {
            return normalize(Quat{w, x, y, z});
        }
    }

    if (const char* text = element->Attribute("euler")) {
        std::istringstream stream(text);
        double a = 0.0;
        double b = 0.0;
        double c = 0.0;
        stream >> a >> b >> c;
        if (!stream.fail()) {
            return quatFromEuler(eulerSequence, a * angleScale, b * angleScale, c * angleScale);
        }
    }

    if (const char* text = element->Attribute("axisangle")) {
        std::istringstream stream(text);
        double x = 0.0;
        double y = 0.0;
        double z = 1.0;
        double angle = 0.0;
        stream >> x >> y >> z >> angle;
        if (!stream.fail()) {
            const double length = std::sqrt(x * x + y * y + z * z);
            if (length > 1e-12) {
                const double half = angle * angleScale * 0.5;
                const double sine = std::sin(half) / length;
                return normalize(Quat{std::cos(half), x * sine, y * sine, z * sine});
            }
        }
    }

    return Quat{};
}

Transform elementTransform(const XMLElement* element, const std::string& eulerSequence,
                           double angleScale) {
    const Vec3 position = parseVec3(element == nullptr ? nullptr : element->Attribute("pos"), Vec3{});
    const Quat rotation = quatFromOrientation(element, eulerSequence, angleScale);
    return Transform{position, rotation};
}

std::string jointTypeFromMjcf(const std::string& type) {
    if (type == "hinge") {
        return "revolute";
    }
    if (type == "slide") {
        return "prismatic";
    }
    if (type == "ball") {
        return "ball";
    }
    if (type == "free") {
        return "floating";
    }
    return "fixed";
}

struct MeshAsset {
    std::string file;
    Vec3 scale{1.0, 1.0, 1.0};
};

} // namespace

ParseResult parseMjcf(const std::filesystem::path& path) {
    ParseResult result;

    const std::string xml = readTextFile(path);
    tinyxml2::XMLDocument document;
    if (xml.empty() || document.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS) {
        result.error = "无法打开 MJCF 文件：" + pathToUtf8(path);
        return result;
    }

    XMLElement* mujoco = document.RootElement();
    if (mujoco == nullptr || std::string(mujoco->Name()) != "mujoco") {
        result.error = "不是有效的 MJCF：根节点应为 <mujoco>。";
        return result;
    }

    result.model.name = attribute(mujoco, "model", pathToUtf8(path.stem()));

    const std::filesystem::path xmlDir =
        path.parent_path().empty() ? std::filesystem::path(".") : path.parent_path();
    const PathResolver resolver(xmlDir);

    std::string meshDirectory;
    std::string eulerSequence = "xyz";
    double angleScale = kPi / 180.0; // MJCF's default angle unit is degrees.
    if (const XMLElement* compiler = mujoco->FirstChildElement("compiler")) {
        meshDirectory = attribute(compiler, "meshdir");
        eulerSequence = attribute(compiler, "eulerseq", "xyz");
        if (attribute(compiler, "angle", "degree") == "radian") {
            angleScale = 1.0;
        }
    }

    if (mujoco->FirstChildElement("include") != nullptr) {
        addWarning(result.model, "MJCF 中包含 <include>，当前版本不会展开被包含的文件。");
    }

    ClassMap geomClasses;
    ClassMap jointClasses;
    for (const XMLElement* defaults = mujoco->FirstChildElement("default"); defaults != nullptr;
         defaults = defaults->NextSiblingElement("default")) {
        parseDefaults(defaults, "", geomClasses, jointClasses);
    }

    std::unordered_map<std::string, MeshAsset> meshes;
    std::unordered_map<std::string, Material> materials;
    if (const XMLElement* asset = mujoco->FirstChildElement("asset")) {
        for (const XMLElement* mesh = asset->FirstChildElement("mesh"); mesh != nullptr;
             mesh = mesh->NextSiblingElement("mesh")) {
            MeshAsset meshAsset;
            meshAsset.file = attribute(mesh, "file");
            if (meshAsset.file.empty()) {
                continue;
            }
            meshAsset.scale = parseVec3(mesh->Attribute("scale"), Vec3{1.0, 1.0, 1.0});

            std::string name = attribute(mesh, "name");
            if (name.empty()) {
                // MuJoCo names unnamed meshes after the file stem.
                name = pathToUtf8(pathFromUtf8(meshAsset.file).stem());
            }
            meshes[name] = meshAsset;
        }

        for (const XMLElement* material = asset->FirstChildElement("material"); material != nullptr;
             material = material->NextSiblingElement("material")) {
            const std::string name = attribute(material, "name");
            if (name.empty()) {
                continue;
            }
            Material parsed;
            parsed.name = name;
            parsed.rgba = parseColor(material->Attribute("rgba"));
            materials[name] = parsed;
        }
    }

    const auto resolveMeshFile = [&](const std::string& file) -> std::optional<std::filesystem::path> {
        std::filesystem::path relative = pathFromUtf8(file);
        if (!meshDirectory.empty()) {
            relative = pathFromUtf8(meshDirectory) / relative;
        }
        return resolver.resolve(pathToUtf8(relative));
    };

    XMLElement* worldbody = mujoco->FirstChildElement("worldbody");
    if (worldbody == nullptr) {
        result.error = "MJCF 缺少 <worldbody>。";
        return result;
    }

    // A synthetic world link anchors root bodies at their MJCF positions.
    const std::string worldLinkName = "world";
    Link worldLink;
    worldLink.name = worldLinkName;
    result.model.linkIndex[worldLinkName] = 0;
    result.model.links.push_back(worldLink);

    std::size_t generatedBodyCounter = 0;

    std::function<int(const XMLElement*, int, const std::string&)> parseBody =
        [&](const XMLElement* body, int parentLink, const std::string& inheritedChildClass) -> int {
        std::string name = attribute(body, "name");
        if (name.empty()) {
            name = "body_" + std::to_string(generatedBodyCounter++);
        }
        if (result.model.linkIndex.count(name) != 0) {
            const std::string base = name;
            do {
                name = base + "_" + std::to_string(generatedBodyCounter++);
            } while (result.model.linkIndex.count(name) != 0);
            addWarning(result.model, "MJCF 中存在重复的 body 名称，已重命名为：" + name);
        }

        const std::string childClass = attribute(body, "childclass", inheritedChildClass);
        const Transform bodyTransform = elementTransform(body, eulerSequence, angleScale);

        Link link;
        link.name = name;

        for (const XMLElement* geom = body->FirstChildElement("geom"); geom != nullptr;
             geom = geom->NextSiblingElement("geom")) {
            const std::string geomClass = attribute(geom, "class", childClass);
            const int group = parseInt(classAttribute(geomClasses, geomClass, "group"), 0);
            if (group >= 3 || geomClass.find("collision") != std::string::npos) {
                continue;
            }

            std::string type = classAttribute(geomClasses, geomClass, "type");
            const std::string meshName = attribute(geom, "mesh");
            if (!meshName.empty()) {
                type = "mesh";
            }
            if (type.empty()) {
                continue;
            }

            Visual visual;
            visual.origin = elementTransform(geom, eulerSequence, angleScale);

            const std::string materialName =
                attribute(geom, "material", classAttribute(geomClasses, geomClass, "material"));
            if (!materialName.empty()) {
                if (const auto it = materials.find(materialName); it != materials.end()) {
                    visual.material = it->second;
                }
            }
            if (geom->Attribute("rgba") != nullptr) {
                visual.material.rgba = parseColor(geom->Attribute("rgba"));
            }

            if (type == "mesh") {
                const auto assetIt = meshes.find(meshName);
                if (assetIt == meshes.end()) {
                    addWarning(result.model, "body '" + name + "' 引用了未知 mesh：" + meshName);
                    continue;
                }
                const auto resolved = resolveMeshFile(assetIt->second.file);
                if (!resolved.has_value()) {
                    addWarning(result.model,
                               "找不到 MJCF 网格文件：" + assetIt->second.file + "（body '" + name + "'）");
                    continue;
                }
                visual.geometry.type = GeometryType::Mesh;
                visual.geometry.meshPath = pathToUtf8(*resolved);
                visual.geometry.scale = assetIt->second.scale;
            } else if (type == "box") {
                const Vec3 half = parseVec3(geom->Attribute("size"), Vec3{0.5, 0.5, 0.5});
                visual.geometry.type = GeometryType::Box;
                visual.geometry.size = Vec3{2.0 * half.x, 2.0 * half.y, 2.0 * half.z};
            } else if (type == "cylinder") {
                const Vec3 size = parseVec3(geom->Attribute("size"), Vec3{0.5, 0.5, 0.0});
                visual.geometry.type = GeometryType::Cylinder;
                visual.geometry.radius = size.x;
                visual.geometry.length = 2.0 * size.y;
            } else if (type == "capsule") {
                const Vec3 size = parseVec3(geom->Attribute("size"), Vec3{0.5, 0.5, 0.0});
                visual.geometry.type = GeometryType::Capsule;
                visual.geometry.radius = size.x;
                visual.geometry.length = 2.0 * size.y;
            } else if (type == "sphere") {
                const Vec3 size = parseVec3(geom->Attribute("size"), Vec3{0.5, 0.0, 0.0});
                visual.geometry.type = GeometryType::Sphere;
                visual.geometry.radius = size.x;
            } else if (type == "ellipsoid") {
                const Vec3 size = parseVec3(geom->Attribute("size"), Vec3{0.5, 0.5, 0.5});
                visual.geometry.type = GeometryType::Sphere;
                visual.geometry.radius = 1.0;
                visual.geometry.scale = size;
            } else {
                addWarning(result.model,
                           "body '" + name + "' 使用了暂不支持的 geom 类型：" + type);
                continue;
            }

            link.visuals.push_back(std::move(visual));
        }

        const int linkIndex = static_cast<int>(result.model.links.size());
        result.model.linkIndex[name] = linkIndex;
        result.model.links.push_back(std::move(link));

        Joint joint;
        joint.name = name + "_joint";
        joint.parent = parentLink >= 0
                           ? result.model.links[static_cast<std::size_t>(parentLink)].name
                           : worldLinkName;
        joint.child = name;
        joint.origin = bodyTransform;
        joint.type = "fixed";

        bool foundJoint = false;
        for (const XMLElement* child = body->FirstChildElement(); child != nullptr;
             child = child->NextSiblingElement()) {
            const std::string elementName = child->Name();
            if (elementName == "freejoint") {
                joint.type = "floating";
                foundJoint = true;
                break;
            }
            if (elementName != "joint") {
                continue;
            }
            if (foundJoint) {
                addWarning(result.model,
                           "body '" + name + "' 有多个关节，当前按零位姿显示，仅保留第一个。");
                continue;
            }

            const std::string jointClass = attribute(child, "class", childClass);
            joint.type = jointTypeFromMjcf(attribute(child, "type", "hinge"));
            if (const char* jointName = child->Attribute("name")) {
                joint.name = jointName;
            }

            const std::string axisText =
                attribute(child, "axis", classAttribute(jointClasses, jointClass, "axis"));
            if (!axisText.empty()) {
                joint.axis = parseVec3(axisText.c_str(), Vec3{0.0, 0.0, 1.0});
            }

            const std::string rangeText =
                attribute(child, "range", classAttribute(jointClasses, jointClass, "range"));
            if (!rangeText.empty()) {
                std::istringstream stream(rangeText);
                double lower = 0.0;
                double upper = 0.0;
                if (stream >> lower >> upper) {
                    joint.lower = lower;
                    joint.upper = upper;
                }
            }

            foundJoint = true;
        }
        result.model.joints.push_back(std::move(joint));

        for (const XMLElement* childBody = body->FirstChildElement("body"); childBody != nullptr;
             childBody = childBody->NextSiblingElement("body")) {
            parseBody(childBody, linkIndex, childClass);
        }

        return linkIndex;
    };

    for (const XMLElement* body = worldbody->FirstChildElement("body"); body != nullptr;
         body = body->NextSiblingElement("body")) {
        parseBody(body, -1, "");
    }

    result.ok = true;
    return result;
}

} // namespace proto
