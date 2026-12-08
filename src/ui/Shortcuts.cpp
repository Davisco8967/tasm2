#include "ui/Shortcuts.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include "executor/Executor.h"
#include <imgui/imgui.h>

void Shortcuts::handle(AppState &state)
{
    ImGuiIO &io = ImGui::GetIO();

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N))
    {
        Actions::requestNew(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O))
    {
        Actions::requestOpen(state);
    }
    bool hasDocument = (state.currentScreen != SCREEN_WELCOME);
    if (io.KeyCtrl && io.KeyShift == false && ImGui::IsKeyPressed(ImGuiKey_S) && hasDocument)
    {
        FileManager::saveFile(state);
    }
    if (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_S) && hasDocument)
    {
        FileManager::saveFileAs(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Q))
    {
        Actions::requestQuit(state);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F1))
    {
        state.showHelpWindow = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F5) && state.currentScreen == SCREEN_IDE)
    {
        Actions::runProgram(state);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F6) && state.currentScreen != SCREEN_WELCOME)
    {
        state.showFlowWindow = (state.showFlowWindow == false);
    }

    if (io.WantTextInput)
    {
        return;
    }

    if (state.currentScreen == SCREEN_EXECUTOR && state.execCtx.history.empty() == false)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
                Executor::step(state.execCtx);
                state.playAccumulator = 0.0f;
                state.runToEnd = false;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        {
            if (state.execCtx.history.size() > 1)
            {
                Executor::stepBack(state.execCtx);
                state.isPlaying = false;
                state.playAccumulator = 0.0f;
                state.runToEnd = false;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Space))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
                state.isPlaying = (state.isPlaying == false);
                state.runToEnd = false;
            }
        }
    }
}
