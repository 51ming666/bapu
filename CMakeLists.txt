cmake_minimum_required(VERSION 3.16)

project(BapuTranscription VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent)

# Find Aubio (REQUIRED now as per user request, but keeping optional for compilation safety if missing)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(AUBIO aubio)
    if(AUBIO_FOUND)
        add_definitions(-DENABLE_AUBIO)
        message(STATUS "Aubio found. Using Aubio for DSP.")
    else()
        message(WARNING "Aubio not found! Please install aubio (vcpkg install aubio:x64-windows) for accurate transcription.")
    endif()
else()
    message(WARNING "PkgConfig not found. Cannot search for Aubio. Please ensure PkgConfig and Aubio are installed.")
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
    resources.qrc
)

add_executable(BapuTranscription ${PROJECT_SOURCES})

target_link_libraries(BapuTranscription PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::Concurrent
)

if(AUBIO_FOUND)
    target_include_directories(BapuTranscription PRIVATE ${AUBIO_INCLUDE_DIRS})
    target_link_libraries(BapuTranscription PRIVATE ${AUBIO_LIBRARIES})
endif()

# Adjust output directory for convenience
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
