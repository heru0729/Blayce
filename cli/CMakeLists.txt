add_executable(nexus
    src/main.cpp
)

target_link_libraries(nexus PRIVATE NEXUS::Runtime nexus_warnings)
if(WIN32)
    target_link_libraries(nexus PRIVATE shell32)
endif()
set_target_properties(nexus PROPERTIES OUTPUT_NAME nexus)
