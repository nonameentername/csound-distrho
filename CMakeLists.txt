cmake_minimum_required(VERSION 3.15)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

set(VCPKG_FEATURE_FLAGS versions)
set(X_VCPKG_APPLOCAL_DEPS_INSTALL ON)
set(VCPKG_OVERLAY_TRIPLETS ${CMAKE_CURRENT_SOURCE_DIR}/platform/vcpkg/triplets)
set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/modules/vcpkg/scripts/buildsystems/vcpkg.cmake CACHE STRING "Vcpkg toolchain file")

if(OSXCROSS_TARGET)
    if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
        set(VCPKG_TARGET_TRIPLET "x64-osxcross")
        set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/platform/osxcross/osx-x86_64.cmake)
    elseif(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
        set(VCPKG_TARGET_TRIPLET "arm64-osxcross")
        set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/platform/osxcross/osx-arm64.cmake)
    endif()

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DDEBUG")
    endif()
elseif (CMAKE_SYSTEM_NAME STREQUAL "MinGW" AND UNIX)
    set(VCPKG_TARGET_TRIPLET "x64-mingw-static")
    set(VCPKG_INSTALL_OPTIONS "--allow-unsupported")
    set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/modules/vcpkg/scripts/toolchains/mingw.cmake)
    set(VCPKG_CMAKE_SYSTEM_NAME MinGW)
    set(VCPKG_TARGET_ARCHITECTURE x64)

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DDEBUG")
    endif()
elseif(UNIX)
    set(VCPKG_TARGET_TRIPLET "x64-linux")

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DDEBUG")
    endif()
endif()

message(STATUS "VCPKG_TARGET_TRIPLET: ${VCPKG_TARGET_TRIPLET}")
message(STATUS "CMAKE_TOOLCHAIN_FILE: ${CMAKE_TOOLCHAIN_FILE}")

project(csound-distrho VERSION 0.1.0)

if(CMAKE_CROSSCOMPILING)
    set(CMAKE_CROSSCOMPILING_EMULATOR echo)
endif()

set(CMAKE_POLICY_DEFAULT_CMP0063 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0069 NEW)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN TRUE)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DDISTRHO_NAMESPACE=CsoundDISTRHO -DDGL_NAMESPACE=CsoundDGL")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_ASAN "Enable AddressSanitizer (address,undefined)" OFF)
set(CSOUND_PREFIX "" CACHE PATH "Path to installed Csound prefix")

if(NOT CSOUND_PREFIX)
    string(TOLOWER "${CMAKE_BUILD_TYPE}" BUILD_TYPE_LOWER)
    if(OSXCROSS_TARGET)
        set(CSOUND_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/build/csound/osxcross-${CMAKE_OSX_ARCHITECTURES}/${BUILD_TYPE_LOWER}")
    elseif(MINGW)
        set(CSOUND_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/build/csound/windows/${BUILD_TYPE_LOWER}")
    else()
        set(CSOUND_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/build/csound/linux/${BUILD_TYPE_LOWER}")
    endif()
endif()

message(STATUS "CSOUND_PREFIX: ${CSOUND_PREFIX}")

add_subdirectory(modules/dpf)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS json)

set(PLUGIN_FORMATS lv2 vst3)

if(NOT APPLE)
    list(APPEND PLUGIN_FORMATS jack)
endif()

dpf_add_plugin(csound-distrho
    TARGETS ${PLUGIN_FORMATS}
    NO_SHARED_RESOURCES
    UI_TYPE opengl
    NO_USE_FILE_BROWSER
    FILES_DSP
        src/csound_distrho_plugin.cpp
        src/csound_distrho_utils.cpp
        src/csound_distrho_plugin_info.cpp
        src/godot_distrho_dynamic_info.cpp
    FILES_UI
        src/csound_distrho_gui_widget.cpp
        src/csound_distrho_ui.cpp
        src/csound_distrho_utils.cpp
        src/csound_distrho_plugin_info.cpp
        src/godot_distrho_dynamic_info.cpp
)

target_compile_definitions(dgl-opengl PUBLIC
    DGL_NAMESPACE=CsoundDGL
    DGL_WINDOWS_ICON_ID=401
    NVG_FONT_TEXTURE_FLAGS=NVG_IMAGE_NEAREST
)

target_include_directories(csound-distrho PUBLIC
    src
    ${CMAKE_BINARY_DIR}
)

if(OSXCROSS_TARGET OR APPLE)
    target_include_directories(csound-distrho PUBLIC
        "${CSOUND_PREFIX}/Library/Frameworks/CsoundLib64.framework/Headers"
    )
    target_link_options(csound-distrho PUBLIC
        "-F${CSOUND_PREFIX}/Library/Frameworks"
        "-Wl,-rpath,@loader_path"
        "-Wl,-rpath,@loader_path/../Frameworks"
    )
    target_link_libraries(csound-distrho PUBLIC
        "-framework CsoundLib64"
    )
elseif(MINGW)
    target_include_directories(csound-distrho PUBLIC
        "${CSOUND_PREFIX}/include/csound"
    )
    target_link_directories(csound-distrho PUBLIC
        "${CSOUND_PREFIX}/lib"
    )
    target_link_libraries(csound-distrho PUBLIC
        csound7_64
    )
else()
    if(EXISTS "${CSOUND_PREFIX}/lib64")
        set(CSOUND_LIB_DIR "${CSOUND_PREFIX}/lib64")
    else()
        set(CSOUND_LIB_DIR "${CSOUND_PREFIX}/lib")
    endif()

    target_include_directories(csound-distrho PUBLIC
        "${CSOUND_PREFIX}/include/csound"
    )
    target_link_directories(csound-distrho PUBLIC
        "${CSOUND_LIB_DIR}"
    )
    target_link_options(csound-distrho PUBLIC
        "-Wl,-rpath,$ORIGIN"
        "-Wl,-rpath,${CSOUND_LIB_DIR}"
    )
    target_link_libraries(csound-distrho PUBLIC
        csound64
    )
endif()

target_link_libraries(csound-distrho PUBLIC
    ${CMAKE_THREAD_LIBS_INIT}
    Boost::json
)

if(ENABLE_ASAN AND UNIX)
    message(STATUS "Building with AddressSanitizer instrumentation")
    target_compile_options(csound-distrho PRIVATE -fsanitize=address -fno-omit-frame-pointer -g)
    target_link_options(csound-distrho PRIVATE -fsanitize=address)
endif()
