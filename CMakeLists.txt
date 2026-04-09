cmake_minimum_required(VERSION 3.14)
project(NeuroShell VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# Download json.hpp single-header
set(JSON_HPP_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/nlohmann/json.hpp")
if(NOT EXISTS "${JSON_HPP_PATH}")
    message(STATUS "Downloading nlohmann/json...")
    file(DOWNLOAD 
        "https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp"
        "${JSON_HPP_PATH}"
    )
endif()

# fmt (header-only mode to avoid compile issues)
FetchContent_Declare(fmt GIT_REPOSITORY https://github.com/fmtlib/fmt.git GIT_TAG 10.1.1)
FetchContent_MakeAvailable(fmt)

# All sources
set(SOURCES
    src/gui_main.cpp
    src/AIClient.cpp
    src/NetworkClient.cpp
    src/ShellExecutor.cpp
    src/ConfigManager.cpp
    src/TaskEngine.cpp
    src/SafetyPolicy.cpp
)

# WIN32 entry point hides the console window and creates a proper GUI app
add_executable(neuroshell WIN32 ${SOURCES})

target_link_libraries(neuroshell PRIVATE
    fmt::fmt
    winhttp
    comctl32
    user32
    gdi32
    shell32
    kernel32
    dwmapi
)

target_include_directories(neuroshell PRIVATE src)

# Enable Visual Styles for modern look
target_compile_definitions(neuroshell PRIVATE UNICODE _UNICODE)
