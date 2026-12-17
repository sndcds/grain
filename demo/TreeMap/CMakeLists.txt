# Add to demo/Image/CMakeLists.txt

# TreeMapDemo
add_executable(
        image_treemap_demo
        TreeMapDemo.cpp
)

target_link_libraries(
        image_treemap_demo
        PRIVATE
        Grain
)


# TreeMapHeaderFilesDemo
add_executable(
        image_treemap_header_files_demo
        TreeMapHeaderFilesDemo.cpp
)

target_link_libraries(
        image_treemap_header_files_demo
        PRIVATE
        Grain
)
