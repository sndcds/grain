add_executable(
        ui_layout_demo
        main.cpp
)

target_include_directories(
        ui_layout_demo
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        ui_layout_demo
        PRIVATE
        Grain
)
