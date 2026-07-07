#include "ui/widgets/weather/weather_widget.h"

#include "models/time_utils.h"

#include <fmt/format.h>

#include <string>

namespace f1dash::ui::widgets {
namespace {

ftxui::Element metric(std::string label, std::string value, ftxui::Color value_color) {
    using namespace ftxui;
    return hbox({
        text(std::move(label)) | color(Color::GrayLight) | size(WIDTH, EQUAL, 20),
        text(std::move(value)) | bold | color(value_color),
    });
}

}  // namespace

ftxui::Element WeatherWidget::render(const models::Weather& weather, bool focused) const {
    using namespace ftxui;

    const auto rain = weather.rainfall.value_or(0.0) > 0.0 ? "YES" : "NO";
    const auto border_color = focused ? Color::Yellow : Color::BlueLight;

    return vbox({
               text(" WEATHER") | bold | color(Color::Cyan),
               separator(),
               metric("Air Temperature", models::format_temperature(weather.air_temperature_celsius), Color::White),
               metric("Track Temperature", models::format_temperature(weather.track_temperature_celsius), Color::White),
               metric("Humidity", models::format_percent(weather.humidity_percent), Color::White),
               metric("Wind Speed", models::format_number(weather.wind_speed_mps, 1, " m/s"), Color::White),
               metric("Rain", rain, rain == std::string{"YES"} ? Color::Red : Color::Green),
               metric("Pressure", models::format_number(weather.pressure_mbar, 0, " mbar"), Color::White),
           }) |
           flex | borderRounded | color(border_color);
}

}  // namespace f1dash::ui::widgets
