#pragma once

#include <string_view>

namespace Grain::SVGDemo {

struct Sample {
    std::string_view name;
    std::string_view xml;
};

// A few small documents that exercise the SVG module: basic shapes,
// gradients and a path with transforms.
inline constexpr Sample kSamples[] = {
    {
        "Shapes",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"220\" height=\"160\" "
        "viewBox=\"0 0 220 160\">"
        "  <rect x=\"0\" y=\"0\" width=\"220\" height=\"160\" fill=\"#f4f6fb\"/>"
        "  <rect x=\"12\" y=\"12\" width=\"70\" height=\"46\" rx=\"8\" "
        "        fill=\"#55a6d9\" stroke=\"#1c3d5a\" stroke-width=\"2\"/>"
        "  <circle cx=\"140\" cy=\"35\" r=\"24\" fill=\"#f2a65a\" "
        "          stroke=\"#7a4a12\" stroke-width=\"2\"/>"
        "  <ellipse cx=\"45\" cy=\"100\" rx=\"30\" ry=\"18\" fill=\"#63b98a\"/>"
        "  <line x1=\"95\" y1=\"85\" x2=\"150\" y2=\"120\" stroke=\"#333b4a\" "
        "        stroke-width=\"3\" stroke-linecap=\"round\"/>"
        "  <polyline points=\"160,80 185,95 200,70\" fill=\"none\" stroke=\"#e85d75\" "
        "            stroke-width=\"2.5\" stroke-linejoin=\"round\"/>"
        "  <polygon points=\"20,140 45,125 60,150\" fill=\"#8068b5\" "
        "           fill-opacity=\"0.8\"/>"
        "</svg>"
    },
    {
        "Gradients",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"220\" height=\"160\" "
        "viewBox=\"0 0 220 160\">"
        "  <defs>"
        "    <linearGradient id=\"sky\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">"
        "      <stop offset=\"0%\" stop-color=\"#55a6d9\"/>"
        "      <stop offset=\"100%\" stop-color=\"#8068b5\"/>"
        "    </linearGradient>"
        "    <radialGradient id=\"sun\" cx=\"50%\" cy=\"50%\" r=\"50%\">"
        "      <stop offset=\"0%\" stop-color=\"#ffe27a\"/>"
        "      <stop offset=\"70%\" stop-color=\"#f2a65a\"/>"
        "      <stop offset=\"100%\" stop-color=\"#e85d75\" stop-opacity=\"0.9\"/>"
        "    </radialGradient>"
        "  </defs>"
        "  <rect x=\"0\" y=\"0\" width=\"220\" height=\"160\" fill=\"url(#sky)\"/>"
        "  <circle cx=\"110\" cy=\"80\" r=\"55\" fill=\"url(#sun)\"/>"
        "  <rect x=\"20\" y=\"120\" width=\"180\" height=\"24\" rx=\"6\" "
        "        fill=\"#ffffff\" fill-opacity=\"0.35\"/>"
        "</svg>"
    },
    {
        "Path",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"240\" height=\"170\" "
        "viewBox=\"0 0 240 170\">"
        "  <rect x=\"0\" y=\"0\" width=\"240\" height=\"170\" fill=\"#10141c\"/>"
        "  <g transform=\"translate(20, 15) rotate(-8)\">"
        "    <path d=\"M10 60 C 30 10, 60 10, 80 60 S 130 110, 150 60 "
        "             Q 170 30, 190 55 T 220 50 A 12 12 0 0 1 220 74 Z\" "
        "          fill=\"none\" stroke=\"#63b98a\" stroke-width=\"3\" "
        "          stroke-linecap=\"round\"/>"
        "  </g>"
        "  <g transform=\"translate(30, 95) scale(0.8)\">"
        "    <path d=\"M0 0 L40 0 L20 35 Z\" fill=\"#e85d75\" fill-opacity=\"0.9\"/>"
        "    <circle cx=\"60\" cy=\"18\" r=\"16\" fill=\"none\" stroke=\"#f2d35e\" "
        "            stroke-width=\"2.5\"/>"
        "  </g>"
        "</svg>"
    },
};

} // namespace Grain::SVGDemo
