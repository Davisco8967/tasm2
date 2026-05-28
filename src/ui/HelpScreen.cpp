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
    ImGui::TextWrapped("Tema: dal menu Impostazioni puoi scegliere tra tema chiaro e scuro e personalizzare il colore di accento. Le preferenze vengono salvate e riapplicate al riavvio.");
    ImGui::TextWrapped("Scorciatoie globali: Ctrl+N, Ctrl+O e Ctrl+S funzionano in qualsiasi schermata, anche mentre scrivi nell'editor.");
    ImGui::TextWrapped("Esecutore: usa la freccia destra per avanzare di un'istruzione, la freccia sinistra per tornare indietro e la barra spaziatrice per avviare o mettere in pausa l'esecuzione automatica.");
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

void HelpScreen::renderCredits(AppState &state)
{
    if (state.showCreditsWindow == false)
    {
        return;
    }

    ImGui::OpenPopup("Crediti");
    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    bool open = true;
    if (ImGui::BeginPopupModal("Crediti", &open, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("TASM2 IDE");
        ImGui::Separator();
        ImGui::TextUnformatted("Simulatore ed editor Assembly 8086");
        ImGui::Spacing();
        ImGui::TextUnformatted("Autori:");
        ImGui::BulletText("Autore 1");
        ImGui::BulletText("Autore 2");
        ImGui::BulletText("Autore 3");
        ImGui::Spacing();
        if (ImGui::Button("Chiudi"))
        {
            state.showCreditsWindow = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (open == false)
    {
        state.showCreditsWindow = false;
    }
}
