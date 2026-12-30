add_executable(
        theme_demo
        main.cpp
)

target_include_directories(
        theme_demo
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        theme_demo
        PRIVATE
        Grain
)
