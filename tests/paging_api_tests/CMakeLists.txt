add_executable(paging_api_tests)

target_sources(paging_api_tests
    PRIVATE
        api_tests.cpp
)

target_link_libraries(paging_api_tests
    PRIVATE
        Paging_Algorithm_lib
        GTest::gtest_main
)

gtest_discover_tests(paging_api_tests
    PROPERTIES
        LABELS "api"
)

find_package(Threads REQUIRED)

target_link_libraries(paging_api_tests
    PRIVATE
        Paging_Algorithm_lib
        GTest::gtest_main
        Threads::Threads
)