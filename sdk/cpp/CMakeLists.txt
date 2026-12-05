add_library(nexus_sdk_cpp STATIC
    src/json.cpp
    src/client.cpp
)
target_include_directories(nexus_sdk_cpp
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
find_package(Threads REQUIRED)
target_link_libraries(nexus_sdk_cpp
    PUBLIC
        $<$<PLATFORM_ID:Windows>:winhttp>
        Threads::Threads
    PRIVATE
        nexus_warnings
)
add_library(NEXUS::CppSdk ALIAS nexus_sdk_cpp)

add_executable(nexus_sdk_cpp_example examples/chat.cpp)
target_link_libraries(nexus_sdk_cpp_example PRIVATE nexus_sdk_cpp)

if(NEXUS_BUILD_TESTS)
    add_executable(nexus_sdk_cpp_tests tests/test_client.cpp)
    target_link_libraries(nexus_sdk_cpp_tests
        PRIVATE
            nexus_sdk_cpp
            GTest::gtest
            GTest::gtest_main
            $<$<PLATFORM_ID:Windows>:ws2_32>
            nexus_warnings
    )
    include(GoogleTest)
    gtest_discover_tests(nexus_sdk_cpp_tests
        PROPERTIES TIMEOUT 60
    )
endif()
