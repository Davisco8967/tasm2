#include "ui/HelpScreen.h"
#include "docs/Documentation.h"
#include <imgui/imgui.h>
#include <vector>
#include <string>

void HelpScreen::render(AppState &state)
{
    if (state.showHelpWindow == false)
    {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f), ImGuiCond_FirstUseEver);
    bool open = true;
    ImGui::Begin("Aiuto", &open);

    ImGui::TextWrapped("TASM2 IDE - Guida all'uso");
    ImGui::Separator();
    ImGui::TextWrapped("Editor: scrivi il codice Assembly 8086 nel pannello a sinistra. Il numero di una riga diventa rosso quando quella riga contiene un errore di sintassi.");
    ImGui::TextWrapped("Sidebar: mentre digiti, nel pannello a destra compaiono i suggerimenti relativi a istruzioni, registri e direttive sotto il cursore.");
    ImGui::TextWrapped("Esegui: il pulsante ESEGUI in basso a destra apre la schermata dell'esecutore.");
    ImGui::TextWrapped("File: dal menu File puoi creare, aprire e salvare i file. Scorciatoie: Ctrl+N nuovo, Ctrl+O apri, Ctrl+S salva.");
    ImGui::Separator();

    if (ImGui::CollapsingHeader("Riferimento istruzioni"))
    {
        std::vector<std::string> mnemonics = Documentation::allOpcodeMnemonics();
        for (size_t index = 0; index < mnemonics.size(); index = index + 1)
        {
            Documentation::OpcodeDoc doc;
            bool found = Documentation::lookupOpcode(mnemonics[index], doc);
            if (found)
            {
                ImGui::TextWrapped("%s  -  %s", doc.signature.c_str(), doc.description.c_str());
            }
        }
    }

    ImGui::End();

    if (open == false)
    {
        state.showHelpWindow = false;
    }
}
