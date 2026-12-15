cmake_minimum_required(VERSION 3.15)
project(trading_system LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
add_executable(trading_system_exe 
    src/main.cpp
)

include(CTest)
enable_testing()
if (BUILD_TESTING)
    add_subdirectory(external/googletest)
    add_executable(trading_system_test
        tests/spsc_buffer_test.cpp
    )
    target_link_libraries(trading_system_test gtest_main)
    include(GoogleTest)
    gtest_discover_tests(trading_system_test)
endif()