cmake_minimum_required(VERSION 3.30)

project(
        Grain
        VERSION 0.1.0
        DESCRIPTION "Modern C++ foundation for the Grain framework"
        LANGUAGES CXX
)

if(APPLE)
    enable_language(OBJCXX)
endif()


#-------------------------------------------------------------------------------
#   C++ standard.
#-------------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_OBJCXX_STANDARD 23)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_EXTENSIONS OFF)

# Generate compile_commands.json for clang tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


#-------------------------------------------------------------------------------
#   Project options.
#-------------------------------------------------------------------------------

option(
        GRAIN_BUILD_TESTS
        "Build tests"
        ON
)

option(
        GRAIN_BUILD_EXAMPLES
        "Build examples"
        ON
)

option(
        GRAIN_BUILD_BENCHMARKS
        "Build benchmarks"
        OFF
)

option(
        GRAIN_ENABLE_SANITIZERS
        "Enable AddressSanitizer and UndefinedBehaviorSanitizer"
        OFF
)

option(
        GRAIN_ENABLE_CLANG_TIDY
        "Run clang-tidy during compilation"
        OFF
)

option(
        GRAIN_DEBUG_TEXT_LAYOUT
        "Enable Text layout diagnostics"
        OFF
)

option(
        GRAIN_WARNINGS_AS_ERRORS
        "Treat compiler warnings as errors"
        OFF
)

option(
        GRAIN_SUPPRESS_WARNINGS
        "Suppress all compiler warnings (legacy default; disable for warning-enabled builds)"
        ON
)

set(
        GRAIN_LINUX_BACKEND
        "X11"
        CACHE STRING
        "Linux backend: X11 or GTK4"
)

set_property(
        CACHE GRAIN_LINUX_BACKEND
        PROPERTY STRINGS X11 GTK4
)


#-------------------------------------------------------------------------------
#   CPM.
#-------------------------------------------------------------------------------

include(cmake/CPM.cmake)


#-------------------------------------------------------------------------------
#   Dependencies.
#-------------------------------------------------------------------------------

if(GRAIN_BUILD_TESTS)

    CPMAddPackage(
            "gh:catchorg/Catch2@3.11.0"
    )

endif()


CPMAddPackage("gh:palacaze/sigslot@1.2.3")

find_package(libpqxx CONFIG REQUIRED)
find_package(CURL REQUIRED)

find_package(PNG REQUIRED)
find_package(JPEG REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(WEBP REQUIRED IMPORTED_TARGET libwebp)
pkg_check_modules(LUA REQUIRED IMPORTED_TARGET lua)


pkg_check_modules(
        FFMPEG
        REQUIRED
        IMPORTED_TARGET
        libavformat
        libavcodec
        libavutil
        libswscale
        libswresample
)


#-------------------------------------------------------------------------------
#   Compiler warnings.
#-------------------------------------------------------------------------------

add_library(GrainWarnings INTERFACE)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

    target_compile_options(
            GrainWarnings
            INTERFACE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wsign-conversion
            -Wshadow
            -Wnon-virtual-dtor
            -Wnull-dereference
            -Wdouble-promotion
            -Wformat=2
            -Wimplicit-fallthrough
            -Woverloaded-virtual
            -Wold-style-cast
            -Wcast-align
            -Wextra-semi
            -Wundef
    )

elseif(MSVC)

    target_compile_options(
            GrainWarnings
            INTERFACE
            /W4
            /permissive-
    )

endif()

if(GRAIN_SUPPRESS_WARNINGS AND NOT GRAIN_WARNINGS_AS_ERRORS)

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

        target_compile_options(
                GrainWarnings
                INTERFACE
                -w
        )

    endif()

endif()

if(GRAIN_WARNINGS_AS_ERRORS)

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

        target_compile_options(
                GrainWarnings
                INTERFACE
                -Werror
        )

    elseif(MSVC)

        target_compile_options(
                GrainWarnings
                INTERFACE
                /WX
        )

    endif()

endif()


#-------------------------------------------------------------------------------
#   Sanitizers.
#-------------------------------------------------------------------------------

if(GRAIN_ENABLE_SANITIZERS)

    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")

        add_library(GrainSanitizers INTERFACE)

        target_compile_options(
                GrainSanitizers
                INTERFACE
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
        )

        target_link_options(
                GrainSanitizers
                INTERFACE
                -fsanitize=address,undefined
        )

    else()

        message(
                WARNING
                "GRAIN_ENABLE_SANITIZERS is not supported for this compiler"
        )

    endif()

endif()


#-------------------------------------------------------------------------------
#   Library.
#-------------------------------------------------------------------------------

add_library(Grain)

target_sources(
        Grain
        PRIVATE

        src/Platform/MainThread.cpp

        src/Type/FixValue.cpp

        src/Core/ThreadPool.cpp

        src/Network/HTTPClient.cpp

        src/JSON/JSONAcessor.cpp
        src/JSON/JSONValue.cpp
        src/JSON/JSONWalker.cpp

        src/Math/Math.cpp
        src/Math/Functions.cpp
        src/Math/Interpolation.cpp
        src/Math/Easing.cpp
        src/Math/Polynomial.cpp
        src/Math/Sphere.cpp
        src/Math/Geo.cpp
        src/Math/Optics.cpp
        src/Math/Quantization.cpp
        src/Math/Vec2.cpp
        src/Math/Quadrilateral.cpp
        src/Math/NumberSeries.cpp

        src/DSP/WeightedSamples.cpp
        src/DSP/Filter.cpp
        src/DSP/BiquadFilter.cpp
        src/DSP/FirstOrderFilter.cpp
        src/DSP/ButterworthFilter.cpp
        src/DSP/LadderFilter.cpp
        src/DSP/AllPassFilter.cpp
        src/DSP/BandPassFilter.cpp
        src/DSP/FormantFilter.cpp
        src/DSP/CombFilter.cpp
        src/DSP/FeedforwardCombFilter.cpp
        src/DSP/DelayFilter.cpp
        src/DSP/MultiTapDelay.cpp
        src/DSP/DSPWindow.cpp
        src/DSP/FFT/FFT.cpp
        src/DSP/FFT/Portable/PortableFFT.cpp
        src/DSP/Partials.cpp
        src/DSP/Convolution.cpp
        src/DSP/ConvolutionStream.cpp
        src/DSP/SpectralProcessor.cpp
        src/DSP/LevelCurve.cpp

        src/String/String.cpp
        src/String/StringUtf8.cpp
        src/String/Character.cpp

        src/Text/TextDocumentFormat.cpp
        src/Text/TextDocument.cpp
        src/Text/TextDocumentLayout.cpp
        src/Text/TextWordLayout.cpp
        src/Text/TextDocumentEditor.cpp
        src/Text/TextEditHistory.cpp
        src/Text/Paragraph.cpp
        src/Text/ParagraphLayout.cpp
        src/Text/ParagraphHeightIndex.cpp
        src/Text/GlyphDictionary.cpp
        src/Text/GlyphEncoder.cpp
        src/Text/GlyphDecoder.cpp
        src/Text/GraphemeSegmenter.cpp
        src/Text/Utf16Map.cpp
        src/Text/WordSegmenter.cpp
        src/Text/GraphemeTranscoder.cpp
        src/Text/GraphemeText.cpp

        src/Database/PSQL.cpp

        src/Geometry/Bezier.cpp
        src/Geometry/BezierValueCurve.cpp
        src/Geometry/CatmullRomCurve.cpp
        src/Geometry/Delaunay.cpp
        src/Geometry/PoissonDisc.cpp
        src/Geometry/TreeMap.cpp

        src/Color/Color.cpp
        src/Color/HSVColor.cpp
        src/Color/ColorLUT.cpp
        src/Color/NamedColor.cpp
        src/Graphics/GraphicContext.cpp
        src/Graphics/GraphicPathPoint.cpp
        src/Graphics/GraphicPath.cpp
        src/Graphics/GraphicCompoundPath.cpp
        src/Graphics/Gradient.cpp
        src/Graphics/Font.cpp

        src/SVG/SVG.cpp
        src/SVG/SVGElement.cpp
        src/SVG/SVGGradient.cpp
        src/SVG/SVGPathParser.cpp

        src/Raster/Mesh.cpp
        src/Raster/Scene.cpp
        src/Raster/Camera.cpp
        src/Raster/SceneView.cpp

        src/Image/Image.cpp
        src/Image/ImageAccess.cpp
        src/Image/ImageTransfer.cpp
        src/Image/ImageIO.cpp
        src/Image/ImageIO_PNG.cpp
        src/Image/ImageIO_JPG.cpp
        src/Image/ImageIO_WebP.cpp

        src/Signal/SignalData.cpp
        src/Signal/Signal.cpp
        src/Signal/SignalRegion.cpp
        src/Signal/SignalWindow.cpp
        src/Signal/SignalFilter.cpp
        src/Signal/SignalConvolution.cpp
        src/Signal/SignalFFT.cpp
        src/Signal/AudioFile.cpp
        src/Signal/FFmpeg/FFmpegReader.cpp
        src/Signal/FFmpeg/FFmpegWriter.cpp

        src/Movie/MovieWriter.cpp

        src/Input/Input.cpp

        src/UI/Accessibility.cpp
        src/UI/UIElement.cpp
        src/UI/View.cpp
        src/UI/RowLayout.cpp
        src/UI/ContainerView.cpp
        src/UI/FlexLayout.cpp
        src/UI/Theme.cpp
        src/UI/Viewport.cpp
        src/UI/SignalView.cpp
        src/UI/SignalViewDrawing.cpp
        src/UI/SignalViewInteraction.cpp
        src/UI/Popup.cpp
        src/UI/PopupInteraction.cpp
        src/UI/MenuPopup.cpp
        src/UI/PopUpButton.cpp
        src/UI/ComboBox.cpp
        src/UI/SelectionModel.cpp
        src/UI/Component.cpp
        src/UI/UIPalette.cpp
        src/UI/UIStyle.cpp
        src/UI/LabelTextLayout.cpp
        src/UI/Label.cpp
        src/UI/Button.cpp
        src/UI/ToggleComponent.cpp
        src/UI/Toggle.cpp
        src/UI/CheckBox.cpp
        src/UI/RadioButton.cpp
        src/UI/ImageView.cpp
        src/UI/Icon.cpp
        src/UI/IconRenderer.cpp
        src/UI/ProgressIndicator.cpp
        src/UI/ValueComponent.cpp
        src/UI/AngleDial.cpp
        src/UI/GradientControl.cpp
        src/UI/GradientControlDrawing.cpp
        src/UI/GradientControlInteraction.cpp
        src/UI/LevelCurveControl.cpp
        src/UI/LevelCurveControlDrawing.cpp
        src/UI/LevelCurveControlInteraction.cpp
        src/UI/BezierCurveControl.cpp
        src/UI/BezierCurveControlDrawing.cpp
        src/UI/BezierCurveControlInteraction.cpp
        src/UI/Knob.cpp
        src/UI/Slider.cpp
        src/UI/TextField.cpp
        src/UI/TextFieldInputClient.cpp
        src/UI/SearchField.cpp
        src/UI/TextEditor.cpp
        src/UI/TextEditorClipboard.cpp
        src/UI/TextEditorController.cpp
        src/UI/TextEditorView.cpp
        src/UI/ParagraphLayoutView.cpp
        src/UI/LayoutEngine.cpp
        src/UI/UIMenuItem.cpp
        src/UI/UIMenuSeparator.cpp

        src/Animation/Animation.cpp
        src/Animation/AnimationDriver.cpp

        src/Script/Lua.cpp

        src/Synth/Node.cpp
        src/Synth/Connector.cpp
        src/Synth/GainNode.cpp
        src/Synth/AudioGraph.cpp
        src/Synth/AudioGraphCompiler.cpp
        src/Synth/AudioGraphRenderer.cpp
        src/Synth/SineOscillatorNode.cpp
        src/Synth/SawtoothOscillatorNode.cpp
        src/Synth/ADSREnvelopeNode.cpp
        src/Synth/LFONode.cpp
        src/Synth/BiquadFilterNode.cpp
        src/Synth/FormantFilterNode.cpp
        src/Synth/LadderFilterNode.cpp

        external/mixbox/mixbox.cpp
        external/tinyxml2.cpp


        PUBLIC
        FILE_SET HEADERS
        BASE_DIRS
        include
        FILES

        include/Grain.hpp

        include/grain/Type/FixValue.hpp

        include/grain/Core/ThreadPool.hpp

        include/grain/Network/HTTPRequest.hpp
        include/grain/Network/HTTPResponse.hpp
        include/grain/Network/HTTPClient.hpp

        include/grain/JSON/JSON.hpp
        include/grain/JSON/JSONAccessor.hpp
        include/grain/JSON/JSONValue.hpp
        include/grain/JSON/JSONWalker.hpp

        include/grain/Math/Math.hpp
        include/grain/Math/Functions.hpp
        include/grain/Math/Statistics.hpp
        include/grain/Math/Random.hpp
        include/grain/Math/Interpolation.hpp
        include/grain/Math/Easing.hpp
        include/grain/Math/Polynomial.hpp
        include/grain/Math/Sphere.hpp
        include/grain/Math/Geo.hpp
        include/grain/Math/Optics.hpp
        include/grain/Math/Quantization.hpp
        include/grain/Math/Scalar.hpp
        include/grain/Math/Vec2.hpp
        include/grain/Math/Vec3.hpp
        include/grain/Math/Mat3.hpp
        include/grain/Math/Mat4.hpp
        include/grain/Math/Quadrilateral.hpp
        include/grain/Math/NumberSeries.hpp

        include/grain/DSP/WeightedSamples.hpp
        include/grain/DSP/Filter.hpp
        include/grain/DSP/BiquadFilter.hpp
        include/grain/DSP/FirstOrderFilter.hpp
        include/grain/DSP/ButterworthFilter.hpp
        include/grain/DSP/LadderFilter.hpp
        include/grain/DSP/AllPassFilter.hpp
        include/grain/DSP/BandPassFilter.hpp
        include/grain/DSP/FormantFilter.hpp
        include/grain/DSP/CombFilter.hpp
        include/grain/DSP/FeedforwardCombFilter.hpp
        include/grain/DSP/DelayFilter.hpp
        include/grain/DSP/MultiTapDelay.hpp
        include/grain/DSP/DSPWindow.hpp
        include/grain/DSP/FFT/FFT.hpp
        include/grain/DSP/Partials.hpp
        include/grain/DSP/Convolution.hpp
        include/grain/DSP/ConvolutionStream.hpp
        include/grain/DSP/SpectralEffect.hpp
        include/grain/DSP/SpectralProcessor.hpp
        include/grain/DSP/SpectralLowPass.hpp
        include/grain/DSP/LevelCurve.hpp

        include/grain/Geometry/Arc.hpp
        include/grain/Geometry/Circle.hpp
        include/grain/Geometry/Superellipse.hpp
        include/grain/Geometry/CatmullRomCurve.hpp
        include/grain/Geometry/Line.hpp
        include/grain/Geometry/Rect.hpp
        include/grain/Geometry/Triangle.hpp
        include/grain/Geometry/Size.hpp
        include/grain/Geometry/Bounds.hpp
        include/grain/Geometry/Bounds3.hpp
        include/grain/Geometry/RemapRect.hpp
        include/grain/Geometry/RectLayout.hpp
        include/grain/Geometry/Bezier.hpp
        include/grain/Geometry/BezierValueCurve.hpp
        include/grain/Geometry/Geometry.hpp
        include/grain/Geometry/Delaunay.hpp
        include/grain/Geometry/PoissonDisc.hpp
        include/grain/Geometry/PoissonDiscDensity.hpp
        include/grain/Geometry/TreeMap.hpp

        include/grain/String/String.hpp
        include/grain/String/StringUtf8.hpp
        include/grain/String/Character.hpp

        include/grain/SVG/SVG.hpp
        include/grain/SVG/SVGElement.hpp
        include/grain/SVG/SVGGradient.hpp
        include/grain/SVG/SVGPathParser.hpp

        include/grain/Database/PSQL.hpp

        include/grain/Container/List.hpp

        include/grain/Events/Emitter.hpp

        include/grain/Input/Input.hpp
        include/grain/Input/Event.hpp

        include/grain/Platform/App.hpp
        include/grain/Platform/Window.hpp
        include/grain/Platform/Popup.hpp

        include/grain/Color/Color.hpp
        include/grain/Color/ColorLUT.hpp
        include/grain/Color/HSVColor.hpp
        include/grain/Graphics/Canvas.hpp
        include/grain/Graphics/GraphicState.hpp
        include/grain/Graphics/GraphicContext.hpp
        include/grain/Graphics/GraphicPathPoint.hpp
        include/grain/Graphics/GraphicPath.hpp
        include/grain/Graphics/GraphicCompoundPath.hpp
        include/grain/Graphics/Gradient.hpp

        include/grain/Raster/Mesh.hpp
        include/grain/Raster/Scene.hpp
        include/grain/Raster/Camera.hpp
        include/grain/Raster/SceneView.hpp

        include/grain/Text/Font.hpp
        include/grain/Text/FontPath.hpp
        include/grain/Text/TextDocumentFormat.hpp
        include/grain/Text/TextDocument.hpp
        include/grain/Text/TextWordLayout.hpp
        include/grain/Text/TextLayout.hpp
        include/grain/Text/Unicode/GraphemeSegmenter.hpp
        include/grain/Text/Unicode/WordSegmenter.hpp
        include/grain/Text/Unicode/detail/WordBreakUnicodeData.hpp
        include/grain/Text/GraphemeTranscoder.hpp
        include/grain/Text/GraphemeText.hpp
        include/grain/Text/Utf16Map.hpp
        include/grain/Text/ParagraphHeightIndex.hpp

        include/grain/Image/Image.hpp
        include/grain/Image/ImageAccess.hpp
        include/grain/Image/ImageTransfer.hpp
        include/grain/Image/ImageIO.hpp

        include/grain/Signal/SignalData.hpp
        include/grain/Signal/Signal.hpp
        include/grain/Signal/SignalRegion.hpp
        include/grain/Signal/SignalWindow.hpp
        include/grain/Signal/SignalFilter.hpp
        include/grain/Signal/SignalConvolution.hpp
        include/grain/Signal/SignalFFT.hpp

        include/grain/Signal/AudioFile.hpp
        include/grain/Signal/FFmpeg/FFmpegFormat.hpp
        include/grain/Signal/FFmpeg/FFmpegReader.hpp
        include/grain/Signal/FFmpeg/FFmpegWriter.hpp

        include/grain/Movie/Movie.hpp
        include/grain/Movie/MovieWriter.hpp

        include/grain/UI/Accessibility.hpp
        include/grain/UI/View.hpp
        include/grain/UI/Viewport.hpp
        include/grain/UI/SignalView.hpp
        include/grain/UI/Popup.hpp
        include/grain/UI/MenuPopup.hpp
        include/grain/UI/PopUpButton.hpp
        include/grain/UI/ComboBox.hpp
        include/grain/UI/SelectionModel.hpp
        include/grain/UI/Component.hpp
        include/grain/UI/Label.hpp
        include/grain/UI/Button.hpp
        include/grain/UI/ToggleComponent.hpp
        include/grain/UI/Toggle.hpp
        include/grain/UI/CheckBox.hpp
        include/grain/UI/RadioButton.hpp
        include/grain/UI/ImageView.hpp
        include/grain/UI/ProgressIndicator.hpp
        include/grain/UI/ValueComponent.hpp
        include/grain/UI/AngleDial.hpp
        include/grain/UI/GradientControl.hpp
        include/grain/UI/LevelCurveControl.hpp
        include/grain/UI/BezierCurveControl.hpp
        include/grain/UI/Knob.hpp
        include/grain/UI/Slider.hpp
        include/grain/UI/TextField.hpp
        include/grain/UI/SearchField.hpp
        include/grain/UI/TextEditor.hpp
        include/grain/UI/TextEditorView.hpp
        include/grain/UI/ParagraphLayoutView.hpp
        include/grain/UI/LayoutEngine.hpp
        include/grain/UI/LayoutResult.hpp
        include/grain/UI/LayoutStyle.hpp
        include/grain/UI/UIElement.hpp
        include/grain/UI/UIStyle.hpp
        include/grain/UI/UIStyles.hpp
        include/grain/UI/UIMenuItem.hpp
        include/grain/UI/UIMenuSeparator.hpp

        include/grain/Animation/Animation.hpp
        include/grain/Animation/AnimationDriver.hpp

        include/grain/Script/Lua.hpp

        include/grain/Synth/Node.hpp
        include/grain/Synth/Connector.hpp
        include/grain/Synth/Wire.hpp
        include/grain/Synth/GainNode.hpp
        include/grain/Synth/AudioProcessContext.hpp
        include/grain/Synth/AudioNodeContext.hpp
        include/grain/Synth/AudioInputBlock.hpp
        include/grain/Synth/AudioOutputBlock.hpp
        include/grain/Synth/ControlInputBlock.hpp
        include/grain/Synth/ControlOutputBlock.hpp
        include/grain/Synth/AudioGraph.hpp
        include/grain/Synth/AudioGraphCompiler.hpp
        include/grain/Synth/AudioGraphCompileResult.hpp
        include/grain/Synth/AudioRenderPlan.hpp
        include/grain/Synth/AudioGraphRenderer.hpp
        include/grain/Synth/SineOscillatorNode.hpp
        include/grain/Synth/SawtoothOscillatorNode.hpp
        include/grain/Synth/ADSREnvelopeNode.hpp
        include/grain/Synth/LFONode.hpp
        include/grain/Synth/BiquadFilterNode.hpp
        include/grain/Synth/SynthBuilder.hpp
        include/grain/Synth/SynthNodeFactory.hpp
        include/grain/Synth/SynthJSONLoader.hpp
        include/grain/Synth/FormantFilterNode.hpp
        include/grain/Synth/LadderFilterNode.hpp

        include/grain/Raytracing/AccelerationStructure.hpp
        include/grain/Raytracing/BruteForceAcceleration.hpp
        include/grain/Raytracing/BSDF.hpp
        include/grain/Raytracing/BVHAcceleration.hpp
        include/grain/Raytracing/Camera.hpp
        include/grain/Raytracing/Geometry.hpp
        include/grain/Raytracing/SdfGeometry.hpp
        include/grain/Raytracing/Intersection.hpp
        include/grain/Raytracing/Material.hpp
        include/grain/Raytracing/PointLight.hpp
        include/grain/Raytracing/Ray.hpp
        include/grain/Raytracing/RayScreen.hpp
        include/grain/Raytracing/Raytracing.hpp
        include/grain/Raytracing/Scene.hpp
        include/grain/Raytracing/SceneNode.hpp
        include/grain/Raytracing/SolidSphere.hpp
        include/grain/Raytracing/SolidCone.hpp
        include/grain/Raytracing/SolidCylinder.hpp
        include/grain/Raytracing/SolidEllipsoid.hpp
        include/grain/Raytracing/SolidCapsule.hpp
        include/grain/Raytracing/SolidConeFrustum.hpp
        include/grain/Raytracing/SolidOrientedBox.hpp
        include/grain/Raytracing/SolidPyramid.hpp
        include/grain/Raytracing/SolidRoundedBox.hpp
        include/grain/Raytracing/SolidRoundedCylinder.hpp
        include/grain/Raytracing/SolidSdf.hpp
        include/grain/Raytracing/SolidTorus.hpp
        include/grain/Raytracing/SolidTriangularPrism.hpp
        include/grain/Raytracing/SolidWedge.hpp
        include/grain/Raytracing/SolidEllipsoid.hpp
        include/grain/Raytracing/SolidBox.hpp
        include/grain/Raytracing/CSG.hpp
        include/grain/Raytracing/CSG/CSGOperation.hpp
        include/grain/Raytracing/CSG/CSGSolid.hpp
        include/grain/Raytracing/CSG/CSGTransform.hpp
        include/grain/Raytracing/TriangleMesh.hpp
        include/grain/Raytracing/BezierPatch.hpp
        include/grain/Raytracing/TriangularBezierPatch.hpp
        include/grain/Raytracing/Renderer.hpp
        include/grain/Raytracing/ObjLoader.hpp
)



#-------------------------------------------------------------------------------
#   Platform implementation
#-------------------------------------------------------------------------------

if(NOT APPLE)

    target_sources(
            Grain
            PRIVATE
            src/Platform/UnsupportedPopup.cpp
            src/Raster/UnsupportedSceneRenderer.cpp
    )

endif()

if(APPLE)

    target_sources(
            Grain
            PRIVATE

            src/Platform/App.cpp
            src/Platform/Window.cpp
            src/Platform/macOS/CocoaApp.mm
            src/Platform/macOS/CocoaWindow.mm
            src/Platform/macOS/CocoaPopup.mm
            src/Platform/macOS/CocoaView.mm
            src/Platform/macOS/CoreGraphicContext.mm
            src/Platform/macOS/CoreTextLayout.mm
            src/Platform/macOS/CocoaFont.mm
            src/Platform/macOS/GrainRootView.mm
            src/Platform/macOS/GrainAccessibilityElement.mm
            src/Platform/macOS/CocoaAnimationDriver.mm
            src/Raster/macOS/MetalSceneRenderer.mm
            src/DSP/FFT/macOS/AccelerateFFT.cpp
    )

    set_property(
            SOURCE src/Raster/macOS/MetalSceneRenderer.mm
            APPEND PROPERTY COMPILE_OPTIONS "-fobjc-arc"
    )

    target_compile_definitions(
            Grain
            PRIVATE
            GRAIN_HAS_ACCELERATE=1
    )

    target_link_libraries(
            Grain
            PUBLIC
            "-framework AppKit"
            "-framework CoreGraphics"
            "-framework CoreText"
            "-framework CoreFoundation"
            "-framework CoreVideo"
            "-framework Metal"
            "-framework Accelerate"
    )

elseif(WIN32)

    # Windows backend not implemented yet.

elseif(UNIX AND NOT APPLE)

    find_package(PkgConfig REQUIRED)

    target_sources(
            Grain
            PRIVATE
            src/Platform/App.cpp
            src/Platform/Window.cpp
    )

    if(GRAIN_LINUX_BACKEND STREQUAL "GTK4")

        pkg_check_modules(
                GTK4
                REQUIRED
                IMPORTED_TARGET
                gtk4>=4.14
        )

        target_sources(
                Grain
                PRIVATE
                src/Platform/LinuxGTK4/Gtk4App.cpp
                src/Platform/LinuxGTK4/Gtk4Window.cpp
                src/Platform/LinuxGTK4/Gtk4GraphicContext.cpp
        )

        target_link_libraries(
                Grain
                PUBLIC
                PkgConfig::GTK4
        )

    elseif(GRAIN_LINUX_BACKEND STREQUAL "X11")

        pkg_check_modules(
                CAIRO
                REQUIRED
                IMPORTED_TARGET
                cairo
        )

        find_package(X11 REQUIRED)

        target_sources(
                Grain
                PRIVATE
                src/Platform/Linux/App.cpp
                src/Platform/Linux/Window.cpp
                src/Platform/Linux/CairoGraphicContext.cpp
        )

        target_link_libraries(
                Grain
                PUBLIC
                X11::X11
                PkgConfig::CAIRO
        )

    else()

        message(
                FATAL_ERROR
                "Unknown GRAIN_LINUX_BACKEND '${GRAIN_LINUX_BACKEND}'; "
                "expected X11 or GTK4"
        )

    endif()

endif()


#-------------------------------------------------------------------------------
#   Library configuration.
#-------------------------------------------------------------------------------

if(GRAIN_DEBUG_TEXT_LAYOUT)

    target_compile_definitions(
            Grain
            PRIVATE
            GRAIN_DEBUG_TEXT_LAYOUT
    )

endif()

target_include_directories(
        Grain
        PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:include>"
)

target_compile_features(
        Grain
        PUBLIC
        cxx_std_23
)

target_link_libraries(
        Grain
        PUBLIC
        libpqxx::pqxx
        Pal::Sigslot
        PkgConfig::LUA
)

target_link_libraries(
        Grain
        PRIVATE
        GrainWarnings
        CURL::libcurl
        PNG::PNG
        JPEG::JPEG
        PkgConfig::WEBP
        PkgConfig::FFMPEG
)


if(GRAIN_ENABLE_SANITIZERS)

    target_link_libraries(
            Grain
            PRIVATE
            GrainSanitizers
    )

endif()


#-------------------------------------------------------------------------------
#   clang-tidy.
#-------------------------------------------------------------------------------

if(GRAIN_ENABLE_CLANG_TIDY)

    find_program(
            CLANG_TIDY
            NAMES clang-tidy
            REQUIRED
    )

    set_target_properties(
            Grain
            PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY}"
    )

endif()


#-------------------------------------------------------------------------------
#   Tests.
#-------------------------------------------------------------------------------

if(GRAIN_BUILD_TESTS)

    enable_testing()

    add_subdirectory(tests)

endif()



#-------------------------------------------------------------------------------
#   Benchmarks.
#-------------------------------------------------------------------------------

if(GRAIN_BUILD_BENCHMARKS)

    add_subdirectory(benchmarks)

endif()
