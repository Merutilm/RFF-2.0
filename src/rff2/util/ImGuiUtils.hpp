//
// Created by Merutilm on 10/7/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <algorithm>
#include <glm/glm.hpp>
#include <numbers>
#include <unordered_map>


#include "../constants/UIConstants.hpp"
#include "../settings/Selectable.h"
#include "imgui.h"

// Use PascalCase for method name in accordance with the ImGui naming convention
namespace merutilm::rff2::ImGuiUtils {

    constexpr static size_t COLS = 2;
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

    static void BeginSettings(const char *txt) {
        ImGui::SeparatorText(txt);
        ImGui::Indent();
        ImGui::PushID(txt);
    }
    static void EndSettings() {
        ImGui::PopID();
        ImGui::Unindent();
    }

    static void NextSettings(const char *txt) {
        EndSettings();
        BeginSettings(txt);
    }

    static void HelpMarker(const char *desc) {
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");

        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(desc);
            ImGui::EndTooltip();
        }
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

    static void BeginSmoothScrollableChild(const char *id, const ImVec2 &size = ImVec2(0, 0), const ImGuiChildFlags flags = 0) {
        ImGui::BeginChild(id, size, flags, ImGuiWindowFlags_NoScrollWithMouse);

        static std::unordered_map<const char*, float> dstScrollMap;
        auto result = dstScrollMap.find(id);
        if (result == dstScrollMap.end()) {
            result = dstScrollMap.try_emplace(id, 0).first;
        }
        float& dstScroll = result->second;
        const auto &io = ImGui::GetIO();

        if (ImGui::IsWindowHovered() && io.MouseWheel != 0) {
            dstScroll -= Constants::UI::SMOOTH_SCROLL_SENSITIVITY * io.MouseWheel;
        }

        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            dstScroll = ImGui::GetScrollY();
        }

        dstScroll = std::clamp(dstScroll, 0.0f, ImGui::GetScrollMaxY());

        const float t = 1.0f - std::exp(-Constants::UI::SMOOTH_SCROLL_SPEED * io.DeltaTime);
        const float scroll = std::lerp(ImGui::GetScrollY(), dstScroll, t);

        ImGui::SetScrollY(scroll);
    }


    static bool BeginTabItem(const char *str) {
        if (!ImGui::BeginTabItem(str))
            return false;

        BeginSmoothScrollableChild(str);
        return true;
    }
    static void EndTabItem() {
        ImGui::EndChild();
        ImGui::EndTabItem();
    }


    static bool BeginPresetExecutor(const char *txt) {
        BeginSettings(txt);
        if (!ImGui::BeginTable(txt, COLS)) {
            EndSettings();
            return false;
        }
        return true;
    }
    static void EndPresetExecutor() {
        ImGui::EndTable();
        EndSettings();
    }


    template<typename App, typename Preset>
    static void AddPresetExecutor(App &app, Preset preset) {
        const std::string name = preset.getName();
        ImGui::TableNextColumn();
        if (ImGui::Button(name.data(), ImVec2(-FLT_MIN, 0))) {
            app.applyPreset(preset);
        }
    }


    /** Same as BeginPresetExecutor(), but the presets are in the dropdown. Use it if there are too many presets. */
    static bool BeginPresetDropdown(const char *txt) {
        BeginSettings(txt);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (!ImGui::BeginCombo("##preset", "Load Preset...", ImGuiComboFlags_HeightLarge)) {
            EndSettings();
            return false;
        }
        return true;
    }
    static void EndPresetDropdown() {
        ImGui::EndCombo();
        EndSettings();
    }


    template<typename App, typename Preset>
    static void AddPresetDropdownItem(App &app, Preset preset) {
        if (ImGui::Selectable(preset.getName().data())) {
            app.applyPreset(preset);
        }
    }
} // namespace merutilm::rff2::ImGuiUtils
