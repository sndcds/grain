add_executable(
        GraphemeTranscoderDemo
        GraphemeTranscoderDemo.cpp
)

target_link_libraries(
        GraphemeTranscoderDemo
        PRIVATE
        Grain
)