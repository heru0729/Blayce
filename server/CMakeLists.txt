add_library(nexus_api STATIC
    src/generation_queue.cpp
    src/json.cpp
    src/json_schema.cpp
    src/tool_calling.cpp
    src/http_server.cpp
    src/gui_api.cpp
)
target_link_libraries(nexus_api
    PUBLIC NEXUS::Runtime
    PRIVATE ws2_32 NEXUS::Shared
)
target_include_directories(nexus_api PUBLIC src)
target_link_libraries(nexus_api PRIVATE nexus_warnings)

add_executable(nexus-server src/main.cpp)
target_link_libraries(nexus-server PRIVATE nexus_api nexus_warnings shell32)
set_target_properties(nexus-server PROPERTIES OUTPUT_NAME nexus-server)
