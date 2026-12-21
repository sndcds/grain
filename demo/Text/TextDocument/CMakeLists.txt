add_executable(
        TextDocumentDemo
        TextDocumentDemo.cpp
)

target_link_libraries(
        TextDocumentDemo
        PRIVATE
        Grain
)