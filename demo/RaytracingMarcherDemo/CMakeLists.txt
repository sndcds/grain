add_executable(
        raytracing_mixed_scene_demo
        RaytracingMixedSceneDemo.cpp
)

target_link_libraries(
        raytracing_mixed_scene_demo
        PRIVATE
        Grain
)
