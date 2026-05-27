#include "ui/WelcomeScreen.h"
#include "app/Actions.h"
#include <imgui/imgui.h>

void WelcomeScreen::render(AppState &state)
{
    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Benvenuto", NULL, flags);

    ImVec2 buttonSize = ImVec2(300.0f, 80.0f);
    float windowWidth = ImGui::GetWindowSize().x;
    float buttonX = (windowWidth - buttonSize.x) / 2.0f;

    ImGui::Dummy(ImVec2(0.0f, 120.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Crea nuovo file", buttonSize))
    {
        Actions::requestNew(state);
    }

    ImGui::Dummy(ImVec2(0.0f, 30.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Apri file", buttonSize))
    {
        Actions::requestOpen(state);
    }

    ImGui::End();
}
