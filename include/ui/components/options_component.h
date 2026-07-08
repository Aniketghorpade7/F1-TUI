#pragma once

#include <ftxui/component/component_base.hpp>
#include <ftxui/screen/box.hpp>

#include <functional>

namespace f1dash::ui {

// Modal options menu. Currently one setting: the refresh interval (1-10s).
// Reads/writes it through callbacks so persistence stays in App. Open/close
// state lives in MainComponent; Render() returns just the dialog.
class OptionsComponent : public ftxui::ComponentBase {
public:
    OptionsComponent(std::function<int()> get_interval,
                     std::function<void(int)> set_interval,
                     std::function<void()> on_close);

    ftxui::Element Render() override;
    bool OnEvent(ftxui::Event event) override;

private:
    void adjust(int delta);

    std::function<int()> get_interval_;
    std::function<void(int)> set_interval_;
    std::function<void()> on_close_;

    ftxui::Box minus_box_;
    ftxui::Box plus_box_;
};

}  // namespace f1dash::ui
