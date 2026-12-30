#include <grain/DSP/FrequencyScale.hpp>
#include <grain/Platform/App.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LayoutStyle.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/UIStyles.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Text/Font.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace Grain;

namespace {

struct GraphDef {
    std::string name;       // button label
    float xMin, xMax;
    float yMin, yMax;
    bool xIsHz;             // x axis is Hz (log-spaced ticks) vs normalized
    bool yIsHz;
    std::function<float(float)> fn;
};

// Builds the list of graphs, one per FrequencyScale function.
auto buildGraphs(const FrequencyRange& range) -> std::vector<GraphDef> {
    std::vector<GraphDef> g;

    auto add = [&](const char* name, float xMin, float xMax, float yMin, float yMax,
                   bool xHz, bool yHz, std::function<float(float)> fn) {
        g.push_back({name, xMin, xMax, yMin, yMax, xHz, yHz, std::move(fn)});
    };

    add("Lin->norm", 20, 20000, 0, 1, true, false,
        [&](float f) { return range.frequencyToLinearNormalized(f); });
    add("Log->norm", 20, 20000, 0, 1, true, false,
        [&](float f) { return range.frequencyToLogNormalized(f); });
    add("Mel->norm", 20, 20000, 0, 1, true, false,
        [&](float f) { return range.frequencyToMelNormalized(f); });
    add("Bark->norm", 20, 20000, 0, 1, true, false,
        [&](float f) { return range.frequencyToBarkNormalized(f); });
    add("ERB->norm", 20, 20000, 0, 1, true, false,
        [&](float f) { return range.frequencyToERBNormalized(f); });

    add("norm->Lin Hz", 0, 1, 20, 20000, false, true,
        [&](float t) { return range.linearNormalizedToFrequency(t); });
    add("norm->Log Hz", 0, 1, 20, 20000, false, true,
        [&](float t) { return range.logNormalizedToFrequency(t); });
    add("norm->Mel Hz", 0, 1, 20, 20000, false, true,
        [&](float t) { return range.melNormalizedToFrequency(t); });
    add("norm->Bark Hz", 0, 1, 20, 20000, false, true,
        [&](float t) { return range.barkNormalizedToFrequency(t); });
    add("norm->ERB Hz", 0, 1, 20, 20000, false, true,
        [&](float t) { return range.erbNormalizedToFrequency(t); });

    add("Lin->Log warp", 0, 1, 0, 1, false, false,
        [&](float t) { return range.linearToLogNormalized(t); });

    add("Hz->logPos", 20, 20000, 0, 1000, true, false,
        [](float f) { return static_cast<float>(
            FrequencyAxis::frequencyToLogPosition(f, 20.0, 20000.0, 0.0, 1000.0)); });

    add("hzToMel raw", 1, 8000, 0, FrequencyRange::hzToMel(8000.0f), true, false,
        [](float f) { return FrequencyRange::hzToMel(f); });
    add("hzToBark raw", 1, 8000, 0, FrequencyRange::hzToBark(8000.0f), true, false,
        [](float f) { return FrequencyRange::hzToBark(f); });
    add("hzToERBRate raw", 1, 8000, 0, FrequencyRange::hzToERBRate(8000.0f), true, false,
        [](float f) { return FrequencyRange::hzToERBRate(f); });

    return g;
}

//------------------------------------------------------------------------------
//  GraphView — draws the selected graph with axes, ticks, and labels.
//------------------------------------------------------------------------------

class GraphView : public View {
public:
    void setGraph(const GraphDef* def) {
        def_ = def;
        requestRedraw();
    }

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;
        const auto& b = bounds();
        if (b.width < 10 || b.height < 10) return;

        const auto palette = effectivePalette();
        const Color bg = palette.backgroundColor();
        const Color fg = palette.foregroundColor();
        const Color grid = Color{fg.red, fg.green, fg.blue, 0.15f};
        const Color axis = Color{fg.red, fg.green, fg.blue, 0.5f};
        const Color curve = palette.accentColor();

        gc.setFillColor(bg);
        gc.fillRect({0, 0, b.width, b.height});

        if (!def_) return;

        const double marginL = 64, marginR = 16, marginT = 28, marginB = 44;
        const double plotX = marginL, plotY = marginT;
        const double plotW = b.width - marginL - marginR;
        const double plotH = b.height - marginT - marginB;

        auto toPx = [&](float x, float y) -> Vec2d {
            const double tx = (x - def_->xMin) / (def_->xMax - def_->xMin);
            const double ty = 1.0 - (y - def_->yMin) / (def_->yMax - def_->yMin);
            return {plotX + tx * plotW, plotY + ty * plotH};
        };

        const Font font("Helvetica", 10.0f);
        const Font titleFont("Helvetica", 13.0f);

        // Title.
        gc.drawText(def_->name, {plotX, 6.0}, &titleFont, fg);

        // Grid + ticks.
        constexpr int kTicks = 5;
        for (int i = 0; i <= kTicks; ++i) {
            const double t = static_cast<double>(i) / kTicks;
            // X ticks
            double xVal = def_->xMin + t * (def_->xMax - def_->xMin);
            if (def_->xIsHz && def_->xMin > 0.0f && def_->xMax / def_->xMin > 10.0) {
                xVal = def_->xMin * std::pow(def_->xMax / def_->xMin, t);
            }
            auto [px, py] = toPx(static_cast<float>(xVal), def_->yMin);
            gc.setStrokeColor(grid);
            gc.setStrokeWidth(1.0);
            gc.beginPath();
            gc.moveTo({px, plotY});
            gc.lineTo({px, plotY + plotH});
            gc.strokePath();
            char buf[64];
            if (def_->xIsHz) std::snprintf(buf, sizeof(buf), "%.0f", xVal);
            else std::snprintf(buf, sizeof(buf), "%.2f", xVal);
            gc.drawText(buf, {px - 14, plotY + plotH + 6}, &font, fg);

            // Y ticks
            double yVal = def_->yMin + t * (def_->yMax - def_->yMin);
            auto [qx, qy] = toPx(def_->xMin, static_cast<float>(yVal));
            gc.setStrokeColor(grid);
            gc.beginPath();
            gc.moveTo({plotX, qy});
            gc.lineTo({plotX + plotW, qy});
            gc.strokePath();
            if (def_->yIsHz) std::snprintf(buf, sizeof(buf), "%.0f", yVal);
            else std::snprintf(buf, sizeof(buf), "%.2f", yVal);
            gc.drawText(buf, {4.0, qy - 4}, &font, fg);
        }

        // Axes.
        gc.setStrokeColor(axis);
        gc.setStrokeWidth(1.5);
        gc.strokeRect({plotX, plotY, plotW, plotH});

        // Curve.
        gc.setStrokeColor(curve);
        gc.setStrokeWidth(2.0);
        gc.beginPath();
        constexpr int kSamples = 300;
        bool first = true;
        for (int i = 0; i <= kSamples; ++i) {
            const double t = static_cast<double>(i) / kSamples;
            double xVal = def_->xMin + t * (def_->xMax - def_->xMin);
            if (def_->xIsHz && def_->xMin > 0.0f && def_->xMax / def_->xMin > 10.0) {
                xVal = def_->xMin * std::pow(def_->xMax / def_->xMin, t);
            }
            const float y = def_->fn(static_cast<float>(xVal));
            auto [px, py] = toPx(static_cast<float>(xVal), y);
            if (first) { gc.moveTo({px, py}); first = false; }
            else gc.lineTo({px, py});
        }
        gc.strokePath();

        // Axis labels. Y label placed below the top tick to avoid collision.
        gc.drawText(def_->xIsHz ? "Hz" : "t [0,1]", {plotX + plotW - 30, plotY + plotH + 22}, &font, fg);
        gc.drawText(def_->yIsHz ? "Hz" : "norm", {2.0, plotY + 12}, &font, fg);
    }

private:
    const GraphDef* def_ = nullptr;
};

auto createStyles(UIStyles& styles) -> void {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {0, 0, 0, 0};
    root.element.child_gap = 0;
    styles.defineViewStyle("root", root);

    LayoutViewStyle toolbar;
    toolbar.direction = LayoutDirection::LeftToRight;
    toolbar.element.padding = {8, 8, 6, 6};
    toolbar.element.child_gap = 4;
    toolbar.element.sizing.width.type = LayoutSizingType::Grow;
    toolbar.element.sizing.height.type = LayoutSizingType::Fixed;
    toolbar.element.sizing.height.min_value = 36;
    toolbar.element.sizing.height.max_value = 36;
    styles.defineViewStyle("toolbar", toolbar);

    LayoutViewStyle graph_area;
    graph_area.direction = LayoutDirection::TopToBottom;
    graph_area.element.padding = {8, 8, 8, 8};
    graph_area.element.sizing.width.type = LayoutSizingType::Grow;
    graph_area.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("graph-area", graph_area);

    LayoutComponentStyle btn;
    btn.element.padding = {8, 8, 4, 4};
    btn.element.sizing.width.type = LayoutSizingType::Fit;
    btn.element.sizing.height.type = LayoutSizingType::Grow;
    btn.visual.font.size = 11.0f;
    styles.defineComponentStyle("graph-btn", btn);
}

} // namespace

int main() {
    auto& app = App::instance();
    UIStyles styles;
    createStyles(styles);

    FrequencyRange range(20.0f, 20000.0f);
    auto graphs = buildGraphs(range);

    auto* window = app.addWindow("freq_demo", "Frequency Scale Graphs", {0, 0, 900, 640});
    auto& root = window->rootView();
    root.setStyle(styles.viewStyle("root"));

    // Toolbar with one button per graph.
    auto& toolbar = root.addChild<View>();
    toolbar.setStyle(styles.viewStyle("toolbar"));

    auto& graph_area = root.addChild<View>();
    graph_area.setStyle(styles.viewStyle("graph-area"));

    auto& graph_view = graph_area.addChild<GraphView>();
    // GraphView must fill the graph area.
    LayoutViewStyle gv_style;
    gv_style.direction = LayoutDirection::TopToBottom;
    gv_style.element.padding = {0, 0, 0, 0};
    gv_style.element.sizing.width.type = LayoutSizingType::Grow;
    gv_style.element.sizing.height.type = LayoutSizingType::Grow;
    graph_view.setStyle(gv_style);

    for (auto& def : graphs) {
        auto& btn = toolbar.addChild<Button>(def.name);
        btn.setStyle(styles.componentStyle("graph-btn"));
        static_cast<void>(btn.clicked.connect([&graph_view, &def]() {
            graph_view.setGraph(&def);
        }));
    }

    // Select the first graph by default.
    graph_view.setGraph(&graphs.front());

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
