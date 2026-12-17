#include <Grain.hpp>

#include "TriangleWindow.hpp"

using namespace Grain;


auto main() -> int {

    auto& app = App::instance();

    Demo::TriangleWindow triangle_demo(app);

    app.run();

    return 0;
}
