#include "Demo.hpp"

#include <grain/Platform/App.hpp>

int main() {
    auto& app = Grain::App::instance();
    Grain::UserInterfaceDemo::Demo demo(app);
    if (!demo.valid()) {
        return 1;
    }

    app.run();
    return 0;
}
