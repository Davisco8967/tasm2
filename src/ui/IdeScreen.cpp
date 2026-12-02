#include "ui/IdeScreen.h"
#include "ui/AsmLanguage.h"
#include "app/Actions.h"
#include "parser/Parser.h"
#include "parser/Tokens.h"
#include "intellisense/Intellisense.h"
#include <imgui/imgui.h>
#include <TextEditor.h>
#include <string>

static TextEditor codeEditor;
static bool editorConfigured = false;
static int appliedTheme = -1;

static void configureEditor()
{
    codeEditor.SetShowWhitespaces(false);
    codeEditor.SetTabSize(4);
    codeEditor.SetLanguageDefinition(AsmLanguage::definition());
    editorConfigured = true;
}

static void applyEditorTheme(const AppState &state)
{
    int theme = (int)state.themeMode;
    if (theme == appliedTheme)
    {
        return;
    }
    codeEditor.SetPalette(AsmLanguage::palette(state.themeMode == THEME_LIGHT));
    appliedTheme = theme;
}

static void runParse(AppState &state)
{
    ParseResult result = Parser::parseSource(state.content);
    state.stackLines = result.stackLines;
    state.dataLines = result.dataLines;
    state.codeLines = result.codeLines;
    state.parseErrors = result.errors;
    state.entryLabel = result.entryLabel;

    TextEditor::ErrorMarkers markers;
    for (size_t index = 0; index < result.errors.size(); index = index + 1)
    {
        int line = result.errors[index].lineNumber;
        if (markers.count(line) != 0)
        {
            markers[line] = markers[line] + "\n" + result.errors[index].message;
        }
        else
        {
            markers[line] = result.errors[index].message;
        }
    }
    codeEditor.SetErrorMarkers(markers);
}

static void moveCursorToLine(int lineNumber)
{
    int line = lineNumber - 1;
    if (line < 0)
    {
        line = 0;
    }
    codeEditor.SetCursorPosition(TextEditor::Coordinates(line, 0));
}

static void renderMultiline(const std::string &label, const std::string &text)
{
    ImGui::TextDisabled("%s", label.c_str());
    ImGui::Indent();
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::Unindent();
    ImGui::Spacing();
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
        const Documentation::OpcodeDoc &doc = suggestion.opcodeDoc;
        ImGui::Text("%s", doc.mnemonic.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", doc.category.c_str());
        ImGui::Spacing();
        renderMultiline("Sintassi", doc.signature);
        renderMultiline("Cosa fa", doc.description);
        renderMultiline("Risultato", doc.resultHandling);
        renderMultiline("Flag modificati", doc.flags);
        ImGui::TextDisabled("Esempio");
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        float lineCount = 1.0f;
        for (size_t index = 0; index < doc.example.size(); index = index + 1)
        {
            if (doc.example[index] == '\n')
            {
                lineCount = lineCount + 1.0f;
            }
        }
        float height = lineCount * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().WindowPadding.y * 2.0f;
        ImGui::BeginChild("ExampleBox", ImVec2(0.0f, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
        ImGui::TextUnformatted(doc.example.c_str());
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_OPCODE_LIST)
    {
        ImGui::TextWrapped("Istruzioni che iniziano con \"%s\":", suggestion.word.c_str());
        ImGui::Spacing();
        for (size_t index = 0; index < suggestion.matches.size(); index = index + 1)
        {
            Documentation::OpcodeDoc doc;
            if (Documentation::lookupOpcode(suggestion.matches[index], doc))
            {
                ImGui::BulletText("%s", doc.signature.c_str());
            }
            else
            {
                ImGui::BulletText("%s", suggestion.matches[index].c_str());
            }
        }
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_REGISTER)
    {
        ImGui::Text("Registro %s", Tokens::toUpper(suggestion.word).c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_DIRECTIVE)
    {
        ImGui::Text("Direttiva %s", Tokens::toUpper(suggestion.word).c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else
    {
        ImGui::TextWrapped("Sposta il cursore su un'istruzione (es. ADD), un registro (es. AX) o una direttiva (es. .data) per vederne qui la spiegazione.");
        ImGui::Spacing();
        ImGui::TextWrapped("Passa il mouse su un registro nell'editor per un promemoria veloce. La guida completa è nel menu Aiuto (F1).");
    }
}

static void renderProblems(AppState &state, float height)
{
    ImGui::BeginChild("ProblemsPane", ImVec2(0.0f, height), ImGuiChildFlags_Borders);
    if (state.parseErrors.empty())
    {
        ImGui::TextUnformatted("Nessun errore: premi ESEGUI (F5).");
    }
    else
    {
        ImGui::Text("Errori: %d  (clicca per andare alla riga)", (int)state.parseErrors.size());
        ImGui::Separator();
        for (size_t index = 0; index < state.parseErrors.size(); index = index + 1)
        {
            const ParseError &error = state.parseErrors[index];
            std::string label = "Riga " + std::to_string(error.lineNumber) + ": " + error.message;
            ImGui::PushID((int)index);
            ImGui::TextWrapped("%s", label.c_str());
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_HeaderHovered, 0.35f));
            }
            if (ImGui::IsItemClicked())
            {
                moveCursorToLine(error.lineNumber);
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void IdeScreen::render(AppState &state)
{
    if (editorConfigured == false)
    {
        configureEditor();
    }
    applyEditorTheme(state);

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
    if (state.pendingEditorLine > 0)
    {
        moveCursorToLine(state.pendingEditorLine);
        state.pendingEditorLine = -1;
    }

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float editorWidth = totalSize.x * 0.66f;
    float sidebarWidth = totalSize.x - editorWidth - ImGui::GetStyle().ItemSpacing.x;

    ImGui::BeginChild("EditorPane", ImVec2(editorWidth, totalSize.y), ImGuiChildFlags_Borders);
    codeEditor.Render("CodeEditor");
    ImGui::EndChild();

    if (codeEditor.IsTextChanged())
    {
        state.content = codeEditor.GetText();
        state.isModified = true;
        state.editorNeedsParse = true;
    }
    if (state.editorNeedsParse)
    {
        runParse(state);
        state.editorNeedsParse = false;
    }

    ImGui::SameLine();

    ImGui::BeginChild("SidebarPane", ImVec2(sidebarWidth, totalSize.y), ImGuiChildFlags_Borders);
    float buttonHeight = ImGui::GetFrameHeight() * 2.2f;
    float problemsHeight = ImGui::GetTextLineHeightWithSpacing() * 3.0f;
    if (state.parseErrors.empty() == false)
    {
        problemsHeight = ImGui::GetContentRegionAvail().y * 0.45f;
    }
    float docsHeight = ImGui::GetContentRegionAvail().y - buttonHeight - ImGui::GetFrameHeight() - problemsHeight - ImGui::GetStyle().ItemSpacing.y * 3.0f;
    ImGui::BeginChild("DocsPane", ImVec2(0.0f, docsHeight), ImGuiChildFlags_None);
    renderSidebarContent(state);
    ImGui::EndChild();

    renderProblems(state, problemsHeight);

    if (ImGui::Button("Diagramma di flusso  (F6)", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f)))
    {
        state.showFlowWindow = (state.showFlowWindow == false);
    }
    if (ImGui::Button("ESEGUI  (F5)", ImVec2(ImGui::GetContentRegionAvail().x, buttonHeight)))
    {
        Actions::runProgram(state);
    }
    ImGui::EndChild();

    ImGui::End();
}
