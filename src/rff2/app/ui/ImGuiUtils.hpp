//
// Created by Merutilm on 10/7/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <glm/glm.hpp>
#include <numbers>
#include <type_traits>
#include <vector>

#include "../../settings/Selectable.h"
#include "imgui.h"

// Use PascalCase for method name in accordance with the ImGui naming convention
namespace merutilm::rff2::ImGuiUtils {

    template<typename Enum>
        requires std::is_enum_v<Enum>
    static bool Dropdown(const char *label, Enum *currentValue) {
        static const std::vector<Enum> values = Selectable::values<Enum>();
        static std::vector<const char *> valueStr;
        valueStr.reserve(values.size());

        const bool newlyAdded = valueStr.empty();

        int valueIndex = 0;
        for (int i = 0; i < values.size(); ++i) {
            if (newlyAdded)
                valueStr.push_back(Selectable::toString(values[i]));
            if (*currentValue == values[i]) {
                valueIndex = i;
            }
        }

        const bool result = ImGui::Combo(label, &valueIndex, valueStr.data(), static_cast<int>(valueStr.size()));
        if (result) {
            *currentValue = static_cast<Enum>(values[valueIndex]);
        }
        return result;
    }

    /**
     * Draws the colors in a single line. It can be clicked and dragged as an item. The color of each pixel is the
     * average, because the colors can be much more than the pixels.
     * @param getColor returns the color of the position, 0 to 1
     */
    template<typename F>
        requires std::is_invocable_r_v<glm::vec4, F, float>
    static void ColorBar(const char *id, const ImVec2 &size, F &&getColor) {
        constexpr int SAMPLES = 16; // per pixel
        // the samples are not evenly spaced, or the repeated colors generate a pattern which does not exist
        constexpr float JITTER = std::numbers::phi_v<float> - 1;
        ImGui::InvisibleButton(id, {size.x < 0 ? ImGui::GetContentRegionAvail().x : size.x, size.y},
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        const int width = ImGui::IsItemVisible() ? static_cast<int>(max.x - min.x) : 0;
        for (int i = 0; i < width; ++i) {
            glm::vec4 color(0);
            for (int k = 0; k < SAMPLES; ++k) {
                const float jitter = glm::fract(static_cast<float>(i * SAMPLES + k) * JITTER);
                const float x = static_cast<float>(i) + (static_cast<float>(k) + jitter) / SAMPLES;
                color += glm::clamp(getColor(x / static_cast<float>(width)), 0.0f, 1.0f) / static_cast<float>(SAMPLES);
            }
            const float x = min.x + static_cast<float>(i);
            ImGui::GetWindowDrawList()->AddRectFilled(
                    {x, min.y}, {x + 1, max.y},
                    ImGui::ColorConvertFloat4ToU32({color.r, color.g, color.b, color.a}));
        }
    }
} // namespace merutilm::rff2::ImGuiUtils
