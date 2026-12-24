include(CTest)

add_executable(
        GrainTests
        Type/TypeTests.cpp
        Containers/ListTests.cpp
        Math/MathTests.cpp
        Math/InterpolationTests.cpp
        Math/Vec2Tests.cpp
        Math/Vec3Tests.cpp
        Math/Mat3Tests.cpp
        Math/QuadrilateralTests.cpp
        Math/EasingTests.cpp
        Math/FunctionsTests.cpp
        Math/GeoTests.cpp
        Math/OpticsTests.cpp
        Math/QuantizationTests.cpp
        Math/SphereTests.cpp
        Math/PolynomialTests.cpp
        Geometry/SizeTests.cpp
        Geometry/LineTests.cpp
        Geometry/RectTests.cpp
        Geometry/RectLayoutTests.cpp
        Geometry/RemapRectTests.cpp
        Geometry/BezierTests.cpp
        Graphics/GraphicPathPointTests.cpp
        Graphics/GraphicPathTests.cpp
        Graphics/FontTests.cpp
        String/StringTests.cpp
        String/StringUtf8Tests.cpp

        Text/GlyphEncodingTests.cpp
        Text/GraphemeSegmenterTests.cpp
        Text/GraphemeTranscoderTests.cpp
        Text/GraphemeTextTests.cpp
        Text/InlineObjectTests.cpp
        Text/TextDocumentFormatTests.cpp
        Text/WordSegmenterTests.cpp
        Text/ParagraphLayoutTests.cpp
        Text/TextDocumentLayoutTests.cpp
        Text/TextDocumentTests.cpp
        Text/TextDocumentEditorTests.cpp
        Text/TextFormattingTests.cpp
        Text/TextAlignmentTests.cpp
        Text/ParagraphHeightIndexTests.cpp

        UI/ViewportTests.cpp
        UI/ViewComponentTests.cpp
        UI/ClassModelTests.cpp
        UI/LayoutResultStandaloneTests.cpp
        UI/LayoutEngineTests.cpp
        UI/InteractionTests.cpp
        UI/EventRoutingTests.cpp
        UI/FocusTests.cpp
        UI/RenderingTests.cpp
        UI/TextFieldTests.cpp
        UI/TextEditorControllerTests.cpp
        UI/TextEditorInteractionTests.cpp
        Input/InputTests.cpp
        DSP/FFTTests.cpp
        DSP/PartialsTests.cpp
        DSP/ConvolutionTests.cpp
        DSP/ConvolutionStreamTests.cpp
        DSP/DSPWindowTests.cpp
        DSP/FilterTests.cpp
        DSP/BiquadFilterTests.cpp
        DSP/FirstOrderFilterTests.cpp
        DSP/ButterworthFilterTests.cpp
        DSP/LadderFilterTests.cpp
        DSP/AllPassFilterTests.cpp
        DSP/BandPassFilterTests.cpp
        DSP/FormantFilterTests.cpp
        DSP/CombFilterTests.cpp
        DSP/FeedforwardCombFilterTests.cpp
        DSP/DelayFilterTests.cpp
        DSP/MultiTapDelayTests.cpp
        DSP/SpectralEffectTests.cpp
        DSP/SpectralProcessorTests.cpp
        DSP/SpectralLowPassTests.cpp
        Signal/SignalTests.cpp
        Signal/SignalConvolutionTests.cpp
        Signal/SignalFFTTests.cpp
        Signal/SignalWindowTests.cpp
        Signal/SignalFilterTests.cpp

        Synth/NodeTests.cpp
        Synth/ConnectorTests.cpp
        Synth/AudioProcessContextTests.cpp
        Synth/AudioNodeContextTests.cpp
        Synth/ControlBlockTests.cpp
        Synth/GainNodeTests.cpp
        Synth/AudioGraphTests.cpp
        Synth/WireTests.cpp
        Synth/AudioGraphCompilerTests.cpp
        Synth/AudioGraphRendererTests.cpp
        Synth/SineOscillatorNodeTests.cpp
        Synth/SawtoothOscillatorNodeTests.cpp
        Synth/BiquadFilterNodeTests.cpp
        Synth/SynthBuilderTests.cpp
        Synth/SynthNodeFactoryTests.cpp
        Synth/SynthJSONLoaderTests.cpp
        Synth/FormantFilterNodeTests.cpp
        Synth/LadderFilterNodeTests.cpp

        Raytracing/BSDFTests.cpp
        Raytracing/GeometrySceneTests.cpp
)

target_link_libraries(
        GrainTests
        PRIVATE
        Grain
        Catch2::Catch2WithMain
)

target_compile_features(
        GrainTests
        PRIVATE
        cxx_std_23
)

add_executable(
        GrainConvolutionStreamAllocationTests
        DSP/ConvolutionStreamAllocationTests.cpp
)

target_link_libraries(
        GrainConvolutionStreamAllocationTests
        PRIVATE
        Grain
)

target_compile_features(
        GrainConvolutionStreamAllocationTests
        PRIVATE
        cxx_std_23
)

add_test(
        NAME GrainConvolutionStreamAllocationTests
        COMMAND GrainConvolutionStreamAllocationTests
)

if(APPLE)
    # target_sources(GrainTests PRIVATE Platform/GrainRootViewTests.mm)
elseif(UNIX AND GRAIN_LINUX_BACKEND STREQUAL "X11")
    # target_sources(GrainTests PRIVATE Platform/CairoGraphicContextTests.cpp)
endif()

include("${Catch2_SOURCE_DIR}/extras/Catch.cmake")

catch_discover_tests(
        GrainTests
        DISCOVERY_MODE PRE_TEST
)