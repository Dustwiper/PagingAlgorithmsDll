add_executable(paging_api_demo)

target_sources(paging_api_demo
    PRIVATE
        demo_api.c
)

target_link_libraries(paging_api_demo
    PRIVATE
        Paging_Algorithm_lib    
)

target_compile_options(paging_api_demo
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic  
)


