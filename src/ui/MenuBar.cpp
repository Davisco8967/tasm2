#include "ui/MenuBar.h"
#include "app/Actions.h"
#include "app/Settings.h"
#include "app/Examples.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>
#include <string>

static std::string shortcutText(const std::string &key)
{
#if defined(__APPLE__) && !defined(__EMSCRIPTEN__)
    return "Cmd+" + key;
#else
    return "Ctrl+" + key;
#endif
}

void MenuBar::render(AppState &state)
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Nuovo file", shortcutText("N").c_str()))
            {
                Actions::requestNew(state);
            }
            if (ImGui::MenuItem("Apri file...", shortcutText("O").c_str()))
            {
                Actions::requestOpen(state);
            }
            if (ImGui::BeginMenu("Apri un esempio"))
            {
                for (int index = 0; index < Examples::count(); index = index + 1)
                {
                    if (ImGui::MenuItem(Examples::title(index).c_str()))
                    {
                        Actions::requestExample(state, index);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            bool hasDocument = (state.currentScreen != SCREEN_WELCOME);
            if (ImGui::MenuItem("Salva", shortcutText("S").c_str(), false, hasDocument))
            {
                FileManager::saveFile(state);
            }
            if (ImGui::MenuItem("Salva con nome...", shortcutText("Shift+S").c_str(), false, hasDocument))
            {
                FileManager::saveFileAs(state);
            }
#ifndef __EMSCRIPTEN__
            ImGui::Separator();
            if (ImGui::MenuItem("Esci", shortcutText("Q").c_str()))
            {
                Actions::requestQuit(state);
            }
#endif
            ImGui::EndMenu();
        }
        if (state.currentScreen == SCREEN_IDE && ImGui::BeginMenu("Esegui"))
        {
            if (ImGui::MenuItem("Esegui il programma", "F5"))
            {
                Actions::runProgram(state);
            }
            if (ImGui::MenuItem("Diagramma di flusso", "F6", state.showFlowWindow))
            {
                state.showFlowWindow = (state.showFlowWindow == false);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Impostazioni"))
        {
            bool settingsChanged = false;

            ImGui::TextUnformatted("Codifica valori");
            int encoding = (int)state.encoding;
            if (ImGui::RadioButton("Esadecimale", &encoding, ENC_HEX))
            {
                settingsChanged = true;
            }
            if (ImGui::RadioButton("Decimale", &encoding, ENC_DEC))
            {
                settingsChanged = true;
            }
            if (ImGui::RadioButton("Binario", &encoding, ENC_BIN))
            {
                settingsChanged = true;
            }
            if (ImGui::RadioButton("Testo", &encoding, ENC_TEXT))
            {
                settingsChanged = true;
            }
            state.encoding = (ValueEncoding)encoding;

            ImGui::Separator();
            ImGui::TextUnformatted("Velocità (istruzioni/sec)");
            float step = 1.0f;
            if (state.autoPlaySpeed < 1.0f)
            {
                step = 0.1f;
            }
            ImGui::SetNextItemWidth(160.0f);
            if (ImGui::InputFloat("##autoPlaySpeed", &state.autoPlaySpeed, step, step, "%.1f"))
            {
                settingsChanged = true;
            }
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
            if (ImGui::RadioButton("Intero (16-bit)", &registerMode, 0))
            {
                settingsChanged = true;
            }
            if (ImGui::RadioButton("High e Low (XH/XL)", &registerMode, 1))
            {
                settingsChanged = true;
            }
            if (registerMode == 1)
            {
                state.splitMainRegisters = true;
            }
            else
            {
                state.splitMainRegisters = false;
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Tema");
            int themeValue = 0;
            if (state.themeMode == THEME_LIGHT)
            {
                themeValue = 1;
            }
            if (ImGui::RadioButton("Tema scuro", &themeValue, 0))
            {
                settingsChanged = true;
            }
            if (ImGui::RadioButton("Tema chiaro", &themeValue, 1))
            {
                settingsChanged = true;
            }
            if (themeValue == 1)
            {
                state.themeMode = THEME_LIGHT;
            }
            else
            {
                state.themeMode = THEME_DARK;
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Dimensione del testo");
            ImGui::SetNextItemWidth(160.0f);
            if (ImGui::SliderFloat("##fontScale", &state.fontScale, 0.8f, 2.0f, "%.1fx"))
            {
                settingsChanged = true;
            }

            ImGui::Separator();
            ImGui::TextUnformatted("Colore di accento");
            float accentColor[3];
            accentColor[0] = state.accentR;
            accentColor[1] = state.accentG;
            accentColor[2] = state.accentB;
            if (ImGui::ColorEdit3("##accentColor", accentColor))
            {
                state.accentR = accentColor[0];
                state.accentG = accentColor[1];
                state.accentB = accentColor[2];
                settingsChanged = true;
            }

            if (settingsChanged)
            {
                Settings::save(state);
            }

            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Aiuto"))
        {
            if (ImGui::MenuItem("Guida e documentazione", "F1"))
            {
                state.showHelpWindow = true;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Crediti"))
        {
            if (ImGui::MenuItem("Informazioni sugli autori"))
            {
                state.showCreditsWindow = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
