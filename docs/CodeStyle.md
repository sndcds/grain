# Grain C++ Code Style

## 1. General Formatting

- Use modern C++ (C++23).
- Use four spaces for indentation.
- Do not use tabs.
- Opening braces are placed on the same line as declarations.
- Use blank lines to separate logical sections.
- Keep lines reasonably short.
- Break long parameter lists and expressions across multiple lines.
- Use descriptive names.
- Avoid unnecessary abbreviations.

## 2. Naming Conventions

| Element | Convention | Example |
|---|---|---|
| Namespace | PascalCase | `Grain::Synth` |
| Class / struct | PascalCase | `WaveOscillator` |
| Enum type | PascalCase | `SignalType` |
| Enum value | PascalCase | `Audio` |
| Function | camelCase | `generateWave()` |
| Variable | snake_case | `sample_count` |
| Class member | snake_case with trailing underscore | `sample_rate_` |
| Constant | camelCase with `k` prefix | `kPi` |
| Template parameter | PascalCase | `SampleType` |
| Macro | UPPER_SNAKE_CASE | `GRAIN_ASSERT` |

## 3. Namespaces

Use namespaces to organize functionality.

```cpp
namespace Grain::Synth {

class WaveOscillator {
};

} // namespace Grain::Synth
```

## 4. Class and Struct Declarations

Use PascalCase for types and trailing underscores for member variables.

```cpp
class WaveOscillator {
public:
    explicit WaveOscillator(double sample_rate);

    auto reset() -> void;

    [[nodiscard]] auto frequency() const -> double;

private:
    double sample_rate_ = 48000.0;
    double frequency_ = 440.0;
};
```

## 5. Functions and Return Types

Use trailing return types.

```cpp
[[nodiscard]] constexpr auto lerp(
    double a,
    double b,
    double t
) -> double {
    return a + t * (b - a);
}
```

For short declarations, keep the function on one line where practical.

```cpp
auto reset() -> void;
```

Use `[[nodiscard]]` for functions whose return values should not be ignored.

## 6. Parameters and Line Breaks

When a function declaration or definition wraps, place every parameter on its own line and place the closing parenthesis on its own line. Do not pack several parameters onto one line or align them beneath the first parameter. Short declarations that fit within the column limit remain on one line.

This applies to pure virtual declarations as well; keep `= 0` after the closing parenthesis:

```cpp
virtual void fillGradient(
    Gradient* gradient,
    const Vec2d& start_pos,
    const Vec2d& end_pos,
    bool draw_before,
    bool draw_after
) = 0;
```

The same rule applies to definitions:

```cpp
void ContentPage::addCommonStateControls(
    View& parent,
    const DemoStyles& styles,
    Component& target
) {
    addCommonStateControls(parent, styles, std::vector<Component*>{&target});
}
```

## 7. Variables and Types

Use explicit types when they improve readability and make interfaces clear.

```cpp
const double range = max - min;
const float amplitude = 0.3f;

const int32_t sample_count = 512;
```

When an assignment wraps, break immediately after `=` and indent each continuation line by one level. Keep binary operators at the end of the preceding line; do not align operands beneath the first operand.

```cpp
const double width =
    layout_result_.intrinsic_size.width +
    Detail::layoutNonNegativeFinite(element.padding.left) +
    Detail::layoutNonNegativeFinite(element.padding.right);
```

Use `auto` when the type is obvious or when it is particularly useful for complex types.

For public function declarations, prefer explicit return types through trailing-return syntax.

## 8. Constants

Use `inline constexpr` for header-defined constants.

```cpp
inline constexpr double kPi = std::numbers::pi;
inline constexpr double kTau = std::numbers::pi * 2.0;
inline constexpr double kEpsilon = std::numeric_limits<double>::epsilon();
```

Use the `k` prefix and camelCase for constant names.

## 9. Control Flow

Always use braces for multi-line control structures.

```cpp
if (sample_count < 2) {
    return false;
}

for (int32_t i = 0; i < sample_count; i++) {
    samples[i] = 0.0f;
}
```

For short conditional expressions, a ternary operator is acceptable.

```cpp
return divisor != 0.0
    ? dividend / divisor
    : 0.0;
```

## 10. Includes

Use `#pragma once` for header guards.

Group includes in the following order:

1. Standard library.
2. External libraries.
3. Grain headers.

Sort includes alphabetically within each group.

```cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include <grain/Math/Math.hpp>
```

## 11. Section Comments

Use separator comments to divide larger files into logical sections.

```cpp
//------------------------------------------------------------------------------
// Interpolation
//------------------------------------------------------------------------------

[[nodiscard]] constexpr auto lerp(
    double a,
    double b,
    double t
) -> double {
    return a + t * (b - a);
}
```

## 12. Comments

Comments should explain intent, non-obvious decisions and constraints.

Avoid comments that merely repeat what the code already says.

```cpp
// Keep the phase in the normalized interval [0, 1).
phase_ -= std::floor(phase_);
```

## 13. Error Handling

Prefer explicit return values and well-defined error types.

Avoid silently ignoring errors.

```cpp
enum class WaveGeneratorError {
    None,
    InvalidSampleCount,
    InvalidSampleRate
};

[[nodiscard]] auto generate(
    int32_t sample_count,
    double sample_rate
) -> WaveGeneratorError;
```

## 14. Modern C++

Prefer:

- `constexpr` where applicable.
- `noexcept` where the function genuinely cannot throw.
- `[[nodiscard]]` where appropriate.
- `std::span` for non-owning contiguous ranges.
- `std::unique_ptr` for exclusive ownership.
- `std::optional` for optional values.
- `std::variant` where a closed set of alternatives is appropriate.
- `enum class` instead of unscoped enums.
- RAII for resource management.

Avoid unnecessary raw owning pointers and manual memory management.

## 15. Formatting Configuration

Use clang-format with an LLVM-based configuration:

- Indentation width: 4.
- Column limit: 100.
- Braces on the same line.
- `AlignAfterOpenBracket: BlockIndent` for a separate closing parenthesis on wrapped declarations.
- `BinPackParameters: false` and `AllowAllParametersOfDeclarationOnNextLine: false` to enforce one parameter per line when a declaration wraps.
- `AlignOperands: false` and `BreakBeforeBinaryOperators: None` for indented continuations and trailing binary operators.
- Breaking immediately after `=` in a wrapped assignment is a manual rule. Clang-format 16 may move the first operand back onto the assignment line when it fits; use `// clang-format off` and `// clang-format on` around statements where the exact layout must be preserved.
- Preserve the project's established line-breaking style.

The `Grain::Math` implementation is the primary reference for formatting and naming conventions.