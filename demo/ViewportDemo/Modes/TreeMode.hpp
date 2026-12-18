#pragma once

#include "DemoMode.hpp"

#include <grain/Color/Color.hpp>
#include <grain/JSON/JSON.hpp>
#include <grain/Math/Vec2.hpp>
#include <grain/Text/Font.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace Grain {

class TreeMode : public DemoMode {
public:
    struct RingStyle {
        double distance = 210.0;
        double min_node_radius = 5.0;
        double max_node_radius = 24.0;
    };

    TreeMode();
    explicit TreeMode(const std::filesystem::path& json_path);

    [[nodiscard]]
    auto contentSize() const -> Sized override;

    void draw(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Sized& size
    ) override;

    auto loadFile(const std::filesystem::path& json_path) -> bool;

    void setRingStyle(std::size_t ring, const RingStyle& style);
    [[nodiscard]]
    auto ringStyle(std::size_t ring) const -> const RingStyle&;

    [[nodiscard]]
    auto errorMessage() const -> const std::string& {
        return error_message_;
    }

private:
    enum class NodeType {
        Organisation,
        Venue,
        Space,
        Event
    };

    struct Node {
        std::string id;
        std::string name;
        NodeType type = NodeType::Organisation;
        std::size_t depth = 0;
        std::size_t leaf_count = 1;
        Vec2d position{};
        double radius = 8.0;
        Color color{};
            std::vector<Node> children;
    };

    auto parseOrganisation(const json& value, std::size_t depth) -> Node;
    void calculateLeafCounts(Node& node);
    void calculateLayout();
    void layoutChildren(Node& parent, double angle_start, double angle_end);
    void drawConnections(GraphicContext& gc, const Node& node);
    void drawNodes(GraphicContext& gc, const Node& node);
    void drawLabels(GraphicContext& gc, const Node& node);

    std::vector<Node> roots_;
    std::vector<RingStyle> ring_styles_;
    std::vector<std::size_t> ring_node_counts_;
    Sized content_size_{2400.0, 2000.0};
    Vec2d center_{1200.0, 1000.0};
    Font font_;
    std::string error_message_;
};

} // namespace Grain
