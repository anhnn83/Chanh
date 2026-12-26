cmake_minimum_required(VERSION 3.20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(chanh LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Static library: vikey_engine (từ third_party/vikey_engine)
# ---------------------------------------------------------------------------
set(VIKEY_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vikey_engine")
add_library(vikey_engine STATIC
    "${VIKEY_ENGINE_DIR}/Engine.cpp"
    "${VIKEY_ENGINE_DIR}/Vietnamese.cpp"
    "${VIKEY_ENGINE_DIR}/SmartSwitchKey.cpp"
    "${VIKEY_ENGINE_DIR}/Driver.cpp"
)
target_include_directories(vikey_engine PUBLIC
    "${VIKEY_ENGINE_DIR}"
    "${VIKEY_ENGINE_DIR}/platforms"
)
set_property(TARGET vikey_engine PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    target_compile_options(vikey_engine PRIVATE
        /utf-8
        /W0
        /EHsc
        $<$<CONFIG:Release>:/O2>
        /bigobj
    )
    target_compile_definitions(vikey_engine PUBLIC
        _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        _CRT_SECURE_NO_WARNINGS
    )
endif()

# ---------------------------------------------------------------------------
# Sources (vikey_engine + Phase 2 offline Win32 layer)
# ---------------------------------------------------------------------------
set(SOURCES
    src/main.cpp
    src/AppSettings.cpp
    src/ChanhEngine.cpp
    src/InputInjector.cpp
    src/KeyboardHookManager.cpp
    src/MacroManager.cpp
    src/PasswordGuard.cpp
    src/SettingsUI.cpp
    src/ExcludeManager.cpp
    resource.rc
)

add_executable(chanh WIN32 ${SOURCES})

target_include_directories(chanh PRIVATE src)

# ---------------------------------------------------------------------------
# Cấu hình MSVC Runtime Library
# Dùng Static CRT (/MT) để file .exe tự do chạy trên máy khác mà không cần cài VC Redist
# ---------------------------------------------------------------------------
set_property(TARGET chanh PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# Compiler + linker flags (MSVC)
# Đã dọn dẹp các cờ cấm thư viện chuẩn, cho phép dùng C++ STL thoải mái
# ---------------------------------------------------------------------------
if(MSVC)
    target_compile_options(chanh PRIVATE
        /W3
        /EHsc
        $<$<CONFIG:Release>:/O2>
        /DUNICODE /D_UNICODE
        /DWIN32 /D_WINDOWS
        /utf-8
    )

    target_link_options(chanh PRIVATE
        /SUBSYSTEM:WINDOWS
        $<$<CONFIG:Release>:/OPT:REF>
        $<$<CONFIG:Release>:/OPT:ICF>
        /machine:x64
    )

    # Win32 API Standard Libraries (100% offline, zero network libs)
    target_link_libraries(chanh PRIVATE
        vikey_engine
        kernel32.lib
        user32.lib
        gdi32.lib
        shell32.lib
        advapi32.lib
        comctl32.lib
        ole32.lib
        oleaut32.lib
    )
endif()