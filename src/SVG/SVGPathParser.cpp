#include <grain/SVG/SVGPathParser.hpp>

#include <grain/Math/Vec2.hpp>

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string_view>

namespace Grain {

namespace {

inline constexpr double kPi = 3.14159265358979323846;

// Sequential reader for SVG path data. Numbers may be separated by commas,
// whitespace, or nothing at all ("10-20" is two numbers).
class PathDataReader {
public:
    explicit PathDataReader(std::string_view data)
        : data_(data) {
    }

    [[nodiscard]] auto atEnd() -> bool {
        skipSeparators();
        return pos_ >= data_.size();
    }

    // Returns true when the next token is a command letter.
    [[nodiscard]] auto peekCommand(char& out_command) -> bool {
        skipSeparators();
        if (pos_ >= data_.size()) {
            return false;
        }
        const char c = data_[pos_];
        if (!std::isalpha(static_cast<unsigned char>(c))) {
            return false;
        }
        out_command = c;
        return true;
    }

    auto readCommand(char& out_command) -> bool {
        if (!peekCommand(out_command)) {
            return false;
        }
        ++pos_;
        return true;
    }

    auto readNumber(double& out_value) -> bool {
        skipSeparators();
        if (pos_ >= data_.size()) {
            return false;
        }
        const char* begin = data_.data() + pos_;
        char* end = nullptr;
        const double value = std::strtod(begin, &end);
        if (end == begin) {
            return false;
        }
        out_value = value;
        pos_ += static_cast<std::size_t>(end - begin);
        return true;
    }

    // Arc flags are single digits and may be concatenated with the following
    // number ("a1 1 0 011 0"), so they are read as single characters.
    auto readFlag(bool& out_flag) -> bool {
        skipSeparators();
        if (pos_ >= data_.size()) {
            return false;
        }
        const char c = data_[pos_];
        if (c != '0' && c != '1') {
            return false;
        }
        out_flag = (c == '1');
        ++pos_;
        return true;
    }

private:
    auto skipSeparators() -> void {
        while (pos_ < data_.size()) {
            const char c = data_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    std::string_view data_;
    std::size_t pos_ = 0;
};

} // namespace


auto SVGPathParser::parse(std::string_view data, GraphicCompoundPath& out) -> bool {
    PathDataReader reader(data);
    out.clear();

    char command = 0;
    bool has_command = false;

    Vec2d current{0.0, 0.0};       // Current pen position.
    Vec2d subpath_start{0.0, 0.0}; // Start of the current subpath (for Z).
    Vec2d prev_cubic_ctrl{0.0, 0.0};
    Vec2d prev_quad_ctrl{0.0, 0.0};
    bool have_prev_cubic = false;
    bool have_prev_quad = false;

    GraphicPath* path = nullptr;

    const auto ensurePath = [&]() -> GraphicPath* {
        if (path == nullptr || path->isClosed()) {
            out.addEmptyPath();
            path = out.lastPathPtr();
        }
        return path;
    };

    const auto resetCurveReflection = [&]() {
        have_prev_cubic = false;
        have_prev_quad = false;
    };

    bool ok = true;

    while (!reader.atEnd()) {
        char next_command = 0;
        if (reader.peekCommand(next_command)) {
            reader.readCommand(command);
            has_command = true;
        } else if (!has_command) {
            break;
        }
        // Otherwise: implicit repetition of the previous command.

        const bool relative = std::islower(static_cast<unsigned char>(command)) != 0;
        const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(command)));

        switch (upper) {
            case 'M': {
                double x = 0.0;
                double y = 0.0;
                if (!reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d point{x, y};
                if (relative) {
                    point = current + point;
                }
                out.addEmptyPath();
                path = out.lastPathPtr();
                path->addPoint(point);
                current = point;
                subpath_start = point;
                resetCurveReflection();
                // Subsequent coordinate pairs are implicit lineto commands.
                command = relative ? 'l' : 'L';
                break;
            }

            case 'L': {
                double x = 0.0;
                double y = 0.0;
                if (!reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d point{x, y};
                if (relative) {
                    point = current + point;
                }
                ensurePath()->addPoint(point);
                current = point;
                resetCurveReflection();
                break;
            }

            case 'H': {
                double x = 0.0;
                if (!reader.readNumber(x)) {
                    ok = false;
                    break;
                }
                const double px = relative ? current.x + x : x;
                ensurePath()->addPoint({px, current.y});
                current.x = px;
                resetCurveReflection();
                break;
            }

            case 'V': {
                double y = 0.0;
                if (!reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                const double py = relative ? current.y + y : y;
                ensurePath()->addPoint({current.x, py});
                current.y = py;
                resetCurveReflection();
                break;
            }

            case 'C': {
                double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0, x = 0.0, y = 0.0;
                if (!reader.readNumber(x1) || !reader.readNumber(y1) ||
                    !reader.readNumber(x2) || !reader.readNumber(y2) ||
                    !reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d control1{x1, y1};
                Vec2d control2{x2, y2};
                Vec2d end{x, y};
                if (relative) {
                    control1 = current + control1;
                    control2 = current + control2;
                    end = current + end;
                }
                ensurePath()->addBezier(control1, control2, end);
                prev_cubic_ctrl = control2;
                have_prev_cubic = true;
                have_prev_quad = false;
                current = end;
                break;
            }

            case 'S': {
                double x2 = 0.0, y2 = 0.0, x = 0.0, y = 0.0;
                if (!reader.readNumber(x2) || !reader.readNumber(y2) ||
                    !reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d control2{x2, y2};
                Vec2d end{x, y};
                if (relative) {
                    control2 = current + control2;
                    end = current + end;
                }
                const Vec2d control1 =
                    have_prev_cubic ? current + (current - prev_cubic_ctrl) : current;
                ensurePath()->addBezier(control1, control2, end);
                prev_cubic_ctrl = control2;
                have_prev_cubic = true;
                have_prev_quad = false;
                current = end;
                break;
            }

            case 'Q': {
                double x1 = 0.0, y1 = 0.0, x = 0.0, y = 0.0;
                if (!reader.readNumber(x1) || !reader.readNumber(y1) ||
                    !reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d control{x1, y1};
                Vec2d end{x, y};
                if (relative) {
                    control = current + control;
                    end = current + end;
                }
                ensurePath()->addQuadraticBezier(control, end);
                prev_quad_ctrl = control;
                have_prev_quad = true;
                have_prev_cubic = false;
                current = end;
                break;
            }

            case 'T': {
                double x = 0.0;
                double y = 0.0;
                if (!reader.readNumber(x) || !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d end{x, y};
                if (relative) {
                    end = current + end;
                }
                const Vec2d control =
                    have_prev_quad ? current + (current - prev_quad_ctrl) : current;
                ensurePath()->addQuadraticBezier(control, end);
                prev_quad_ctrl = control;
                have_prev_quad = true;
                have_prev_cubic = false;
                current = end;
                break;
            }

            case 'A': {
                double rx = 0.0, ry = 0.0, rotation = 0.0, x = 0.0, y = 0.0;
                bool large_arc = false;
                bool sweep = false;
                if (!reader.readNumber(rx) || !reader.readNumber(ry) ||
                    !reader.readNumber(rotation) || !reader.readFlag(large_arc) ||
                    !reader.readFlag(sweep) || !reader.readNumber(x) ||
                    !reader.readNumber(y)) {
                    ok = false;
                    break;
                }
                Vec2d end{x, y};
                if (relative) {
                    end = current + end;
                }
                if (rx == 0.0 || ry == 0.0) {
                    // A zero radius degenerates to a straight line.
                    ensurePath()->addPoint(end);
                } else {
                    ensurePath()->addArcAsBezier(
                        {std::abs(rx), std::abs(ry)},
                        rotation,  // arcToBezierPosArray expects degrees
                        large_arc,
                        sweep,
                        end
                    );
                }
                current = end;
                resetCurveReflection();
                break;
            }

            case 'Z': {
                if (path != nullptr) {
                    path->setClosed(true);
                }
                current = subpath_start;
                resetCurveReflection();
                // Z takes no parameters; only a new command letter may follow.
                has_command = false;
                command = 0;
                break;
            }

            default:
                ok = false;
                break;
        }

        if (!ok) {
            break;
        }
    }

    return ok;
}

} // namespace Grain
