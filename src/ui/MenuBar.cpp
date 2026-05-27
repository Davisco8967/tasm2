#include "ui/MenuBar.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void MenuBar::render(AppState& state) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Nuovo file", "Ctrl+N")) {
                Actions::requestNew(state);
            }
            if (ImGui::MenuItem("Apri file", "Ctrl+O")) {
                Actions::requestOpen(state);
            }
            if (ImGui::MenuItem("Salva file", "Ctrl+S")) {
                FileManager::saveFile(state);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Impostazioni")) {
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Aiuto")) {
            if (ImGui::MenuItem("Guida e documentazione")) {
                state.showHelpWindow = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
