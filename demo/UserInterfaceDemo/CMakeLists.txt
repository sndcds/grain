add_executable(
        user_interface_demo
        main.cpp
        Demo.cpp
        DemoStyles.cpp
        ContentPage.cpp
        Pages/LabelPage.cpp
        Pages/ButtonPage.cpp
        Pages/CheckBoxPage.cpp
        Pages/RadioButtonPage.cpp
        Pages/SliderPage.cpp
        Pages/AngleDialPage.cpp
        Pages/KnobPage.cpp
        Pages/GradientControlPage.cpp
        Pages/ProgressIndicatorPage.cpp
)

target_include_directories(
        user_interface_demo
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        user_interface_demo
        PRIVATE
        Grain
)
