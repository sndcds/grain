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

# popup_demo

add_executable(
        popup_demo
        PopupDemo.cpp
)

target_link_libraries(
        popup_demo
        PRIVATE
        Grain
)

# component_state_demo

add_executable(
        component_state_demo
        ComponentStateDemo.cpp
)

target_link_libraries(
        component_state_demo
        PRIVATE
        Grain
)

# text_field_demo

add_executable(
        text_field_demo
        TextFieldDemo.cpp
)

target_link_libraries(
        text_field_demo
        PRIVATE
        Grain
)
