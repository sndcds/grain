add_executable(
        raytracing_demo
        RaytracingDemo.cpp
)

target_link_libraries(
        raytracing_demo
        PRIVATE
        Grain
)