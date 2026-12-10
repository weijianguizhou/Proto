#include "io/UrdfParser.h"

#include <cstdio>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <model.urdf>\n", argv[0]);
        return 2;
    }

    const proto::UrdfParseResult result = proto::parseUrdf(argv[1]);
    if (!result.ok) {
        std::fprintf(stderr, "error: %s\n", result.error.c_str());
        return 1;
    }

    std::size_t visualCount = 0;
    for (const auto& link : result.model.links) {
        visualCount += link.visuals.size();
    }

    std::printf("model:   %s\n", result.model.name.c_str());
    std::printf("links:   %zu\n", result.model.links.size());
    std::printf("joints:  %zu\n", result.model.joints.size());
    std::printf("visuals: %zu\n", visualCount);

    std::vector<proto::Transform> world;
    if (!proto::assembleRestPose(result.model, world)) {
        std::fprintf(stderr, "error: rest pose assembly failed\n");
        return 1;
    }

    for (const char* name : {"base", "FL_hip", "FL_thigh", "FL_calf"}) {
        const int index = result.model.findLink(name);
        if (index >= 0) {
            const auto& t = world[static_cast<std::size_t>(index)].translation;
            std::printf("%-10s %8.4f %8.4f %8.4f\n", name, t.x, t.y, t.z);
        }
    }

    for (const auto& warning : result.model.warnings) {
        std::printf("warning: %s\n", warning.c_str());
    }

    return result.model.warnings.empty() ? 0 : 3;
}
