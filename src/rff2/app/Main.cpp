//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#include "../constants/ExternalMemoryConstants.hpp"
#include "RFF2.hpp"

#ifndef NDEBUG

static void counter(const std::filesystem::path &path, uint32_t *cnt) {
    std::string str = path.string();
    const std::vector arrs = {
        ".cpp",
        ".hpp",
        ".h",
        ".glsl",
        ".comp",
        ".vert",
        ".frag",
        ".geom",
        ".tess"
    };

    if (std::filesystem::is_directory(path)) {
        for (std::filesystem::directory_iterator it(path); it != std::filesystem::directory_iterator(); ++it) {
            auto child = it->path();
            counter(child, cnt);
        }
    } else if (std::ranges::any_of(arrs, [&](auto &v) {return str.ends_with(v);})) {

        std::ifstream ifs(path);
        std::string v;
        while (std::getline(ifs, v)) {
            ++*cnt;
        }
    }
}

static void count() {
    uint32_t cnt = 0;
    counter(std::filesystem::path("../shaders/include"), &cnt);
    counter(std::filesystem::path("../shaders/src"), &cnt);
    counter(std::filesystem::path("../src"), &cnt);
    counter(std::filesystem::path("../include"), &cnt);
    std::cout << cnt << std::endl;
}

#endif

int main() {
    using namespace merutilm;

#ifndef NDEBUG
    count();
#endif
    vkh::Application::start<rff2::RFF2>({.version = VK_API_VERSION_1_3,
                              .instanceExtensions = {},
                              .deviceExtensions =
                                      {
                                              VK_KHR_SWAPCHAIN_EXTENSION_NAME
                                      },
                              .optionalDeviceExtensions = {rff2::Constants::ExternalMemory::EXTENSION}},
                             {.framerate = rff2::Constants::Render::INIT_FPS,
                              .name = "RFF 2.0",
                              .icon = "../res/icon.png",
                              .widthInfo = {.min = rff2::Constants::Render::MIN_WINDOW_WIDTH,
                                            .max = GLFW_DONT_CARE,
                                            .first = rff2::Constants::Render::INIT_WINDOW_WIDTH},
                              .heightInfo = {.min = rff2::Constants::Render::MIN_WINDOW_HEIGHT,
                                             .max = GLFW_DONT_CARE,
                                             .first = rff2::Constants::Render::INIT_WINDOW_HEIGHT},
                              .resizable = true,
                              .filedrop = false});

    return 0;
}
