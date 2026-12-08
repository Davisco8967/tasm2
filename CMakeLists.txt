cmake_minimum_required(VERSION 3.16)
project(TASM2 VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    add_compile_options(/utf-8 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX)
endif()

option(TASM2_GUI "Build the TASM2 IDE (desktop or web)" ON)
option(TASM2_CLI "Build the tasm2 command line tool" ON)
option(TASM2_TUI "Build the tasm2-tui terminal debugger" ON)
option(TASM2_TESTS "Build the logic tests" ON)
option(TASM2_WEB_ENGINE "Build the JavaScript engine used by the mobile web app (Emscripten only)" ON)

if(EMSCRIPTEN)
    set(TASM2_CLI OFF)
    set(TASM2_TUI OFF)
    set(TASM2_TESTS OFF)
endif()

include(FetchContent)

# Engine shared by every edition: parser, executor, docs, value formatting.
add_library(tasm2_core STATIC
    src/parser/Tokens.cpp
    src/parser/Parser.cpp
    src/parser/Macros.cpp
    src/parser/Semantics.cpp
    src/executor/Registers.cpp
    src/executor/Memory.cpp
    src/executor/Operands.cpp
    src/executor/Flags.cpp
    src/executor/Executor.cpp
    src/docs/Documentation.cpp
    src/intellisense/Intellisense.cpp
    src/flow/Flowchart.cpp
    src/ui/ValueFormat.cpp
    src/ui/DataView.cpp
)
target_include_directories(tasm2_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(tasm2_core PUBLIC TASM2_VERSION="${PROJECT_VERSION}")

# Example programs embedded in the binaries (also used as CLI tests).
file(GLOB EXAMPLE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/examples/*.asm)
list(SORT EXAMPLE_SOURCES)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${EXAMPLE_SOURCES})
set(EXAMPLES_CONTENT "")
foreach(EXAMPLE_FILE ${EXAMPLE_SOURCES})
    get_filename_component(EXAMPLE_FILE_NAME ${EXAMPLE_FILE} NAME)
    file(READ ${EXAMPLE_FILE} EXAMPLE_TEXT)
    # MSVC accepts at most about 16 KB in one string literal: a long example
    # is cut at line ends into adjacent literals, which the compiler joins.
    set(EXAMPLE_LITERALS "")
    string(LENGTH "${EXAMPLE_TEXT}" EXAMPLE_LENGTH)
    while(EXAMPLE_LENGTH GREATER 8000)
        string(SUBSTRING "${EXAMPLE_TEXT}" 0 8000 EXAMPLE_PIECE)
        string(FIND "${EXAMPLE_PIECE}" "\n" EXAMPLE_CUT REVERSE)
        if(EXAMPLE_CUT LESS 0)
            set(EXAMPLE_CUT 7999)
        endif()
        math(EXPR EXAMPLE_CUT "${EXAMPLE_CUT} + 1")
        string(SUBSTRING "${EXAMPLE_TEXT}" 0 ${EXAMPLE_CUT} EXAMPLE_PIECE)
        string(SUBSTRING "${EXAMPLE_TEXT}" ${EXAMPLE_CUT} -1 EXAMPLE_TEXT)
        string(APPEND EXAMPLE_LITERALS "R\"TASM2EXAMPLE(${EXAMPLE_PIECE})TASM2EXAMPLE\"\n        ")
        string(LENGTH "${EXAMPLE_TEXT}" EXAMPLE_LENGTH)
    endwhile()
    string(APPEND EXAMPLE_LITERALS "R\"TASM2EXAMPLE(${EXAMPLE_TEXT})TASM2EXAMPLE\"")
    string(APPEND EXAMPLES_CONTENT "    {\"${EXAMPLE_FILE_NAME}\", ${EXAMPLE_LITERALS}},\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/generated/ExamplesData.h.tmp
    "struct EmbeddedExample\n{\n    const char *fileName;\n    const char *source;\n};\n\nstatic const EmbeddedExample embeddedExamples[] = {\n${EXAMPLES_CONTENT}};\n")
configure_file(${CMAKE_CURRENT_BINARY_DIR}/generated/ExamplesData.h.tmp ${CMAKE_CURRENT_BINARY_DIR}/generated/ExamplesData.h COPYONLY)

# Application state, settings and file handling (no GUI toolkit needed).
set(APP_SOURCES
    src/app/AppState.cpp
    src/app/Settings.cpp
    src/app/Actions.cpp
    src/app/Examples.cpp
    src/filesystem/FileManager.cpp
    src/platform/Paths.cpp
)
if(APPLE AND NOT EMSCRIPTEN)
    enable_language(OBJC OBJCXX)
    list(APPEND APP_SOURCES src/platform/FileDialogsMac.mm)
else()
    list(APPEND APP_SOURCES src/platform/FileDialogs.cpp)
endif()
add_library(tasm2_app STATIC ${APP_SOURCES})
target_link_libraries(tasm2_app PUBLIC tasm2_core)
target_include_directories(tasm2_app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
if(WIN32)
    target_link_libraries(tasm2_app PUBLIC comdlg32)
elseif(APPLE AND NOT EMSCRIPTEN)
    target_link_libraries(tasm2_app PUBLIC "-framework AppKit")
endif()

if(MINGW)
    set(TASM2_STATIC_RUNTIME -static -static-libgcc -static-libstdc++)
endif()

if(TASM2_TESTS)
    enable_testing()
    add_executable(tasm2_tests tests/test_logic.cpp tests/test_engine.cpp)
    target_link_libraries(tasm2_tests tasm2_app)
    add_test(NAME logic COMMAND tasm2_tests)
endif()

if(TASM2_CLI)
    add_executable(tasm2 src/cli/main.cpp)
    target_link_libraries(tasm2 tasm2_core)
    target_link_options(tasm2 PRIVATE ${TASM2_STATIC_RUNTIME})
    if(TASM2_TESTS)
        file(GLOB EXAMPLE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/examples/*.asm)
        foreach(EXAMPLE ${EXAMPLE_FILES})
            get_filename_component(EXAMPLE_NAME ${EXAMPLE} NAME_WE)
            add_test(NAME example_${EXAMPLE_NAME}
                COMMAND ${CMAKE_COMMAND} -DTASM2=$<TARGET_FILE:tasm2> -DASM=${EXAMPLE}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_example.cmake)
        endforeach()
    endif()
endif()

# Engine for the mobile web app in site/app: one self-contained JavaScript file
# (WebAssembly embedded) that also works when index.html is opened without a server.
if(EMSCRIPTEN AND TASM2_WEB_ENGINE)
    add_executable(tasm2_engine src/web/EngineApi.cpp)
    target_link_libraries(tasm2_engine tasm2_core)
    target_include_directories(tasm2_engine PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
    set_target_properties(tasm2_engine PROPERTIES OUTPUT_NAME tasm2-engine SUFFIX ".js")
    target_link_options(tasm2_engine PRIVATE
        -sMODULARIZE=1 -sEXPORT_NAME=createTasm2Engine -sSINGLE_FILE=1
        -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,worker,node
        -sEXPORTED_FUNCTIONS=_malloc,_free
        -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,lengthBytesUTF8)
endif()

if(TASM2_TUI)
    FetchContent_Declare(ftxui
        URL https://github.com/ArthurSonzogni/FTXUI/archive/refs/tags/v6.1.9.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(FTXUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(ftxui)
    add_executable(tasm2-tui src/tui/main.cpp)
    target_link_libraries(tasm2-tui tasm2_core ftxui::component ftxui::dom ftxui::screen)
    target_link_options(tasm2-tui PRIVATE ${TASM2_STATIC_RUNTIME})
endif()

if(TASM2_GUI)
    # Embed the home screen logo so the IDE is a single self-contained file.
    set(LOGO_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/LogoData.h)
    set(LOGO_PNG ${CMAKE_CURRENT_SOURCE_DIR}/resources/logo_home.png)
    if(NOT EXISTS ${LOGO_HEADER} OR ${LOGO_PNG} IS_NEWER_THAN ${LOGO_HEADER})
        file(READ ${LOGO_PNG} LOGO_HEX HEX)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," LOGO_BYTES "${LOGO_HEX}")
        file(WRITE ${LOGO_HEADER} "static const unsigned char logoPngData[] = {${LOGO_BYTES}};\n")
    endif()
    # Window icon for Linux (Windows takes it from app.rc, macOS from the bundle).
    set(ICON_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/IconData.h)
    set(ICON_PNG ${CMAKE_CURRENT_SOURCE_DIR}/resources/tasm2.png)
    if(NOT EXISTS ${ICON_HEADER} OR ${ICON_PNG} IS_NEWER_THAN ${ICON_HEADER})
        file(READ ${ICON_PNG} ICON_HEX HEX)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," ICON_BYTES "${ICON_HEX}")
        file(WRITE ${ICON_HEADER} "static const unsigned char iconPngData[] = {${ICON_BYTES}};\n")
    endif()

    set(IMGUI_SOURCES
        imgui/imgui.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui/imgui_demo.cpp
        imgui/imgui_impl_glfw.cpp
        imgui/imgui_impl_opengl3.cpp
        external/ImGuiColorTextEdit/TextEditor.cpp
    )
    file(GLOB GUI_SOURCES src/main.cpp src/ui/*.cpp)
    list(REMOVE_ITEM GUI_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/ValueFormat.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/DataView.cpp)

    set(GUI_RESOURCES "")
    if(WIN32)
        enable_language(RC)
        set(GUI_RESOURCES resources/app.rc)
    elseif(APPLE AND NOT EMSCRIPTEN)
        set(GUI_RESOURCES resources/TASM2.icns)
        set_source_files_properties(resources/TASM2.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    endif()

    add_executable(TASM2_IDE ${GUI_SOURCES} ${IMGUI_SOURCES} ${GUI_RESOURCES})
    target_include_directories(TASM2_IDE PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui
        ${CMAKE_CURRENT_SOURCE_DIR}/external/ImGuiColorTextEdit
        ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
        ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_link_libraries(TASM2_IDE tasm2_app)

    if(EMSCRIPTEN)
        set_target_properties(TASM2_IDE PROPERTIES OUTPUT_NAME index SUFFIX ".html")
        target_compile_definitions(TASM2_IDE PRIVATE IMGUI_IMPL_OPENGL_ES3)
        target_compile_options(TASM2_IDE PRIVATE --use-port=contrib.glfw3)
        target_link_options(TASM2_IDE PRIVATE
            --use-port=contrib.glfw3 -sUSE_WEBGL2=1 -sFULL_ES3=1 -sALLOW_MEMORY_GROWTH=1
            -sEXPORTED_RUNTIME_METHODS=ccall -sEXPORTED_FUNCTIONS=_main,_tasm2WebFileLoaded
            --shell-file ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html)
    else()
        FetchContent_Declare(glfw
            URL https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(glfw)
        find_package(OpenGL REQUIRED)
        target_link_libraries(TASM2_IDE glfw OpenGL::GL)
    endif()

    if(WIN32)
        set_target_properties(TASM2_IDE PROPERTIES WIN32_EXECUTABLE TRUE)
        target_link_options(TASM2_IDE PRIVATE ${TASM2_STATIC_RUNTIME})
        if(MSVC)
            target_link_options(TASM2_IDE PRIVATE /ENTRY:mainCRTStartup)
        endif()
    elseif(APPLE AND NOT EMSCRIPTEN)
        target_compile_definitions(TASM2_IDE PRIVATE GL_SILENCE_DEPRECATION)
        set_target_properties(TASM2_IDE PROPERTIES
            MACOSX_BUNDLE TRUE
            OUTPUT_NAME "TASM2 IDE"
            MACOSX_BUNDLE_BUNDLE_NAME "TASM2 IDE"
            MACOSX_BUNDLE_GUI_IDENTIFIER "it.pacinottiarchimede.tasm2"
            MACOSX_BUNDLE_ICON_FILE TASM2.icns
            MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
            MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
    endif()
endif()
