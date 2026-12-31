add_executable(
    VectorDraw
    main.cpp
    VectorDrawApp.cpp
    VectorDrawTheme.cpp
    MenuBar.cpp
    Sidebar.cpp
    DrawingArea.cpp
    ToolPanel.cpp
)

target_link_libraries(
    VectorDraw
    PRIVATE
    Grain
)
