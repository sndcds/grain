add_executable(
        raytracing_marcher_demo
        RaytracingMarcherDemo.cpp
)

target_link_libraries(
        raytracing_marcher_demo
        PRIVATE
        Grain
)
