#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <filesystem>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <GLFW/emscripten_glfw3.h>
#endif

#include <app/AppState.h>
#include <app/Settings.h>
#include <app/Actions.h>
#include <filesystem/FileManager.h>
#include <platform/Paths.h>
#include <ui/MenuBar.h>
#include <ui/Theme.h>
#include <ui/WelcomeScreen.h>
#include <ui/IdeScreen.h>
#include <ui/ExecutorScreen.h>
#include <ui/HelpScreen.h>
#include <ui/FlowWindow.h>
#include <ui/SaveDialog.h>
#include <ui/ErrorDialog.h>
#include <ui/Shortcuts.h>

#if defined(__linux__)
#include <stb_image.h>
#include "IconData.h"

static void setWindowIcon(GLFWwindow *window)
{
    GLFWimage icon;
    int channels = 0;
    icon.pixels = stbi_load_from_memory(iconPngData, (int)sizeof(iconPngData), &icon.width, &icon.height, &channels, 4);
    if (icon.pixels == nullptr)
    {
        return;
    }
    glfwSetWindowIcon(window, 1, &icon);
    stbi_image_free(icon.pixels);
}
#endif

static GLFWwindow *window = nullptr;
static AppState state;
static std::string iniPath;
static std::string lastTitle;

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void tasm2WebFileLoaded(const char *name, const char *content)
{
    state.filePath = name;
    state.content = content;
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
}
#endif

static void updateWindowTitle()
{
    std::string title = "TASM2 IDE";
    if (state.filePath.empty() == false)
    {
        title = std::filesystem::path(state.filePath).filename().string() + " - TASM2 IDE";
        if (state.isModified)
        {
            title = "* " + title;
        }
    }
    if (title != lastTitle)
    {
        glfwSetWindowTitle(window, title.c_str());
        lastTitle = title;
    }
}

static void renderFrame()
{
    glfwPollEvents();

    if (glfwWindowShouldClose(window))
    {
        glfwSetWindowShouldClose(window, GLFW_FALSE);
        Actions::requestQuit(state);
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    Theme::apply(state);

    MenuBar::render(state);

    if (state.currentScreen == SCREEN_WELCOME)
    {
        WelcomeScreen::render(state);
    }
    else if (state.currentScreen == SCREEN_IDE)
    {
        IdeScreen::render(state);
    }
    else
    {
        ExecutorScreen::render(state);
    }

    FlowWindow::render(state);
    HelpScreen::render(state);
    HelpScreen::renderCredits(state);

    Shortcuts::handle(state);
    SaveDialog::render(state);
    ErrorDialog::render(state);

    if (state.pendingAction != ACTION_NONE && state.showSaveDialog == false)
    {
        Actions::executePending(state);
    }

    updateWindowTitle();

    ImGui::Render();
    int displayWidth = 0;
    int displayHeight = 0;
    glfwGetFramebufferSize(window, &displayWidth, &displayHeight);
    glViewport(0, 0, displayWidth, displayHeight);
    ImVec4 backgroundColor = Theme::clearColor(state);
    glClearColor(backgroundColor.x, backgroundColor.y, backgroundColor.z, backgroundColor.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);

    if (state.confirmedQuit)
    {
        Settings::save(state);
    }
}

int main(int argc, char **argv)
{
    if (!glfwInit())
    {
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    const char *glslVersion = "#version 300 es";
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(__APPLE__)
    const char *glslVersion = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    const char *glslVersion = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    float mainScale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    window = glfwCreateWindow((int)(1280 * mainScale), (int)(720 * mainScale), "TASM2 IDE", nullptr, nullptr);
    if (window == nullptr)
    {
        glfwTerminate();
        return 1;
    }
    glfwSetWindowSizeLimits(window, (int)(960 * mainScale), (int)(600 * mainScale), GLFW_DONT_CARE, GLFW_DONT_CARE);
#if defined(__linux__)
    setWindowIcon(window);
#endif
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    iniPath = Paths::configFile("imgui.ini");
    ImGui::GetIO().IniFilename = iniPath.c_str();
#ifdef __EMSCRIPTEN__
    ImGui::GetIO().IniFilename = nullptr;
#endif
    ImGui::GetIO().Fonts->AddFontDefaultVector();
    ImGuiStyle &style = ImGui::GetStyle();
    style.FontSizeBase = 15.0f;
    style.ScaleAllSizes(mainScale);
    style.FontScaleDpi = mainScale;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    initAppState(state);
    Settings::load(state);
    if (argc > 1)
    {
        FileManager::loadPath(state, argv[1]);
    }

#ifdef __EMSCRIPTEN__
    emscripten_glfw_make_canvas_resizable(window, "window", nullptr);
    emscripten_set_main_loop(renderFrame, 0, true);
#else
    while (state.confirmedQuit == false)
    {
        renderFrame();
    }
#endif

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
