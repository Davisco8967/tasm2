#include "ui/WelcomeScreen.h"
#include "ui/Texture.h"
#include "app/Actions.h"
#include <imgui/imgui.h>

#ifdef _WIN32
#include <windows.h>
#endif

static bool backgroundLoadAttempted = false;
static bool backgroundLoaded = false;
static unsigned int backgroundTextureId = 0;
static int backgroundWidth = 0;
static int backgroundHeight = 0;

static void ensureBackground()
{
    if (backgroundLoadAttempted)
    {
        return;
    }
    backgroundLoadAttempted = true;

#ifdef _WIN32
    HMODULE moduleHandle = GetModuleHandle(NULL);
    HRSRC resourceHandle = FindResource(moduleHandle, "LOGO_ESTESO", RT_RCDATA);
    if (resourceHandle != NULL)
    {
        HGLOBAL loadedResource = LoadResource(moduleHandle, resourceHandle);
        if (loadedResource != NULL)
        {
            const unsigned char *resourceData = (const unsigned char *)LockResource(loadedResource);
            int resourceSize = (int)SizeofResource(moduleHandle, resourceHandle);
            if (resourceData != NULL && resourceSize > 0)
            {
                backgroundLoaded = Texture::loadFromMemory(resourceData, resourceSize, backgroundTextureId, backgroundWidth, backgroundHeight);
                return;
            }
        }
    }
#endif

    backgroundLoaded = Texture::loadFromFile("Logo_esteso.png", backgroundTextureId, backgroundWidth, backgroundHeight);
}

void WelcomeScreen::render(AppState &state)
{
    ensureBackground();

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Benvenuto", NULL, flags);

    ImVec2 windowSize = ImGui::GetWindowSize();

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = ImVec4(state.accentR * 1.2f, state.accentG * 1.2f, state.accentB * 1.2f, 1.0f);

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    if (backgroundLoaded)
    {
        float imageAspect = (float)backgroundWidth / (float)backgroundHeight;
        float logoWidth = windowSize.x * 0.5f;
        if (logoWidth > 520.0f)
        {
            logoWidth = 520.0f;
        }
        float logoHeight = logoWidth / imageAspect;
        ImGui::SetCursorPosX((windowSize.x - logoWidth) / 2.0f);
        ImGui::Image((ImTextureID)(intptr_t)backgroundTextureId, ImVec2(logoWidth, logoHeight));
    }
    else
    {
        float titleWidth = ImGui::CalcTextSize("TASM2 IDE").x;
        ImGui::SetCursorPosX((windowSize.x - titleWidth) / 2.0f);
        ImGui::TextUnformatted("TASM2 IDE");
    }

    float subtitleWidth = ImGui::CalcTextSize("Ambiente di sviluppo Assembly 8086").x;
    ImGui::SetCursorPosX((windowSize.x - subtitleWidth) / 2.0f);
    ImGui::TextUnformatted("Ambiente di sviluppo Assembly 8086");

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    ImVec2 buttonSize = ImVec2(260.0f, 80.0f);
    float buttonSpacing = 40.0f;
    float rowWidth = buttonSize.x * 2.0f + buttonSpacing;
    float rowStartX = (windowSize.x - rowWidth) / 2.0f;

    ImGui::PushStyleColor(ImGuiCol_Button, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHovered);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);

    ImGui::SetCursorPosX(rowStartX);
    if (ImGui::Button("Crea nuovo file", buttonSize))
    {
        Actions::requestNew(state);
    }

    ImGui::SameLine(0.0f, buttonSpacing);
    if (ImGui::Button("Apri file", buttonSize))
    {
        Actions::requestOpen(state);
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    ImGui::End();
}
