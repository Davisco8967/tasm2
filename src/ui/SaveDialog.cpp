#include "ui/SaveDialog.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void SaveDialog::render(AppState &state)
{
    if (state.showSaveDialog == false)
    {
        return;
    }

    ImGui::OpenPopup("Salvare le modifiche?");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal("Salvare le modifiche?", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Il file contiene modifiche non salvate.");
        ImGui::Text("Vuoi salvarle prima di continuare?");
        ImGui::Separator();

        if (ImGui::Button("Si", ImVec2(100.0f, 0.0f)))
        {
            bool saved = FileManager::saveFile(state);
            if (saved)
            {
                state.showSaveDialog = false;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("No", ImVec2(100.0f, 0.0f)))
        {
            state.isModified = false;
            state.showSaveDialog = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Annulla", ImVec2(100.0f, 0.0f)))
        {
            state.pendingAction = ACTION_NONE;
            state.showSaveDialog = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
