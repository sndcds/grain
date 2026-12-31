#pragma once

#include <grain/UI/View.hpp>

#include <string>
#include <vector>

namespace Grain { class Icon; }

namespace VectorDraw {

class App;

// Left sidebar: 2 columns × 8 rows of lucide tool icons.
class Sidebar : public Grain::View {
public:
    explicit Sidebar(App& app);

    static constexpr int kColumns = 2;
    static constexpr int kRows = 8;
    static constexpr double kIconSize = 24.0;
    static constexpr double kCellSize = kIconSize + 6;
    static constexpr double kSidebarWidth = kColumns * kCellSize + 12;

private:
    std::vector<Grain::Icon*> icons_;
    std::vector<std::string> tool_names_;
};

} // namespace VectorDraw
