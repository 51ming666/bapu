cmake_minimum_required(VERSION 3.16)

project(BapuTranscription VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ═══════════════════════════════════════════════════════════════
#  MinGW-specific fixes for Windows
# ═══════════════════════════════════════════════════════════════
if(MINGW)
    # 使用动态链接运行时库（避免fprintf等符号链接错误）
    # 注意：不使用-static-libgcc，让MinGW自动处理C运行时库
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mthreads")
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ═══════════════════════════════════════════════════════════════
#  Find Qt6 - Auto-detect common installation paths
# ═══════════════════════════════════════════════════════════════
if(NOT DEFINED CMAKE_PREFIX_PATH AND WIN32)
    # Auto-detect Qt installation on Windows
    set(POSSIBLE_QT_PATHS
        "C:/Qt/6.9.3/mingw_64"
        "C:/Qt/6.9.3/msvc2022_64"
        "$ENV{USERPROFILE}/Qt/6.9.3/mingw_64"
        "C:/Qt/6.8.0/mingw_64"
    )
    foreach(QT_PATH ${POSSIBLE_QT_PATHS})
        if(EXISTS "${QT_PATH}")
            set(CMAKE_PREFIX_PATH "${QT_PATH}")
            message(STATUS "Auto-detected Qt at: ${QT_PATH}")
            break()
        endif()
    endforeach()
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent)

# ═══════════════════════════════════════════════════════════════
#  Find Aubio - REQUIRED for accurate transcription
# ═══════════════════════════════════════════════════════════════
message(STATUS "Searching for Aubio...")

set(AUBIO_FOUND FALSE)

# Method 1: Try vcpkg first (Windows)
if(WIN32)
    find_package(Aubio CONFIG QUIET)
    if(Aubio_FOUND)
        message(STATUS "Aubio found via vcpkg")
        set(AUBIO_INCLUDE_DIRS "")
        set(AUBIO_LIBRARIES "aubio")
        set(AUBIO_FOUND TRUE)
    endif()
endif()

# Method 2: Try manual vcpkg path detection (Windows fallback)
if(NOT AUBIO_FOUND AND WIN32)
    set(POSSIBLE_VCPKG_PATHS
        "C:/Users/Admin/vcpkg/installed/x64-windows"
        "C:/vcpkg/installed/x64-windows"
        "$ENV{USERPROFILE}/vcpkg/installed/x64-windows"
    )
    foreach(VCPKG_PATH ${POSSIBLE_VCPKG_PATHS})
        if(EXISTS "${VCPKG_PATH}/include/aubio.h" OR EXISTS "${VCPKG_PATH}/include/aubio/aubio.h")
            set(AUBIO_INCLUDE_DIRS "${VCPKG_PATH}/include")
            set(AUBIO_LIBRARIES "${VCPKG_PATH}/lib/aubio.lib")
            set(AUBIO_FOUND TRUE)
            message(STATUS "Aubio found via manual path: ${VCPKG_PATH}")
            break()
        endif()
    endforeach()
endif()

# Method 3: Try pkg-config (Linux/macOS)
if(NOT AUBIO_FOUND)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(AUBIO QUIET aubio)
        if(AUBIO_FOUND)
            message(STATUS "Aubio found via pkg-config")
            set(AUBIO_FOUND TRUE)
        endif()
    endif()
endif()

# Final check
if(NOT AUBIO_FOUND)
    message(FATAL_ERROR
        "══════════════════════════════════════════════════════════════\n"
        "  AUBIO NOT FOUND!\n"
        "══════════════════════════════════════════════════════════════\n"
        "  Aubio is REQUIRED for accurate audio transcription.\n\n"
        "  Installation:\n"
        "    Windows: vcpkg install aubio:x64-windows\n"
        "    Linux:   sudo apt-get install libaubio-dev\n"
        "    macOS:   brew install aubio\n\n"
        "  After installation, re-run CMake.\n"
        "══════════════════════════════════════════════════════════════"
    )
endif()

# Source files
set(PROJECT_SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/WaveformView.cpp
    src/WaveformView.h
    src/NoteTableView.cpp
    src/NoteTableView.h
    src/CodeGenerator.cpp
    src/CodeGenerator.h
    src/AudioReader.cpp
    src/AudioReader.h
    src/AnalysisEngine.cpp
    src/AnalysisEngine.h
    src/WavUtils.cpp
    src/WavUtils.h
    src/MusicalScale.cpp
    src/MusicalScale.h
    resources.qrc
)

add_executable(BapuTranscription ${PROJECT_SOURCES})

target_link_libraries(BapuTranscription PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::Concurrent
)

# ═══════════════════════════════════════════════════════════════
#  Windows-specific system libraries
# ═══════════════════════════════════════════════════════════════
if(WIN32)
    # Link Windows system libraries
    target_link_libraries(BapuTranscription PRIVATE
        ws2_32       # Windows Sockets (required by some Qt modules)
        winmm        # Windows Multimedia (required by Qt Multimedia)
    )
endif()

# ═══════════════════════════════════════════════════════════════
#  Link Aubio
# ═══════════════════════════════════════════════════════════════
if(AUBIO_FOUND)
    target_compile_definitions(BapuTranscription PRIVATE ENABLE_AUBIO)
    if(AUBIO_INCLUDE_DIRS)
        target_include_directories(BapuTranscription PRIVATE ${AUBIO_INCLUDE_DIRS})
    endif()
    if(AUBIO_LIBRARIES)
        target_link_libraries(BapuTranscription PRIVATE ${AUBIO_LIBRARIES})
    endif()
    message(STATUS "Aubio linked successfully")
endif()

# Adjust output directory for convenience
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
