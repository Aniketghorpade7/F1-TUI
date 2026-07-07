#include "app/app.h"

#include <exception>
#include <iostream>

int main() {
    try {
        f1dash::app::App app;
        return app.run();
    } catch (const std::exception& error) {
        std::cerr << "f1dash failed: " << error.what() << '\n';
        return 1;
    }
}

