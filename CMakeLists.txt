# cmake -S . -B build
# cmake --build build --config Release

cmake_minimum_required( VERSION 3.20 )
project( "KANISHK_CHEAT" LANGUAGES CXX RC )

if( NOT WIN32 )
    message( FATAL_ERROR "KANISHK CHEAT apps are Windows programs (Win32 and DirectX 11)." )
endif( )

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" )

add_executable( "DICTATORS" WIN32
    src/samayui..cpp
    src/silkui/runtime.cpp
    src/silkui/blur.cpp
    src/silkui/image.cpp
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/imgui_impl_dx11.cpp
    vendor/imgui/imgui_impl_win32.cpp
    src/ui/ui.cpp
    src/ui/pages.cpp
    src/ui/widgets.cpp
    src/ui/assets.cpp
    src/ui/fonts.cpp
    src/auth/keyauth.cpp
    src/esp_settings.cpp
    src/overlay.cpp
    src/esp/esp_data.cpp
    src/esp/silent_aim.cpp
    src/esp/namegun.cpp
    src/kernel/kernel_bridge.cpp
    src/kernel/kernel_structs.cpp
    src/kernel/maps_service.cpp
    src/kernel/memoryengine.cpp
    src/kernel/memory_platform.cpp
    src/kernel/gva_memory_bridge.cpp
    resources.rc
)

set_target_properties( "DICTATORS" PROPERTIES OUTPUT_NAME "DICTATORS" )

target_include_directories( "DICTATORS" PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel
    ${CMAKE_CURRENT_SOURCE_DIR}/src/esp
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/imgui
)

target_compile_definitions( "KANISHK_CHEAT" PRIVATE _WINDOWS NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE )

if( MSVC )
    target_compile_options( "KANISHK_CHEAT" PRIVATE /W3 /sdl /permissive- /MP /utf-8 )
endif( )

if( MINGW )
    target_link_options( "KANISHK_CHEAT" PRIVATE -static -static-libgcc -static-libstdc++ )
    target_compile_options( "KANISHK_CHEAT" PRIVATE -Wno-attributes -Wno-conversion-null )
endif( )

target_link_libraries( "KANISHK_CHEAT" PRIVATE
    d3d11
    d3dcompiler
    dxgi
    dwmapi
    gdi32
    winmm
    ws2_32
    windowscodecs
    wininet
    advapi32
    shell32
    ole32
    uuid
)
