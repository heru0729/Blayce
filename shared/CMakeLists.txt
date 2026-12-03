add_library(nexus_shared STATIC
    src/preferences.cpp
    src/model_catalog.cpp
    src/context.cpp
    src/hardware.cpp
)

target_include_directories(nexus_shared
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(nexus_shared
    PRIVATE
        nexus_warnings
)

add_library(NEXUS::Shared ALIAS nexus_shared)
