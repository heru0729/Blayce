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
