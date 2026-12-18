#include "TreeMode.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <stdexcept>

namespace Grain {

namespace {

constexpr double kTau = 2.0 * std::numbers::pi;

auto nodeColor(int depth) -> Color {
    switch (depth) {
        case 0: return {0.20f, 0.39f, 0.78f, 1.0f};
        case 1: return {0.16f, 0.62f, 0.48f, 1.0f};
        case 2: return {0.93f, 0.58f, 0.20f, 1.0f};
        default: return {0.85f, 0.30f, 0.48f, 1.0f};
    }
}


} // namespace

TreeMode::TreeMode()
    : ring_styles_{
        RingStyle{170.0, 18.0, 30.0},
        RingStyle{250.0, 10.0, 23.0},
        RingStyle{250.0, 7.0, 17.0},
        RingStyle{250.0, 4.0, 11.0}
    },
      font_("SFPro-Regular", 12.0f) {
}

TreeMode::TreeMode(const std::filesystem::path& json_path)
    : TreeMode() {
    (void)loadFile(json_path);
}

auto TreeMode::contentSize() const -> Sized {
    return content_size_;
}

void TreeMode::setRingStyle(std::size_t ring, const RingStyle& style) {
    if (ring >= ring_styles_.size()) {
        ring_styles_.resize(ring + 1);
    }
    ring_styles_[ring] = style;
    calculateLayout();
}

auto TreeMode::ringStyle(std::size_t ring) const -> const RingStyle& {
    return ring_styles_.at(ring);
}

auto TreeMode::loadFile(const std::filesystem::path& json_path) -> bool {
    roots_.clear();
    error_message_.clear();

    try {
        std::ifstream input(json_path);
        if (!input) {
            error_message_ = "Could not open tree JSON file: " + json_path.string();
            return false;
        }

        json document;
        input >> document;

        if (!document.contains("organisations") ||
            !document["organisations"].is_array()) {
            error_message_ = "JSON must contain an 'organisations' array.";
            return false;
        }

        for (const auto& organisation : document["organisations"]) {
            roots_.push_back(parseOrganisation(organisation, 0));
        }

        if (roots_.empty()) {
            error_message_ = "The tree does not contain any organisations.";
            return false;
        }

        for (auto& root : roots_) {
            calculateLeafCounts(root);
        }

        calculateLayout();
        return true;
    }
    catch (const std::exception& exception) {
        roots_.clear();
        error_message_ = exception.what();
        return false;
    }
}

auto TreeMode::parseOrganisation(const json& value, std::size_t depth) -> Node {
    Node node;
    node.id = value.value("id", std::string{});
    node.name = value.value("name", std::string{"Unnamed"});
    node.depth = depth;
    node.color = nodeColor(static_cast<int>(depth));

    const char* child_key = nullptr;
    switch (depth) {
        case 0: node.type = NodeType::Organisation; child_key = "venues"; break;
        case 1: node.type = NodeType::Venue; child_key = "spaces"; break;
        case 2: node.type = NodeType::Space; child_key = "events"; break;
        default: node.type = NodeType::Event; break;
    }

    if (child_key && value.contains(child_key) && value[child_key].is_array()) {
        for (const auto& child : value[child_key]) {
            node.children.push_back(parseOrganisation(child, depth + 1));
        }
    }

    return node;
}

void TreeMode::calculateLeafCounts(Node& node) {
    if (node.children.empty()) {
        node.leaf_count = 1;
        return;
    }

    node.leaf_count = 0;
    for (auto& child : node.children) {
        calculateLeafCounts(child);
        node.leaf_count += child.leaf_count;
    }
}

void TreeMode::calculateLayout() {
    if (roots_.empty()) {
        return;
    }

    // Count nodes per ring so node radii adapt to the total density
    // of each level, not just the number of siblings under one parent.
    ring_node_counts_.assign(ring_styles_.size(), 0);
    const auto count_nodes = [this](const auto& self, const Node& node) -> void {
        if (node.depth >= ring_node_counts_.size()) {
            ring_node_counts_.resize(node.depth + 1, 0);
        }
        ++ring_node_counts_[node.depth];
        for (const auto& child : node.children) {
            self(self, child);
        }
    };
    for (const auto& root : roots_) {
        count_nodes(count_nodes, root);
    }

    // The organisations form the innermost ring.
    const double root_radius = ring_styles_[0].distance;
    const double root_step = kTau / static_cast<double>(roots_.size());

    for (std::size_t i = 0; i < roots_.size(); ++i) {
        const double angle = -std::numbers::pi * 0.5 + root_step * static_cast<double>(i);
        Node& root = roots_[i];
        root.position = {
            center_.x + std::cos(angle) * root_radius,
            center_.y + std::sin(angle) * root_radius
        };
        const double root_density = 1.0 / std::sqrt(
            std::max(1.0, static_cast<double>(ring_node_counts_[0]) / 8.0)
        );
        root.radius = std::clamp(
            ring_styles_[0].max_node_radius * root_density,
            ring_styles_[0].min_node_radius,
            ring_styles_[0].max_node_radius
        );

        const double sector_start = angle - root_step * 0.5;
        const double sector_end = angle + root_step * 0.5;
        layoutChildren(root, sector_start, sector_end);
    }
}

void TreeMode::layoutChildren(Node& parent, double angle_start, double angle_end) {
    if (parent.children.empty()) {
        return;
    }

    const std::size_t depth = parent.depth + 1;
    if (depth >= ring_styles_.size()) {
        ring_styles_.resize(depth + 1);
    }

    const RingStyle& style = ring_styles_[depth];
    const double span = angle_end - angle_start;
    double cursor = angle_start;

    for (auto& child : parent.children) {
        const double fraction = static_cast<double>(child.leaf_count) /
            static_cast<double>(std::max<std::size_t>(1, parent.leaf_count));
        const double child_span = span * fraction;
        const double angle = cursor + child_span * 0.5;

        double radial_distance = ring_styles_[0].distance;
        for (std::size_t ring = 1; ring <= depth; ++ring) {
            radial_distance += ring_styles_[ring].distance;
        }

        child.position = {
            center_.x + std::cos(angle) * radial_distance,
            center_.y + std::sin(angle) * radial_distance
        };

        // More siblings means less angular room, so shrink smoothly but
        // never exceed the configured per-ring limits.
        const double ring_count = static_cast<double>(ring_node_counts_[depth]);
        const double density_factor = 1.0 / std::sqrt(std::max(1.0, ring_count / 8.0));
        child.radius = std::clamp(
            style.max_node_radius * density_factor,
            style.min_node_radius,
            style.max_node_radius
        );
        child.color = nodeColor(static_cast<int>(child.depth));

        layoutChildren(child, cursor, cursor + child_span);
        cursor += child_span;
    }
}

void TreeMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    (void)dirty_rect;
    (void)size;

    gc.setFillColor({0.975f, 0.978f, 0.985f, 1.0f});
    gc.fillRect({0.0, 0.0, content_size_.width, content_size_.height});

    for (const auto& root : roots_) {
        drawConnections(gc, root);
    }
    for (const auto& root : roots_) {
        drawNodes(gc, root);
    }
    for (const auto& root : roots_) {
        drawLabels(gc, root);
    }

    if (!error_message_.empty()) {
        gc.drawText(
            String(error_message_),
            {24.0, 36.0},
            &font_,
            {0.75f, 0.12f, 0.16f, 1.0f}
        );
    }
}

void TreeMode::drawConnections(GraphicContext& gc, const Node& node) {
    for (const auto& child : node.children) {
        const Vec2d direction = (child.position - node.position).normalized();
        const Vec2d start = node.position + direction * node.radius;
        const Vec2d end = child.position - direction * child.radius;
        const Vec2d delta = end - start;

        // Control points follow the parent-to-child direction, creating
        // a soft radial curve while preserving the branch grouping.
        const Vec2d control1 = start + delta * 0.38;
        const Vec2d control2 = start + delta * 0.72;

        gc.beginPath();
        gc.moveTo(start);
        gc.curveTo(control1, control2, end);
        gc.setStrokeColor({0.48f, 0.53f, 0.62f, 0.42f});
        gc.setStrokeWidth(1.25);
        gc.strokePath();

        drawConnections(gc, child);
    }
}

void TreeMode::drawNodes(GraphicContext& gc, const Node& node) {
    gc.setFillColor(node.color);
    gc.fillCircle(node.position, node.radius);

    gc.setStrokeColor({1.0f, 1.0f, 1.0f, 0.95f});
    gc.setStrokeWidth(1.5);
    gc.strokeCircle(node.position, node.radius);

    for (const auto& child : node.children) {
        drawNodes(gc, child);
    }
}

void TreeMode::drawLabels(GraphicContext& gc, const Node& node) {
    if (node.depth <= 1) {
        const double x = node.position.x + node.radius + 6.0;
        const double y = node.position.y + 4.0;
        gc.drawText(
            String(node.name),
            {x, y},
            &font_,
            {0.16f, 0.18f, 0.22f, 1.0f}
        );
    }

    for (const auto& child : node.children) {
        drawLabels(gc, child);
    }
}

} // namespace Grain
