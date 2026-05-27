#include "ui/Shortcuts.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include "executor/Executor.h"
#include <imgui/imgui.h>

void Shortcuts::handle(AppState &state)
{
    ImGuiIO &io = ImGui::GetIO();
    if (io.WantTextInput)
    {
        return;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N))
    {
        Actions::requestNew(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O))
    {
        Actions::requestOpen(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
    {
        FileManager::saveFile(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C))
    {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V))
    {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X))
    {
    }
    if (state.currentScreen == SCREEN_EXECUTOR && state.execCtx.history.empty() == false)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
                Executor::step(state.execCtx);
                state.playAccumulator = 0.0f;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        {
            if (state.execCtx.history.size() > 1)
            {
                Executor::stepBack(state.execCtx);
                state.isPlaying = false;
                state.playAccumulator = 0.0f;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Space))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
                state.isPlaying = (state.isPlaying == false);
            }
        }
    }
}
