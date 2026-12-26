//
// Created by Merutilm on 7/14/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "FnPreset.hpp"

#include "../../preset/calc/approx/ClcApproxPresets.hpp"
#include "../../preset/calc/compress/ClcCompressPresets.hpp"
#include "../../preset/calc/sync/ClcSyncPresets.hpp"
#include "../../preset/render/compute/RndComputePresets.hpp"
#include "../../preset/render/display/RndDisplayPresets.hpp"
#include "../../preset/resolution/ResolutionPresets.hpp"
#include "../../preset/shader/palette/ShdPalettePresets.hpp"
#include "../../util/PaletteGenerator.hpp"
#include "SettingsPanel.hpp"

namespace merutilm::rff2 {


    void FnPreset::approximation(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Preset", ClcApproxPresets::UltraFast(), ClcApproxPresets::Fast(),
                            ClcApproxPresets::Normal(), ClcApproxPresets::Best(), ClcApproxPresets::UltraBest());
    }

    void FnPreset::compression(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Compression", ClcCompressPresets::None(), ClcCompressPresets::SemiCompressed(),
                            ClcCompressPresets::Compressed(), ClcCompressPresets::MoreCompressed());
    }

    void FnPreset::synchronization(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Synchronization", ClcSyncPresets::Fast(), ClcSyncPresets::Normal(),
                            ClcSyncPresets::Best());
    }

    void FnPreset::display(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Preset", RndDisplayPresets::Potato(), RndDisplayPresets::Low(),
                            RndDisplayPresets::Medium(), RndDisplayPresets::High(), RndDisplayPresets::Ultra(),
                            RndDisplayPresets::Extreme());
    }

    void FnPreset::computeShader(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Preset", RndComputePresets::None(), RndComputePresets::General(),
                            RndComputePresets::LightZoomSpirals(), RndComputePresets::DeepZoomSpirals());
    }

    void FnPreset::resolution(RFF2 &app, SettingsPanel &panel) {
        panel.presetButtons(app, "Window Preset", ResolutionPresets::L1(), ResolutionPresets::L2(),
                            ResolutionPresets::L3(), ResolutionPresets::L4(), ResolutionPresets::L5());
    }

    void FnPreset::palette(RFF2 &app) {
        const float width = ImGui::CalcTextSize("Presets").x + ImGui::GetStyle().FramePadding.x * 2;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
        if (ImGui::Button("Presets"))
            ImGui::OpenPopup("##presets");
        ImGui::SetNextWindowSizeConstraints({0, 0}, {FLT_MAX, ImGui::GetIO().DisplaySize.y * 0.7f});
        if (!ImGui::BeginPopup("##presets"))
            return;

        // the colors of the preset are displayed, because the names are not enough to find it
        ShdPalettePresets::forEach(ImGui::SeparatorText, [&](const auto &preset) {
            const std::string name = preset.getName();
            static std::unordered_map<std::string, std::vector<ImU32>> previews;
            std::vector<ImU32> &preview = previews[name];
            if (preview.empty()) {
                const ShdPaletteSettings source = preset.genPalette();
                const auto colors = source.getLevelColors(0);
                for (int i = 0; i < Constants::UI::PRESET_PREVIEW_COLORS; ++i) {
                    const glm::vec4 color = PaletteGenerator::getColor(
                            colors, static_cast<float>(i) / Constants::UI::PRESET_PREVIEW_COLORS);
                    preview.push_back(ImGui::ColorConvertFloat4ToU32({color.r, color.g, color.b, 1}));
                }
            }

            const ImVec2 min = ImGui::GetCursorScreenPos();
            const float height = ImGui::GetTextLineHeight();
            if (ImGui::Selectable(("##" + name).data(), false, 0, {Constants::UI::PRESET_PREVIEW_WIDTH + 220, height}))
                app.applyPreset(preset);
            for (int i = 0; i < Constants::UI::PRESET_PREVIEW_COLORS; ++i) {
                const float x = min.x + Constants::UI::PRESET_PREVIEW_WIDTH * static_cast<float>(i) /
                                                Constants::UI::PRESET_PREVIEW_COLORS;
                ImGui::GetWindowDrawList()->AddRectFilled(
                        {x, min.y + 2},
                        {x + Constants::UI::PRESET_PREVIEW_WIDTH / Constants::UI::PRESET_PREVIEW_COLORS,
                         min.y + height - 2},
                        preview[i]);
            }
            ImGui::GetWindowDrawList()->AddText({min.x + Constants::UI::PRESET_PREVIEW_WIDTH + 12, min.y},
                                                ImGui::GetColorU32(ImGuiCol_Text), name.data());
        });
        ImGui::EndPopup();
    }
} // namespace merutilm::rff2
