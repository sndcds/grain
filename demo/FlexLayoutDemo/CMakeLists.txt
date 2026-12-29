add_executable(
        flex_layout_demo
        main.cpp
)

target_include_directories(
        flex_layout_demo
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        flex_layout_demo
        PRIVATE
        Grain
)
