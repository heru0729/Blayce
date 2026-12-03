add_library(nexus_tui STATIC
    src/tui.cpp
)

target_link_libraries(nexus_tui
    PUBLIC
        NEXUS::Runtime
        NEXUS::Shared
    PRIVATE
        nexus_warnings
)

target_include_directories(nexus_tui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

add_executable(nexus
    src/main.cpp
)

target_link_libraries(nexus PRIVATE nexus_tui NEXUS::Runtime nexus_warnings)
if(WIN32)
    target_link_libraries(nexus PRIVATE shell32)
endif()
set_target_properties(nexus PROPERTIES OUTPUT_NAME nexus)
