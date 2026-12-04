#-------------------------------------------------------------------------------
#   audio_demo
#-------------------------------------------------------------------------------

add_executable(
        audio_demo
        AudioDemo.cpp
)

target_link_libraries(
        audio_demo
        PRIVATE
        Grain
)


#-------------------------------------------------------------------------------
#   convolution_demo
#-------------------------------------------------------------------------------

add_executable(
        convolution_demo
        ConvolutionDemo.cpp
)

target_link_libraries(
        convolution_demo
        PRIVATE
        Grain
)


#-------------------------------------------------------------------------------
#   signal_filter_demo
#-------------------------------------------------------------------------------

add_executable(
        signal_filter_demo
        SignalFilterDemo.cpp
)

target_link_libraries(
        signal_filter_demo
        PRIVATE
        Grain
)


#-------------------------------------------------------------------------------
#   fft_partials_demo
#-------------------------------------------------------------------------------

add_executable(
        fft_partials_demo
        FFTPartialsDemo.cpp
)

target_link_libraries(
        fft_partials_demo
        PRIVATE
        Grain
)


#-------------------------------------------------------------------------------
#   synth_render_demo
#-------------------------------------------------------------------------------

add_executable(
        synth_render_demo
        SynthRenderDemo.cpp
)

target_link_libraries(
        synth_render_demo
        PRIVATE
        Grain
)