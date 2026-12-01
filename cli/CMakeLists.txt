add_executable(nexus
    src/main.cpp
)

target_link_libraries(nexus PRIVATE NEXUS::Runtime)
if(WIN32)
    target_link_libraries(nexus PRIVATE shell32)
endif()
target_compile_definitions(nexus PRIVATE
    NEXUS_VERSION_STRING="${PROJECT_VERSION}-dev"
)

set_target_properties(nexus PROPERTIES OUTPUT_NAME nexus)
