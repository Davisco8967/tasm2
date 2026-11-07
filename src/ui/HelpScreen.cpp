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

    ImGui::TextUnformatted("TASM2 IDE - Guida all'uso");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::CollapsingHeader("Per iniziare", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::BulletText("Editor: scrivi il codice Assembly 8086 nel pannello a sinistra.");
        ImGui::Indent();
        ImGui::TextWrapped("Il numero di una riga diventa rosso quando quella riga contiene un errore.");
        ImGui::Unindent();
        ImGui::BulletText("Sidebar: mentre digiti compaiono i suggerimenti su istruzioni, registri e direttive.");
        ImGui::BulletText("Esegui: il pulsante ESEGUI apre la schermata dell'esecutore.");
        ImGui::BulletText("File: Ctrl+N nuovo, Ctrl+O apri, Ctrl+S salva (attivi in ogni schermata).");
        ImGui::BulletText("Tema: dal menu Impostazioni scegli chiaro/scuro e il colore di accento.");
        ImGui::BulletText("Esecutore: freccia destra avanza, freccia sinistra torna indietro, barra spaziatrice avvia/pausa.");
    }

    if (ImGui::CollapsingHeader("Tipi di dato"))
    {
        ImGui::TextWrapped("Le variabili si dichiarano nel segmento .data con una direttiva di tipo.");
        ImGui::Spacing();
        ImGui::BulletText("DB - Define Byte: dato a 8 bit (intervallo -128..255).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  eta db 25");
        ImGui::Unindent();
        ImGui::BulletText("DW - Define Word: dato a 16 bit (intervallo -32768..65535).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  totale dw 1000");
        ImGui::Unindent();
        ImGui::BulletText("DD - Define Doubleword: dato a 32 bit.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  grande dd 100000");
        ImGui::Unindent();
        ImGui::BulletText("Array: piu' valori separati da virgola.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  vett db 10, 20, 30");
        ImGui::Unindent();
        ImGui::BulletText("DUP: ripete un valore iniziale piu' volte.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  buffer db 5 DUP(0)   ; cinque byte a zero");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextWrapped("Un valore che supera l'intervallo del tipo viene segnalato come errore di overflow.");
    }

    if (ImGui::CollapsingHeader("Macro"))
    {
        ImGui::TextWrapped("Una macro è un blocco di codice riusabile, espanso testualmente a ogni chiamata.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Definizione:");
        ImGui::Indent();
        ImGui::TextUnformatted("NOME MACRO parametro1, parametro2");
        ImGui::TextUnformatted("    ... istruzioni ...");
        ImGui::TextUnformatted("ENDM");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextUnformatted("Esempio:");
        ImGui::Indent();
        ImGui::TextUnformatted("stampa MACRO testo");
        ImGui::TextUnformatted("    mov dx, offset testo");
        ImGui::TextUnformatted("    mov ah, 09h");
        ImGui::TextUnformatted("    int 21h");
        ImGui::TextUnformatted("ENDM");
        ImGui::TextUnformatted("stampa messaggio   ; chiamata: testo viene sostituito con messaggio");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::BulletText("I parametri sono posizionali e sostituiti come parole intere.");
        ImGui::BulletText("Le macro possono essere annidate (fino a 50 livelli di profondita').");
    }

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
        ImGui::BulletText("Earl Denver Balitaan Manalili");
        ImGui::BulletText("Davide Scozzi");
        ImGui::TextUnformatted("della 3°Binfv 2025/2026 dell'");
        ImGui::TextUnformatted("IIS Pacinotti-Archimede di Roma");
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
