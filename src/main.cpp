#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include <app/AppState.h>
#include <app/Settings.h>
#include <app/Actions.h>
#include <ui/MenuBar.h>
#include <ui/Theme.h>
#include <ui/WelcomeScreen.h>
#include <ui/IdeScreen.h>
#include <ui/ExecutorScreen.h>
#include <ui/HelpScreen.h>
#include <ui/SaveDialog.h>
#include <ui/Shortcuts.h>

int main()
{
    if (!glfwInit())
    {
        return 1;
    }

    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow *window = glfwCreateWindow(1280, 720, "TASM2 IDE", nullptr, nullptr);
    if (window == nullptr)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    AppState state;
    initAppState(state);
    Settings::load(state);

    bool keepRunning = true;
    while (keepRunning)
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

        HelpScreen::render(state);
        HelpScreen::renderCredits(state);

        Shortcuts::handle(state);
        SaveDialog::render(state);

        if (state.pendingAction != ACTION_NONE && state.showSaveDialog == false)
        {
            Actions::executePending(state);
        }

        ImGui::Render();
        int display_w;
        int display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        ImVec4 backgroundColor = Theme::clearColor(state);
        glClearColor(backgroundColor.x, backgroundColor.y, backgroundColor.z, backgroundColor.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

        if (state.confirmedQuit)
        {
            Settings::save(state);
            keepRunning = false;
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
