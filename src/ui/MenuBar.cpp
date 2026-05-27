#include "ui/MenuBar.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void MenuBar::render(AppState &state)
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Nuovo file", "Ctrl+N"))
            {
                Actions::requestNew(state);
            }
            if (ImGui::MenuItem("Apri file", "Ctrl+O"))
            {
                Actions::requestOpen(state);
            }
            if (ImGui::MenuItem("Salva file", "Ctrl+S"))
            {
                FileManager::saveFile(state);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Impostazioni"))
        {
            ImGui::TextUnformatted("Codifica valori");
            int encoding = (int)state.encoding;
            ImGui::RadioButton("Esadecimale", &encoding, ENC_HEX);
            ImGui::RadioButton("Decimale", &encoding, ENC_DEC);
            ImGui::RadioButton("Binario", &encoding, ENC_BIN);
            ImGui::RadioButton("Testo", &encoding, ENC_TEXT);
            state.encoding = (ValueEncoding)encoding;

            ImGui::Separator();
            ImGui::TextUnformatted("Velocita (istruzioni/sec)");
            float step = 1.0f;
            if (state.autoPlaySpeed < 1.0f)
            {
                step = 0.1f;
            }
            ImGui::SetNextItemWidth(160.0f);
            ImGui::InputFloat("##autoPlaySpeed", &state.autoPlaySpeed, step, step, "%.1f");
            if (state.autoPlaySpeed < 0.1f)
            {
                state.autoPlaySpeed = 0.1f;
            }
            if (state.autoPlaySpeed > 20.0f)
            {
                state.autoPlaySpeed = 20.0f;
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Registri principali");
            int registerMode = 0;
            if (state.splitMainRegisters)
            {
                registerMode = 1;
            }
            ImGui::RadioButton("Intero (16-bit)", &registerMode, 0);
            ImGui::RadioButton("High e Low (XH/XL)", &registerMode, 1);
            if (registerMode == 1)
            {
                state.splitMainRegisters = true;
            }
            else
            {
                state.splitMainRegisters = false;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Aiuto"))
        {
            if (ImGui::MenuItem("Guida e documentazione"))
            {
                state.showHelpWindow = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
