#include "ui/widgets/footer/footer_widget.h"

#include <fmt/format.h>

#include <string>

namespace f1dash::ui::widgets {

ftxui::Element FooterWidget::render(const core::AppSnapshot& snapshot, int focused_widget) const {
    using namespace ftxui;

    const auto focus_label = fmt::format("focus {}", focused_widget + 1);
    auto status = snapshot.error_message.value_or("OpenF1 live data");
    auto status_color = snapshot.error_message.has_value() ? Color::RedLight : Color::GreenLight;

    return hbox({
               text("  Q quit  R refresh  S session  1:Live  2:Analytics  3:Standings  TAB panel  UP/DOWN driver") | color(Color::GrayLight),
               filler(),
               text(focus_label + "  |  " + status + "  ") | color(status_color),
           }) |
           borderRounded | bgcolor(Color::RGB(20, 24, 34));
}

}  // namespace f1dash::ui::widgets
