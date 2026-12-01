add_executable(nexus
    src/main.cpp
)

target_link_libraries(nexus PRIVATE NEXUS::Runtime)
target_compile_definitions(nexus PRIVATE
    NEXUS_VERSION_STRING="${PROJECT_VERSION}-rc.3"
)

set_target_properties(nexus PROPERTIES OUTPUT_NAME nexus)
