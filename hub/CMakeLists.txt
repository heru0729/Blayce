if(WIN32)
    enable_language(RC)
endif()

add_library(nexus_hub_core STATIC
    src/hub_settings.cpp
    src/model_store.cpp
    src/download_manager.cpp
)

target_link_libraries(nexus_hub_core
    PUBLIC
        nexus_runtime
        NEXUS::Shared
    PRIVATE
        winhttp
        bcrypt
)

target_compile_definitions(nexus_hub_core
    PUBLIC
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
)

add_executable(nexus_hub WIN32
    src/main.cpp
    hub.rc
)

target_link_libraries(nexus_hub
    PRIVATE
        nexus_hub_core
        comctl32
        comdlg32
        imm32
        shell32
        shlwapi
        uxtheme
        dwmapi
        ole32
        uuid
)

if(TARGET nexus_api)
    target_link_libraries(nexus_hub PRIVATE nexus_api)
    target_compile_definitions(nexus_hub PRIVATE NEXUS_HUB_HAS_TOOLS=1)
endif()

if(MINGW)
    target_link_options(nexus_hub PRIVATE -municode)
endif()

if(MSVC)
    target_compile_options(nexus_hub PRIVATE /utf-8)
endif()

set_target_properties(nexus_hub PROPERTIES
    OUTPUT_NAME "NEXUSHub"
)

if(TARGET nexus-server)
    add_custom_command(TARGET nexus_hub POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:nexus-server> $<TARGET_FILE_DIR:nexus_hub>
        COMMENT "Copy nexus-server next to NEXUSHub for API-page tests"
    )
endif()

if(NEXUS_BUILD_TESTS AND TARGET GTest::gtest_main)
    add_executable(nexus_hub_tests
        tests/test_hub_core.cpp
    )
    target_link_libraries(nexus_hub_tests
        PRIVATE
            nexus_hub_core
            GTest::gtest
            GTest::gtest_main
    )
    target_include_directories(nexus_hub_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
    include(GoogleTest)
    gtest_discover_tests(nexus_hub_tests
        PROPERTIES TIMEOUT 120
    )

    add_executable(nexus_hub_ui_tests tests/test_hub_ui.cpp)
    target_link_libraries(nexus_hub_ui_tests
        PRIVATE
            GTest::gtest
            GTest::gtest_main
            comctl32
    )
    add_test(NAME HubUiTest COMMAND nexus_hub_ui_tests)
    set_tests_properties(HubUiTest PROPERTIES TIMEOUT 90
        ENVIRONMENT "NEXUS_HUB_LANG=en")

    add_executable(nexus_hub_surface_tests tests/test_hub_surface.cpp)
    target_link_libraries(nexus_hub_surface_tests
        PRIVATE
            GTest::gtest
            GTest::gtest_main
            comctl32
    )
    add_test(NAME HubSurfaceTest COMMAND nexus_hub_surface_tests)
    set_tests_properties(HubSurfaceTest PROPERTIES TIMEOUT 90
        ENVIRONMENT "NEXUS_HUB_LANG=en")
endif()
