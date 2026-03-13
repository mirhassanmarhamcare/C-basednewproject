cmake_minimum_required(VERSION 3.16)
project(NexusDM VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ─── Output ───────────────────────────────────────────────────────────────────
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ─── Sources ──────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/DownloadTask.cpp
    src/DownloadManager.cpp
    src/HttpUtils.cpp
    src/Database.cpp
)

set(HEADERS
    include/DownloadTask.h
    include/DownloadManager.h
    include/HttpUtils.h
    include/Database.h
)

add_executable(NexusDM_v2 ${SOURCES} ${HEADERS})
target_include_directories(NexusDM_v2 PRIVATE include)

# ─── Dependencies ─────────────────────────────────────────────────────────────

# libcurl
find_package(CURL REQUIRED)
target_link_libraries(NexusDM_v2 PRIVATE CURL::libcurl)

# SQLite3 — try find_package first, fall back to pkg-config
find_package(SQLite3 QUIET)
if(SQLite3_FOUND)
    target_link_libraries(NexusDM_v2 PRIVATE SQLite::SQLite3)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SQLITE3 REQUIRED sqlite3)
    target_include_directories(NexusDM_v2 PRIVATE ${SQLITE3_INCLUDE_DIRS})
    target_link_libraries(NexusDM_v2 PRIVATE ${SQLITE3_LIBRARIES})
endif()

# Threads
find_package(Threads REQUIRED)
target_link_libraries(NexusDM_v2 PRIVATE Threads::Threads)

# Filesystem (GCC < 9 needs explicit -lstdc++fs)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS "9.0")
    target_link_libraries(NexusDM_v2 PRIVATE stdc++fs)
endif()

# ─── Windows specifics ────────────────────────────────────────────────────────
if(WIN32)
    target_link_libraries(NexusDM_v2 PRIVATE ws2_32 wldap32 crypt32)
    # Enable Unicode Windows APIs
    target_compile_definitions(NexusDM_v2 PRIVATE UNICODE _UNICODE)
    # Disable min/max macros that clash with std::
    target_compile_definitions(NexusDM_v2 PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# ─── Compile options ──────────────────────────────────────────────────────────
if(MSVC)
    target_compile_options(NexusDM_v2 PRIVATE /W4 /WX- /utf-8)
    target_compile_options(NexusDM_v2 PRIVATE $<$<CONFIG:Release>:/O2>)
else()
    target_compile_options(NexusDM_v2 PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(NexusDM_v2 PRIVATE $<$<CONFIG:Release>:-O3>)
endif()

# ─── Install ──────────────────────────────────────────────────────────────────
install(TARGETS NexusDM_v2 DESTINATION bin)

message(STATUS "NexusDM v${PROJECT_VERSION} — Phase 1 Engine")
message(STATUS "  Compiler : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  Build    : ${CMAKE_BUILD_TYPE}")
