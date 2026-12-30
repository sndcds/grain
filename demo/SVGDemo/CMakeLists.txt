add_executable(
    SVGDemo
    main.cpp
    SVGDemoWindow.cpp
    SVGView.cpp
    IconMatrix.cpp
)

target_link_libraries(
    SVGDemo
    PRIVATE
    Grain
)
