add_executable(
        row_layout_demo
        main.cpp
)

target_include_directories(
        row_layout_demo
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        row_layout_demo
        PRIVATE
        Grain
)
