#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <grain/SVG/SVG.hpp>
#include <grain/SVG/SVGPathParser.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>

using namespace Grain;

namespace {

constexpr double kEpsilon = 1e-9;

void requirePoint(const Vec2d& actual, const Vec2d& expected, double tolerance = kEpsilon) {
    REQUIRE_THAT(actual.x, Catch::Matchers::WithinAbs(expected.x, tolerance));
    REQUIRE_THAT(actual.y, Catch::Matchers::WithinAbs(expected.y, tolerance));
}

} // namespace


//------------------------------------------------------------------------------
// Path parser
//------------------------------------------------------------------------------

TEST_CASE("SVGPathParser parses moveto and lineto", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("M 10 20 L 30 40 L 50 60", path));

    REQUIRE(path.pathCount() == 1);
    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub != nullptr);
    REQUIRE(sub->pointCount() == 3);
    requirePoint(sub->pointPtrAtIndex(0)->anchor, {10.0, 20.0});
    requirePoint(sub->pointPtrAtIndex(1)->anchor, {30.0, 40.0});
    requirePoint(sub->pointPtrAtIndex(2)->anchor, {50.0, 60.0});
    REQUIRE(!sub->isClosed());
}

TEST_CASE("SVGPathParser parses relative and implicit repeated commands", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("m10 10 20 0 0 20 l5 5", path));

    REQUIRE(path.pathCount() == 1);
    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() == 4);
    requirePoint(sub->pointPtrAtIndex(0)->anchor, {10.0, 10.0});
    requirePoint(sub->pointPtrAtIndex(1)->anchor, {30.0, 10.0});
    requirePoint(sub->pointPtrAtIndex(2)->anchor, {30.0, 30.0});
    requirePoint(sub->pointPtrAtIndex(3)->anchor, {35.0, 35.0});
}

TEST_CASE("SVGPathParser parses horizontal and vertical lines", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("M0 0 H10 V20 h-5 v-5", path));

    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() == 5);
    requirePoint(sub->pointPtrAtIndex(1)->anchor, {10.0, 0.0});
    requirePoint(sub->pointPtrAtIndex(2)->anchor, {10.0, 20.0});
    requirePoint(sub->pointPtrAtIndex(3)->anchor, {5.0, 20.0});
    requirePoint(sub->pointPtrAtIndex(4)->anchor, {5.0, 15.0});
}

TEST_CASE("SVGPathParser parses cubic and smooth cubic curves", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("M0 0 C10 0 20 10 30 10 S50 20 60 20", path));

    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() == 3);

    // First cubic: previous point gets the first control as right handle,
    // the end point gets the second control as left handle.
    const GraphicPathPoint* p0 = sub->pointPtrAtIndex(0);
    const GraphicPathPoint* p1 = sub->pointPtrAtIndex(1);
    REQUIRE(p0->right_flag);
    requirePoint(p0->right, {10.0, 0.0});
    REQUIRE(p1->left_flag);
    requirePoint(p1->left, {20.0, 10.0});
    requirePoint(p1->anchor, {30.0, 10.0});

    // Smooth cubic reflects the previous second control point:
    // 2 * (30,10) - (20,10) = (40,10).
    const GraphicPathPoint* p2 = sub->pointPtrAtIndex(2);
    REQUIRE(p1->right_flag);
    requirePoint(p1->right, {40.0, 10.0});
    requirePoint(p2->left, {50.0, 20.0});
    requirePoint(p2->anchor, {60.0, 20.0});
}

TEST_CASE("SVGPathParser parses quadratic and smooth quadratic curves", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("M0 0 Q10 10 20 0 T40 0", path));

    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() == 3);
    requirePoint(sub->pointPtrAtIndex(1)->anchor, {20.0, 0.0});
    requirePoint(sub->pointPtrAtIndex(2)->anchor, {40.0, 0.0});
}

TEST_CASE("SVGPathParser parses closepath and starts a new subpath", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(SVGPathParser::parse("M0 0 L10 0 L10 10 Z M20 20 L30 20", path));

    REQUIRE(path.pathCount() == 2);
    REQUIRE(path.pathPtrAtIndex(0)->isClosed());
    REQUIRE(!path.pathPtrAtIndex(1)->isClosed());
    requirePoint(path.pathPtrAtIndex(1)->pointPtrAtIndex(0)->anchor, {20.0, 20.0});
}

TEST_CASE("SVGPathParser parses arc commands with concatenated flags", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    // Flags written without separators: "0110" means large-arc=0, sweep=1, x=10.
    REQUIRE(SVGPathParser::parse("M0 0 A 5 5 0 0110 10", path));

    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() > 1);
    // Arc endpoints are approximated through Bézier conversion.
    requirePoint(sub->lastPointPtr()->anchor, {10.0, 10.0}, 1e-6);
}

TEST_CASE("SVGPathParser parses compact number syntax", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    // "10-20" is two numbers, "1.5.5" is 1.5 and 0.5.
    REQUIRE(SVGPathParser::parse("M10-20 1.5.5", path));

    const GraphicPath* sub = path.pathPtrAtIndex(0);
    REQUIRE(sub->pointCount() == 2);
    requirePoint(sub->pointPtrAtIndex(0)->anchor, {10.0, -20.0});
    requirePoint(sub->pointPtrAtIndex(1)->anchor, {1.5, 0.5});
}

TEST_CASE("SVGPathParser rejects malformed data", "[SVG][PathParser]") {
    GraphicCompoundPath path;
    REQUIRE(!SVGPathParser::parse("M 10", path));
    REQUIRE(!SVGPathParser::parse("X 10 20", path));
    // Implicit repetition of L with a missing second coordinate fails.
    REQUIRE(!SVGPathParser::parse("L 1 2 3", path));
    REQUIRE(!SVGPathParser::parse("M 10 10 C 1 2 3", path));
}


//------------------------------------------------------------------------------
// Parsing utilities
//------------------------------------------------------------------------------

TEST_CASE("parseSVGColor parses hex, functional and named colors", "[SVG][Color]") {
    Color color;

    REQUIRE(parseSVGColor("#ff0000", color));
    REQUIRE_THAT(color.red, Catch::Matchers::WithinAbs(1.0, 0.001));
    REQUIRE_THAT(color.green, Catch::Matchers::WithinAbs(0.0, 0.001));

    REQUIRE(parseSVGColor("#f00", color));
    REQUIRE_THAT(color.red, Catch::Matchers::WithinAbs(1.0, 0.001));

    REQUIRE(parseSVGColor("#ff000080", color));
    REQUIRE_THAT(color.alpha, Catch::Matchers::WithinAbs(128.0 / 255.0, 0.001));

    REQUIRE(parseSVGColor("rgb(255, 0, 0)", color));
    REQUIRE_THAT(color.red, Catch::Matchers::WithinAbs(1.0, 0.001));

    REQUIRE(parseSVGColor("rgba(100%, 0%, 0%, 0.5)", color));
    REQUIRE_THAT(color.red, Catch::Matchers::WithinAbs(1.0, 0.001));
    REQUIRE_THAT(color.alpha, Catch::Matchers::WithinAbs(0.5, 0.001));

    REQUIRE(parseSVGColor("blue", color));
    REQUIRE_THAT(color.blue, Catch::Matchers::WithinAbs(1.0, 0.001));

    REQUIRE(parseSVGColor("transparent", color));
    REQUIRE_THAT(color.alpha, Catch::Matchers::WithinAbs(0.0, 0.001));

    REQUIRE(!parseSVGColor("not-a-color", color));
    REQUIRE(!parseSVGColor("#ff", color));
    REQUIRE(!parseSVGColor("", color));
}

TEST_CASE("parseSVGPaint parses none, url references and colors", "[SVG][Paint]") {
    SVGPaint paint;

    REQUIRE(parseSVGPaint("none", paint));
    REQUIRE(paint.kind == SVGPaintKind::None);

    REQUIRE(parseSVGPaint("url(#myGradient)", paint));
    REQUIRE(paint.kind == SVGPaintKind::GradientRef);
    REQUIRE(paint.gradient_id == "myGradient");

    REQUIRE(parseSVGPaint("url('#other')", paint));
    REQUIRE(paint.gradient_id == "other");

    REQUIRE(parseSVGPaint("#00ff00", paint));
    REQUIRE(paint.kind == SVGPaintKind::Color);
    REQUIRE_THAT(paint.color.green, Catch::Matchers::WithinAbs(1.0, 0.001));
}

TEST_CASE("parseSVGTransform parses transform lists", "[SVG][Transform]") {
    Mat3d transform;

    REQUIRE(parseSVGTransform("translate(10, 20)", transform));
    requirePoint(transform.transform({0.0, 0.0}), {10.0, 20.0});

    REQUIRE(parseSVGTransform("translate(10)", transform));
    requirePoint(transform.transform({1.0, 1.0}), {11.0, 1.0});

    REQUIRE(parseSVGTransform("scale(2, 3)", transform));
    requirePoint(transform.transform({1.0, 1.0}), {2.0, 3.0});

    REQUIRE(parseSVGTransform("scale(2)", transform));
    requirePoint(transform.transform({1.0, 1.0}), {2.0, 2.0});

    REQUIRE(parseSVGTransform("rotate(90)", transform));
    const Vec2d rotated = transform.transform({1.0, 0.0});
    requirePoint(rotated, {0.0, 1.0}, 1e-9);

    REQUIRE(parseSVGTransform("rotate(90, 10, 10)", transform));
    requirePoint(transform.transform({10.0, 10.0}), {10.0, 10.0});

    REQUIRE(parseSVGTransform("matrix(1, 0, 0, 1, 5, 6)", transform));
    requirePoint(transform.transform({0.0, 0.0}), {5.0, 6.0});

    REQUIRE(parseSVGTransform("skewX(45)", transform));
    requirePoint(transform.transform({0.0, 1.0}), {1.0, 1.0}, 1e-9);

    // Transform lists apply left to right: translate then scale.
    REQUIRE(parseSVGTransform("translate(10, 0) scale(2)", transform));
    requirePoint(transform.transform({1.0, 0.0}), {12.0, 0.0});

    REQUIRE(!parseSVGTransform("", transform));
    REQUIRE(!parseSVGTransform("bogus(1)", transform));
    REQUIRE(!parseSVGTransform("translate(1, 2", transform));
}

TEST_CASE("applySVGStyleProperty sets style values and rejects unknown names", "[SVG][Style]") {
    SVGStyle style;

    REQUIRE(applySVGStyleProperty(style, "fill", "red"));
    REQUIRE(style.fill.kind == SVGPaintKind::Color);

    REQUIRE(applySVGStyleProperty(style, "stroke", "none"));
    REQUIRE(style.stroke.kind == SVGPaintKind::None);

    REQUIRE(applySVGStyleProperty(style, "stroke-width", "2.5"));
    REQUIRE_THAT(style.stroke_width, Catch::Matchers::WithinAbs(2.5, kEpsilon));

    REQUIRE(applySVGStyleProperty(style, "stroke-linecap", "round"));
    REQUIRE(style.stroke_line_cap == StrokeCapStyle::Round);

    REQUIRE(applySVGStyleProperty(style, "stroke-linejoin", "bevel"));
    REQUIRE(style.stroke_line_join == StrokeJoinStyle::Bevel);

    REQUIRE(applySVGStyleProperty(style, "fill-rule", "evenodd"));
    REQUIRE(style.fill_rule == FillWindingRule::EvenOdd);

    // Opacity is clamped to 0..1.
    REQUIRE(applySVGStyleProperty(style, "opacity", "2"));
    REQUIRE_THAT(style.opacity, Catch::Matchers::WithinAbs(1.0, kEpsilon));

    REQUIRE(!applySVGStyleProperty(style, "unknown-property", "1"));
}


//------------------------------------------------------------------------------
// Document
//------------------------------------------------------------------------------

TEST_CASE("SVG loads a document and exposes viewport info", "[SVG][Document]") {
    SVG svg;
    const auto error = svg.loadString(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"100\" "
        "viewBox=\"0 0 400 200\">"
        "  <rect x=\"10\" y=\"10\" width=\"50\" height=\"30\" fill=\"red\"/>"
        "</svg>"
    );

    REQUIRE(error == SVGError::None);
    REQUIRE(svg.isValid());
    REQUIRE_THAT(svg.width(), Catch::Matchers::WithinAbs(200.0, kEpsilon));
    REQUIRE_THAT(svg.height(), Catch::Matchers::WithinAbs(100.0, kEpsilon));
    REQUIRE(svg.hasViewBox());
    REQUIRE_THAT(svg.viewBox().width, Catch::Matchers::WithinAbs(400.0, kEpsilon));

    const SVGElement* root = svg.root();
    REQUIRE(root != nullptr);
    REQUIRE(root->type() == SVGElementType::Svg);
    REQUIRE(root->childCount() == 1);

    const SVGElement* rect = root->childAtIndex(0);
    REQUIRE(rect != nullptr);
    REQUIRE(rect->type() == SVGElementType::Rect);
    REQUIRE(rect->path().hasPaths());
    REQUIRE(rect->style().fill.kind == SVGPaintKind::Color);
    REQUIRE_THAT(rect->style().fill.color.red, Catch::Matchers::WithinAbs(1.0, 0.001));
}

TEST_CASE("SVG parses groups, style inheritance and inline style", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <g fill=\"blue\" stroke=\"black\" stroke-width=\"2\">"
        "    <rect width=\"10\" height=\"10\" style=\"fill: #00ff00; fill-opacity: 0.5\"/>"
        "  </g>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* group = svg.root()->childAtIndex(0);
    REQUIRE(group != nullptr);
    REQUIRE(group->type() == SVGElementType::Group);
    REQUIRE_THAT(group->style().stroke_width, Catch::Matchers::WithinAbs(2.0, kEpsilon));

    const SVGElement* rect = group->childAtIndex(0);
    REQUIRE(rect != nullptr);
    // Inline style overrides the inherited presentation attribute.
    REQUIRE_THAT(rect->style().fill.color.green, Catch::Matchers::WithinAbs(1.0, 0.001));
    REQUIRE_THAT(rect->style().fill_opacity, Catch::Matchers::WithinAbs(0.5, kEpsilon));
    // Non-overridden properties are inherited from the group.
    REQUIRE_THAT(rect->style().stroke_width, Catch::Matchers::WithinAbs(2.0, kEpsilon));
    REQUIRE(rect->style().stroke.kind == SVGPaintKind::Color);
}

TEST_CASE("SVG parses gradients and resolves them by id", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <linearGradient id=\"grad\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"0\">"
        "      <stop offset=\"0%\" stop-color=\"black\"/>"
        "      <stop offset=\"100%\" stop-color=\"white\" stop-opacity=\"0.5\"/>"
        "    </linearGradient>"
        "  </defs>"
        "  <rect width=\"10\" height=\"10\" fill=\"url(#grad)\"/>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* gradient = svg.elementById("grad");
    REQUIRE(gradient != nullptr);
    REQUIRE(gradient->isGradientDef());
    REQUIRE(gradient->gradient().type == SVGGradientType::Linear);
    REQUIRE(gradient->gradient().stops.size() == 2);
    REQUIRE_THAT(gradient->gradient().stops[1].offset, Catch::Matchers::WithinAbs(1.0, kEpsilon));
    REQUIRE_THAT(
        gradient->gradient().stops[1].color.alpha,
        Catch::Matchers::WithinAbs(0.5, 0.001)
    );

    // The rect references the gradient.
    const SVGElement* rect = svg.root()->childAtIndex(1);
    REQUIRE(rect != nullptr);
    REQUIRE(rect->style().fill.kind == SVGPaintKind::GradientRef);
    REQUIRE(rect->style().fill.gradient_id == "grad");
}

TEST_CASE("SVG parses transform attributes on elements", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <g transform=\"translate(5, 5) rotate(90)\">"
        "    <rect width=\"10\" height=\"10\"/>"
        "  </g>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* group = svg.root()->childAtIndex(0);
    REQUIRE(group != nullptr);
    const Vec2d moved = group->transform().transform({0.0, 0.0});
    requirePoint(moved, {5.0, 5.0});
}

TEST_CASE("SVG default stroke is none and inherits as none", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <g>"
        "    <rect width=\"10\" height=\"10\"/>"
        "    <circle cx=\"5\" cy=\"5\" r=\"4\" stroke=\"red\"/>"
        "  </g>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* rect = svg.root()->childAtIndex(0)->childAtIndex(0);
    REQUIRE(rect != nullptr);
    // SVG spec default: fill black, stroke none.
    REQUIRE(rect->style().fill.kind == SVGPaintKind::Color);
    REQUIRE(rect->style().stroke.kind == SVGPaintKind::None);

    const SVGElement* circle = svg.root()->childAtIndex(0)->childAtIndex(1);
    REQUIRE(circle != nullptr);
    REQUIRE(circle->style().stroke.kind == SVGPaintKind::Color);
    REQUIRE_THAT(circle->style().stroke.color.red, Catch::Matchers::WithinAbs(1.0, 0.001));
}

TEST_CASE("SVG resolves gradient xlink:href chains", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <linearGradient id=\"base\">"
        "      <stop offset=\"0\" stop-color=\"black\"/>"
        "      <stop offset=\"1\" stop-color=\"white\"/>"
        "    </linearGradient>"
        "    <linearGradient id=\"chained\" xlink:href=\"#base\" "
        "        x1=\"0\" y1=\"0\" x2=\"1\" y2=\"0\" "
        "        gradientUnits=\"userSpaceOnUse\" "
        "        gradientTransform=\"translate(10, 0)\"/>"
        "  </defs>"
        "  <rect width=\"10\" height=\"10\" fill=\"url(#chained)\"/>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* chained = svg.elementById("chained");
    REQUIRE(chained != nullptr);
    // Stops are inherited from the referenced gradient.
    REQUIRE(chained->gradient().stops.size() == 2);
    // Own attributes win; unset ones would be inherited.
    REQUIRE(chained->gradient().units == SVGGradientUnits::UserSpaceOnUse);
    REQUIRE_THAT(chained->gradient().x2, Catch::Matchers::WithinAbs(1.0, kEpsilon));
    // gradientTransform is parsed.
    requirePoint(
        chained->gradient().transform.transform({0.0, 0.0}),
        {10.0, 0.0}
    );
}

TEST_CASE("SVG gradient href inherits gradientTransform when unset", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <linearGradient id=\"base\" gradientTransform=\"translate(5, 7)\"/>"
        "    <linearGradient id=\"child\" xlink:href=\"#base\"/>"
        "  </defs>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* child = svg.elementById("child");
    REQUIRE(child != nullptr);
    requirePoint(
        child->gradient().transform.transform({0.0, 0.0}),
        {5.0, 7.0}
    );
}

TEST_CASE("SVG href between gradient types keeps the referencing geometry", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <linearGradient id=\"lin\">"
        "      <stop offset=\"0\" stop-color=\"white\"/>"
        "      <stop offset=\"1\" stop-color=\"black\"/>"
        "    </linearGradient>"
        "    <radialGradient id=\"rad\" xlink:href=\"#lin\" cx=\"30\" cy=\"40\" r=\"10\"/>"
        "  </defs>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* rad = svg.elementById("rad");
    REQUIRE(rad != nullptr);
    // Stops inherit across the type boundary, but the radial keeps its own
    // circle geometry and focal point.
    REQUIRE(rad->gradient().stops.size() == 2);
    REQUIRE_THAT(rad->gradient().cx, Catch::Matchers::WithinAbs(30.0, kEpsilon));
    REQUIRE_THAT(rad->gradient().fx, Catch::Matchers::WithinAbs(30.0, kEpsilon));
    REQUIRE_THAT(rad->gradient().fy, Catch::Matchers::WithinAbs(40.0, kEpsilon));
}

TEST_CASE("SVG radial gradient focal point defaults to center", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <radialGradient id=\"plain\" cx=\"30\" cy=\"40\" r=\"10\"/>"
        "    <radialGradient id=\"pct\" gradientUnits=\"userSpaceOnUse\" cx=\"50%\" cy=\"25%\"/>"
        "  </defs>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* plain = svg.elementById("plain");
    REQUIRE(plain != nullptr);
    REQUIRE_THAT(plain->gradient().fx, Catch::Matchers::WithinAbs(30.0, kEpsilon));
    REQUIRE_THAT(plain->gradient().fy, Catch::Matchers::WithinAbs(40.0, kEpsilon));

    // A percentage center makes the defaulted focal point a percentage too.
    const SVGElement* pct = svg.elementById("pct");
    REQUIRE(pct != nullptr);
    REQUIRE_THAT(pct->gradient().fx, Catch::Matchers::WithinAbs(0.5, kEpsilon));
    REQUIRE((pct->gradient().set_mask & SVGGradient::kPctFX) != 0);
    REQUIRE((pct->gradient().set_mask & SVGGradient::kPctFY) != 0);
}

TEST_CASE("SVG gradient stops are clamped to monotonic offsets", "[SVG][Document]") {
    SVGGradient gradient;
    gradient.stops = {
        {0.8, Color(1.0f, 0.0f, 0.0f, 1.0f)},
        {0.5, Color(0.0f, 0.0f, 1.0f, 1.0f)},
        {1.5, Color(0.0f, 1.0f, 0.0f, 1.0f)},
    };
    Gradient render_gradient;
    gradient.buildGradient(render_gradient);
    REQUIRE(render_gradient.stopCount() == 3);
    double previous = 0.0;
    for (int32_t i = 0; i < render_gradient.stopCount(); ++i) {
        const float pos = render_gradient.stopPtrAtIndex(i)->pos();
        REQUIRE(pos >= previous - 1e-6f);
        REQUIRE(pos <= 1.0f);
        previous = pos;
    }
    // The 0.5 offset was clamped up to the previous 0.8; 1.5 clamped to 1.
    REQUIRE_THAT(render_gradient.stopPtrAtIndex(0)->pos(), Catch::Matchers::WithinAbs(0.8f, 1e-6f));
    REQUIRE_THAT(render_gradient.stopPtrAtIndex(2)->pos(), Catch::Matchers::WithinAbs(1.0f, 1e-6f));
}

TEST_CASE("SVG parses currentColor as black and inherits root paint attributes", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"24\" height=\"24\" viewBox=\"0 0 24 24\" fill=\"none\" "
        "stroke=\"currentColor\" stroke-width=\"2\">"
        "  <path d=\"M4 12h16\"/>"
        "  <circle cx=\"16\" cy=\"4\" r=\"1\" fill=\"currentColor\"/>"
        "</svg>"
    ) == SVGError::None);

    // The root <svg> presentation attributes are inherited by children.
    const SVGElement* root = svg.root();
    REQUIRE(root != nullptr);
    REQUIRE(root->style().fill.kind == SVGPaintKind::None);
    REQUIRE(root->style().stroke.kind == SVGPaintKind::Color);

    const SVGElement* path = root->childAtIndex(0);
    REQUIRE(path != nullptr);
    // currentColor resolves to the initial 'color' value, black.
    REQUIRE(path->style().stroke.color.red == 0.0f);
    REQUIRE(path->style().stroke.color.green == 0.0f);
    REQUIRE(path->style().stroke.color.blue == 0.0f);
    REQUIRE_THAT(path->style().stroke_width, Catch::Matchers::WithinAbs(2.0, kEpsilon));

    const SVGElement* circle = root->childAtIndex(1);
    REQUIRE(circle != nullptr);
    REQUIRE(circle->style().fill.kind == SVGPaintKind::Color);
    REQUIRE(circle->style().fill.color.red == 0.0f);
}

TEST_CASE("SVG parses visibility, display and stroke-dasharray", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <rect width=\"10\" height=\"10\" style=\"visibility:hidden\"/>"
        "  <rect width=\"10\" height=\"10\" display=\"none\"/>"
        "  <line x1=\"0\" y1=\"0\" x2=\"10\" y2=\"0\" stroke=\"black\" "
        "        stroke-dasharray=\"4 2\"/>"
        "</svg>"
    ) == SVGError::None);

    REQUIRE(!svg.root()->childAtIndex(0)->isVisible());
    REQUIRE(!svg.root()->childAtIndex(1)->isVisible());

    const SVGElement* line = svg.root()->childAtIndex(2);
    REQUIRE(line->isVisible());
    REQUIRE(line->style().stroke_dash_array.size() == 2);
    REQUIRE_THAT(line->style().stroke_dash_array[0], Catch::Matchers::WithinAbs(4.0, kEpsilon));
    REQUIRE_THAT(line->style().stroke_dash_array[1], Catch::Matchers::WithinAbs(2.0, kEpsilon));
}

TEST_CASE("SVG parses feGaussianBlur filter references", "[SVG][Document]") {
    SVG svg;
    REQUIRE(svg.loadString(
        "<svg width=\"100\" height=\"100\">"
        "  <defs>"
        "    <filter id=\"blur\"><feGaussianBlur stdDeviation=\"2.5\"/></filter>"
        "  </defs>"
        "  <rect width=\"10\" height=\"10\" style=\"filter:url(#blur)\"/>"
        "</svg>"
    ) == SVGError::None);

    const SVGElement* filter = svg.elementById("blur");
    REQUIRE(filter != nullptr);
    REQUIRE(filter->type() == SVGElementType::Filter);
    REQUIRE_THAT(filter->blurStdDeviation(), Catch::Matchers::WithinAbs(2.5, kEpsilon));

    const SVGElement* rect = svg.root()->childAtIndex(1);
    REQUIRE(rect->filterId() == "blur");
}

TEST_CASE("SVG reports errors for invalid input", "[SVG][Document]") {
    SVG svg;

    REQUIRE(svg.loadString("<html></html>") == SVGError::MissingSvgRoot);
    REQUIRE(!svg.isValid());
    REQUIRE(!svg.errorMessage().empty());

    REQUIRE(svg.loadString("<svg><unclosed>") == SVGError::XMLParseError);

    REQUIRE(svg.loadFile("/nonexistent/path/image.svg") == SVGError::FileNotFound);
}

TEST_CASE("SVG loads a document from a file", "[SVG][Document]") {
    const auto temp_path = std::filesystem::temp_directory_path() / "grain_svg_test.svg";

    {
        std::ofstream out(temp_path);
        REQUIRE(out.good());
        out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"64\" height=\"48\" "
               "viewBox=\"0 0 64 48\">"
               "<circle id=\"dot\" cx=\"32\" cy=\"24\" r=\"20\" fill=\"#ff0000\"/>"
               "</svg>";
    }

    SVG svg;
    REQUIRE(svg.loadFile(temp_path) == SVGError::None);
    REQUIRE(svg.isValid());
    REQUIRE_THAT(svg.width(), Catch::Matchers::WithinAbs(64.0, kEpsilon));
    REQUIRE_THAT(svg.height(), Catch::Matchers::WithinAbs(48.0, kEpsilon));

    const SVGElement* dot = svg.elementById("dot");
    REQUIRE(dot != nullptr);
    REQUIRE(dot->type() == SVGElementType::Circle);
    REQUIRE(dot->path().hasPaths());

    std::filesystem::remove(temp_path);
}
