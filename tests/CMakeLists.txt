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
        Geometry/BezierValueCurveTests.cpp
        Graphics/GraphicPathPointTests.cpp
        Graphics/GraphicPathTests.cpp
        Graphics/FontTests.cpp
        Graphics/GradientTests.cpp
        Image/ImageTests.cpp
        String/StringTests.cpp
        String/StringUtf8Tests.cpp

        SVG/SVGTests.cpp

        Text/GlyphEncodingTests.cpp
        Text/GraphemeSegmenterTests.cpp
        Text/Utf16MapTests.cpp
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

        UI/AccessibilityTests.cpp
        UI/ViewportTests.cpp
        UI/ContainerViewTests.cpp
        UI/FlexLayoutTests.cpp
        UI/ThemeTests.cpp
        UI/SignalViewTests.cpp
        UI/ValueComponentTests.cpp
        UI/AngleDialTests.cpp
        UI/GradientControlTests.cpp
        UI/GradientControlDemoTests.cpp
        UI/LevelCurveControlTests.cpp
        UI/UIPaletteTests.cpp
        UI/LevelCurveControlDemoTests.cpp
        UI/BezierCurveControlTests.cpp
        UI/BezierCurveControlDemoTests.cpp
        UI/ToggleDemoTests.cpp
        UI/KnobTests.cpp
        UI/KnobDemoTests.cpp
        ../demo/UserInterfaceDemo/ContentPage.cpp
        ../demo/UserInterfaceDemo/DemoStyles.cpp
        ../demo/UserInterfaceDemo/Pages/KnobPage.cpp
        ../demo/UserInterfaceDemo/Pages/GradientControlPage.cpp
        ../demo/UserInterfaceDemo/Pages/LevelCurveControlPage.cpp
        ../demo/UserInterfaceDemo/Pages/BezierCurveControlPage.cpp
        ../demo/UserInterfaceDemo/Pages/TogglePage.cpp
        UI/SliderTests.cpp
        UI/ButtonTests.cpp
        UI/ImageViewTests.cpp
        UI/ToggleComponentTests.cpp
        UI/ToggleTests.cpp
        UI/ProgressIndicatorTests.cpp
        UI/MenuPopupTests.cpp
        UI/MenuPopupModelTests.cpp
        UI/PopupInteractionTests.cpp
        UI/PopupTests.cpp
        UI/PopUpButtonTests.cpp
        UI/ComboBoxTests.cpp
        UI/UIMenuItemTests.cpp
        UI/ViewComponentTests.cpp
        UI/ViewHierarchyTests.cpp
        UI/ClassModelTests.cpp
        UI/LayoutResultStandaloneTests.cpp
        UI/LayoutEngineTests.cpp
        UI/LayoutSizingTests.cpp
        UI/InteractionTests.cpp
        UI/EventRoutingTests.cpp
        UI/FocusTests.cpp
        UI/RenderingTests.cpp
        UI/TextFieldTests.cpp
        UI/TextFieldCommitTests.cpp
        UI/TextFieldAllocationTests.cpp
        UI/TextFieldInputClientTests.cpp
        UI/SearchFieldTests.cpp
        UI/SelectionModelTests.cpp
        UI/StyleTests.cpp
        UI/LabelTests.cpp
        UI/ParagraphLayoutViewTests.cpp
        UI/TextEditorControllerTests.cpp
        UI/TextEditorViewTests.cpp
        UI/TextEditorInteractionTests.cpp
        Input/InputTests.cpp
        Platform/PopupGeometryTests.cpp
        Platform/WindowTests.cpp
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
        DSP/LevelCurveTests.cpp
        Signal/SignalTests.cpp
        Signal/SignalRegionTests.cpp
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

        Raster/RasterTests.cpp
        Raster/SceneViewTests.cpp
        Raster/SceneViewBlendingTests.cpp
        Raster/SceneViewTransformTests.cpp
        Raster/SceneViewAspectTests.cpp
        Raster/SceneViewLifetimeTests.cpp
)

target_include_directories(
        GrainTests
        PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../demo/UserInterfaceDemo"
)

target_link_libraries(
        GrainTests
        PRIVATE
        Grain
        GrainWarnings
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
        GrainWarnings
)

target_compile_features(
        GrainConvolutionStreamAllocationTests
        PRIVATE
        cxx_std_23
)

add_executable(
        GrainBezierValueCurveAllocationTests
        Geometry/BezierValueCurveAllocationTests.cpp
)

target_link_libraries(
        GrainBezierValueCurveAllocationTests
        PRIVATE
        Grain
        GrainWarnings
)

target_compile_features(
        GrainBezierValueCurveAllocationTests
        PRIVATE
        cxx_std_23
)

if(GRAIN_ENABLE_SANITIZERS)
    target_link_libraries(
            GrainTests
            PRIVATE
            GrainSanitizers
    )
    target_link_libraries(
            GrainConvolutionStreamAllocationTests
            PRIVATE
            GrainSanitizers
    )
    target_link_libraries(
            GrainBezierValueCurveAllocationTests
            PRIVATE
            GrainSanitizers
    )
endif()

add_test(
        NAME GrainConvolutionStreamAllocationTests
        COMMAND GrainConvolutionStreamAllocationTests
)

add_test(
        NAME GrainBezierValueCurveAllocationTests
        COMMAND GrainBezierValueCurveAllocationTests
)

if(APPLE)
    target_sources(
            GrainTests
            PRIVATE
            Platform/GrainAccessibilityElementTests.mm
            Platform/GrainAccessibilityLifetimeTests.mm
            UI/ZeroSizeTests.cpp
    )
elseif(UNIX AND GRAIN_LINUX_BACKEND STREQUAL "X11")
    # target_sources(GrainTests PRIVATE Platform/CairoGraphicContextTests.cpp)
endif()

include("${Catch2_SOURCE_DIR}/extras/Catch.cmake")

catch_discover_tests(
        GrainTests
        DISCOVERY_MODE PRE_TEST
)