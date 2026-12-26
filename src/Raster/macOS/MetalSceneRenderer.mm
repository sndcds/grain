#import <Metal/Metal.h>
#import <simd/simd.h>

#include "../SceneRenderer.hpp"

#include <grain/Image/Image.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace Grain::Raster::Detail {

namespace {

constexpr std::uint32_t kMaxTextureDimension = 16384;
constexpr std::size_t kReadbackRowAlignment = 64;

struct MetalVertex {
    float position[3];
    float normal[3];
};

struct Uniforms {
    simd_float4x4 model_view_projection;
    simd_float4x4 normal_matrix;
    simd_float4 base_color;
    simd_float4 light_direction;
};

constexpr const char* kMetalShaderSource = R"metal(
#include <metal_stdlib>
using namespace metal;

struct VertexInput {
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
};

struct VertexOut {
    float4 position [[position]];
    float3 normal;
};

struct Uniforms {
    float4x4 modelViewProjection;
    float4x4 normalMatrix;
    float4 baseColor;
    float4 lightDirection;
};

float3 normalizedOrFallback(float3 value, float3 fallback) {
    const float scale = max(abs(value.x), max(abs(value.y), abs(value.z)));
    if (!isfinite(scale) || scale <= 0.0) {
        return fallback;
    }

    const float3 scaled = value / scale;
    const float len = length(scaled);
    if (!isfinite(len) || len <= 0.0) {
        return fallback;
    }
    return scaled / len;
}

vertex VertexOut sceneVertex(
    VertexInput input [[stage_in]],
    constant Uniforms& uniforms [[buffer(1)]]
) {
    VertexOut output;
    output.position = uniforms.modelViewProjection * float4(input.position, 1.0);
    output.normal = (uniforms.normalMatrix * float4(input.normal, 0.0)).xyz;
    return output;
}

fragment float4 sceneFragment(
    VertexOut input [[stage_in]],
    constant Uniforms& uniforms [[buffer(1)]],
    bool front_facing [[front_facing]]
) {
    float3 normal = normalizedOrFallback(input.normal, float3(0.0, 0.0, 1.0));
    if (!front_facing) {
        normal = -normal;
    }

    const float3 light_direction = normalizedOrFallback(
        uniforms.lightDirection.xyz,
        float3(0.0, 1.0, 0.0)
    );
    const float diffuse = max(dot(normal, light_direction), 0.0);
    const float brightness = 0.25 + 0.75 * diffuse;
    const float alpha = uniforms.baseColor.a;
    return float4(uniforms.baseColor.rgb * brightness * alpha, alpha);
}
)metal";

[[nodiscard]] auto toMetalMatrix(const Mat4f& matrix) noexcept -> simd_float4x4 {
    simd_float4x4 result;
    for (std::size_t column = 0; column < 4; ++column) {
        for (std::size_t row = 0; row < 4; ++row) {
            result.columns[column][row] = matrix(row, column);
        }
    }
    return result;
}

[[nodiscard]] auto toDouble(const Mat4f& matrix) noexcept -> Mat4d {
    Mat4d result;
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            result(row, column) = static_cast<double>(matrix(row, column));
        }
    }
    return result;
}

[[nodiscard]] auto toFloat(const Mat4d& matrix) noexcept -> Mat4f {
    Mat4f result;
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            result(row, column) = static_cast<float>(matrix(row, column));
        }
    }
    return result;
}

[[nodiscard]] auto isFinite(const Mat4f& matrix) noexcept -> bool {
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) {
            if (!std::isfinite(matrix(row, column))) {
                return false;
            }
        }
    }
    return true;
}

[[nodiscard]] auto determinant3x3(const Mat4f& matrix) noexcept -> double {
    const double a = static_cast<double>(matrix(0, 0));
    const double b = static_cast<double>(matrix(0, 1));
    const double c = static_cast<double>(matrix(0, 2));
    const double d = static_cast<double>(matrix(1, 0));
    const double e = static_cast<double>(matrix(1, 1));
    const double f = static_cast<double>(matrix(1, 2));
    const double g = static_cast<double>(matrix(2, 0));
    const double h = static_cast<double>(matrix(2, 1));
    const double i = static_cast<double>(matrix(2, 2));
    return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
}

[[nodiscard]] auto errorMessage(NSString* prefix, NSError* error) -> std::string {
    std::string result = "Metal rendering failed";
    if (prefix != nil && prefix.UTF8String != nullptr) {
        result = prefix.UTF8String;
    }
    if (error != nil && error.localizedDescription.UTF8String != nullptr) {
        result += ": ";
        result += error.localizedDescription.UTF8String;
    }
    return result;
}

class MetalSceneRenderer final : public SceneRenderer {
  public:
    MetalSceneRenderer() {
        @autoreleasepool {
            initialize();
        }
    }

    [[nodiscard]] auto isSupported() const noexcept -> bool override {
        return device_ != nil && command_queue_ != nil && pipeline_state_ != nil
            && depth_state_ != nil && transparent_depth_state_ != nil;
    }

    [[nodiscard]] auto backendName() const noexcept -> const char* override {
        return "Metal";
    }

    [[nodiscard]] auto availabilityError() const -> std::string override {
        return initialization_error_;
    }

    auto render(
        const Scene& scene,
        const Camera& camera,
        const Color& clear_color,
        std::uint32_t width,
        std::uint32_t height,
        float aspect_ratio,
        Image& output,
        std::string& error
    ) -> bool override {
        error.clear();

        if (!isSupported()) {
            error = initialization_error_.empty() ? "Metal renderer is unavailable"
                                                  : initialization_error_;
            return false;
        }
        if (width == 0 || height == 0 || width > kMaxTextureDimension
            || height > kMaxTextureDimension) {
            error = "Metal render dimensions are outside the supported texture range";
            return false;
        }

        @autoreleasepool {
            return renderImpl(
                scene,
                camera,
                clear_color,
                width,
                height,
                aspect_ratio,
                output,
                error
            );
        }
    }

  private:
    void initialize() {
        device_ = MTLCreateSystemDefaultDevice();
        if (device_ == nil) {
            initialization_error_ = "Metal could not create a system default device";
            return;
        }

        command_queue_ = [device_ newCommandQueue];
        if (command_queue_ == nil) {
            initialization_error_ = "Metal could not create a command queue";
            return;
        }

        NSString* source = [NSString stringWithUTF8String:kMetalShaderSource];
        NSError* error = nil;
        id<MTLLibrary> library = [device_ newLibraryWithSource:source options:nil error:&error];
        if (library == nil) {
            initialization_error_
                = errorMessage(@"Metal could not compile the scene shaders", error);
            return;
        }

        id<MTLFunction> vertex_function = [library newFunctionWithName:@"sceneVertex"];
        id<MTLFunction> fragment_function = [library newFunctionWithName:@"sceneFragment"];
        if (vertex_function == nil || fragment_function == nil) {
            initialization_error_ = "Metal could not find the scene shader entry points";
            return;
        }

        MTLVertexDescriptor* vertex_descriptor = [[MTLVertexDescriptor alloc] init];
        vertex_descriptor.attributes[0].format = MTLVertexFormatFloat3;
        vertex_descriptor.attributes[0].offset = offsetof(MetalVertex, position);
        vertex_descriptor.attributes[0].bufferIndex = 0;
        vertex_descriptor.attributes[1].format = MTLVertexFormatFloat3;
        vertex_descriptor.attributes[1].offset = offsetof(MetalVertex, normal);
        vertex_descriptor.attributes[1].bufferIndex = 0;
        vertex_descriptor.layouts[0].stride = sizeof(MetalVertex);
        vertex_descriptor.layouts[0].stepFunction = MTLVertexStepFunctionPerVertex;

        MTLRenderPipelineDescriptor* pipeline_descriptor =
            [[MTLRenderPipelineDescriptor alloc] init];
        pipeline_descriptor.vertexFunction = vertex_function;
        pipeline_descriptor.fragmentFunction = fragment_function;
        pipeline_descriptor.vertexDescriptor = vertex_descriptor;
        pipeline_descriptor.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;

        MTLRenderPipelineColorAttachmentDescriptor* color_attachment
            = pipeline_descriptor.colorAttachments[0];
        color_attachment.pixelFormat = MTLPixelFormatRGBA8Unorm;
        color_attachment.blendingEnabled = YES;
        color_attachment.rgbBlendOperation = MTLBlendOperationAdd;
        color_attachment.alphaBlendOperation = MTLBlendOperationAdd;
        color_attachment.sourceRGBBlendFactor = MTLBlendFactorOne;
        color_attachment.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        color_attachment.sourceAlphaBlendFactor = MTLBlendFactorOne;
        color_attachment.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

        pipeline_state_ = [device_ newRenderPipelineStateWithDescriptor:pipeline_descriptor
                                                                  error:&error];
        if (pipeline_state_ == nil) {
            initialization_error_
                = errorMessage(@"Metal could not create the scene pipeline", error);
            return;
        }

        MTLDepthStencilDescriptor* depth_descriptor = [[MTLDepthStencilDescriptor alloc] init];
        depth_descriptor.depthCompareFunction = MTLCompareFunctionLess;
        depth_descriptor.depthWriteEnabled = YES;
        depth_state_ = [device_ newDepthStencilStateWithDescriptor:depth_descriptor];

        MTLDepthStencilDescriptor* transparent_descriptor =
            [[MTLDepthStencilDescriptor alloc] init];
        transparent_descriptor.depthCompareFunction = MTLCompareFunctionLessEqual;
        transparent_descriptor.depthWriteEnabled = NO;
        transparent_depth_state_ =
            [device_ newDepthStencilStateWithDescriptor:transparent_descriptor];

        if (depth_state_ == nil || transparent_depth_state_ == nil) {
            initialization_error_ = "Metal could not create the scene depth states";
        }
    }

    auto renderImpl(
        const Scene& scene,
        const Camera& camera,
        const Color& clear_color,
        std::uint32_t width,
        std::uint32_t height,
        float aspect_ratio,
        Image& output,
        std::string& error
    ) -> bool {
        const Mat4f view_projection = camera.viewProjection(aspect_ratio);

        std::vector<Uniforms> uniforms;
        std::vector<bool> mirrored;
        uniforms.reserve(scene.instances().size());
        mirrored.reserve(scene.instances().size());

        const simd_float3 light = simd_normalize(simd_make_float3(-0.45F, 0.75F, -0.55F));

        for (const MeshInstance& instance : scene.instances()) {
            Uniforms values{};
            if (instance.baseColor.alpha <= 0.0F) {
                // Preserve draw-index alignment without validating geometry that will be skipped.
                uniforms.push_back(values);
                mirrored.push_back(false);
                continue;
            }

            Mat4d inverse_double;
            if (!toDouble(instance.model).inverted(inverse_double)) {
                error = "Raster::MeshInstance model transform must be invertible";
                return false;
            }

            mirrored.push_back(determinant3x3(instance.model) < 0.0);
            const Mat4f normal_matrix = toFloat(inverse_double.transposed());
            const Mat4f model_view_projection = view_projection * instance.model;
            if (!isFinite(normal_matrix) || !isFinite(model_view_projection)) {
                error = "Raster::SceneView produced a non-finite transformation";
                return false;
            }

            const Mesh& mesh = *instance.mesh;
            if (mesh.positions().size()
                    > std::numeric_limits<std::size_t>::max() / sizeof(MetalVertex)
                || mesh.indices().size()
                    > std::numeric_limits<std::size_t>::max() / sizeof(std::uint32_t)) {
                error = "Raster::Mesh is too large for Metal buffers";
                return false;
            }

            values.model_view_projection = toMetalMatrix(model_view_projection);
            values.normal_matrix = toMetalMatrix(normal_matrix);
            values.base_color = simd_make_float4(
                instance.baseColor.red,
                instance.baseColor.green,
                instance.baseColor.blue,
                instance.baseColor.alpha
            );
            values.light_direction = simd_make_float4(light.x, light.y, light.z, 0.0F);
            uniforms.push_back(values);
        }

        MTLTextureDescriptor* color_descriptor =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                               width:width
                                                              height:height
                                                           mipmapped:NO];
        color_descriptor.storageMode = MTLStorageModeShared;
        color_descriptor.usage = MTLTextureUsageRenderTarget;
        id<MTLTexture> color_texture = [device_ newTextureWithDescriptor:color_descriptor];

        MTLTextureDescriptor* depth_descriptor =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                               width:width
                                                              height:height
                                                           mipmapped:NO];
        depth_descriptor.storageMode = MTLStorageModePrivate;
        depth_descriptor.usage = MTLTextureUsageRenderTarget;
        id<MTLTexture> depth_texture = [device_ newTextureWithDescriptor:depth_descriptor];

        if (color_texture == nil || depth_texture == nil) {
            error = "Metal could not allocate the scene render textures";
            return false;
        }

        MTLRenderPassDescriptor* pass_descriptor = [MTLRenderPassDescriptor renderPassDescriptor];
        pass_descriptor.colorAttachments[0].texture = color_texture;
        pass_descriptor.colorAttachments[0].loadAction = MTLLoadActionClear;
        pass_descriptor.colorAttachments[0].storeAction = MTLStoreActionStore;
        const double clear_alpha = static_cast<double>(clear_color.alpha);
        pass_descriptor.colorAttachments[0].clearColor = MTLClearColorMake(
            static_cast<double>(clear_color.red) * clear_alpha,
            static_cast<double>(clear_color.green) * clear_alpha,
            static_cast<double>(clear_color.blue) * clear_alpha,
            clear_alpha
        );
        pass_descriptor.depthAttachment.texture = depth_texture;
        pass_descriptor.depthAttachment.loadAction = MTLLoadActionClear;
        pass_descriptor.depthAttachment.storeAction = MTLStoreActionDontCare;
        pass_descriptor.depthAttachment.clearDepth = 1.0;

        id<MTLCommandBuffer> command_buffer = [command_queue_ commandBuffer];
        id<MTLRenderCommandEncoder> encoder =
            [command_buffer renderCommandEncoderWithDescriptor:pass_descriptor];
        if (command_buffer == nil || encoder == nil) {
            error = "Metal could not create the scene command encoder";
            return false;
        }

        [encoder setRenderPipelineState:pipeline_state_];
        [encoder setCullMode:MTLCullModeNone];
        const MTLViewport
            viewport{0.0, 0.0, static_cast<double>(width), static_cast<double>(height), 0.0, 1.0};
        [encoder setViewport:viewport];

        const auto draw_instance = [&](std::size_t index) -> bool {
            const MeshInstance& instance = scene.instances()[index];
            const Mesh& mesh = *instance.mesh;

            std::vector<MetalVertex> vertices(mesh.positions().size());
            for (std::size_t vertex_index = 0; vertex_index < vertices.size(); ++vertex_index) {
                const Vec3f& position = mesh.positions()[vertex_index];
                const Vec3f& normal = mesh.normals()[vertex_index];
                vertices[vertex_index].position[0] = position.x;
                vertices[vertex_index].position[1] = position.y;
                vertices[vertex_index].position[2] = position.z;
                vertices[vertex_index].normal[0] = normal.x;
                vertices[vertex_index].normal[1] = normal.y;
                vertices[vertex_index].normal[2] = normal.z;
            }

            id<MTLBuffer> vertex_buffer =
                [device_ newBufferWithBytes:vertices.data()
                                     length:vertices.size() * sizeof(MetalVertex)
                                    options:MTLResourceStorageModeShared];
            id<MTLBuffer> index_buffer =
                [device_ newBufferWithBytes:mesh.indices().data()
                                     length:mesh.indices().size() * sizeof(std::uint32_t)
                                    options:MTLResourceStorageModeShared];
            if (vertex_buffer == nil || index_buffer == nil) {
                error = "Metal could not allocate the scene geometry buffers";
                return false;
            }

            [encoder setFrontFacingWinding:mirrored[index] ? MTLWindingClockwise
                                                           : MTLWindingCounterClockwise];
            [encoder setVertexBuffer:vertex_buffer offset:0 atIndex:0];
            [encoder setVertexBytes:&uniforms[index] length:sizeof(Uniforms) atIndex:1];
            [encoder setFragmentBytes:&uniforms[index] length:sizeof(Uniforms) atIndex:1];
            [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:mesh.indices().size()
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:index_buffer
                         indexBufferOffset:0];
            return true;
        };

        // Opaque geometry writes depth. Translucent geometry is submitted back-to-front by the
        // caller and tests against that depth without occluding other translucent instances.
        [encoder setDepthStencilState:depth_state_];
        for (std::size_t index = 0; index < scene.instances().size(); ++index) {
            if (scene.instances()[index].baseColor.alpha >= 1.0F && !draw_instance(index)) {
                [encoder endEncoding];
                return false;
            }
        }

        [encoder setDepthStencilState:transparent_depth_state_];
        for (std::size_t index = 0; index < scene.instances().size(); ++index) {
            const float alpha = scene.instances()[index].baseColor.alpha;
            if (alpha > 0.0F && alpha < 1.0F && !draw_instance(index)) {
                [encoder endEncoding];
                return false;
            }
        }

        [encoder endEncoding];
        [command_buffer commit];
        [command_buffer waitUntilCompleted];

        if (command_buffer.status == MTLCommandBufferStatusError) {
            error = errorMessage(@"Metal scene rendering failed", command_buffer.error);
            return false;
        }

        const std::size_t row_bytes = static_cast<std::size_t>(width) * 4;
        if (row_bytes > std::numeric_limits<std::size_t>::max() - (kReadbackRowAlignment - 1)) {
            error = "Metal readback row size overflows";
            return false;
        }
        const std::size_t padded_row_bytes = (row_bytes + kReadbackRowAlignment - 1)
            / kReadbackRowAlignment * kReadbackRowAlignment;
        if (height > std::numeric_limits<std::size_t>::max() / padded_row_bytes) {
            error = "Metal readback size overflows";
            return false;
        }

        std::vector<std::uint8_t> readback(padded_row_bytes * static_cast<std::size_t>(height));
        const MTLRegion region = MTLRegionMake2D(0, 0, width, height);
        [color_texture getBytes:readback.data()
                    bytesPerRow:padded_row_bytes
                     fromRegion:region
                    mipmapLevel:0];

        if (!output.create(width, height, 4, Image::PixelType::UInt8)) {
            error = "Raster::SceneView could not allocate the output image";
            return false;
        }

        for (std::uint32_t row = 0; row < height; ++row) {
            auto* destination = output.rowData(row);
            std::memcpy(
                destination,
                readback.data() + static_cast<std::size_t>(row) * padded_row_bytes,
                row_bytes
            );

            // Metal blends premultiplied RGBA; Grain::Image stores straight alpha.
            for (std::uint32_t column = 0; column < width; ++column) {
                auto* pixel = destination + static_cast<std::size_t>(column) * 4;
                const unsigned int alpha = pixel[3];
                if (alpha == 0) {
                    pixel[0] = 0;
                    pixel[1] = 0;
                    pixel[2] = 0;
                    continue;
                }
                if (alpha == 255) {
                    continue;
                }

                for (std::size_t component = 0; component < 3; ++component) {
                    const unsigned int value
                        = (static_cast<unsigned int>(pixel[component]) * 255U + alpha / 2U) / alpha;
                    pixel[component] = static_cast<std::uint8_t>(std::min(value, 255U));
                }
            }
        }

        return true;
    }

    id<MTLDevice> device_ = nil;
    id<MTLCommandQueue> command_queue_ = nil;
    id<MTLRenderPipelineState> pipeline_state_ = nil;
    id<MTLDepthStencilState> depth_state_ = nil;
    id<MTLDepthStencilState> transparent_depth_state_ = nil;
    std::string initialization_error_;
};

} // namespace

auto createSceneRenderer() -> std::unique_ptr<SceneRenderer> {
    return std::make_unique<MetalSceneRenderer>();
}

} // namespace Grain::Raster::Detail
