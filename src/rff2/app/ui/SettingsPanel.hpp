//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>

#include "../../constants/UIConstants.hpp"
#include "../../settings/Settings.h"
#include "ImGuiUtils.hpp"
#include "PanelAnimationManager.hpp"
#include "imgui.h"

namespace merutilm::rff2 {
    class RFF2;

    /**
     * The frame of the settings, docked at the right of the window. The cards are drawn by Fn...,
     * with the methods of this class.
     * - Rail : the icons of the pages. Click the current one again to hide the page.
     * - Page : the settings are divided into the cards. The effect can be turned off in the title of the card, and its
     *   settings are restored if it is turned on again.
     * - Row : the label is always at the left, and the point is displayed if the value is not the default. Click the
     * point to restore it. The description is displayed if the mouse is over the label.
     * - Search : finds the rows of all pages.
     */
    class SettingsPanel {
        enum class Page : uint32_t { FILE, LOCATION, FRACTAL, DISPLAY, PATTERN, SURFACE, LIGHT, COLOR, VIDEO };

        struct PageInfo {
            const char *name;
            const char *description;
        };

        // the order is the same as Page
        static constexpr std::array PAGES = {
                PageInfo{"File", "Save, load and backup"},
                PageInfo{"Location", "Coordinate, zoom and minibrot"},
                PageInfo{"Fractal", "Iterations, reference, approximation and HNRE"},
                PageInfo{"Display", "Resolution, threads and compute shader"},
                PageInfo{"Pattern", "Palette and stripe"},
                PageInfo{"Surface", "Slope, texture and edge glow"},
                PageInfo{"Light", "Fog, bloom and light rays"},
                PageInfo{"Color", "Color, tone mapping and noise"},
                PageInfo{"Video", "Keyframes and export"},
        };

        struct SwitchState {
            bool value;
            float position; // 0 : off, 1 : on
        };

        struct ScrollState {
            float position = 0;
            float target = 0;
        };

        PanelAnimationManager animations;

        bool visible = true;
        float visibility = 1; // 0 : outside of the window, 1 : at the right edge

        Page page = Page::LOCATION;
        bool pageVisible = true;
        float pageVisibility = 1;
        float pageAppearance = 1; // 0 when the page is changed
        float railPosition = static_cast<float>(Page::LOCATION); // the mark of the current page
        float pageWidth = Constants::UI::DEFAULT_PAGE_WIDTH;
        bool searchFocusRequested = false;
        std::string search;

        // the state of the current frame
        const char *settingsBegin = nullptr;
        const char *currentCard = nullptr;
        bool cardOpened = false; // the child window of the card, the search opens it when the first row is found
        int cardDepth = 0;
        size_t foundRows = 0;
        bool helpAvailable = false; // whether the previous row is visible, for help()
        bool labelHovered = false;

        // the fractal settings changed after the last calculation
        bool recomputeRequired = false;
        uint64_t recomputeCount = 0;

        std::unordered_map<ImGuiID, SwitchState> switches;
        // the address and the size of the values changed while the effect is turned off
        std::unordered_map<const void *, size_t> editedValues;
        std::unordered_map<std::string, ScrollState> scrolls;
        std::string wheelScroll; // the innermost scroll under the mouse, only this one is moved by the wheel
        std::string hoveredScroll;

    public:
        void render(RFF2 &app);

        /** Shows or hides the panel, same as the settings button of BottomPanel. */
        void toggle() { setVisible(!visible); }

        [[nodiscard]] bool isVisible() const { return visible; }

        /** 0 if it is outside of the window, 1 if it is completely shown. */
        [[nodiscard]] float getVisibility() const { return visibility; }

        // the methods below are used by the cards of Fn...
        // card
        [[nodiscard]] bool isSearching() const { return !search.empty(); }
        /**
         * Starts the card. If it is already started, only the title of the section is displayed.
         * @param header draws the additional items in the title
         */
        void beginCard(const char *title, const std::function<void()> &header = {});
        void endCard();
        /**
         * The switch and the presets of the effect. The settings are kept while it is turned off,
         * and the values changed in the meantime are used when it is turned on again.
         * @param P the first preset is the disabled state, the second one is used if there are no settings to restore
         */
        template<typename P, typename App, typename T>
        std::function<void()> effectHeader(App &app, T &settings, bool used,
                                           void (*disable)(std::type_identity_t<T> &));
        bool toggleSwitch(const char *id, bool value);
        template<typename App, typename... P>
        void presetButtons(App &app, const char *label, const P &...presets);

        /** The scroll is moved by the animation. It must be ended by ImGui::EndChild(). */
        void beginScroll(const char *id, const ImVec2 &size);

        // row, they have the same parameters as ImGui
        void help(const char *description);
        void text(const char *format, ...);
        bool button(const char *label, const ImVec2 &size = ImVec2(-FLT_MIN, 0), bool primary = false);

        bool checkbox(const char *label, bool *value);
        bool sliderFloat(const char *label, float *value, float min, float max, const char *format = "%.3f",
                         ImGuiSliderFlags flags = 0);
        bool sliderFloat2(const char *label, float *value, float min, float max, const char *format = "%.3f",
                          ImGuiSliderFlags flags = 0);
        bool sliderFloat3(const char *label, float *value, float min, float max, const char *format = "%.3f",
                          ImGuiSliderFlags flags = 0);
        bool sliderInt(const char *label, int *value, int min, int max, const char *format = "%d",
                       ImGuiSliderFlags flags = 0);
        bool sliderInt3(const char *label, int *value, int min, int max);
        bool sliderScalar(const char *label, ImGuiDataType type, void *value, const void *min, const void *max);
        bool dragFloat(const char *label, float *value, float speed, float min, float max, const char *format = "%.3f",
                       ImGuiSliderFlags flags = 0);
        bool dragFloatRange2(const char *label, float *begin, float *end, float speed, float min, float max,
                             const char *format, const char *formatMax, ImGuiSliderFlags flags);
        bool inputFloat(const char *label, float *value);
        bool inputDouble(const char *label, double *value);
        bool inputInt(const char *label, int *value);
        bool inputScalar(const char *label, ImGuiDataType type, void *value);
        bool inputScalarN(const char *label, ImGuiDataType type, void *value, int count);
        bool inputText(const char *label, std::string *value);
        bool colorEdit3(const char *label, float *value, ImGuiColorEditFlags flags = 0);
        bool colorEdit4(const char *label, float *value, ImGuiColorEditFlags flags = 0);
        template<typename Enum>
        bool dropdown(const char *label, Enum *value);

    private:
        // animation
        void setVisible(bool value);
        void setPageVisible(bool value);
        void setPage(Page target);

        // frame
        void renderRail(float height);
        void renderPage(RFF2 &app, float width, float height);
        void renderHeader();
        void renderActions(RFF2 &app);
        void renderCards(RFF2 &app, Page target);
        static void drawIcon(ImDrawList *draw, Page target, ImVec2 center, float radius, ImU32 color);

        // the values changed while the effect is turned off
        void clearEditedValues(const void *settings, size_t size);
        /**
         * Copies only the edited values.
         * @param source the copy of the settings, which has the edited values
         */
        void restoreEditedValues(void *settings, const void *source, size_t size) const;

        // card and row
        [[nodiscard]] bool matches(const char *label) const;
        void openCardWindow(const char *title);
        /** @param value used to compare with the default settings, if it is a part of the settings */
        bool beginRow(const char *label, void *value, size_t size, bool &changed);
        bool endRow(const void *value, size_t size, bool changed);
        template<typename Widget>
        bool row(const char *label, void *value, size_t size, Widget widget);
    };

    template<typename P, typename App, typename T>
    std::function<void()> SettingsPanel::effectHeader(App &app, T &settings, const bool used,
                                                      void (*disable)(std::type_identity_t<T> &)) {
        static_assert(std::is_trivially_copyable_v<T>);
        return [this, &app, &settings, used, disable] {
            static std::optional<T> stored; // the settings before it is turned off
            static bool usedBefore = false; // of the previous frame

            // the change which turned it off is not the one to keep
            if (used || usedBefore)
                clearEditedValues(&settings, sizeof(T));
            usedBefore = used;

            // it can also be turned off by dragging the value to 0, then the values before dragging are restored
            if (used && !ImGui::IsAnyItemActive())
                stored = settings;

            const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
            const ImVec2 begin = ImGui::GetCursorPos();
            const float switchWidth = ImGui::GetFrameHeight() * Constants::UI::SWITCH_WIDTH_RATIO;

            ImGui::SetCursorPos({right - switchWidth, begin.y});
            if (toggleSwitch("##use", used)) {
                if (used) {
                    stored = settings;
                    disable(settings);
                } else {
                    const T edited = settings;
                    if (stored) {
                        settings = *stored;
                    } else {
                        const P preset(static_cast<typename P::Type>(1));
                        app.applyPreset(preset);
                    }
                    restoreEditedValues(&settings, &edited, sizeof(T));
                }
                app.getRequests().requestShader();
            }

            const float width = ImGui::CalcTextSize("Presets").x + ImGui::GetStyle().FramePadding.x * 2;
            ImGui::SetCursorPos({right - switchWidth - width - ImGui::GetStyle().ItemSpacing.x, begin.y});
            if (ImGui::Button("Presets"))
                ImGui::OpenPopup("##presets");
            if (ImGui::BeginPopup("##presets")) {
                // the first one is the same as the switch
                for (size_t i = 1; i < P::NAMES.size(); ++i) {
                    if (ImGui::Selectable(P::NAMES[i])) {
                        const P preset(static_cast<typename P::Type>(i));
                        app.applyPreset(preset);
                    }
                }
                ImGui::EndPopup();
            }
        };
    }

    template<typename App, typename... P>
    void SettingsPanel::presetButtons(App &app, const char *label, const P &...presets) {
        bool changed = false;
        if (!beginRow(label, nullptr, 0, changed))
            return;
        // the empty item is required to continue the line
        const float begin = ImGui::GetCursorPosX();
        const float right = begin + ImGui::GetContentRegionAvail().x;
        float x = begin;
        const auto add = [&](const auto &preset) {
            const std::string name = preset.getName();
            const float width = ImGui::CalcTextSize(name.data()).x + ImGui::GetStyle().FramePadding.x * 2;
            if (x > begin && x + width <= right)
                ImGui::SameLine(0, 4);
            else if (x > begin) {
                ImGui::SetCursorPosX(begin);
                x = begin;
            }
            if (ImGui::Button(name.data()))
                app.applyPreset(preset);
            x += width + 4;
        };
        ImGui::BeginGroup();
        (add(presets), ...);
        ImGui::EndGroup();
        endRow(nullptr, 0, false);
    }

    template<typename Widget>
    bool SettingsPanel::row(const char *label, void *value, const size_t size, Widget widget) {
        bool changed = false;
        if (!beginRow(label, value, size, changed))
            return false;
        changed |= widget();
        return endRow(value, size, changed);
    }

    template<typename Enum>
    bool SettingsPanel::dropdown(const char *label, Enum *value) {
        return row(label, value, sizeof(Enum), [&] { return ImGuiUtils::Dropdown("##value", value); });
    }
} // namespace merutilm::rff2
