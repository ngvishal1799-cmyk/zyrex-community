FROM node:20-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    g++-mingw-w64-x86-64 \
    mingw-w64-tools \
    && ln -sf /usr/x86_64-w64-mingw32/include/windows.h /usr/x86_64-w64-mingw32/include/Windows.h \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

# Precompile all static modules with the exact container MinGW-w64 GCC-POSIX toolchain (fixes ABI mismatch)
RUN rm -rf build_obj && mkdir -p build_obj && \
    x86_64-w64-mingw32-windres resources.rc -O coff -o build_obj/resources.res && \
    FLAGS="-std=c++20 -O1 -Wno-attributes -Wno-conversion-null -Wno-write-strings -D_WINDOWS -DNOMINMAX -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE -Isrc -Isrc/ui -Isrc/kernel -Isrc/esp -Ivendor/imgui" && \
    for f in \
        src/silkui/runtime.cpp src/silkui/blur.cpp src/silkui/image.cpp \
        vendor/imgui/imgui.cpp vendor/imgui/imgui_draw.cpp vendor/imgui/imgui_tables.cpp \
        vendor/imgui/imgui_widgets.cpp vendor/imgui/imgui_impl_dx11.cpp vendor/imgui/imgui_impl_win32.cpp \
        src/ui/pages.cpp src/ui/widgets.cpp src/ui/assets.cpp src/ui/fonts.cpp \
        src/auth/keyauth.cpp src/esp_settings.cpp src/overlay.cpp \
        src/esp/esp_data.cpp src/esp/silent_aim.cpp src/esp/namegun.cpp \
        src/kernel/kernel_bridge.cpp src/kernel/kernel_structs.cpp src/kernel/maps_service.cpp \
        src/kernel/memoryengine.cpp src/kernel/memory_platform.cpp src/kernel/gva_memory_bridge.cpp; \
    do \
        out="build_obj/$(echo "$f" | tr '/.' '__').o"; \
        x86_64-w64-mingw32-g++-posix -c "$f" -o "$out" $FLAGS || exit 1; \
    done && \
    x86_64-w64-mingw32-g++-posix -c src/ui/ui.cpp -o build_obj/src_ui_ui_cpp.o $FLAGS && \
    x86_64-w64-mingw32-g++-posix -c src/samayui..cpp -o build_obj/src_samayui__cpp.o $FLAGS && \
    mkdir -p /app/template && \
    x86_64-w64-mingw32-g++-posix build_obj/*.o build_obj/resources.res -o /app/template/DICTATORS.exe -mwindows -static -static-libgcc -static-libstdc++ -ld3d11 -ld3dcompiler -ldxgi -ldwmapi -lgdi32 -lwinmm -lws2_32 -lwindowscodecs -lwininet -ladvapi32 -lshell32 -lole32 -luuid

ENV PORT=5000
EXPOSE 5000

CMD ["node", "web_platform/server.js"]
