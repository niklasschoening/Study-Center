cmake_minimum_required(VERSION 3.20)
project(StudyCenterBackend VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Platform Detection
if(WIN32)
    message(STATUS "Building for Windows")
    add_compile_definitions(_WIN32_WINNT=0x0A00)
elseif(APPLE)
    message(STATUS "Building for macOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0")
elseif(UNIX)
    message(STATUS "Building for Linux")
endif()

# Compiler Flags
if(MSVC)
    # Windows MSVC
    add_compile_options(/W4 /WX)
else()
    # GCC/Clang (macOS/Linux)
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Include Directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/external/json/include)
include_directories(${CMAKE_SOURCE_DIR}/external/httplib)

# Enable OpenSSL support for cpp-httplib
add_compile_definitions(CPPHTTPLIB_OPENSSL_SUPPORT)

# Find System Dependencies
find_package(OpenSSL REQUIRED)
# Note: These will be added as we progress
# find_package(CURL REQUIRED)
# find_package(SQLite3 REQUIRED)

# Source Files
set(SOURCES
    src/main.cpp
    src/ipc_server.cpp
    src/file_scanner.cpp
    src/vault_manager.cpp
    src/markdown_parser.cpp
    src/content_block_extractor.cpp
    src/formula_collection_generator.cpp
    src/task_extractor.cpp
    src/event_extractor.cpp
    src/file_watcher.cpp
    src/sse_manager.cpp
    src/summary_generator.cpp
    src/google_auth_manager.cpp
    src/google_calendar_service.cpp
    src/google_tasks_service.cpp
    src/sync_state_manager.cpp
    # Add more source files as we implement them
)

# Executable
add_executable(StudyCenterBackend ${SOURCES})

# Link Libraries
target_link_libraries(StudyCenterBackend
    OpenSSL::SSL
    OpenSSL::Crypto
    # CURL::libcurl
    # SQLite::SQLite3
)

# Output Directory
set_target_properties(StudyCenterBackend PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Install Target (optional)
install(TARGETS StudyCenterBackend
    RUNTIME DESTINATION bin
)

# Print Configuration Summary
message(STATUS "")
message(STATUS "========================================")
message(STATUS "  Study-Center Backend Configuration")
message(STATUS "========================================")
message(STATUS "  CMake Version: ${CMAKE_VERSION}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Compiler: ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "========================================")
message(STATUS "")
