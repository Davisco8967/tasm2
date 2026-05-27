#include "ui/IdeScreen.h"
#include "parser/Parser.h"
#include "intellisense/Intellisense.h"
#include <imgui/imgui.h>
#include <TextEditor.h>
#include <string>

static TextEditor codeEditor;
static bool editorConfigured = false;

static void configureEditor()
{
    codeEditor.SetShowWhitespaces(false);
    editorConfigured = true;
}

static void runParse(AppState &state)
{
    std::string source = codeEditor.GetText();
    ParseResult result = Parser::parseSource(source);
    state.stackLines = result.stackLines;
    state.dataLines = result.dataLines;
    state.codeLines = result.codeLines;
    state.parseErrors = result.errors;

    TextEditor::ErrorMarkers markers;
    for (size_t index = 0; index < result.errors.size(); index = index + 1)
    {
        markers[result.errors[index].lineNumber] = result.errors[index].message;
    }
    codeEditor.SetErrorMarkers(markers);
}

static void renderSidebarContent(AppState &state)
{
    TextEditor::Coordinates cursor = codeEditor.GetCursorPosition();
    std::string lineText = codeEditor.GetCurrentLineText();
    std::string word = Intellisense::wordAtColumn(lineText, cursor.mColumn);
    Intellisense::Suggestion suggestion = Intellisense::lookup(word);

    ImGui::TextUnformatted("Aiuto contestuale");
    ImGui::Separator();

    if (suggestion.kind == Intellisense::SUGGESTION_OPCODE)
    {
        ImGui::TextWrapped("Istruzione: %s", suggestion.opcodeDoc.mnemonic.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Sintassi: %s", suggestion.opcodeDoc.signature.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Descrizione: %s", suggestion.opcodeDoc.description.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Risultato: %s", suggestion.opcodeDoc.resultHandling.c_str());
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_OPCODE_LIST)
    {
        ImGui::TextWrapped("Istruzioni che iniziano con \"%s\":", suggestion.word.c_str());
        ImGui::Spacing();
        for (size_t index = 0; index < suggestion.matches.size(); index = index + 1)
        {
            ImGui::BulletText("%s", suggestion.matches[index].c_str());
        }
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_REGISTER)
    {
        ImGui::TextWrapped("Registro: %s", suggestion.word.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_DIRECTIVE)
    {
        ImGui::TextWrapped("Direttiva: %s", suggestion.word.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else
    {
        ImGui::TextWrapped("Inizia a digitare un'istruzione (es. ADD), un registro (es. AX) o una direttiva (es. .data) per vedere qui i suggerimenti.");
    }
}

void IdeScreen::render(AppState &state)
{
    if (editorConfigured == false)
    {
        configureEditor();
    }

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("IDE", NULL, flags);

    if (state.editorNeedsReload)
    {
        codeEditor.SetText(state.content);
        state.editorNeedsReload = false;
        state.editorNeedsParse = true;
    }

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float editorWidth = totalSize.x * 0.70f;
    float sidebarWidth = totalSize.x - editorWidth - 8.0f;

    ImGui::BeginChild("EditorPane", ImVec2(editorWidth, totalSize.y), true);
    codeEditor.Render("CodeEditor");
    ImGui::EndChild();

    if (codeEditor.IsTextChanged())
    {
        state.isModified = true;
        state.editorNeedsParse = true;
    }

    ImGui::SameLine();

    ImGui::BeginChild("SidebarPane", ImVec2(sidebarWidth, totalSize.y), true);
    float buttonHeight = 60.0f;
    float docsHeight = ImGui::GetContentRegionAvail().y - buttonHeight - 8.0f;
    ImGui::BeginChild("DocsPane", ImVec2(0.0f, docsHeight), false);
    renderSidebarContent(state);
    ImGui::EndChild();

    ImVec2 buttonSize = ImVec2(160.0f, buttonHeight);
    float sidebarAvailWidth = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sidebarAvailWidth - buttonSize.x);
    if (ImGui::Button("ESEGUI", buttonSize))
    {
        state.content = codeEditor.GetText();
        ParseResult runResult = Parser::parseSource(state.content);
        state.stackLines = runResult.stackLines;
        state.dataLines = runResult.dataLines;
        state.codeLines = runResult.codeLines;
        state.parseErrors = runResult.errors;
        state.executorNeedsInit = true;
        state.currentScreen = SCREEN_EXECUTOR;
    }
    ImGui::EndChild();

    state.content = codeEditor.GetText();

    if (state.editorNeedsParse)
    {
        runParse(state);
        state.editorNeedsParse = false;
    }

    ImGui::End();
}
