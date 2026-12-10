#include "io/UrdfParser.h"

#include "io/PathResolver.h"
#include "io/PathUtils.h"

#include <tinyxml2.h>

#include <cstdlib>
#include <sstream>
#include <unordered_map>

namespace proto {
namespace {

using tinyxml2::XMLElement;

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

double parseDouble(const char* text, double fallback) {
    if (text == nullptr) {
        return fallback;
    }
    char* end = nullptr;
    const double value = std::strtod(text, &end);
    return end == text ? fallback : value;
}

std::array<double, 4> parseColor(const char* text) {
    std::array<double, 4> rgba{0.8, 0.8, 0.8, 1.0};
    if (text == nullptr) {
        return rgba;
    }
    std::istringstream stream(text);
    stream >> rgba[0] >> rgba[1] >> rgba[2] >> rgba[3];
    if (stream.fail()) {
        // Allow three-component colors.
        std::istringstream retry(text);
        rgba = {0.8, 0.8, 0.8, 1.0};
        retry >> rgba[0] >> rgba[1] >> rgba[2];
        rgba[3] = 1.0;
    }
    return rgba;
}

void addWarning(Model& model, const std::string& message) { model.warnings.push_back(message); }

} // namespace

ParseResult parseUrdf(const std::filesystem::path& path) {
    ParseResult result;

    // Read through std::filesystem so non-ASCII (e.g. Chinese) paths work on
    // Windows, where tinyxml2's LoadFile() would receive a UTF-8 narrow path.
    const std::string xml = readTextFile(path);
    tinyxml2::XMLDocument document;
    if (xml.empty() || document.Parse(xml.data(), xml.size()) != tinyxml2::XML_SUCCESS) {
        result.error = "无法打开 URDF 文件：" + pathToUtf8(path);
        return result;
    }

    XMLElement* robot = document.RootElement();
    if (robot == nullptr || std::string(robot->Name()) != "robot") {
        result.error = "不是有效的 URDF：根节点应为 <robot>。";
        return result;
    }

    result.model.name = attribute(robot, "name", pathToUtf8(path.stem()));
    const PathResolver resolver(path.parent_path().empty() ? std::filesystem::path(".")
                                                           : path.parent_path());

    // Robot-level material definitions, referenced by name from <visual>.
    std::unordered_map<std::string, Material> materials;
    for (XMLElement* element = robot->FirstChildElement("material"); element != nullptr;
         element = element->NextSiblingElement("material")) {
        Material material;
        material.name = attribute(element, "name");
        if (XMLElement* color = element->FirstChildElement("color")) {
            material.rgba = parseColor(color->Attribute("rgba"));
        }
        if (!material.name.empty()) {
            materials[material.name] = material;
        }
    }

    for (XMLElement* linkElement = robot->FirstChildElement("link"); linkElement != nullptr;
         linkElement = linkElement->NextSiblingElement("link")) {
        Link link;
        link.name = attribute(linkElement, "name");
        if (link.name.empty()) {
            addWarning(result.model, "跳过没有 name 的 <link>。");
            continue;
        }
        if (result.model.linkIndex.count(link.name) != 0) {
            addWarning(result.model, "重复的 link 名称，已跳过：" + link.name);
            continue;
        }

        for (XMLElement* visualElement = linkElement->FirstChildElement("visual");
             visualElement != nullptr; visualElement = visualElement->NextSiblingElement("visual")) {
            Visual visual;

            if (XMLElement* origin = visualElement->FirstChildElement("origin")) {
                visual.origin = Transform::fromXYZRPY(parseVec3(origin->Attribute("xyz"), Vec3{}),
                                                      parseVec3(origin->Attribute("rpy"), Vec3{}));
            }

            XMLElement* geometry = visualElement->FirstChildElement("geometry");
            if (geometry == nullptr) {
                addWarning(result.model, "link '" + link.name + "' 的 <visual> 缺少 <geometry>，已跳过。");
                continue;
            }

            bool parsed = false;
            if (XMLElement* mesh = geometry->FirstChildElement("mesh")) {
                const std::string filename = attribute(mesh, "filename");
                if (filename.empty()) {
                    addWarning(result.model, "link '" + link.name + "' 的 <mesh> 缺少 filename，已跳过。");
                    continue;
                }
                const auto resolved = resolver.resolve(filename);
                if (!resolved.has_value()) {
                    addWarning(result.model,
                               "找不到网格文件，已跳过：" + filename + "（link '" + link.name + "'）");
                    continue;
                }
                visual.geometry.type = GeometryType::Mesh;
                visual.geometry.meshPath = pathToUtf8(*resolved);
                visual.geometry.scale = parseVec3(mesh->Attribute("scale"), Vec3{1.0, 1.0, 1.0});
                parsed = true;
            } else if (XMLElement* box = geometry->FirstChildElement("box")) {
                visual.geometry.type = GeometryType::Box;
                visual.geometry.size = parseVec3(box->Attribute("size"), Vec3{1.0, 1.0, 1.0});
                parsed = true;
            } else if (XMLElement* cylinder = geometry->FirstChildElement("cylinder")) {
                visual.geometry.type = GeometryType::Cylinder;
                visual.geometry.radius = parseDouble(cylinder->Attribute("radius"), 0.5);
                visual.geometry.length = parseDouble(cylinder->Attribute("length"), 1.0);
                parsed = true;
            } else if (XMLElement* sphere = geometry->FirstChildElement("sphere")) {
                visual.geometry.type = GeometryType::Sphere;
                visual.geometry.radius = parseDouble(sphere->Attribute("radius"), 0.5);
                parsed = true;
            }

            if (!parsed) {
                addWarning(result.model, "link '" + link.name + "' 使用了不支持的几何类型，已跳过。");
                continue;
            }

            visual.material = Material{"default", {0.8, 0.8, 0.8, 1.0}};
            if (XMLElement* material = visualElement->FirstChildElement("material")) {
                const std::string name = attribute(material, "name");
                if (!name.empty()) {
                    const auto found = materials.find(name);
                    if (found != materials.end()) {
                        visual.material = found->second;
                    } else {
                        visual.material.name = name;
                    }
                }
                if (XMLElement* color = material->FirstChildElement("color")) {
                    visual.material.rgba = parseColor(color->Attribute("rgba"));
                }
            }

            link.visuals.push_back(std::move(visual));
        }

        result.model.linkIndex[link.name] = static_cast<int>(result.model.links.size());
        result.model.links.push_back(std::move(link));
    }

    for (XMLElement* jointElement = robot->FirstChildElement("joint"); jointElement != nullptr;
         jointElement = jointElement->NextSiblingElement("joint")) {
        Joint joint;
        joint.name = attribute(jointElement, "name");
        joint.type = attribute(jointElement, "type", "fixed");

        XMLElement* parent = jointElement->FirstChildElement("parent");
        XMLElement* child = jointElement->FirstChildElement("child");
        joint.parent = attribute(parent, "link");
        joint.child = attribute(child, "link");

        if (joint.parent.empty() || joint.child.empty()) {
            addWarning(result.model, "关节 '" + joint.name + "' 缺少 parent/child，已跳过。");
            continue;
        }
        if (result.model.findLink(joint.parent) < 0 || result.model.findLink(joint.child) < 0) {
            addWarning(result.model, "关节 '" + joint.name + "' 引用了未知 link，已跳过。");
            continue;
        }

        if (XMLElement* origin = jointElement->FirstChildElement("origin")) {
            joint.origin = Transform::fromXYZRPY(parseVec3(origin->Attribute("xyz"), Vec3{}),
                                                 parseVec3(origin->Attribute("rpy"), Vec3{}));
        }
        if (XMLElement* axis = jointElement->FirstChildElement("axis")) {
            joint.axis = parseVec3(axis->Attribute("xyz"), Vec3{0.0, 0.0, 1.0});
        }
        if (XMLElement* limit = jointElement->FirstChildElement("limit")) {
            joint.lower = parseDouble(limit->Attribute("lower"), 0.0);
            joint.upper = parseDouble(limit->Attribute("upper"), 0.0);
        }

        result.model.joints.push_back(std::move(joint));
    }

    result.ok = true;
    return result;
}

} // namespace proto
