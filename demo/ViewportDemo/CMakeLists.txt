add_executable(
    ViewportDemo
    main.cpp
    ViewportDemoWindow.cpp
    Modes/DemoContentView.cpp
    Modes/TriangleMode.cpp
    Modes/TextMode.cpp
    Modes/TextEditorMode.cpp
    Modes/ObjMode.cpp
    Modes/TreeMode.cpp
)

target_link_libraries(
    ViewportDemo
    PRIVATE
    Grain
)
