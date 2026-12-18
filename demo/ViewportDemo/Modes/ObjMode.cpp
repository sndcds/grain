
#include "ObjMode.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace Grain {

namespace {

auto parseVertexIndex(const std::string& token, size_t vertex_count)
    -> int64_t {

    const size_t slash = token.find('/');
    const std::string index_string = token.substr(0, slash);

    if (index_string.empty()) {
        return -1;
    }

    try {
        const int64_t index = std::stoll(index_string);

        if (index > 0) {
            return index - 1;
        }

        if (index < 0) {
            return static_cast<int64_t>(vertex_count) + index;
        }
    }
    catch (...) {
        return -1;
    }

    return -1;
}

auto makeEdgeKey(uint32_t a, uint32_t b) -> uint64_t {
    if (a > b) {
        std::swap(a, b);
    }

    return (static_cast<uint64_t>(a) << 32) | b;
}

} // namespace


//------------------------------------------------------------------------------
//  Construction
//------------------------------------------------------------------------------

ObjMode::ObjMode()
    : font_("SFPro-Regular", 16.0f) {
}

ObjMode::ObjMode(const std::filesystem::path& file_path)
    : ObjMode() {

    loadFile(file_path);
}


//------------------------------------------------------------------------------
//  Content
//------------------------------------------------------------------------------

auto ObjMode::contentSize() const -> Sized {
    return {1000.0, 800.0};
}


//------------------------------------------------------------------------------
//  File loading
//------------------------------------------------------------------------------

auto ObjMode::loadFile(const std::filesystem::path& file_path) -> bool {
    vertices_.clear();
    edges_.clear();

    error_message_.clear();
    file_name_ = file_path.filename().string();

    rotation_x_ = -0.35;
    rotation_y_ = 0.55;

    if (!parseFile(file_path)) {
        vertices_.clear();
        edges_.clear();
        return false;
    }

    calculateBounds();
    return true;
}


auto ObjMode::parseFile(const std::filesystem::path& file_path) -> bool {
    std::ifstream file(file_path);

    if (!file.is_open()) {
        error_message_ = "Could not open OBJ file.";
        return false;
    }

    std::unordered_set<uint64_t> edge_keys;

    std::string line;

    while (std::getline(file, line)) {
        std::istringstream stream(line);

        std::string command;
        stream >> command;

        if (command.empty() || command[0] == '#') {
            continue;
        }

        // Vertex.
        if (command == "v") {
            double x = 0.0;
            double y = 0.0;
            double z = 0.0;

            if (!(stream >> x >> y >> z)) {
                continue;
            }

            vertices_.emplace_back(x, y, z);
        }

        // Face.
        else if (command == "f") {
            std::vector<uint32_t> face;

            std::string token;

            while (stream >> token) {
                const int64_t index = parseVertexIndex(
                    token,
                    vertices_.size()
                );

                if (index < 0 ||
                    index >= static_cast<int64_t>(vertices_.size())) {
                    continue;
                }

                face.push_back(static_cast<uint32_t>(index));
            }

            if (face.size() < 2) {
                continue;
            }

            // Add polygon boundary edges.
            for (size_t i = 0; i < face.size(); ++i) {
                const uint32_t a = face[i];
                const uint32_t b = face[(i + 1) % face.size()];

                if (a == b) {
                    continue;
                }

                const uint64_t key = makeEdgeKey(a, b);

                if (edge_keys.insert(key).second) {
                    edges_.push_back({a, b});
                }
            }
        }
    }

    if (vertices_.empty()) {
        error_message_ = "The OBJ file contains no vertices.";
        return false;
    }

    if (edges_.empty()) {
        error_message_ = "The OBJ file contains no valid faces.";
        return false;
    }

    return true;
}


//------------------------------------------------------------------------------
//  Bounds
//------------------------------------------------------------------------------

void ObjMode::calculateBounds() {
    Vec3d minimum = vertices_.front();
    Vec3d maximum = vertices_.front();

    for (const auto& vertex : vertices_) {
        minimum.x = std::min(minimum.x, vertex.x);
        minimum.y = std::min(minimum.y, vertex.y);
        minimum.z = std::min(minimum.z, vertex.z);

        maximum.x = std::max(maximum.x, vertex.x);
        maximum.y = std::max(maximum.y, vertex.y);
        maximum.z = std::max(maximum.z, vertex.z);
    }

    center_ = {
        (minimum.x + maximum.x) * 0.5,
        (minimum.y + maximum.y) * 0.5,
        (minimum.z + maximum.z) * 0.5
    };

    model_radius_ = 0.0;

    for (const auto& vertex : vertices_) {
        model_radius_ = std::max(
            model_radius_,
            vertex.distance(center_)
        );
    }

    if (model_radius_ < 1e-9) {
        model_radius_ = 1.0;
    }
}


//------------------------------------------------------------------------------
//  Projection
//------------------------------------------------------------------------------

auto ObjMode::projectVertex(
    const Vec3d& vertex,
    const Sized& size
) const -> Vec2d {

    constexpr double model_scale = 0.002;

    Vec3d point = vertex - center_;

    point.x *= model_scale;
    point.y *= model_scale;
    point.z *= model_scale;

    point.rotateX(rotation_x_);
    point.rotateY(rotation_y_);

    // Perspective projection.
    const double camera_distance = model_radius_ * 3.5;

    const double depth = camera_distance - point.z;

    if (depth <= 0.001) {
        return {
            -100000.0,
            -100000.0
        };
    }

    const double scale = std::min(
        size.width,
        size.height
    ) * 0.38 * camera_distance / depth;

    return {
        size.width * 0.5 + point.x * scale,
        size.height * 0.5 - point.y * scale
    };
}


//------------------------------------------------------------------------------
//  Rendering
//------------------------------------------------------------------------------

void ObjMode::draw(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Sized& size
) {
    (void)dirty_rect;

    gc.setFillColor({0.97f, 0.97f, 0.98f, 1.0f});
    gc.fillRect({
        0.0,
        0.0,
        size.width,
        size.height
    });

    if (!error_message_.empty()) {
        gc.drawText(
            String(error_message_),
            {24.0, 40.0},
            &font_,
            {0.8f, 0.15f, 0.15f, 1.0f}
        );

        gc.drawText(
            "Load an OBJ file using ObjMode::loadFile(path).",
            {24.0, 68.0},
            &font_,
            {0.35f, 0.35f, 0.38f, 1.0f}
        );

        return;
    }

    if (vertices_.empty()) {
        gc.drawText(
            "No OBJ model loaded.",
            {24.0, 40.0},
            &font_,
            {0.25f, 0.25f, 0.28f, 1.0f}
        );

        return;
    }

    drawModel(gc, size);

    gc.drawText(
        String(file_name_),
        {16.0, size.height - 20.0},
        &font_,
        {0.35f, 0.35f, 0.38f, 1.0f}
    );

    gc.drawText(
        "Drag with the left mouse button to rotate",
        {16.0, 24.0},
        &font_,
        {0.35f, 0.35f, 0.38f, 1.0f}
    );
}


void ObjMode::drawModel(
    GraphicContext& gc,
    const Sized& size
) {
    gc.setStrokeColor({0.12f, 0.22f, 0.34f, 1.0f});
    gc.setStrokeWidth(0.2f);

    for (const auto& edge : edges_) {
        const Vec2d a = projectVertex(
            vertices_[edge.a],
            size
        );

        const Vec2d b = projectVertex(
            vertices_[edge.b],
            size
        );

        if (a.x < -50000.0 || b.x < -50000.0) {
            continue;
        }

        gc.beginPath();
        gc.moveTo(a);
        gc.lineTo(b);
        gc.strokePath();
    }
}


//------------------------------------------------------------------------------
//  Interaction
//------------------------------------------------------------------------------

void ObjMode::onMouseEvent(const Event& event) {
    if (event.type_ == EventType::MouseButtonDown &&
        event.mouse_button_ == MouseButton::Left) {

        dragging_ = true;
        return;
    }

    if (event.type_ == EventType::MouseButtonUp &&
        event.mouse_button_ == MouseButton::Left) {

        dragging_ = false;
        return;
    }

    if (event.type_ == EventType::MouseMove && dragging_) {
        constexpr double sensitivity = 0.008;

        rotation_y_ += event.mouse_delta_.x * sensitivity;
        rotation_x_ += event.mouse_delta_.y * sensitivity;

        rotation_x_ = std::clamp(
            rotation_x_,
            -1.55,
            1.55
        );
    }
}

} // namespace Grain
