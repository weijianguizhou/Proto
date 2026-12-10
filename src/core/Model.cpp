#include "core/Model.h"

#include <functional>

namespace proto {

int Model::findLink(const std::string& linkName) const {
    const auto it = linkIndex.find(linkName);
    return it == linkIndex.end() ? -1 : it->second;
}

bool assembleRestPose(const Model& model, std::vector<Transform>& worldTransforms) {
    const int linkCount = static_cast<int>(model.links.size());
    worldTransforms.assign(linkCount, Transform{});

    // For every link, remember the joint connecting it to its parent.
    std::vector<int> parentJoint(linkCount, -1);
    for (int j = 0; j < static_cast<int>(model.joints.size()); ++j) {
        const Joint& joint = model.joints[j];
        const int child = model.findLink(joint.child);
        if (child < 0) {
            return false;
        }
        parentJoint[child] = j;
    }

    // 0 = unvisited, 1 = visiting, 2 = done.
    std::vector<int> state(linkCount, 0);

    std::function<bool(int)> visit = [&](int link) -> bool {
        if (state[link] == 2) {
            return true;
        }
        if (state[link] == 1) {
            return false; // cycle
        }
        state[link] = 1;

        const int jointIndex = parentJoint[link];
        if (jointIndex >= 0) {
            const Joint& joint = model.joints[jointIndex];
            const int parent = model.findLink(joint.parent);
            if (parent < 0) {
                return false;
            }
            if (!visit(parent)) {
                return false;
            }
            // At the zero configuration every joint contributes only its origin.
            worldTransforms[link] = worldTransforms[parent] * joint.origin;
        } else {
            worldTransforms[link] = Transform{};
        }

        state[link] = 2;
        return true;
    };

    for (int i = 0; i < linkCount; ++i) {
        if (!visit(i)) {
            return false;
        }
    }
    return true;
}

} // namespace proto
