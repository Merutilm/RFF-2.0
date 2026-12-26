//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "BottomPanel.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <utility>

#include "../../constants/UIConstants.hpp"
#include "SettingsPanel.hpp"
#include "imgui.h"

namespace merutilm::rff2 {
    namespace {
        /** The ratio of "12.3%" in the message, or a negative value if it does not exist. */
        float findProgress(const std::string &message) {
            const size_t end = message.find('%');
            if (end == std::string::npos)
                return -1;
            size_t begin = end;
            while (begin > 0 &&
                   (std::isdigit(static_cast<unsigned char>(message[begin - 1])) || message[begin - 1] == '.')) {
                --begin;
            }
            return begin == end ? -1 : std::strtof(message.c_str() + begin, nullptr) / 100;
        }
    } // namespace

    void BottomPanel::render(SettingsPanel &settingsPanel) const {
        const float height = getHeight();

        ImGui::SetNextWindowPos(ImVec2(0, ImGui::GetIO().DisplaySize.y - height));
        ImGui::SetNextWindowSize(ImVec2(ImGui::GetIO().DisplaySize.x, height));

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ImGui::Begin("##StatusBar", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();

        const float progress = findProgress(statusInfos[Constants::Status::RENDER_STATUS].status);
        if (progress >= 0 && progress < 1) {
            const ImVec2 min = ImGui::GetWindowPos();
            ImGui::GetWindowDrawList()->AddRectFilled(min, {min.x + ImGui::GetWindowWidth() * progress, min.y + 3},
                                                      Constants::UI::ACCENT_COLOR);
        }

        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
        if (ImGui::BeginTable("StatusBarTable", static_cast<int>(statusInfos.size()), ImGuiTableFlags_BordersInner,
                              ImVec2(-height, 0))) {
            for (const auto &statusInfo: statusInfos) {
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(statusInfo.status.c_str());

                if (ImGui::IsItemHovered() && !statusInfo.tooltip.empty()) {
                    ImGui::BeginTooltip();
                    ImGui::TextUnformatted(statusInfo.tooltip.c_str());
                    ImGui::EndTooltip();
                }
            }
            ImGui::EndTable();
        }

        ImGui::PopStyleVar();
        renderSettingsButton(settingsPanel);
        ImGui::End();
    }

    void BottomPanel::setStatusMessage(const int index, std::string &&message) {
        statusInfos[index].status = std::string("  ").append(std::move(message));
    }

    void BottomPanel::setTooltipMessage(const int index, std::string &&tooltip) {
        statusInfos[index].tooltip = std::move(tooltip);
    }

    float BottomPanel::getHeight() { return ImGui::GetTextLineHeight() + ImGui::GetStyle().WindowPadding.y * 2; }

    void BottomPanel::renderSettingsButton(SettingsPanel &settingsPanel) {
        const bool visible = settingsPanel.isVisible();

        // the square at the right end of the status bar
        const ImVec2 origin = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const ImVec2 min = {origin.x + size.x - size.y, origin.y};
        ImGui::PushClipRect(min, {origin.x + size.x, origin.y + size.y}, false);
        ImGui::SetCursorScreenPos(min);
        if (ImGui::InvisibleButton("##settings", {size.y, size.y}))
            settingsPanel.toggle();
        const bool hovered = ImGui::IsItemHovered();
        if (hovered)
            ImGui::SetTooltip("%s (Ctrl+B)", visible ? "Hide the settings" : "Show the settings");

        ImDrawList *draw = ImGui::GetWindowDrawList();
        if (hovered)
            draw->AddRectFilled({min.x + 2, min.y + 2}, {min.x + size.y - 2, min.y + size.y - 2},
                                Constants::UI::HOVERED_COLOR, 6);

        // the gear turns while the panel moves
        constexpr int TEETH = 8;
        constexpr float THICKNESS = 2;
        const float radius = size.y * 0.19f;
        const float rotation = settingsPanel.getVisibility() * std::numbers::pi_v<float> / 2;
        const ImVec2 center = {min.x + size.y / 2, min.y + size.y / 2};
        const ImU32 color = visible ? Constants::UI::ACCENT_COLOR : ImGui::GetColorU32(ImGuiCol_Text);
        draw->AddCircle(center, radius, color, 0, THICKNESS);
        for (int i = 0; i < TEETH; ++i) {
            const float angle = rotation + static_cast<float>(i) * 2 * std::numbers::pi_v<float> / TEETH;
            const ImVec2 direction = {std::cos(angle), std::sin(angle)};
            draw->AddLine({center.x + direction.x * radius, center.y + direction.y * radius},
                          {center.x + direction.x * radius * 1.55f, center.y + direction.y * radius * 1.55f}, color,
                          THICKNESS * 1.5f);
        }
        ImGui::PopClipRect();
    }
} // namespace merutilm::rff2
