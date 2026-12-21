
add_executable(
        glyph_encoding_demo
        GlyphEncodingDemo.cpp
)

target_link_libraries(
        glyph_encoding_demo
        PRIVATE
        Grain
)
