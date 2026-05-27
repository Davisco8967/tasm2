#include "ui/Shortcuts.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void Shortcuts::handle(AppState& state) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) {
        return;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N)) {
        Actions::requestNew(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O)) {
        Actions::requestOpen(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
        FileManager::saveFile(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V)) {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X)) {
    }
}
