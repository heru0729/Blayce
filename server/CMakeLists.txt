add_library(nexus_api STATIC
    src/generation_queue.cpp
    src/json.cpp
    src/json_schema.cpp
    src/tool_calling.cpp
    src/http_server.cpp
    src/gui_api.cpp
    src/catalog_download.cpp
    src/app_update.cpp
    src/server_settings.cpp
    src/usage_stats.cpp
    src/backup_manager.cpp
)
target_link_libraries(nexus_api
    PUBLIC NEXUS::Runtime NEXUS::Shared
    PRIVATE ws2_32
    # LAN address enumeration (GetAdaptersAddresses).
    PRIVATE $<$<PLATFORM_ID:Windows>:iphlpapi>
    # Catalog downloads use the OS WinHTTP stack; no external dependency.
    PRIVATE $<$<PLATFORM_ID:Windows>:winhttp>
)
target_include_directories(nexus_api PUBLIC src)
target_link_libraries(nexus_api PRIVATE nexus_warnings)

add_executable(nexus-server src/main.cpp)
target_link_libraries(nexus-server PRIVATE nexus_api NEXUS::Shared nexus_warnings shell32)
set_target_properties(nexus-server PROPERTIES OUTPUT_NAME nexus-server)
