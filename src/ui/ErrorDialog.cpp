#include "ui/ErrorDialog.h"
#include <imgui/imgui.h>

void ErrorDialog::render(AppState &state)
{
    if (state.errorMessage.empty())
    {
        return;
    }

    ImGui::OpenPopup("Attenzione");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal("Attenzione", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextUnformatted(state.errorMessage.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Separator();
        if (ImGui::Button("OK", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter))
        {
            state.errorMessage = "";
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
