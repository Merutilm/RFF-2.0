//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <array>
#include <string>

#include "../../constants/StatusConstants.hpp"
#include "StatusBarInfo.hpp"

namespace merutilm::rff2 {
    class SettingsPanel;

    /**
     * The panel at the bottom of the window. It shows the status and the progress of the application, and the settings
     * button at the right end shows or hides SettingsPanel.
     */
    class BottomPanel {
        std::array<StatusBarInfo, Constants::Status::LENGTH> statusInfos = {};

    public:
        void render(SettingsPanel &settingsPanel) const;

        /** @param index one of Constants::Status */
        void setStatusMessage(int index, std::string &&message);
        /** Shown if the mouse is over the message. */
        void setTooltipMessage(int index, std::string &&tooltip);

        /** The other panels must not cover this height. */
        [[nodiscard]] static float getHeight();

    private:
        static void renderSettingsButton(SettingsPanel &settingsPanel);
    };
} // namespace merutilm::rff2
