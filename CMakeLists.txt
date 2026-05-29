cmake_minimum_required(VERSION 3.15)
project(TASM2_IDE CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/external/ImGuiColorTextEdit
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
)

file(GLOB IMGUI_SOURCES
    "imgui/*.cpp"
    "imgui/*.h"
)

file(GLOB_RECURSE APP_SOURCES
    "src/*.cpp"
)

set(APP_RESOURCES "")
if(WIN32)
    enable_language(RC)
    set(APP_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc)
endif()

add_executable(TASM2_IDE ${APP_SOURCES} ${IMGUI_SOURCES} external/ImGuiColorTextEdit/TextEditor.cpp ${APP_RESOURCES})

target_link_libraries(TASM2_IDE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/lib/libglfw3.a
    opengl32
    gdi32
    imm32
    comdlg32
)

if(WIN32)
    set_target_properties(TASM2_IDE PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_options(TASM2_IDE PRIVATE -static -static-libgcc -static-libstdc++)
endif()

add_executable(tasm2_tests
    tests/test_logic.cpp
    src/ui/ValueFormat.cpp
    src/ui/DataView.cpp
    src/app/AppState.cpp
    src/app/Settings.cpp
    src/filesystem/FileManager.cpp
    src/app/Actions.cpp
    src/parser/Tokens.cpp
    src/parser/Parser.cpp
    src/parser/Macros.cpp
    src/parser/Semantics.cpp
    src/docs/Documentation.cpp
    src/intellisense/Intellisense.cpp
    src/executor/Registers.cpp
    src/executor/Memory.cpp
    src/executor/Operands.cpp
    src/executor/Flags.cpp
    src/executor/Executor.cpp
)
target_link_libraries(tasm2_tests comdlg32)
