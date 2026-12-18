#include <Grain.hpp>

#include "ViewportDemoWindow.hpp"

int main() {
    auto& app = Grain::App::instance();

    ViewportDemoWindow demo(app);

    app.run();

    return 0;
}
