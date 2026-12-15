# nexus-tray: Windows system-tray resident launcher (Win32 API only).
# The root CMakeLists only adds this directory on Windows.
if(NOT WIN32)
    return()
endif()

# Embed the shared application icon. The .rc is generated so the icon path
# is absolute: rc.exe and windres disagree on how relative paths in a
# resource script are resolved.
get_filename_component(NEXUS_ICON_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/../assets/nexus.ico" ABSOLUTE)
file(TO_CMAKE_PATH "${NEXUS_ICON_PATH}" NEXUS_ICON_PATH)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus-tray.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/nexus-tray.rc"
    @ONLY)

add_executable(nexus-tray WIN32
    main.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/nexus-tray.rc")
target_compile_definitions(nexus-tray PRIVATE
    UNICODE
    _UNICODE
    WINVER=0x0601
    _WIN32_WINNT=0x0601
    _WIN32_IE=0x0600)
target_link_libraries(nexus-tray PRIVATE
    nexus_warnings
    shell32
    user32
    advapi32
    ws2_32)
set_target_properties(nexus-tray PROPERTIES OUTPUT_NAME nexus-tray)
