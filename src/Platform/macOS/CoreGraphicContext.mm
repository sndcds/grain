#include "CoreGraphicContext.hpp"
#include "CFObject.hpp"
#include "CoreTextLayout.hpp"
#include "grain/Geometry/Bezier.hpp"
#include "grain/Graphics/Gradient.hpp"
#include "grain/Image/Image.hpp"

#include <CoreText/CoreText.h>

#include <cmath>
#include <new>

namespace Grain {
namespace {

struct GradientEvaluationInfo {
    explicit GradientEvaluationInfo(const Gradient* source) : gradient(source) {
        gradient.setBlendMode(source->blendMode());
    }

    Gradient gradient;
};

void releaseGradientEvaluationInfo(void* info) {
    delete static_cast<GradientEvaluationInfo*>(info);
}

void evaluateGradient(void* info, const CGFloat* input, CGFloat* output) {
    if (output == nullptr) {
        return;
    }

    Color color = Color::transparent();
    auto* evaluation = static_cast<GradientEvaluationInfo*>(info);
    if (evaluation != nullptr && input != nullptr) {
        try {
            static_cast<void>(
                evaluation->gradient.lookupColor(static_cast<float>(input[0]), color)
            );
        } catch (...) {
            // C callbacks must not unwind through Core Graphics.
            color = Color::transparent();
        }
    }

    output[0] = static_cast<CGFloat>(color.red);
    output[1] = static_cast<CGFloat>(color.green);
    output[2] = static_cast<CGFloat>(color.blue);
    output[3] = static_cast<CGFloat>(color.alpha);
}

} // namespace

CoreGraphicContext::CoreGraphicContext(CGContextRef context)
    : context_(context ? CGContextRetain(context) : nullptr) {
    color_space_ = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
}

CoreGraphicContext::~CoreGraphicContext() {
    if (context_ != nullptr) {
        CGContextRelease(context_);
    }

    if (color_space_ != nullptr) {
        CGColorSpaceRelease(color_space_);
    }
}

void CoreGraphicContext::save() {
    if (context_ == nullptr) {
        return;
    }

    // Mirror Grain's state alongside the native state. The current path is
    // intentionally not part of this stack.
    state_stack_.push_back(state_);
    CGContextSaveGState(context_);
}

void CoreGraphicContext::restore() {
    if (context_ == nullptr) {
        return;
    }

    CGContextRestoreGState(context_);
    if (!state_stack_.empty()) {
        state_ = state_stack_.back();
        state_stack_.pop_back();
    }
}

//------------------------------------------------------------------------------
//  Clip
//------------------------------------------------------------------------------

void CoreGraphicContext::clip(const Rectd& clip_rect) {
    if (context_ == nullptr) {
        return;
    }

    CGContextClipToRect(context_,
                        CGRectMake(clip_rect.x, clip_rect.y, clip_rect.width, clip_rect.height));
}

void CoreGraphicContext::clipPath() {
    if (context_ == nullptr) {
        return;
    }

    CGContextClip(context_);
}

void CoreGraphicContext::clipPathEvenOdd() {
    if (context_ == nullptr) {
        return;
    }

    CGContextEOClip(context_);
}

//------------------------------------------------------------------------------
//  Blend
//------------------------------------------------------------------------------

void CoreGraphicContext::setBlendMode(ColorBlendMode mode) {
    static constexpr std::array<CGBlendMode, 28> cg_modes = {kCGBlendModeNormal,
                                                             kCGBlendModeMultiply,
                                                             kCGBlendModeScreen,
                                                             kCGBlendModeOverlay,
                                                             kCGBlendModeDarken,
                                                             kCGBlendModeLighten,
                                                             kCGBlendModeColorDodge,
                                                             kCGBlendModeColorBurn,
                                                             kCGBlendModeSoftLight,
                                                             kCGBlendModeHardLight,
                                                             kCGBlendModeDifference,
                                                             kCGBlendModeExclusion,
                                                             kCGBlendModeHue,
                                                             kCGBlendModeSaturation,
                                                             kCGBlendModeColor,
                                                             kCGBlendModeLuminosity,
                                                             kCGBlendModeClear,
                                                             kCGBlendModeCopy,
                                                             kCGBlendModeSourceIn,
                                                             kCGBlendModeSourceOut,
                                                             kCGBlendModeSourceAtop,
                                                             kCGBlendModeDestinationOver,
                                                             kCGBlendModeDestinationIn,
                                                             kCGBlendModeDestinationOut,
                                                             kCGBlendModeDestinationAtop,
                                                             kCGBlendModeXOR,
                                                             kCGBlendModePlusDarker,
                                                             kCGBlendModePlusLighter};

    if (context_ == nullptr) {
        return;
    }

    const auto index = static_cast<int32_t>(mode);

    if (index < 0 || index >= static_cast<int32_t>(cg_modes.size())) {
        return;
    }

    GraphicContext::setBlendMode(mode);
    CGContextSetBlendMode(context_, cg_modes[index]);
}

//--------------------------------------------------------------------------
//  Rendering configuration
//--------------------------------------------------------------------------

void CoreGraphicContext::setAllowsAntialiasing(bool flag) {
    if (context_ == nullptr) {
        return;
    }
    CGContextSetAllowsAntialiasing(context_, flag);
}

void CoreGraphicContext::setShouldSmoothFonts(bool flag) {
    if (context_ == nullptr) {
        return;
    }
    CGContextSetShouldSmoothFonts(context_, flag);
}

void CoreGraphicContext::setShouldSubpixelQuantizeFonts(bool flag) {
    if (context_ == nullptr) {
        return;
    }
    CGContextSetShouldSubpixelQuantizeFonts(context_, flag);
}

void CoreGraphicContext::setTextMatrix(double a, double b, double c, double d, double tx, double ty,
                                       bool flipped) {
    if (context_ == nullptr) {
        return;
    }

    if (!flipped) {
        d = -d;
    }
    CGContextSetTextMatrix(context_, CGAffineTransformMake(a, b, c, d, tx, ty));
}

//------------------------------------------------------------------------------
//  Fill
//------------------------------------------------------------------------------

void CoreGraphicContext::setFillColor(const Color& color) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::setFillColor(color);
    CGContextSetRGBFillColor(context_, color.red, color.green, color.blue, color.alpha);
}

//------------------------------------------------------------------------------
//  Stroke
//------------------------------------------------------------------------------

void CoreGraphicContext::setStrokeColor(const Color& color) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::setStrokeColor(color);
    CGContextSetRGBStrokeColor(context_, color.red, color.green, color.blue, color.alpha);
}

void CoreGraphicContext::setStrokeWidth(double width) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::setStrokeWidth(width);
    CGContextSetLineWidth(context_, width);
}

void CoreGraphicContext::setStrokeJoinStyle(StrokeJoinStyle style) {
    if (context_ == nullptr) {
        return;
    }

    CGLineJoin join;

    switch (style) {
    case StrokeJoinStyle::Miter:
        join = kCGLineJoinMiter;
        break;

    case StrokeJoinStyle::Round:
        join = kCGLineJoinRound;
        break;

    case StrokeJoinStyle::Bevel:
        join = kCGLineJoinBevel;
        break;

    default:
        return;
    }

    GraphicContext::setStrokeJoinStyle(style);
    CGContextSetLineJoin(context_, join);
}

void CoreGraphicContext::setStrokeCapStyle(StrokeCapStyle style) {
    if (context_ == nullptr) {
        return;
    }

    CGLineCap cap;

    switch (style) {
    case StrokeCapStyle::Butt:
        cap = kCGLineCapButt;
        break;

    case StrokeCapStyle::Round:
        cap = kCGLineCapRound;
        break;

    case StrokeCapStyle::Square:
        cap = kCGLineCapSquare;
        break;

    default:
        return;
    }

    GraphicContext::setStrokeCapStyle(style);
    CGContextSetLineCap(context_, cap);
}

void CoreGraphicContext::setStrokeDash(double phase, const double* lengths, size_t count) {
    if (context_ == nullptr) {
        return;
    }

    if (count > 0 && lengths == nullptr) {
        return;
    }

    CGContextSetLineDash(context_, phase, lengths, count);
}

void CoreGraphicContext::setStrokeMiterLimit(double limit) {
    if (context_ == nullptr || !std::isfinite(limit) || limit < 1.0) {
        return;
    }

    state_.miter_limit_ = limit;
    CGContextSetMiterLimit(context_, static_cast<CGFloat>(limit));
}

void CoreGraphicContext::setStrokeSolid() {
    if (context_ == nullptr) {
        return;
    }

    CGContextSetLineDash(context_, 0, nullptr, 0);
}

//------------------------------------------------------------------------------
//  Path
//------------------------------------------------------------------------------

void CoreGraphicContext::beginPath() {
    if (context_ == nullptr) {
        return;
    }

    CGContextBeginPath(context_);
}

void CoreGraphicContext::moveTo(const Vec2d& point) {
    if (context_ == nullptr) {
        return;
    }

    CGContextMoveToPoint(context_, point.x, point.y);
    last_point_ = point;
}

void CoreGraphicContext::lineTo(const Vec2d& point) {
    if (context_ == nullptr) {
        return;
    }

    CGContextAddLineToPoint(context_, point.x, point.y);
    last_point_ = point;
}

void CoreGraphicContext::curveTo(const Vec2d& control1, const Vec2d& control2, const Vec2d& point) {
    if (context_ == nullptr) {
        return;
    }

    CGContextAddCurveToPoint(context_, control1.x, control1.y, control2.x, control2.y, point.x,
                             point.y);
    last_point_ = point;
}

void CoreGraphicContext::closePath() {
    if (context_ == nullptr) {
        return;
    }

    CGContextClosePath(context_);
}

void CoreGraphicContext::addRectPath(const Rectd& rect) {
    if (context_ == nullptr) {
        return;
    }

    CGContextAddRect(context_, CGRectMake(rect.x, rect.y, rect.width, rect.height));
}

void CoreGraphicContext::addEllipsePath(const Rectd& rect) {
    if (context_ == nullptr) {
        return;
    }

    CGContextAddEllipseInRect(context_, CGRectMake(rect.x, rect.y, rect.width, rect.height));
}

void CoreGraphicContext::addCirclePath(const Vec2d& center, double radius) {
    if (context_ == nullptr) {
        return;
    }

    addEllipsePath(Rectd(center.x - radius, center.y - radius, radius * 2.0, radius * 2.0));
}

void CoreGraphicContext::addRingPath(const Vec2d& center, double outer_radius,
                                     double inner_radius) {
    if (context_ == nullptr || outer_radius <= 0.0 || inner_radius < 0.0 ||
        inner_radius >= outer_radius) {
        return;
    }

    addCirclePath(center, outer_radius);
    addCirclePath(center, inner_radius);
}

void CoreGraphicContext::fillRect(const Rectd& rect) {
    if (context_ == nullptr) {
        return;
    }

    CGContextFillRect(context_, CGRectMake(rect.x, rect.y, rect.width, rect.height));
}

void CoreGraphicContext::fillCircle(const Vec2d& center, double radius) {
    if (context_ == nullptr || radius <= 0.0) {
        return;
    }
    beginPath();
    addCirclePath(center, radius);
    fillPath();
}

void CoreGraphicContext::fillEllipse(const Rectd& rect) {
    if (context_ == nullptr || rect.width <= 0.0 || rect.height <= 0.0) {
        return;
    }

    beginPath();
    addEllipsePath(rect);
    fillPath();
}

void CoreGraphicContext::strokeRect(const Rectd& rect) {
    if (context_ == nullptr) {
        return;
    }

    CGContextStrokeRect(context_, CGRectMake(rect.x, rect.y, rect.width, rect.height));
}

void CoreGraphicContext::strokeCircle(const Vec2d& center, double radius) {
    if (context_ == nullptr || radius <= 0.0) {
        return;
    }

    beginPath();
    addCirclePath(center, radius);
    strokePath();
}

void CoreGraphicContext::strokeEllipse(const Rectd& rect) {
    if (context_ == nullptr || rect.width <= 0.0 || rect.height <= 0.0) {
        return;
    }

    beginPath();
    addEllipsePath(rect);
    strokePath();
}

void CoreGraphicContext::fillPath() {
    if (context_ != nullptr) {
        CGContextFillPath(context_);
    }
}

void CoreGraphicContext::fillPathEvenOdd() {
    if (context_ != nullptr) {
        CGContextEOFillPath(context_);
    }
}

void CoreGraphicContext::strokePath() {
    if (context_ != nullptr) {
        CGContextStrokePath(context_);
    }
}

void CoreGraphicContext::fillStrokedPath(
    float line_width,
    StrokeCapStyle cap_style,
    StrokeJoinStyle join_style,
    float miter_limit
) {
    if (context_ == nullptr) {
        return;
    }

    CFObject<CGPathRef> path(CGContextCopyPath(context_));
    if (!path) {
        CGContextBeginPath(context_);
        return;
    }

    // Copying a path does not consume it. Clear the native current path before
    // any early return so failed stroking cannot leak geometry into later draws.
    CGContextBeginPath(context_);

    if (!std::isfinite(line_width) || line_width <= 0.0F || !std::isfinite(miter_limit) ||
        miter_limit < 1.0F) {
        return;
    }

    CFObject<CGPathRef> stroked_path(CGPathCreateCopyByStrokingPath(
        path.get(), nullptr, static_cast<CGFloat>(line_width), toCGLineCap(cap_style),
        toCGLineJoin(join_style), static_cast<CGFloat>(miter_limit)
    ));
    if (!stroked_path) {
        return;
    }

    save();
    setFillColor(state_.stroke_color_);
    CGContextAddPath(context_, stroked_path.get());
    CGContextFillPath(context_);
    restore();
}

void CoreGraphicContext::fillGradient(Gradient* gradient, const Vec2d& start_pos,
                                      const Vec2d& end_pos, bool draw_before, bool draw_after) {
    if (context_ == nullptr || color_space_ == nullptr || gradient == nullptr
        || gradient->stopCount() < 2 || !std::isfinite(start_pos.x)
        || !std::isfinite(start_pos.y) || !std::isfinite(end_pos.x)
        || !std::isfinite(end_pos.y)
        || (start_pos.x == end_pos.x && start_pos.y == end_pos.y)) {
        return;
    }

    // Evaluate the portable model at shading positions instead of asking Core
    // Graphics to reinterpret raw stops with different endpoint, step, and
    // blending semantics. Discontinuous and subpixel features still depend on
    // native sampling. The function owns its model copy until Core Graphics
    // has finished with it, including any deferred drawing work.
    auto* info = new (std::nothrow) GradientEvaluationInfo(gradient);
    if (info == nullptr) {
        return;
    }

    CGFunctionCallbacks callbacks = {0, evaluateGradient, releaseGradientEvaluationInfo};
    const CGFloat domain[2] = {0.0, 1.0};
    const CGFloat range[8] = {0.0, 1.0, 0.0, 1.0, 0.0, 1.0, 0.0, 1.0};
    CGFunctionRef function = CGFunctionCreate(info, 1, domain, 4, range, &callbacks);
    if (function == nullptr) {
        releaseGradientEvaluationInfo(info);
        return;
    }

    CGShadingRef shading = CGShadingCreateAxial(
        color_space_,
        CGPointMake(start_pos.x, start_pos.y),
        CGPointMake(end_pos.x, end_pos.y),
        function,
        draw_before,
        draw_after
    );
    if (shading != nullptr) {
        CGContextDrawShading(context_, shading);
        CGShadingRelease(shading);
    }
    CGFunctionRelease(function);
}

void CoreGraphicContext::fillRadialGradient(Gradient* gradient, const Vec2d& start_center,
                                            double start_radius, const Vec2d& end_center,
                                            double end_radius, bool draw_before, bool draw_after) {
    if (context_ == nullptr || gradient == nullptr || gradient->stopCount() < 2 ||
        !std::isfinite(start_radius) || !std::isfinite(end_radius) || start_radius < 0.0 ||
        end_radius < 0.0) {
        return;
    }

    std::vector<CGFloat> locations;
    std::vector<CGFloat> components;

    locations.reserve(static_cast<size_t>(gradient->stopCount()) * 2);
    components.reserve(static_cast<size_t>(gradient->stopCount()) * 8);

    for (int32_t i = 0; i < gradient->stopCount(); ++i) {
        const GradientStop* stop = gradient->stopPtrAtIndex(i);

        if (stop == nullptr) {
            return;
        }

        const CGFloat pos = std::clamp(static_cast<CGFloat>(stop->pos()), 0.0, 1.0);

        const Color left = stop->leftColor();
        const Color right = stop->rightColor();

        auto appendColor = [&](const Color& color, CGFloat location) {
            locations.push_back(location);

            components.push_back(color.red);
            components.push_back(color.green);
            components.push_back(color.blue);
            components.push_back(color.alpha);
        };

        if (stop->isTwoColored()) {
            appendColor(left, pos);
            appendColor(right, pos);
        } else {
            appendColor(left, pos);
        }
    }

    if (locations.size() < 2) {
        return;
    }

    CGColorSpaceRef color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (color_space == nullptr) {
        return;
    }

    CGGradientRef cg_gradient = CGGradientCreateWithColorComponents(
        color_space, components.data(), locations.data(), locations.size());

    CGColorSpaceRelease(color_space);

    if (cg_gradient == nullptr) {
        return;
    }

    CGGradientDrawingOptions options = 0;

    if (draw_before) {
        options |= kCGGradientDrawsBeforeStartLocation;
    }

    if (draw_after) {
        options |= kCGGradientDrawsAfterEndLocation;
    }

    CGContextDrawRadialGradient(context_, cg_gradient, CGPointMake(start_center.x, start_center.y),
                                static_cast<CGFloat>(start_radius),
                                CGPointMake(end_center.x, end_center.y),
                                static_cast<CGFloat>(end_radius), options);

    CGGradientRelease(cg_gradient);
}

//------------------------------------------------------------------------------
//  Text
//------------------------------------------------------------------------------

CFObject<CTLineRef> CoreGraphicContext::createTextLine(const String& text, const Font* font) {
    if (font == nullptr) {
        return {};
    }

    CFStringRef keys[] = {kCTFontAttributeName, kCTForegroundColorFromContextAttributeName};

    CFTypeRef values[] = {font->nativeHandle(), kCFBooleanTrue};

    CFObject<CFDictionaryRef> attributes(
        CFDictionaryCreate(kCFAllocatorDefault, reinterpret_cast<const void**>(keys),
                           reinterpret_cast<const void**>(values), 2,
                           &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));

    if (!attributes) {
        return {};
    }

    CFObject<CFStringRef> string(
        CFStringCreateWithCString(kCFAllocatorDefault, text.utf8(), kCFStringEncodingUTF8));

    if (!string) {
        return {};
    }

    CFObject<CFAttributedStringRef> attributed_string(
        CFAttributedStringCreate(kCFAllocatorDefault, string.get(), attributes.get()));

    if (!attributed_string) {
        return {};
    }

    return CFObject<CTLineRef>(CTLineCreateWithAttributedString(attributed_string.get()));
}

void drawLineAtTopLeft(CGContextRef context, CTLineRef line, const Vec2d& position, double ascent,
                       const Color& color) {
    if (context == nullptr || line == nullptr) {
        return;
    }

    CGContextSaveGState(context);

    CGContextSetRGBFillColor(context, color.red, color.green, color.blue, color.alpha);

    // Convert the top-left position to a Core Text baseline.
    CGContextTranslateCTM(context, position.x, position.y + ascent);

    // Core Text glyph coordinates point upwards; NSView is flipped.
    CGContextScaleCTM(context, 1.0, -1.0);

    CGContextSetTextMatrix(context, CGAffineTransformIdentity);

    CGContextSetTextPosition(context, 0.0, 0.0);

    CTLineDraw(line, context);

    CGContextRestoreGState(context);
}

std::unique_ptr<TextLayout> CoreGraphicContext::createTextLayout(const String& text,
                                                                 const Font& font) {
    return std::make_unique<CoreTextLayout>(text, font);
}

void CoreGraphicContext::drawTextLayout(const TextLayout& layout, const Vec2d& position,
                                        const Color& color) {
    const auto* core_layout = dynamic_cast<const CoreTextLayout*>(&layout);

    if (core_layout == nullptr) {
        return;
    }

    drawLineAtTopLeft(context_, core_layout->nativeLine(), position, core_layout->ascent(), color);
}

void CoreGraphicContext::drawText(const String& text, const Vec2d& pos, const Font* font,
                                  const Color& color) {
    if (font == nullptr || !font->isValid()) {
        return;
    }

    CoreTextLayout layout(text, *font);

    drawLineAtTopLeft(context_, layout.nativeLine(), pos, layout.ascent(), color);
}

double CoreGraphicContext::drawTextInRect(const String& text, const Rectd& rect,
                                          Alignment alignment, const Font* font,
                                          const Color& color) {
    if (context_ == nullptr || font == nullptr) {
        return 0.0;
    }

    save();

    setTextMatrix(1.0, 0.0, 0.0, -1.0, 0.0, 0.0);

    CFObject<CTLineRef> line = createTextLine(text, font);
    if (!line) {
        restore();
        return 0.0;
    }

    CGFloat ascent = 0.0;
    CGFloat descent = 0.0;
    CGFloat leading = 0.0;

    const double textWidth = CTLineGetTypographicBounds(line.get(), &ascent, &descent, &leading);

    double textX;
    double textY;

    // Horizontal alignment
    switch (alignment) {
    case Alignment::Center:
    case Alignment::Top:
    case Alignment::Bottom:
        textX = rect.x + rect.width / 2.0 - textWidth / 2.0;
        break;

    case Alignment::Right:
    case Alignment::TopRight:
    case Alignment::BottomRight:
        textX = rect.x + rect.width - textWidth;
        break;

    default:
        textX = rect.x;
        break;
    }

    // Vertical alignment
    switch (alignment) {
    case Alignment::Center:
    case Alignment::Left:
    case Alignment::Right:
        textY = rect.y + rect.height / 2.0 + (ascent - descent) / 2.0;
        break;

    case Alignment::BottomLeft:
    case Alignment::Bottom:
    case Alignment::BottomRight:
        textY = rect.y + descent;
        break;

    default:
        textY = rect.y + rect.height - ascent;
        break;
    }

    CGContextSetTextPosition(context_, textX, textY);

    setFillColor(color);

    CTLineDraw(line.get(), context_);

    const CGRect lineBounds = CTLineGetImageBounds(line.get(), context_);

    restore();

    return lineBounds.size.width;
}

void CoreGraphicContext::drawTextLayoutRange(const TextLayout& layout, const Vec2d& position,
                                             int32_t start, int32_t end, const Color& color) {
    if (context_ == nullptr || start >= end) {
        return;
    }

    const auto* text_layout = dynamic_cast<const CoreTextLayout*>(&layout);
    if (text_layout == nullptr) {
        return;
    }

    const CTLineRef line = text_layout->nativeLine();
    if (line == nullptr) {
        return;
    }

    // Clamp grapheme-boundary indices to the valid range in offsetForIndex().
    start = std::max<int32_t>(0, start);
    end = std::max(start, end);

    const double start_x = text_layout->offsetForIndex(start);
    const double end_x = text_layout->offsetForIndex(end);
    if (start_x == end_x) {
        return;
    }

    const double ascent = text_layout->ascent();

    CGContextSaveGState(context_);

    // Restrict drawing to the selected horizontal range.
    const CGRect clip_rect =
        CGRectMake(position.x + std::min(start_x, end_x), position.y, std::abs(end_x - start_x),
                   text_layout->ascent() + text_layout->descent());

    CGContextClipToRect(context_, clip_rect);

    CGContextSetRGBFillColor(context_, color.red, color.green, color.blue, color.alpha);

    // Match the coordinate transformation used by drawTextLayout().
    CGContextTranslateCTM(context_, position.x, position.y + ascent);

    CGContextScaleCTM(context_, 1.0, -1.0);

    CGContextSetTextMatrix(context_, CGAffineTransformIdentity);
    CGContextSetTextPosition(context_, 0.0, 0.0);

    CTLineDraw(line, context_);

    CGContextRestoreGState(context_);
}

//------------------------------------------------------------------------------
//  Image
//------------------------------------------------------------------------------

void CoreGraphicContext::drawImage(const Image& image, const Rectd& rect, float alpha) {
    if (context_ == nullptr || !image.isUsable() || rect.width <= 0.0 || rect.height <= 0.0 ||
        !std::isfinite(alpha)) {
        return;
    }

    CGImageRef cg_image = image.macos_cgImageRef();

    if (cg_image == nullptr) {
        return;
    }

    CGContextSaveGState(context_);

    CGContextSetAlpha(context_, std::clamp(static_cast<CGFloat>(alpha), 0.0, 1.0));

    CGContextSetInterpolationQuality(context_, kCGInterpolationMedium);

    CGContextTranslateCTM(context_, 0.0, rect.y * 2.0 + rect.height);

    CGContextScaleCTM(context_, 1.0, -1.0);

    CGContextDrawImage(context_, CGRectMake(rect.x, rect.y, rect.width, rect.height), cg_image);

    CGContextRestoreGState(context_);
}

//------------------------------------------------------------------------------
//  Transformation
//------------------------------------------------------------------------------

void CoreGraphicContext::translate(double x, double y) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::translate(x, y);
    CGContextTranslateCTM(context_, x, y);
}

void CoreGraphicContext::scale(double x, double y) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::scale(x, y);
    CGContextScaleCTM(context_, x, y);
}

void CoreGraphicContext::rotate(double radians) {
    if (context_ == nullptr) {
        return;
    }

    GraphicContext::rotate(radians);
    CGContextRotateCTM(context_, radians);
}

void CoreGraphicContext::rotateDegrees(double degrees) {
    if (context_ == nullptr) {
        return;
    }

    const double radians = degrees * std::numbers::pi / 180.0;

    GraphicContext::rotateDegrees(degrees);
    CGContextRotateCTM(context_, radians);
}

//------------------------------------------------------------------------------
//  Helper
//------------------------------------------------------------------------------

void CoreGraphicContext::setTextMatrix(double a, double b, double c, double d, double tx,
                                       double ty) {
    // d = -d;
    CGContextSetTextMatrix(context_, CGAffineTransformMake(a, b, c, d, tx, ty));
}

CGColorRef CoreGraphicContext::createCGColor(const Color& color) const {
    if (color_space_ == nullptr) {
        return nullptr;
    }

    const CGFloat components[] = {color.red, color.green, color.blue, color.alpha};

    return CGColorCreate(color_space_, components);
}

auto GraphicContext::createGraphicContext(Image& image) -> std::unique_ptr<GraphicContext> {

    if (!image.isUsable() || image.componentsPerPixel() != 4 || image.width() <= 0 ||
        image.height() <= 0) {
        return nullptr;
    }

    const auto width = static_cast<std::size_t>(image.width());

    const auto height = static_cast<std::size_t>(image.height());

    std::size_t bits_per_component = 0;
    std::size_t bytes_per_pixel = 0;
    CGBitmapInfo bitmap_info = 0;

    switch (image.pixelType()) {

    case Image::PixelType::UInt8:
        bits_per_component = 8;
        bytes_per_pixel = 4;
        bitmap_info = kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big;
        break;

    case Image::PixelType::Float32:
        bits_per_component = 32;
        bytes_per_pixel = 4 * sizeof(float);
        bitmap_info =
            kCGImageAlphaPremultipliedLast | kCGBitmapFloatComponents | kCGBitmapByteOrder32Little;
        break;

    default:
        return nullptr;
    }

    if (width > std::numeric_limits<std::size_t>::max() / bytes_per_pixel) {
        return nullptr;
    }

    const auto minimum_bytes_per_row = width * bytes_per_pixel;

    const auto bytes_per_row = image.bytesPerRow();

    if (bytes_per_row < minimum_bytes_per_row) {
        return nullptr;
    }

    auto color_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);

    if (color_space == nullptr) {
        return nullptr;
    }

    auto context = CGBitmapContextCreate(image.mutPixelData(), width, height, bits_per_component,
                                         bytes_per_row, color_space, bitmap_info);

    CGColorSpaceRelease(color_space);

    if (context == nullptr) {
        return nullptr;
    }

    CGContextTranslateCTM(context, 0.0, static_cast<CGFloat>(height));

    CGContextScaleCTM(context, 1.0, -1.0);

    auto* result = new (std::nothrow) CoreGraphicContext(context);

    CGContextRelease(context);

    if (result == nullptr) {
        return nullptr;
    }

    return std::unique_ptr<GraphicContext>(result);
}

} // namespace Grain