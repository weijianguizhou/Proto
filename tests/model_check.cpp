#include "io/MjcfParser.h"
#include "io/ParseResult.h"
#include "io/PathUtils.h"
#include "io/UrdfParser.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

std::filesystem::path modelPathFromArgs(int argc, char** argv) {
#if defined(_WIN32)
    // CommandLineToArgvW decodes the command line as UTF-16, so paths outside
    // the ANSI code page (e.g. Chinese directories) still work.
    int wideArgc = 0;
    if (LPWSTR* wideArgv = CommandLineToArgvW(GetCommandLineW(), &wideArgc)) {
        std::filesystem::path path;
        if (wideArgc >= 2) {
            path = wideArgv[1];
        }
        LocalFree(wideArgv);
        return path;
    }
#endif
    return argc >= 2 ? std::filesystem::path(argv[1]) : std::filesystem::path();
}

std::string lowerExtension(const std::filesystem::path& path) {
    std::string extension = proto::pathToUtf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <model.urdf|model.xml|model.mjcf>\n", argv[0]);
        return 2;
    }

    const std::filesystem::path path = modelPathFromArgs(argc, argv);
    if (path.empty()) {
        return 2;
    }
    const std::string extension = lowerExtension(path);

    proto::ParseResult result;
    if (extension == ".urdf") {
        result = proto::parseUrdf(path);
    } else if (extension == ".xml" || extension == ".mjcf") {
        result = proto::parseMjcf(path);
    } else {
        std::fprintf(stderr, "unsupported extension: %s\n", extension.c_str());
        return 2;
    }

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
            const auto& translation = world[static_cast<std::size_t>(index)].translation;
            std::printf("%-10s %8.4f %8.4f %8.4f\n", name, translation.x, translation.y,
                        translation.z);
        }
    }

    for (const auto& warning : result.model.warnings) {
        std::printf("warning: %s\n", warning.c_str());
    }

    return result.model.warnings.empty() ? 0 : 3;
}
