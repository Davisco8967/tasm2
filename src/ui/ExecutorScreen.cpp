#include "ui/ExecutorScreen.h"
#include <imgui/imgui.h>

void ExecutorScreen::render(AppState& state) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Esecutore", NULL, flags);

    ImGui::Dummy(ImVec2(0.0f, 120.0f));
    ImGui::TextUnformatted("Schermata Esecutore - in arrivo");
    ImGui::Spacing();
    if (ImGui::Button("Torna all'IDE", ImVec2(200.0f, 50.0f))) {
        state.currentScreen = SCREEN_IDE;
    }

    ImGui::End();
}
