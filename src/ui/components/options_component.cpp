#include "ui/components/options_component.h"

#include <algorithm>
#include <fmt/format.h>
#include <ftxui/component/event.hpp>
#include <ftxui/component/mouse.hpp>
#include <ftxui/dom/elements.hpp>

#include <string>
#include <utility>

namespace f1dash::ui {

OptionsComponent::OptionsComponent(std::function<int()> get_interval,
                                   std::function<void(int)> set_interval,
                                   std::function<void()> on_close)
    : get_interval_{std::move(get_interval)},
      set_interval_{std::move(set_interval)},
      on_close_{std::move(on_close)} {}

void OptionsComponent::adjust(int delta) {
    set_interval_(std::clamp(get_interval_() + delta, 1, 10));
}

ftxui::Element OptionsComponent::Render() {
    using namespace ftxui;

    const int interval = get_interval_();

    auto row = hbox({
        text("  Refresh interval  ") | color(Color::White),
        text(" - ") | bold | color(Color::Black) | bgcolor(Color::Cyan) | reflect(minus_box_),
        text(fmt::format("  {}s  ", interval)) | bold | color(Color::Yellow),
        text(" + ") | bold | color(Color::Black) | bgcolor(Color::Cyan) | reflect(plus_box_),
    });

    return vbox({
               text("  OPTIONS  ") | bold | color(Color::Cyan) | center,
               separator(),
               row,
               text("  (faster settings are capped by the API budget)") | color(Color::GrayDark),
               separator(),
               text(" ←/→ or -/+ adjust · Esc close ") | color(Color::GrayLight) | center,
           }) |
           borderDouble | color(Color::Cyan) | bgcolor(Color::RGB(12, 15, 21)) | clear_under | center |
           size(WIDTH, LESS_THAN, 54);
}

bool OptionsComponent::OnEvent(ftxui::Event event) {
    using namespace ftxui;

    if (event.is_mouse()) {
        const auto& mouse = event.mouse();
        if (mouse.button == Mouse::Left && mouse.motion == Mouse::Pressed) {
            if (minus_box_.Contain(mouse.x, mouse.y)) {
                adjust(-1);
                return true;
            }
            if (plus_box_.Contain(mouse.x, mouse.y)) {
                adjust(1);
                return true;
            }
        }
        return false;
    }

    if (event == Event::ArrowRight || event == Event::Character('+') || event == Event::Character('=')) {
        adjust(1);
        return true;
    }
    if (event == Event::ArrowLeft || event == Event::Character('-')) {
        adjust(-1);
        return true;
    }
    if (event == Event::Escape) {
        on_close_();
        return true;
    }
    return true;  // modal: swallow everything else
}

}  // namespace f1dash::ui
