cmake_minimum_required(VERSION 3.16)
project(CampusLostFound LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Backend static library (100% UI-independent C++17 OOP + DSA)
add_library(CampusLostFoundBackend STATIC
    src/backend/Report.cpp
    src/backend/LinkedList.cpp
    src/backend/HashTable.cpp
    src/backend/ClaimQueue.cpp
    src/backend/HistoryStack.cpp
    src/backend/Matcher.cpp
    src/backend/LostFoundSystem.cpp
)

target_include_directories(CampusLostFoundBackend PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/backend
)

if (MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(CampusLostFoundBackend PRIVATE -Wall -Wextra)
endif()

# Compile Windows resource manifest cleanly (avoids windres -I space issues)
set(APP_RC_OBJ "${CMAKE_CURRENT_BINARY_DIR}/app.rc.obj")
if (MINGW)
    find_program(WINDRES_EXECUTABLE windres)
    if (WINDRES_EXECUTABLE)
        add_custom_command(
            OUTPUT "${APP_RC_OBJ}"
            COMMAND "${WINDRES_EXECUTABLE}" -O coff -i app.rc -o "${APP_RC_OBJ}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc"
                    "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.manifest"
            COMMENT "Compiling Windows manifest resource"
        )
    endif()
endif()

# Desktop GUI executable (Win32 + GDI+)
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc" AND WINDRES_EXECUTABLE)
    add_executable(CampusLostFound WIN32
        src/main.cpp
        src/ui/Dialogs.cpp
        src/ui/MainWindow.cpp
        "${APP_RC_OBJ}"
    )
else()
    add_executable(CampusLostFound WIN32
        src/main.cpp
        src/ui/Dialogs.cpp
        src/ui/MainWindow.cpp
    )
endif()

target_include_directories(CampusLostFound PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(CampusLostFound PRIVATE UNICODE _UNICODE)

target_link_libraries(CampusLostFound PRIVATE
    CampusLostFoundBackend
    gdiplus
    comctl32
    comdlg32
    user32
    gdi32
    shell32
)

if (MINGW)
    target_compile_options(CampusLostFound PRIVATE -Wall -Wextra)
    # Static runtime linking so CampusLostFound.exe runs standalone on Windows PCs
    target_link_options(CampusLostFound PRIVATE
        -mwindows
        -municode
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()

# Automated Backend Test Suite
add_executable(CampusLostFoundTests
    tests/backend_tests.cpp
)

target_link_libraries(CampusLostFoundTests PRIVATE
    CampusLostFoundBackend
)

if (MINGW)
    target_link_options(CampusLostFoundTests PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()

enable_testing()
add_test(NAME BackendTests COMMAND CampusLostFoundTests)
