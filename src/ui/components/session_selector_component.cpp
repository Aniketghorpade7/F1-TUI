#include "ui/components/session_selector_component.h"

#include <fmt/format.h>
#include <ftxui/component/event.hpp>
#include <ftxui/component/mouse.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace f1dash::ui {
namespace {

constexpr std::size_t k_visible_sessions = 12U;

}  // namespace

SessionSelectorComponent::SessionSelectorComponent(std::function<const core::AppSnapshot&()> snapshot,
                                                   std::function<void(const models::Session&)> on_pick,
                                                   std::function<void()> on_close)
    : snapshot_{std::move(snapshot)}, on_pick_{std::move(on_pick)}, on_close_{std::move(on_close)} {}

ftxui::Element SessionSelectorComponent::Render() {
    using namespace ftxui;

    const auto& sessions = snapshot_().historical_sessions;

    Elements selector_rows;
    selector_rows.push_back(text("  SELECT HISTORICAL RACE  ") | bold | color(Color::Yellow) | center);
    selector_rows.push_back(separator());

    const auto selector_limit = std::min(sessions.size(), k_visible_sessions);
    row_boxes_.assign(selector_limit, Box{});
    for (std::size_t i = 0; i < selector_limit; ++i) {
        const auto& session = sessions[i];
        std::string date_str = session.date_start.size() >= 10 ? session.date_start.substr(0, 10) : "";
        auto label = fmt::format(" [{}] {} - {} ", date_str, session.circuit_short_name, session.session_name);
        auto element = text(label);
        if (static_cast<int>(i) == selected_idx_) {
            element = element | inverted | color(Color::Yellow);
        } else if (static_cast<int>(i) == hovered_idx_) {
            element = element | bgcolor(Color::RGB(60, 60, 20));
        }
        selector_rows.push_back(element | reflect(row_boxes_[i]));
    }

    return vbox(std::move(selector_rows)) | borderDouble | color(Color::Yellow) |
           bgcolor(Color::RGB(12, 15, 21)) | clear_under | center | size(WIDTH, LESS_THAN, 60);
}

bool SessionSelectorComponent::OnEvent(ftxui::Event event) {
    using namespace ftxui;

    const auto& sessions = snapshot_().historical_sessions;
    if (sessions.empty()) {
        return false;
    }

    if (event.is_mouse()) {
        const auto& mouse = event.mouse();
        hovered_idx_ = -1;
        for (std::size_t i = 0; i < row_boxes_.size(); ++i) {
            if (row_boxes_[i].Contain(mouse.x, mouse.y)) {
                hovered_idx_ = static_cast<int>(i);
                break;
            }
        }
        if (hovered_idx_ >= 0 && mouse.button == Mouse::Left && mouse.motion == Mouse::Pressed) {
            selected_idx_ = hovered_idx_;
            on_pick_(sessions[static_cast<std::size_t>(selected_idx_)]);
            return true;
        }
        return hovered_idx_ >= 0;
    }

    if (event == Event::ArrowDown) {
        const auto max_idx = static_cast<int>(sessions.size()) - 1;
        selected_idx_ = std::min(max_idx, selected_idx_ + 1);
        return true;
    }
    if (event == Event::ArrowUp) {
        selected_idx_ = std::max(0, selected_idx_ - 1);
        return true;
    }
    if (event == Event::Return) {
        if (selected_idx_ >= 0 && selected_idx_ < static_cast<int>(sessions.size())) {
            on_pick_(sessions[static_cast<std::size_t>(selected_idx_)]);
        }
        return true;
    }
    if (event == Event::Escape) {
        on_close_();
        return true;
    }
    return false;
}

}  // namespace f1dash::ui
