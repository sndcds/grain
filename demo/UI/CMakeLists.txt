# window_demo

# add_executable(
#         window_demo
#         WindowDemo.cpp
# )

# target_link_libraries(
#         window_demo
#         PRIVATE
#         Grain
# )


# view_layout_demo

add_executable(
        view_layout_demo
        ViewLayoutDemo.cpp
)

target_link_libraries(
        view_layout_demo
        PRIVATE
        Grain
)

# focus_demo

add_executable(
        focus_demo
        FocusDemo.cpp
)

target_link_libraries(
        focus_demo
        PRIVATE
        Grain
)
