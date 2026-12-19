
#pragma once

#include <grain/Raytracing/TriangleMesh.hpp>

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace Grain::Raytracing {

template <ScalarType T>
class ObjLoader {
private:
    //--------------------------------------------------------------------------
    // Parsing helpers
    //--------------------------------------------------------------------------

    [[noreturn]]
    static auto fail(
        std::size_t line_number,
        const std::string& message
    ) -> void {
        throw std::runtime_error(
            "OBJ loader, line " +
            std::to_string(line_number) +
            ": " +
            message
        );
    }

    [[nodiscard]]
    static auto parseVertexIndex(
        std::string_view token,
        std::size_t vertex_count,
        std::size_t line_number
    ) -> std::uint32_t {
        // Only the position index is needed by the current TriangleMesh.
        // OBJ face tokens may also contain texture and normal indices:
        //
        // v
        // v/vt
        // v//vn
        // v/vt/vn

        const std::size_t slash = token.find('/');

        const std::string_view position_token =
            token.substr(0, slash);

        if (position_token.empty()) {
            fail(line_number, "Missing vertex index in face");
        }

        std::int64_t index = 0;

        const auto [end, error] = std::from_chars(
            position_token.data(),
            position_token.data() + position_token.size(),
            index
        );

        if (
            error != std::errc{} ||
            end != position_token.data() + position_token.size() ||
            index == 0
        ) {
            fail(line_number, "Invalid vertex index");
        }

        // OBJ indices are one-based.
        // Negative indices are relative to the current vertex list.
        std::int64_t resolved_index = 0;

        if (index > 0) {
            resolved_index = index - 1;
        } else {
            resolved_index =
                static_cast<std::int64_t>(vertex_count) + index;
        }

        if (
            resolved_index < 0 ||
            static_cast<std::uint64_t>(resolved_index) >= vertex_count
        ) {
            fail(line_number, "Vertex index out of range");
        }

        if (
            static_cast<std::uint64_t>(resolved_index) >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            fail(line_number, "Vertex index exceeds supported range");
        }

        return static_cast<std::uint32_t>(resolved_index);
    }


public:
    //--------------------------------------------------------------------------
    // Loading
    //--------------------------------------------------------------------------

    static auto load(
        const std::string& filename,
        T scale = T{1}
    ) -> std::shared_ptr<TriangleMesh<T>> {

        if (!std::isfinite(scale) || scale <= T{}) {
            throw std::invalid_argument(
                "OBJ loader: scale must be finite and greater than zero"
            );
        }

        std::ifstream file(filename);

        if (!file.is_open()) {
            throw std::runtime_error(
                "OBJ loader: could not open file: " + filename
            );
        }

        std::vector<Vec3<T>> vertices;
        std::vector<std::uint32_t> indices;

        std::string line;
        std::size_t line_number = 0;

        while (std::getline(file, line)) {
            ++line_number;

            std::istringstream stream(line);

            std::string identifier;
            stream >> identifier;

            if (identifier.empty() || identifier[0] == '#') {
                continue;
            }

            //------------------------------------------------------------------
            // Vertex position
            //------------------------------------------------------------------

            if (identifier == "v") {
                T x{};
                T y{};
                T z{};

                if (!(stream >> x >> y >> z)) {
                    fail(line_number, "Invalid vertex position");
                }

                if (
                    !std::isfinite(x) ||
                    !std::isfinite(y) ||
                    !std::isfinite(z)
                ) {
                    fail(line_number, "Non-finite vertex position");
                }

                vertices.emplace_back(
                    x * scale,
                    y * scale,
                    z * scale
                );

                continue;
            }

            //------------------------------------------------------------------
            // Face
            //------------------------------------------------------------------

            if (identifier == "f") {
                std::vector<std::uint32_t> face;

                std::string token;

                while (stream >> token) {
                    if (!token.empty() && token[0] == '#') {
                        break;
                    }

                    face.push_back(
                        parseVertexIndex(
                            token,
                            vertices.size(),
                            line_number
                        )
                    );
                }

                if (face.size() < 3) {
                    fail(line_number, "Face must have at least three vertices");
                }

                //--------------------------------------------------------------
                // Triangulate polygon using a triangle fan.
                //
                // Example:
                //
                //     0 ----- 1
                //     |    /  |
                //     |  /    |
                //     |/      |
                //     3 ----- 2
                //
                // becomes:
                //
                //     0, 1, 2
                //     0, 2, 3
                //--------------------------------------------------------------

                if (
                    face.size() - 2 >
                    (
                        std::numeric_limits<std::size_t>::max() -
                        indices.size()
                    ) / 3
                ) {
                    fail(line_number, "Too many face indices");
                }

                for (std::size_t i = 1; i + 1 < face.size(); ++i) {
                    indices.push_back(face[0]);
                    indices.push_back(face[i]);
                    indices.push_back(face[i + 1]);
                }

                continue;
            }

            //------------------------------------------------------------------
            // Other OBJ statements
            //------------------------------------------------------------------

            // These statements are currently not needed by TriangleMesh:
            //
            // vt       Texture coordinates
            // vn       Vertex normals
            // o        Object name
            // g        Group name
            // s        Smoothing group
            // usemtl   Material assignment
            // mtllib   Material library
        }

        if (file.bad()) {
            throw std::runtime_error(
                "OBJ loader: error while reading file: " + filename
            );
        }

        if (vertices.empty()) {
            throw std::runtime_error(
                "OBJ loader: file contains no vertices: " + filename
            );
        }

        if (indices.empty()) {
            throw std::runtime_error(
                "OBJ loader: file contains no faces: " + filename
            );
        }

        return std::make_shared<TriangleMesh<T>>(
            std::move(vertices),
            std::move(indices)
        );
    }
};


//------------------------------------------------------------------------------
// Standard types
//------------------------------------------------------------------------------

using ObjLoaderf = ObjLoader<float>;
using ObjLoaderd = ObjLoader<double>;

} // namespace Grain::Raytracing
