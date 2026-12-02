if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "NEXUS_BUILD_FUZZERS requires Clang/libFuzzer")
endif()

add_executable(nexus_fuzz_json
    fuzz_json.cpp
    ${PROJECT_SOURCE_DIR}/server/src/json.cpp)
target_include_directories(nexus_fuzz_json PRIVATE
    ${PROJECT_SOURCE_DIR}/server/src)
target_compile_options(nexus_fuzz_json PRIVATE
    -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
target_link_options(nexus_fuzz_json PRIVATE
    -fsanitize=fuzzer,address,undefined)

add_executable(nexus_fuzz_gguf fuzz_gguf.cpp)
target_link_libraries(nexus_fuzz_gguf PRIVATE NEXUS::Runtime)
target_compile_options(nexus_fuzz_gguf PRIVATE
    -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
target_link_options(nexus_fuzz_gguf PRIVATE
    -fsanitize=fuzzer,address,undefined)
