add_executable(
        raytracing_demo
        RaytracingBasicDemo.cpp
)

target_link_libraries(
        raytracing_demo
        PRIVATE
        Grain
)