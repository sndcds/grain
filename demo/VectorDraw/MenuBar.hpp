#pragma once

#include <grain/UI/View.hpp>

namespace VectorDraw {

class App;

// Top menu bar with Draw / File / Tools / Help buttons.
class MenuBar : public Grain::View {
public:
    explicit MenuBar(App& app);
};

} // namespace VectorDraw
