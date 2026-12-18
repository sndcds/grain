#include "TriangleWindow.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace Grain;


namespace {


//------------------------------------------------------------------------------
//  TriangleGeometry
//------------------------------------------------------------------------------

struct TriangleGeometry {
    std::array<Vec2d, 3> points{};

    Vec2d centroid{};
    Vec2d circumcenter{};
    Vec2d incenter{};
    Vec2d orthocenter{};

    double circumradius = 0.0;
    double inradius = 0.0;

    double area = 0.0;
    double perimeter = 0.0;

    bool valid = false;


    auto calculate() -> void {

        const auto& a = points[0];
        const auto& b = points[1];
        const auto& c = points[2];

        const Vec2d ab = b - a;
        const Vec2d ac = c - a;

        const double cross = ab.cross(ac);

        area = std::abs(cross) * 0.5;

        const double side_a = b.distance(c);
        const double side_b = c.distance(a);
        const double side_c = a.distance(b);

        perimeter = side_a + side_b + side_c;

        centroid = (a + b + c) / 3.0;

        valid =
            area > 1.0e-8 &&
            perimeter > 1.0e-8;

        if (!valid) {
            return;
        }


        //----------------------------------------------------------------------
        //  Circumcenter
        //----------------------------------------------------------------------

        const double denominator = 2.0 * cross;

        const double a2 = a.dot(a);
        const double b2 = b.dot(b);
        const double c2 = c.dot(c);

        const double ux =
            (
                a2 * (b.y - c.y) +
                b2 * (c.y - a.y) +
                c2 * (a.y - b.y)
            ) / denominator;

        const double uy =
            (
                a2 * (c.x - b.x) +
                b2 * (a.x - c.x) +
                c2 * (b.x - a.x)
            ) / denominator;

        circumcenter = {ux, uy};

        circumradius = circumcenter.distance(a);


        //----------------------------------------------------------------------
        //  Incenter
        //----------------------------------------------------------------------

        incenter = (
            a * side_a +
            b * side_b +
            c * side_c
        ) / perimeter;

        inradius = (2.0 * area) / perimeter;


        //----------------------------------------------------------------------
        //  Orthocenter
        //----------------------------------------------------------------------

        // H = A + B + C - 2O

        orthocenter =
            a + b + c - circumcenter * 2.0;
    }
};


//------------------------------------------------------------------------------
//  TriangleView
//------------------------------------------------------------------------------

class TriangleView : public View {
public:

    TriangleView() = default;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        (void)dirty_rect;

        initializePoints();

        const auto points = trianglePoints();

        TriangleGeometry geometry;
        geometry.points = points;
        geometry.calculate();

        gc.save();
        gc.clip({0.0, 0.0, bounds().width, bounds().height});


        //----------------------------------------------------------------------
        //  Background
        //----------------------------------------------------------------------

        gc.setFillColor({0.97f, 0.97f, 0.96f, 1.0f});
        gc.fillRect({
            0.0,
            0.0,
            bounds().width,
            bounds().height
        });


        //----------------------------------------------------------------------
        //  Circumcircle
        //----------------------------------------------------------------------

        if (geometry.valid) {

            gc.setStrokeColor({0.25f, 0.48f, 0.85f, 0.75f});
            gc.setStrokeWidth(1.5);

            gc.strokeCircle(
                geometry.circumcenter,
                geometry.circumradius
            );


            //------------------------------------------------------------------
            //  Incircle
            //------------------------------------------------------------------

            gc.setStrokeColor({0.12f, 0.65f, 0.40f, 0.95f});
            gc.setStrokeWidth(2.0);

            gc.strokeCircle(
                geometry.incenter,
                geometry.inradius
            );


            //------------------------------------------------------------------
            //  Euler line
            //------------------------------------------------------------------

            drawLine(
                gc,
                geometry.circumcenter,
                geometry.orthocenter,
                {0.85f, 0.35f, 0.25f, 0.9f},
                1.5
            );


            //------------------------------------------------------------------
            //  Triangle
            //------------------------------------------------------------------

            gc.beginPath();

            gc.moveTo(points[0]);
            gc.lineTo(points[1]);
            gc.lineTo(points[2]);
            gc.closePath();

            gc.setFillColor({0.85f, 0.88f, 0.94f, 0.45f});
            gc.fillPath();

            gc.setStrokeColor({0.12f, 0.15f, 0.22f, 1.0f});
            gc.setStrokeWidth(2.5);
            gc.strokePath();


            //------------------------------------------------------------------
            //  Medians
            //------------------------------------------------------------------

            drawLine(
                gc,
                points[0],
                (points[1] + points[2]) * 0.5,
                {0.55f, 0.55f, 0.55f, 0.55f},
                1.0
            );

            drawLine(
                gc,
                points[1],
                (points[2] + points[0]) * 0.5,
                {0.55f, 0.55f, 0.55f, 0.55f},
                1.0
            );

            drawLine(
                gc,
                points[2],
                (points[0] + points[1]) * 0.5,
                {0.55f, 0.55f, 0.55f, 0.55f},
                1.0
            );


            //------------------------------------------------------------------
            //  Altitudes
            //------------------------------------------------------------------

            drawAltitude(gc, points[0], points[1], points[2]);
            drawAltitude(gc, points[1], points[2], points[0]);
            drawAltitude(gc, points[2], points[0], points[1]);


            //------------------------------------------------------------------
            //  Centroid
            //------------------------------------------------------------------

            drawPoint(
                gc,
                geometry.centroid,
                5.0,
                {0.95f, 0.55f, 0.10f, 1.0f}
            );


            //------------------------------------------------------------------
            //  Orthocenter
            //------------------------------------------------------------------

            drawPoint(
                gc,
                geometry.orthocenter,
                5.0,
                {0.85f, 0.25f, 0.20f, 1.0f}
            );


            //------------------------------------------------------------------
            //  Circumcenter
            //------------------------------------------------------------------

            drawPoint(
                gc,
                geometry.circumcenter,
                5.0,
                {0.20f, 0.40f, 0.90f, 1.0f}
            );


            //------------------------------------------------------------------
            //  Incenter
            //------------------------------------------------------------------

            drawPoint(
                gc,
                geometry.incenter,
                5.0,
                {0.10f, 0.60f, 0.35f, 1.0f}
            );


            //------------------------------------------------------------------
            //  Labels
            //------------------------------------------------------------------

            drawLabel(gc, "G", geometry.centroid + Vec2d(8, -8));
            drawLabel(gc, "H", geometry.orthocenter + Vec2d(8, -8));
            drawLabel(gc, "O", geometry.circumcenter + Vec2d(8, -8));
            drawLabel(gc, "I", geometry.incenter + Vec2d(8, -8));
        }


        //----------------------------------------------------------------------
        //  Triangle vertices
        //----------------------------------------------------------------------

        for (int i = 0; i < 3; ++i) {

            drawPoint(
                gc,
                points[i],
                selected_point_ == i ? 9.0 : 7.0,
                selected_point_ == i
                    ? Color{0.95f, 0.35f, 0.15f, 1.0f}
                    : Color{0.10f, 0.12f, 0.18f, 1.0f}
            );

            drawLabel(
                gc,
                vertexNames_[i],
                points[i] + Vec2d(10, 16)
            );
        }


        //----------------------------------------------------------------------
        //  Information
        //----------------------------------------------------------------------

        drawLabel(
            gc,
            "Drag the triangle vertices to change the geometry.",
            {16.0, 24.0}
        );

        gc.restore();
    }


    //--------------------------------------------------------------------------
    //  Mouse events
    //--------------------------------------------------------------------------

    void onMouseEvent(const Event& event) override {

        switch (event.type_) {

        case EventType::MouseButtonDown: {

            if (event.mouse_button_ != MouseButton::Left) {
                break;
            }

            initializePoints();

            const auto points = trianglePoints();
            const Vec2d position = event.mouse_pos_;

            selected_point_ = -1;

            double nearest_distance = handle_radius_;

            for (int i = 0; i < 3; ++i) {

                const double distance =
                    points[i].distance(position);

                if (distance < nearest_distance) {
                    nearest_distance = distance;
                    selected_point_ = i;
                }
            }

            break;
        }


        case EventType::MouseMove: {

            if (selected_point_ < 0) {
                break;
            }

            // Convert view coordinates to triangle-local coordinates.
            local_points_[selected_point_] =
                event.mouse_pos_ - viewCenter();

            requestRedraw();

            break;
        }


        case EventType::MouseButtonUp: {

            if (event.mouse_button_ == MouseButton::Left) {
                selected_point_ = -1;
                requestRedraw();
            }

            break;
        }


        default:
            break;
        }
    }


private:

    //--------------------------------------------------------------------------
    //  State
    //--------------------------------------------------------------------------

    // Triangle vertices relative to the triangle's center.
    std::array<Vec2d, 3> local_points_{};

    bool points_initialized_ = false;

    int selected_point_ = -1;

    static constexpr double handle_radius_ = 14.0;

    static constexpr std::array<const char*, 3> vertexNames_ = {
        "A", "B", "C"
    };


    //--------------------------------------------------------------------------
    //  Initialization
    //--------------------------------------------------------------------------

    void initializePoints() {
        if (points_initialized_) {
            return;
        }

        local_points_[0] = {0.0, -180.0};
        local_points_[1] = {-220.0, 150.0};
        local_points_[2] = {220.0, 150.0};

        points_initialized_ = true;
    }


    [[nodiscard]] auto viewCenter() const -> Vec2d {
        return {
            bounds().width * 0.5,
            bounds().height * 0.5
        };
    }

    [[nodiscard]] auto trianglePoints() const -> std::array<Vec2d, 3> {
        const Vec2d center = viewCenter();

        return {
            center + local_points_[0],
            center + local_points_[1],
            center + local_points_[2]
        };
    }


    //--------------------------------------------------------------------------
    //  Drawing helpers
    //--------------------------------------------------------------------------

    static void drawLine(
        GraphicContext& gc,
        const Vec2d& a,
        const Vec2d& b,
        const Color& color,
        double width
    ) {

        gc.beginPath();
        gc.moveTo(a);
        gc.lineTo(b);

        gc.setStrokeColor(color);
        gc.setStrokeWidth(width);
        gc.strokePath();
    }


    static void drawPoint(
        GraphicContext& gc,
        const Vec2d& position,
        double radius,
        const Color& color
    ) {

        gc.setFillColor(Color::white());
        gc.fillCircle(position, radius + 2.0);

        gc.setFillColor(color);
        gc.fillCircle(position, radius);
    }


    static void drawLabel(
        GraphicContext& gc,
        const char* text,
        const Vec2d& position
    ) {

        static Font font("SFPro-Regular", 13.0f);

        gc.drawText(
            String(text),
            position,
            &font,
            {0.12f, 0.14f, 0.20f, 1.0f}
        );
    }


    //--------------------------------------------------------------------------
    //  Altitude
    //--------------------------------------------------------------------------

    static void drawAltitude(
        GraphicContext& gc,
        const Vec2d& vertex,
        const Vec2d& side_a,
        const Vec2d& side_b
    ) {

        const Vec2d side = side_b - side_a;

        const double length_squared = side.squaredLength();

        if (length_squared <= 1.0e-12) {
            return;
        }

        const double t = std::clamp(
            (vertex - side_a).dot(side) / length_squared,
            0.0,
            1.0
        );

        const Vec2d foot = side_a + side * t;

        drawLine(
            gc,
            vertex,
            foot,
            {0.85f, 0.35f, 0.25f, 0.55f},
            1.0
        );

        drawPoint(
            gc,
            foot,
            2.5,
            {0.85f, 0.35f, 0.25f, 0.8f}
        );
    }
};

} // namespace


//------------------------------------------------------------------------------
//  TriangleWindow
//------------------------------------------------------------------------------

namespace Demo {

TriangleWindow::TriangleWindow(App& app) {

    //----------------------------------------------------------------------
    //  Styles
    //----------------------------------------------------------------------

    LayoutViewStyle root_style;

    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {0, 0, 0, 0};
    root_style.element.child_gap = 0;

    styles_.defineViewStyle("root", root_style);


    LayoutViewStyle triangle_view_style;

    triangle_view_style.direction = LayoutDirection::TopToBottom;

    triangle_view_style.element.padding = {0, 0, 0, 0};

    triangle_view_style.element.sizing.width.type =
        LayoutSizingType::Grow;

    triangle_view_style.element.sizing.height.type =
        LayoutSizingType::Grow;

    styles_.defineViewStyle("triangle-view", triangle_view_style);


    //----------------------------------------------------------------------
    //  Window
    //----------------------------------------------------------------------

    window_ = app.addWindow(
        "triangle_demo",
        "Grain Triangle Demo",
        {0, 0, 1100, 800}
    );

    auto& root = window_->rootView();

    root.setStyle(styles_.viewStyle("root"));


    //----------------------------------------------------------------------
    //  Triangle view
    //----------------------------------------------------------------------

    auto& triangle_view = root.addChild<TriangleView>();

    triangle_view.setStyle(
        styles_.viewStyle("triangle-view")
    );


    //----------------------------------------------------------------------
    //  Show
    //----------------------------------------------------------------------

    window_->updateLayout();
    window_->show();
}

} // namespace Demo
