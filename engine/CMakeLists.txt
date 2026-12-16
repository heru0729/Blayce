find_package(Threads REQUIRED)

add_library(nexus_runtime STATIC
    src/core/version.cpp
    src/core/error.cpp
    src/core/log.cpp
    src/core/thread_pool.cpp
    src/core/cpu.cpp
    src/core/system.cpp
    src/core/mapped_file.cpp
    src/core/multi_gpu.cpp
    src/core/gpu_memory.cpp
    src/core/path.cpp
    src/tensor/shape.cpp
    src/tensor/dtype.cpp
    src/tensor/quant.cpp
    src/tensor/memory_pool.cpp
    src/tensor/tensor.cpp
    src/tokenizer/sentencepiece_tokenizer.cpp
    src/tokenizer/gpt2_bpe_tokenizer.cpp
    src/tokenizer/tokenizer_factory.cpp
    src/tokenizer/chat_template.cpp
    src/sampling/sampler.cpp
    src/kv_cache/kv_cache.cpp
    src/speculative/speculative.cpp
    src/transformer/attention.cpp
    src/transformer/llama_model.cpp
    src/engine/engine.cpp
    src/engine/benchmark.cpp
    src/backend/cpu/cpu_backend.cpp
    src/backend/backends.cpp
    src/backend/cpu/kernels_scalar.cpp
    src/backend/cpu/kernels_avx2.cpp
    src/backend/cpu/kernels_quant_scalar.cpp
    src/backend/cpu/kernels_quant_avx2.cpp
    src/backend/cpu/ops.cpp
    src/gguf/registry.cpp
    src/gguf/gguf_reader.cpp
    src/gguf/gguf_model.cpp
)

set(NEXUS_VULKAN_HEADERS
    "${PROJECT_SOURCE_DIR}/third_party/vulkan-headers/include")
set(NEXUS_VOLK_DIR
    "${PROJECT_SOURCE_DIR}/third_party/volk")
if(NEXUS_ENABLE_VULKAN AND
   EXISTS "${NEXUS_VULKAN_HEADERS}/vulkan/vulkan.h" AND
   EXISTS "${NEXUS_VOLK_DIR}/volk.c")
    if(NOT TARGET nexus_volk)
        add_library(nexus_volk STATIC "${NEXUS_VOLK_DIR}/volk.c")
        target_include_directories(nexus_volk PUBLIC
            "${NEXUS_VULKAN_HEADERS}"
            "${NEXUS_VOLK_DIR}")
        if(NOT MSVC)
            target_compile_options(nexus_volk PRIVATE -w)
        endif()
    endif()
    target_sources(nexus_runtime PRIVATE
        src/vulkan/vulkan_backend.cpp
        src/vulkan/vulkan_compute.cpp
        src/transformer/gpu_llama.cpp)
    target_include_directories(nexus_runtime PRIVATE
        "${NEXUS_VULKAN_HEADERS}"
        "${NEXUS_VOLK_DIR}")
    target_compile_definitions(nexus_runtime PRIVATE NEXUS_HAS_VULKAN=1)
    target_link_libraries(nexus_runtime PRIVATE nexus_volk)
else()
    target_sources(nexus_runtime PRIVATE
        src/vulkan/vulkan_stub.cpp
        src/vulkan/vulkan_compute_stub.cpp)
endif()

add_library(NEXUS::Runtime ALIAS nexus_runtime)

target_include_directories(nexus_runtime
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(nexus_runtime
    PUBLIC
        nexus_warnings
        Threads::Threads
)

if(WIN32)
    target_link_libraries(nexus_runtime PRIVATE psapi dxgi ole32)
endif()

if(MSVC)
    target_compile_options(nexus_runtime PRIVATE /utf-8)
endif()

# AVX2 kernels live in their own translation unit so the rest of the library
# remains runnable on CPUs without AVX2. Dispatch happens at runtime.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86_64|AMD64|amd64|i[3-6]86)")
    if(MSVC)
        set_source_files_properties(
            src/backend/cpu/kernels_avx2.cpp
            src/backend/cpu/kernels_quant_avx2.cpp
            PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    else()
        set_source_files_properties(
            src/backend/cpu/kernels_avx2.cpp
            src/backend/cpu/kernels_quant_avx2.cpp
            PROPERTIES COMPILE_OPTIONS "-mavx2;-mfma")
    endif()
endif()

set_target_properties(nexus_runtime PROPERTIES
    OUTPUT_NAME nexus_runtime
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
)
