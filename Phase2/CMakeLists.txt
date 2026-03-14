cmake_minimum_required(VERSION 3.16)
project(NexusDM VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ─── Find Qt6 ─────────────────────────────────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS
    Core Widgets Gui Network
)

# ─── Phase 1 engine sources ───────────────────────────────────────────────────
# Assumes Phase 1 sources live in ../Phase1/src and ../Phase1/include
# Adjust these paths to where your Phase 1 code lives

set(PHASE1_SRC_DIR  "${CMAKE_SOURCE_DIR}/../src")
set(PHASE1_INC_DIR  "${CMAKE_SOURCE_DIR}/../include")

# ─── GUI sources ──────────────────────────────────────────────────────────────
set(GUI_SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/SidebarWidget.cpp
    src/DownloadTableWidget.cpp
    src/SpeedGraphWidget.cpp
    src/AddUrlDialog.cpp
)

set(GUI_HEADERS
    include/MainWindow.h
    include/SidebarWidget.h
    include/DownloadTableWidget.h
    include/SpeedGraphWidget.h
    include/AddUrlDialog.h
    include/Theme.h
)

# Phase 1 engine sources (copy/symlink these into this project or adjust path)
set(ENGINE_SOURCES
    ${PHASE1_SRC_DIR}/DownloadTask.cpp
    ${PHASE1_SRC_DIR}/DownloadManager.cpp
    ${PHASE1_SRC_DIR}/HttpUtils.cpp
    ${PHASE1_SRC_DIR}/Database.cpp
    src/HlsEngine.cpp
    src/StreamDetector.cpp
    src/YtDlpBridge.cpp
)

add_executable(NexusDM
    ${GUI_SOURCES}
    ${GUI_HEADERS}
    ${ENGINE_SOURCES}
)

target_include_directories(NexusDM PRIVATE
    include
    ${PHASE1_INC_DIR}
)

# ─── Qt6 link ─────────────────────────────────────────────────────────────────
target_link_libraries(NexusDM PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::Network
)

# ─── libcurl + sqlite ─────────────────────────────────────────────────────────
find_package(CURL REQUIRED)
target_link_libraries(NexusDM PRIVATE CURL::libcurl)

find_package(SQLite3 QUIET)
if(SQLite3_FOUND)
    target_link_libraries(NexusDM PRIVATE SQLite::SQLite3)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SQLITE3 REQUIRED sqlite3)
    target_include_directories(NexusDM PRIVATE ${SQLITE3_INCLUDE_DIRS})
    target_link_libraries(NexusDM PRIVATE ${SQLITE3_LIBRARIES})
endif()

find_package(Threads REQUIRED)
target_link_libraries(NexusDM PRIVATE Threads::Threads)

# ─── Windows ──────────────────────────────────────────────────────────────────
if(WIN32)
    target_link_libraries(NexusDM PRIVATE ws2_32 wldap32 crypt32)
    target_compile_definitions(NexusDM PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)

    # Windows app (no console window in release)
    set_target_properties(NexusDM PROPERTIES
        WIN32_EXECUTABLE $<CONFIG:Release>
    )
endif()

# ─── Compile options ──────────────────────────────────────────────────────────
if(MSVC)
    target_compile_options(NexusDM PRIVATE /W3 /utf-8 $<$<CONFIG:Release>:/O2>)
else()
    target_compile_options(NexusDM PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O3>)
endif()

# ─── Post-build: deploy Qt DLLs on Windows ────────────────────────────────────
if(WIN32)
    add_custom_command(TARGET NexusDM POST_BUILD
        COMMAND "${Qt6_DIR}/../../../bin/windeployqt6.exe"
                --no-translations
                "$<TARGET_FILE:NexusDM>"
        COMMENT "Running windeployqt6..."
        VERBATIM
    )
endif()

message(STATUS "NexusDM v${PROJECT_VERSION} — Phase 2 Qt6 GUI")
message(STATUS "  Qt6      : ${Qt6_VERSION}")
message(STATUS "  Compiler : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
