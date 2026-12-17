add_executable(
        TriangleDemo
        main.cpp
        TriangleWindow.cpp
)

target_link_libraries(
        TriangleDemo
        PRIVATE
        Grain
)
