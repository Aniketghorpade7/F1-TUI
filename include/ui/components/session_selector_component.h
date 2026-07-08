#pragma once

#include "core/app_state.h"

#include <ftxui/component/component_base.hpp>
#include <ftxui/screen/box.hpp>

#include <functional>
#include <vector>

namespace f1dash::ui {

// Modal historical-session picker. Owns its highlighted index and hover state;
// open/closed state lives in MainComponent, which routes events here only
// while the dialog is open. Render() returns just the dialog element.
class SessionSelectorComponent : public ftxui::ComponentBase {
public:
    SessionSelectorComponent(std::function<const core::AppSnapshot&()> snapshot,
                             std::function<void(const models::Session&)> on_pick,
                             std::function<void()> on_close);

    ftxui::Element Render() override;
    bool OnEvent(ftxui::Event event) override;

private:
    std::function<const core::AppSnapshot&()> snapshot_;
    std::function<void(const models::Session&)> on_pick_;
    std::function<void()> on_close_;

    int selected_idx_{0};
    int hovered_idx_{-1};
    std::vector<ftxui::Box> row_boxes_;
};

}  // namespace f1dash::ui
