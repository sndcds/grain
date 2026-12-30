add_executable(
    IconDemo
    main.cpp
    IconDemoWindow.cpp
)

target_link_libraries(
    IconDemo
    PRIVATE
    Grain
)
