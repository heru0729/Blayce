add_executable(nexus_runtime_tests
    test_core.cpp
    test_error.cpp
    test_dtype_shape.cpp
    test_quant.cpp
    test_memory_tensor.cpp
    test_thread_pool.cpp
    test_cpu_ops.cpp
    test_gguf.cpp
    test_tokenizer.cpp
    test_qwen2.cpp
    test_sampling.cpp
    test_kv_cache.cpp
    test_transformer_math.cpp
    test_engine.cpp
    test_llama_layer.cpp
    test_reference_logits.cpp
    test_quant_matmul.cpp
    test_quantized_inference.cpp
    test_tinyllama.cpp
    test_gpu.cpp
    test_vulkan.cpp
    test_benchmark.cpp
    test_chat_template.cpp
    test_prefill.cpp
    test_multi_gpu.cpp
    test_memory_budget.cpp
    test_path.cpp
    test_fuzz_smoke.cpp
)

if(TARGET nexus_volk)
    target_sources(nexus_runtime_tests PRIVATE test_gpu_sampling.cpp)
endif()

if(TARGET nexus_api)
    target_sources(nexus_runtime_tests PRIVATE test_api_server.cpp
                                                test_generation_queue.cpp
                                                test_tool_calling.cpp)
    target_link_libraries(nexus_runtime_tests PRIVATE nexus_api ws2_32)
endif()

if(TARGET nexus_tui)
    add_executable(nexus_cli_tui_tests test_cli_tui.cpp)
    target_link_libraries(nexus_cli_tui_tests
        PRIVATE
            nexus_tui
            GTest::gtest
            GTest::gtest_main
            nexus_warnings
    )
    add_test(NAME CliTuiTest COMMAND nexus_cli_tui_tests)
    set_tests_properties(CliTuiTest PROPERTIES TIMEOUT 60)
endif()

if(TARGET nexus)
    add_test(NAME CliVersion COMMAND $<TARGET_FILE:nexus> version)
    set_tests_properties(CliVersion PROPERTIES TIMEOUT 30
        PASS_REGULAR_EXPRESSION "nexus 1\\.0")
    add_test(NAME CliStatus COMMAND $<TARGET_FILE:nexus> status)
    set_tests_properties(CliStatus PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "backend cpu")
    add_test(NAME CliHelpAliases COMMAND $<TARGET_FILE:nexus> help)
    set_tests_properties(CliHelpAliases PROPERTIES TIMEOUT 30
        PASS_REGULAR_EXPRESSION "Remove NEXUS")
    add_test(NAME CliInteractiveHelp COMMAND $<TARGET_FILE:nexus>
        --plain --help)
    set_tests_properties(CliInteractiveHelp PROPERTIES TIMEOUT 30
        PASS_REGULAR_EXPRESSION "NEXUS Interactive CLI")
    add_test(NAME CliRuntimeInfo COMMAND $<TARGET_FILE:nexus> runtime info)
    set_tests_properties(CliRuntimeInfo PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "NEXUS Runtime")
    add_test(NAME CliRuntimeMemory COMMAND $<TARGET_FILE:nexus> runtime memory)
    set_tests_properties(CliRuntimeMemory PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "Working set|working set|RAM")
    add_test(NAME CliHardware COMMAND $<TARGET_FILE:nexus> hardware)
    set_tests_properties(CliHardware PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "CPU")
    add_test(NAME CliBackendList COMMAND $<TARGET_FILE:nexus> backend list)
    set_tests_properties(CliBackendList PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "cpu")
    add_test(NAME CliGpuInfo COMMAND $<TARGET_FILE:nexus> gpu info)
    set_tests_properties(CliGpuInfo PROPERTIES TIMEOUT 60)
    add_test(NAME CliModelsList COMMAND $<TARGET_FILE:nexus> models list
        ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(CliModelsList PROPERTIES TIMEOUT 60)
    add_test(NAME CliRuntimeSelftest COMMAND $<TARGET_FILE:nexus> runtime selftest
        --threads 2)
    set_tests_properties(CliRuntimeSelftest PROPERTIES TIMEOUT 120
        PASS_REGULAR_EXPRESSION "GFLOP/s")
    add_test(NAME CliDoctor COMMAND $<TARGET_FILE:nexus> doctor)
    set_tests_properties(CliDoctor PROPERTIES TIMEOUT 60
        PASS_REGULAR_EXPRESSION "doctor: (PASS|FAIL)")
    add_test(NAME CliUninstallHelp COMMAND $<TARGET_FILE:nexus>
        uninstall --help)
    set_tests_properties(CliUninstallHelp PROPERTIES TIMEOUT 30
        PASS_REGULAR_EXPRESSION "Usage: nexus uninstall")
    add_test(NAME CliUninstallInvalid COMMAND $<TARGET_FILE:nexus>
        uninstall --not-an-option)
    set_tests_properties(CliUninstallInvalid PROPERTIES TIMEOUT 30
        WILL_FAIL TRUE)
    add_test(NAME CliSessions COMMAND $<TARGET_FILE:nexus> sessions)
    set_tests_properties(CliSessions PROPERTIES TIMEOUT 30
        PASS_REGULAR_EXPRESSION "Conversations:")
endif()

if(TARGET nexus_shared)
    add_executable(nexus_shared_tests test_shared_preferences.cpp)
    target_link_libraries(nexus_shared_tests
        PRIVATE
            NEXUS::Shared
            GTest::gtest
            GTest::gtest_main
            nexus_warnings
    )
    include(GoogleTest)
    gtest_discover_tests(nexus_shared_tests
        PROPERTIES TIMEOUT 60
    )
endif()

target_link_libraries(nexus_runtime_tests
    PRIVATE
        NEXUS::Runtime
        GTest::gtest
        GTest::gtest_main
)

target_include_directories(nexus_runtime_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/engine/src
)

include(GoogleTest)
gtest_discover_tests(nexus_runtime_tests
    PROPERTIES TIMEOUT 120
)
