cmake_minimum_required(VERSION 3.20)
set(version_file "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_file}")
file(READ "${version_file}" version_text)
string(STRIP "${version_text}" version_text)
if(NOT version_text MATCHES "^(0|[1-9][0-9]*)[.](0|[1-9][0-9]*)[.](0|[1-9][0-9]*)$")
    message(FATAL_ERROR "VERSION must contain major.minor.patch")
endif()
string(REPLACE "." ";" version_parts "${version_text}")
foreach(part IN LISTS version_parts)
    if(part GREATER 65535)
        message(FATAL_ERROR "VERSION component exceeds 65535")
    endif()
endforeach()
project(MouseSide VERSION "${version_text}" LANGUAGES CXX RC)

set(RES "${CMAKE_CURRENT_SOURCE_DIR}/resources")
set(GEN "${CMAKE_CURRENT_BINARY_DIR}/generated")
string(REPLACE "." "," VERSION_TUPLE "${PROJECT_VERSION}.0")
configure_file(cmake/MouseSideVersion.h.in generated/MouseSideVersion.h @ONLY)
configure_file(resources/app.manifest.in generated/app.manifest @ONLY)
configure_file(resources/app.rc.in generated/app.rc @ONLY)
set(APP_RC "${GEN}/app.rc")
set_property(SOURCE "${APP_RC}" PROPERTY OBJECT_DEPENDS
    "${RES}/app.ico;${RES}/app_paused.ico;${GEN}/app.manifest")
set(APP_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/src/core" "${CMAKE_CURRENT_SOURCE_DIR}/src/ui" "${CMAKE_CURRENT_SOURCE_DIR}/src/platform" "${CMAKE_CURRENT_SOURCE_DIR}/src" "${RES}" "${GEN}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# MSVC：静态链接运行时，避免依赖 VC 运行库（单文件、免安装）
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(MOUSESIDE_SOURCES
    src/main.cpp
    src/platform/Startup.cpp
    src/core/Config.cpp
    src/core/KeyMapper.cpp
    src/core/MouseHook.cpp
    src/ui/ShortcutRecorder.cpp
    src/ui/Drawing.cpp
    src/ui/SettingsWindow.cpp
    src/platform/TrayUI.cpp
    "${APP_RC}"
)

set(MOUSESIDE_HEADERS
    src/Common.h
    src/core/Config.h
    src/core/KeyMapper.h
    src/core/MouseHook.h
    src/ui/SettingsWindow.h
    src/platform/TrayUI.h
    resources/resource.h
)

add_executable(MouseSide WIN32 ${MOUSESIDE_SOURCES} ${MOUSESIDE_HEADERS})

target_include_directories(MouseSide PRIVATE
    ${APP_INCLUDES}
)

target_compile_definitions(MouseSide PRIVATE
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    UNICODE
    _UNICODE
)

target_link_libraries(MouseSide PRIVATE
    dwmapi
    user32
    gdi32
    gdiplus
    shell32
    ole32
    advapi32
    comctl32
    shlwapi
)

if(MSVC)
    target_compile_options(MouseSide PRIVATE /utf-8 /W4 /permissive- /Zc:__cplusplus)
    target_compile_options(MouseSide PRIVATE
        $<$<CONFIG:Release>:/O2> $<$<CONFIG:Release>:/Gy> $<$<CONFIG:Release>:/GF>)
    target_link_options(MouseSide PRIVATE /MANIFEST:NO
        $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
else()
    target_compile_options(MouseSide PRIVATE -Wall -Wextra -municode)
    target_link_options(MouseSide PRIVATE -municode)
    if(MINGW)
        # 静态链接，单文件 EXE 无需额外 DLL
        target_link_options(MouseSide PRIVATE -static -static-libgcc -static-libstdc++)
        if(CMAKE_BUILD_TYPE STREQUAL "Release")
            target_link_options(MouseSide PRIVATE -s)
        endif()
    endif()
endif()

set_target_properties(MouseSide PROPERTIES
    OUTPUT_NAME "MouseSide"
    WIN32_EXECUTABLE TRUE
)

# 安装：默认把可执行文件放到 install/bin
install(TARGETS MouseSide RUNTIME DESTINATION bin)

# Regression tests use the real source and isolate desktop/input OS boundaries.
include(CTest)
if(BUILD_TESTING)
    add_executable(MouseSideRegression tests/regression.cpp "${APP_RC}")
    target_include_directories(MouseSideRegression PRIVATE ${APP_INCLUDES})
    target_compile_definitions(MouseSideRegression PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_link_libraries(MouseSideRegression PRIVATE dwmapi user32 gdi32 gdiplus shell32 ole32 advapi32 comctl32 shlwapi)
    if(MSVC)
        target_link_options(MouseSideRegression PRIVATE /MANIFEST:NO)
        target_compile_options(MouseSideRegression PRIVATE /utf-8 /W4 /permissive-)
    else()
        target_compile_options(MouseSideRegression PRIVATE -Wall -Wextra)
        target_link_options(MouseSideRegression PRIVATE -municode -static -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME MouseSideRegression COMMAND MouseSideRegression)
endif()
