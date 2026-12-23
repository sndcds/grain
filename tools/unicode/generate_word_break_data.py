#!/usr/bin/env python3

import re
import sys
from collections import defaultdict
from pathlib import Path

PROPERTIES = {
    "CR": "CR",
    "LF": "LF",
    "Newline": "Newline",
    "Extend": "Extend",
    "Format": "Format",
    "ZWJ": "ZWJ",
    "Regional_Indicator": "RegionalIndicator",
    "ALetter": "ALetter",
    "Hebrew_Letter": "HebrewLetter",
    "Numeric": "Numeric",
    "Katakana": "Katakana",
    "ExtendNumLet": "ExtendNumLet",
    "MidLetter": "MidLetter",
    "MidNum": "MidNum",
    "MidNumLet": "MidNumLet",
    "Single_Quote": "SingleQuote",
    "Double_Quote": "DoubleQuote",
    "WSegSpace": "WSegSpace",
}

def main():
    if len(sys.argv) != 3:
        print(
            "Usage: generate_word_break_data.py "
            "WordBreakProperty.txt output.hpp"
        )
        return 1

    source = Path(sys.argv[1])
    output = Path(sys.argv[2])

    if "17.0.0" not in source.read_text(encoding="utf-8")[:200]:
        raise RuntimeError("Expected Unicode 17.0.0 WordBreakProperty.txt")

    ranges = defaultdict(list)

    pattern = re.compile(
        r"^\s*([0-9A-F]+)(?:\.\.([0-9A-F]+))?\s*;\s*(\w+)"
    )

    for line in source.read_text(encoding="utf-8").splitlines():
        match = pattern.match(line)
        if not match:
            continue

        first = int(match.group(1), 16)
        last = int(match.group(2) or match.group(1), 16)
        prop = match.group(3)

        if prop in PROPERTIES:
            ranges[prop].append((first, last))

    lines = [
        "#pragma once",
        "",
        "#include <array>",
        "#include <cstdint>",
        "",
        "namespace Grain::Text::Unicode::Detail {",
        "",
        "struct WordBreakCodePointRange {",
        "    char32_t first;",
        "    char32_t last;",
        "};",
        "",
    ]

    for prop, name in PROPERTIES.items():
        values = ranges[prop]

        lines.append(
            f"inline constexpr auto WordBreak{name}Ranges = "
            "std::to_array<WordBreakCodePointRange>({"
        )
        lines.append("    " + ",\n    ".join(
            f"WordBreakCodePointRange{{0x{first:X}, 0x{last:X}}}"
            for first, last in values
        ))
        lines.append("});")
        lines.append("")

    lines.extend([
        "} // namespace Grain::Text::Unicode::Detail",
        "",
    ])

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(lines), encoding="utf-8")

    print(f"Generated {output}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())