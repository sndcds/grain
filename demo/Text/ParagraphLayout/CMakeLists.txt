
add_executable(
        ParagraphLayoutDemo
        main.cpp
        ParagraphLayoutDemoWindow.cpp
        ParagraphLayoutView.cpp
)

target_link_libraries(
        ParagraphLayoutDemo
        PRIVATE
        Grain
)
