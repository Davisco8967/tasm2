# Task 8 — Finiture, Tema, Scorciatoie, Home — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Scorciatoie file globali, sistema tema chiaro/scuro con accento personalizzabile e persistente, restyling Home con immagine di sfondo, finestra Crediti, docs aggiornate e verifica globale.

**Architecture:** Stato tema/impostazioni in `AppState` (campi semplici, niente dipendenza da imgui). Nuovo modulo `Settings` serializza/deserializza su `settings.ini` (logica testabile a unita). Nuovo modulo `Theme` applica stile ImGui + accento ad ogni frame. Nuovo modulo `Texture` carica PNG via `stb_image` + GL 1.1. UI rifinita in `WelcomeScreen`, `MenuBar`, `HelpScreen`.

**Tech Stack:** C++11, Dear ImGui, GLFW, OpenGL (opengl32, GL 1.1), stb_image.h.

**Regole tassative:** nessun commento, nessun operatore ternario, condizioni/variabili per esteso, identificatori inglese / stringhe italiano.

---

## File Structure

Nuovi:
- `src/app/Settings.h` / `src/app/Settings.cpp` — serialize/deserialize + load/save su file
- `src/ui/Theme.h` / `src/ui/Theme.cpp` — applica stile e accento, fornisce clear color
- `src/ui/Texture.h` / `src/ui/Texture.cpp` — carica PNG come texture OpenGL
- `external/stb/stb_image.h` — loader immagini (header singolo)

Modificati:
- `src/app/AppState.h` / `src/app/AppState.cpp` — nuovi campi e default
- `src/ui/Shortcuts.cpp` — scorciatoie globali
- `src/ui/MenuBar.cpp` — controlli tema, voce Crediti, salvataggio impostazioni
- `src/ui/WelcomeScreen.cpp` — sfondo e pulsanti
- `src/ui/HelpScreen.h` / `src/ui/HelpScreen.cpp` — crediti + docs
- `src/main.cpp` — apply tema, clear color, save su quit
- `CMakeLists.txt` — include stb, nuove sorgenti nel test target
- `tests/test_logic.cpp` — test Settings

---

## Task 1: Campi tema/impostazioni in AppState

**Files:**
- Modify: `src/app/AppState.h`
- Modify: `src/app/AppState.cpp`

- [ ] **Step 1: Aggiungere enum e campi in `AppState.h`**

Dopo l'enum `PendingAction` aggiungere:

```cpp
enum ThemeMode
{
    THEME_DARK,
    THEME_LIGHT
};
```

Dentro `struct AppState`, dopo `bool splitMainRegisters;` aggiungere:

```cpp
    ThemeMode themeMode;
    float accentR;
    float accentG;
    float accentB;
    bool showCreditsWindow;
```

- [ ] **Step 2: Default in `AppState.cpp`**

In `initAppState`, dopo `state.splitMainRegisters = false;` aggiungere:

```cpp
    state.themeMode = THEME_DARK;
    state.accentR = 0.26f;
    state.accentG = 0.59f;
    state.accentB = 0.98f;
    state.showCreditsWindow = false;
```

- [ ] **Step 3: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori.

- [ ] **Step 4: Commit**

```bash
git add src/app/AppState.h src/app/AppState.cpp
git commit -m "feat: campi tema e impostazioni in AppState"
```

---

## Task 2: Modulo Settings (serialize/deserialize) con test

**Files:**
- Create: `src/app/Settings.h`
- Create: `src/app/Settings.cpp`
- Test: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Scrivere il test che fallisce**

In `tests/test_logic.cpp`, aggiungere `#include "app/Settings.h"` accanto agli altri include in cima. Il file usa la macro `assert()` di `<cassert>` (gia inclusa) e `<cmath>` (gia incluso) per `std::fabs`. Inserire prima del `main` queste funzioni:

```cpp
void test_settings_round_trip() {
    AppState original;
    initAppState(original);
    original.themeMode = THEME_LIGHT;
    original.accentR = 0.10f;
    original.accentG = 0.20f;
    original.accentB = 0.30f;
    original.encoding = ENC_BIN;
    original.autoPlaySpeed = 7.5f;
    original.splitMainRegisters = true;

    std::string text = Settings::serialize(original);

    AppState restored;
    initAppState(restored);
    Settings::deserialize(restored, text);

    assert(restored.themeMode == THEME_LIGHT);
    assert(restored.encoding == ENC_BIN);
    assert(restored.splitMainRegisters == true);
    assert(std::fabs(restored.accentR - 0.10f) < 0.001f);
    assert(std::fabs(restored.accentG - 0.20f) < 0.001f);
    assert(std::fabs(restored.accentB - 0.30f) < 0.001f);
    assert(std::fabs(restored.autoPlaySpeed - 7.5f) < 0.001f);
}

void test_settings_malformed_ignored() {
    AppState state;
    initAppState(state);
    std::string text = "garbage line\nthemeMode=1\n=bad\nnokeyvalue\naccentR=0.42\n";
    Settings::deserialize(state, text);

    assert(state.themeMode == THEME_LIGHT);
    assert(std::fabs(state.accentR - 0.42f) < 0.001f);
}
```

Aggiungere le chiamate `test_settings_round_trip();` e `test_settings_malformed_ignored();` dentro `main()` (vicino a `test_initAppState_defaults();`).

- [ ] **Step 2: Aggiungere Settings.cpp al test target in `CMakeLists.txt`**

Nella lista sorgenti di `add_executable(tasm2_tests ...)` aggiungere la riga:

```cmake
    src/app/Settings.cpp
```

- [ ] **Step 3: Run test per verificare fallimento di compilazione/link**

Run: `cmake --build build --target tasm2_tests`
Expected: FAIL (Settings.h non esiste / simboli non definiti).

- [ ] **Step 4: Creare `src/app/Settings.h`**

```cpp
#ifndef SETTINGS_H
#define SETTINGS_H

#include <string>
#include "app/AppState.h"

namespace Settings
{
    std::string serialize(const AppState &state);
    void deserialize(AppState &state, const std::string &text);
    void load(AppState &state);
    void save(const AppState &state);
}

#endif
```

- [ ] **Step 5: Creare `src/app/Settings.cpp`**

```cpp
#include "app/Settings.h"
#include <sstream>
#include <fstream>

static const char *SETTINGS_FILE_PATH = "settings.ini";

std::string Settings::serialize(const AppState &state)
{
    std::ostringstream out;
    int themeValue = 0;
    if (state.themeMode == THEME_LIGHT)
    {
        themeValue = 1;
    }
    int splitValue = 0;
    if (state.splitMainRegisters)
    {
        splitValue = 1;
    }
    out << "themeMode=" << themeValue << "\n";
    out << "accentR=" << state.accentR << "\n";
    out << "accentG=" << state.accentG << "\n";
    out << "accentB=" << state.accentB << "\n";
    out << "encoding=" << (int)state.encoding << "\n";
    out << "autoPlaySpeed=" << state.autoPlaySpeed << "\n";
    out << "splitMainRegisters=" << splitValue << "\n";
    return out.str();
}

static bool parseLine(const std::string &line, std::string &key, std::string &value)
{
    std::string::size_type separator = line.find('=');
    if (separator == std::string::npos)
    {
        return false;
    }
    if (separator == 0)
    {
        return false;
    }
    key = line.substr(0, separator);
    value = line.substr(separator + 1);
    if (key.empty())
    {
        return false;
    }
    if (value.empty())
    {
        return false;
    }
    return true;
}

void Settings::deserialize(AppState &state, const std::string &text)
{
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
        {
            continue;
        }
        if (line[line.size() - 1] == '\r')
        {
            line.erase(line.size() - 1);
        }
        std::string key;
        std::string value;
        bool ok = parseLine(line, key, value);
        if (ok == false)
        {
            continue;
        }
        if (key == "themeMode")
        {
            int themeValue = std::atoi(value.c_str());
            if (themeValue == 1)
            {
                state.themeMode = THEME_LIGHT;
            }
            else
            {
                state.themeMode = THEME_DARK;
            }
        }
        else if (key == "accentR")
        {
            state.accentR = (float)std::atof(value.c_str());
        }
        else if (key == "accentG")
        {
            state.accentG = (float)std::atof(value.c_str());
        }
        else if (key == "accentB")
        {
            state.accentB = (float)std::atof(value.c_str());
        }
        else if (key == "encoding")
        {
            state.encoding = (ValueEncoding)std::atoi(value.c_str());
        }
        else if (key == "autoPlaySpeed")
        {
            state.autoPlaySpeed = (float)std::atof(value.c_str());
        }
        else if (key == "splitMainRegisters")
        {
            int splitValue = std::atoi(value.c_str());
            if (splitValue == 1)
            {
                state.splitMainRegisters = true;
            }
            else
            {
                state.splitMainRegisters = false;
            }
        }
    }
}

void Settings::load(AppState &state)
{
    std::ifstream file(SETTINGS_FILE_PATH);
    if (file.is_open() == false)
    {
        return;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    Settings::deserialize(state, buffer.str());
}

void Settings::save(const AppState &state)
{
    std::ofstream file(SETTINGS_FILE_PATH);
    if (file.is_open() == false)
    {
        return;
    }
    file << Settings::serialize(state);
    file.close();
}
```

Nota: includere `<cstdlib>` per `std::atoi`/`std::atof` se non gia incluso transitivamente. Aggiungere `#include <cstdlib>` in cima a `Settings.cpp`.

- [ ] **Step 6: Run test per verificare passaggio**

Run: `cmake --build build --target tasm2_tests` poi eseguire `build/tasm2_tests` (o `./tasm2_tests`).
Expected: tutti i test PASS inclusi i due nuovi.

- [ ] **Step 7: Commit**

```bash
git add src/app/Settings.h src/app/Settings.cpp tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: modulo Settings con serialize/deserialize e test"
```

---

## Task 3: Caricamento/salvataggio impostazioni nel ciclo app

**Files:**
- Modify: `src/app/AppState.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Caricare impostazioni in `initAppState`**

In `AppState.cpp`, aggiungere include in cima:

```cpp
#include "app/Settings.h"
```

Alla fine di `initAppState`, dopo l'impostazione di `showCreditsWindow`, aggiungere:

```cpp
    Settings::load(state);
```

- [ ] **Step 2: Salvare impostazioni alla chiusura in `main.cpp`**

In `main.cpp`, aggiungere include:

```cpp
#include "app/Settings.h"
```

Dentro il blocco `if (state.confirmedQuit)`, prima di `keepRunning = false;`, aggiungere:

```cpp
            Settings::save(state);
```

- [ ] **Step 3: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori.

- [ ] **Step 4: Commit**

```bash
git add src/app/AppState.cpp src/main.cpp
git commit -m "feat: carica impostazioni all'avvio e salva alla chiusura"
```

---

## Task 4: Modulo Theme e applicazione in main

**Files:**
- Create: `src/ui/Theme.h`
- Create: `src/ui/Theme.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Creare `src/ui/Theme.h`**

```cpp
#ifndef THEME_H
#define THEME_H

#include <imgui/imgui.h>
#include "app/AppState.h"

namespace Theme
{
    void apply(const AppState &state);
    ImVec4 clearColor(const AppState &state);
}

#endif
```

- [ ] **Step 2: Creare `src/ui/Theme.cpp`**

```cpp
#include "ui/Theme.h"

static ImVec4 scaleColor(const ImVec4 &base, float factor)
{
    ImVec4 result;
    result.x = base.x * factor;
    result.y = base.y * factor;
    result.z = base.z * factor;
    result.w = base.w;
    if (result.x > 1.0f)
    {
        result.x = 1.0f;
    }
    if (result.y > 1.0f)
    {
        result.y = 1.0f;
    }
    if (result.z > 1.0f)
    {
        result.z = 1.0f;
    }
    return result;
}

void Theme::apply(const AppState &state)
{
    if (state.themeMode == THEME_LIGHT)
    {
        ImGui::StyleColorsLight();
    }
    else
    {
        ImGui::StyleColorsDark();
    }

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = scaleColor(accent, 1.2f);
    ImVec4 accentActive = scaleColor(accent, 0.8f);

    ImGuiStyle &style = ImGui::GetStyle();
    style.Colors[ImGuiCol_Button] = accent;
    style.Colors[ImGuiCol_ButtonHovered] = accentHovered;
    style.Colors[ImGuiCol_ButtonActive] = accentActive;
    style.Colors[ImGuiCol_Header] = accent;
    style.Colors[ImGuiCol_HeaderHovered] = accentHovered;
    style.Colors[ImGuiCol_HeaderActive] = accentActive;
    style.Colors[ImGuiCol_FrameBgActive] = accentActive;
    style.Colors[ImGuiCol_CheckMark] = accent;
    style.Colors[ImGuiCol_SliderGrab] = accent;
    style.Colors[ImGuiCol_SliderGrabActive] = accentActive;
    style.Colors[ImGuiCol_TabActive] = accent;
    style.Colors[ImGuiCol_TabHovered] = accentHovered;

    ImVec4 selected = accent;
    selected.w = 0.4f;
    style.Colors[ImGuiCol_TextSelectedBg] = selected;
}

ImVec4 Theme::clearColor(const AppState &state)
{
    if (state.themeMode == THEME_LIGHT)
    {
        return ImVec4(0.90f, 0.91f, 0.93f, 1.0f);
    }
    return ImVec4(0.15f, 0.16f, 0.21f, 1.0f);
}
```

- [ ] **Step 3: Applicare il tema in `main.cpp`**

In `main.cpp` aggiungere include:

```cpp
#include "ui/Theme.h"
```

Subito dopo `ImGui::NewFrame();` (e prima di `MenuBar::render(state);`) aggiungere:

```cpp
        Theme::apply(state);
```

Sostituire la riga `glClearColor(0.15f, 0.16f, 0.21f, 1.0f);` con:

```cpp
        ImVec4 backgroundColor = Theme::clearColor(state);
        glClearColor(backgroundColor.x, backgroundColor.y, backgroundColor.z, backgroundColor.w);
```

- [ ] **Step 4: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori.

- [ ] **Step 5: Commit**

```bash
git add src/ui/Theme.h src/ui/Theme.cpp src/main.cpp
git commit -m "feat: sistema tema chiaro/scuro con accento applicato per frame"
```

---

## Task 5: Controlli tema nel menu Impostazioni

**Files:**
- Modify: `src/ui/MenuBar.cpp`

- [ ] **Step 1: Aggiungere include Settings in `MenuBar.cpp`**

In cima aggiungere:

```cpp
#include "app/Settings.h"
```

- [ ] **Step 2: Aggiungere i controlli tema nel menu Impostazioni**

Dentro `if (ImGui::BeginMenu("Impostazioni"))`, dopo il blocco "Registri principali" e prima di `ImGui::EndMenu();`, aggiungere:

```cpp
            ImGui::Separator();
            ImGui::TextUnformatted("Tema");
            int themeValue = 0;
            if (state.themeMode == THEME_LIGHT)
            {
                themeValue = 1;
            }
            bool themeChanged = false;
            if (ImGui::RadioButton("Tema scuro", &themeValue, 0))
            {
                themeChanged = true;
            }
            if (ImGui::RadioButton("Tema chiaro", &themeValue, 1))
            {
                themeChanged = true;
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
            ImGui::TextUnformatted("Colore di accento");
            float accentColor[3];
            accentColor[0] = state.accentR;
            accentColor[1] = state.accentG;
            accentColor[2] = state.accentB;
            bool accentChanged = ImGui::ColorEdit3("##accentColor", accentColor);
            if (accentChanged)
            {
                state.accentR = accentColor[0];
                state.accentG = accentColor[1];
                state.accentB = accentColor[2];
            }

            if (themeChanged || accentChanged)
            {
                Settings::save(state);
            }
```

- [ ] **Step 3: Salvare anche al cambio degli altri controlli del menu**

Per garantire la persistenza di codifica, velocita e registri, alla fine del menu Impostazioni (subito prima di `ImGui::EndMenu();`) aggiungere:

```cpp
            if (ImGui::IsWindowFocused() && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
            {
                Settings::save(state);
            }
```

- [ ] **Step 4: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila. Avviare l'app: il menu Impostazioni mostra radio tema e color picker; cambiando tema l'interfaccia cambia, l'accento aggiorna i pulsanti.

- [ ] **Step 5: Commit**

```bash
git add src/ui/MenuBar.cpp
git commit -m "feat: controlli tema e colore accento nel menu Impostazioni"
```

---

## Task 6: Scorciatoie file globali

**Files:**
- Modify: `src/ui/Shortcuts.cpp`

- [ ] **Step 1: Riordinare le scorciatoie e rimuovere C/V/X**

Sostituire l'intero corpo di `Shortcuts::handle` con:

```cpp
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
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
    {
        FileManager::saveFile(state);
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
```

Nota: la riga `state.isPlaying = (state.isPlaying == false);` non e un ternario, e un'assegnazione booleana gia presente nel codice originale; mantenerla.

- [ ] **Step 2: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila. Verifica manuale: nell'editor IDE, mentre il cursore e nel testo, Ctrl+S salva, Ctrl+N e Ctrl+O funzionano.

- [ ] **Step 3: Commit**

```bash
git add src/ui/Shortcuts.cpp
git commit -m "fix: scorciatoie file globali attive anche durante input testo"
```

---

## Task 7: Loader immagini (stb_image + Texture)

**Files:**
- Create: `external/stb/stb_image.h`
- Create: `src/ui/Texture.h`
- Create: `src/ui/Texture.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Ottenere `stb_image.h`**

Scaricare l'header singolo public-domain da `https://raw.githubusercontent.com/nothings/stb/master/stb_image.h` e salvarlo in `external/stb/stb_image.h`. (Durante l'esecuzione inline: usare WebFetch su quell'URL e scrivere il contenuto nel file.)
Expected: file presente, inizia con `/* stb_image - v...`.

- [ ] **Step 2: Aggiungere include dir in `CMakeLists.txt`**

Dentro `include_directories(...)` aggiungere la riga:

```cmake
    ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
```

- [ ] **Step 3: Creare `src/ui/Texture.h`**

```cpp
#ifndef TEXTURE_H
#define TEXTURE_H

#include <string>

namespace Texture
{
    bool loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height);
}

#endif
```

- [ ] **Step 4: Creare `src/ui/Texture.cpp`**

```cpp
#include "ui/Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <GLFW/glfw3.h>

bool Texture::loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height)
{
    int channels = 0;
    unsigned char *pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (pixels == nullptr)
    {
        return false;
    }

    GLuint generatedId = 0;
    glGenTextures(1, &generatedId);
    glBindTexture(GL_TEXTURE_2D, generatedId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    stbi_image_free(pixels);
    textureId = (unsigned int)generatedId;
    return true;
}
```

- [ ] **Step 5: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori (la sorgente e gia inclusa via `file(GLOB_RECURSE APP_SOURCES "src/*.cpp")`).

- [ ] **Step 6: Commit**

```bash
git add external/stb/stb_image.h src/ui/Texture.h src/ui/Texture.cpp CMakeLists.txt
git commit -m "feat: loader PNG con stb_image e helper Texture"
```

---

## Task 8: Restyling schermata Home

**Files:**
- Modify: `src/ui/WelcomeScreen.cpp`

- [ ] **Step 1: Riscrivere `WelcomeScreen.cpp`**

Sostituire l'intero contenuto con:

```cpp
#include "ui/WelcomeScreen.h"
#include "ui/Texture.h"
#include "app/Actions.h"
#include <imgui/imgui.h>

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

    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 windowSize = ImGui::GetWindowSize();

    if (backgroundLoaded)
    {
        float imageAspect = (float)backgroundWidth / (float)backgroundHeight;
        float drawWidth = windowSize.x * 0.6f;
        float drawHeight = drawWidth / imageAspect;
        float drawX = windowPos.x + (windowSize.x - drawWidth) / 2.0f;
        float drawY = windowPos.y + (windowSize.y - drawHeight) / 2.0f;
        ImVec2 topLeft = ImVec2(drawX, drawY);
        ImVec2 bottomRight = ImVec2(drawX + drawWidth, drawY + drawHeight);
        ImU32 tint = IM_COL32(255, 255, 255, 38);
        ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)backgroundTextureId, topLeft, bottomRight, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint);
    }

    ImVec2 buttonSize = ImVec2(340.0f, 90.0f);
    float buttonX = (windowSize.x - buttonSize.x) / 2.0f;

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = ImVec4(state.accentR * 1.2f, state.accentG * 1.2f, state.accentB * 1.2f, 1.0f);

    ImGui::Dummy(ImVec2(0.0f, 100.0f));

    float titleWidth = ImGui::CalcTextSize("TASM2 IDE").x;
    ImGui::SetCursorPosX((windowSize.x - titleWidth) / 2.0f);
    ImGui::TextUnformatted("TASM2 IDE");

    float subtitleWidth = ImGui::CalcTextSize("Ambiente di sviluppo Assembly 8086").x;
    ImGui::SetCursorPosX((windowSize.x - subtitleWidth) / 2.0f);
    ImGui::TextUnformatted("Ambiente di sviluppo Assembly 8086");

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    ImGui::PushStyleColor(ImGuiCol_Button, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHovered);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);

    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Crea nuovo file", buttonSize))
    {
        Actions::requestNew(state);
    }

    ImGui::Dummy(ImVec2(0.0f, 30.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Apri file", buttonSize))
    {
        Actions::requestOpen(state);
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    ImGui::End();
}
```

- [ ] **Step 2: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila. Verifica manuale: la Home mostra il logo in trasparenza dietro al titolo e ai due pulsanti arrotondati con colore di accento.

- [ ] **Step 3: Commit**

```bash
git add src/ui/WelcomeScreen.cpp
git commit -m "feat: home con sfondo logo trasparente e pulsanti curati"
```

---

## Task 9: Menu e finestra Crediti

**Files:**
- Modify: `src/ui/MenuBar.cpp`
- Modify: `src/ui/HelpScreen.h`
- Modify: `src/ui/HelpScreen.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Aggiungere voce di menu "Crediti" in `MenuBar.cpp`**

Dopo il blocco `if (ImGui::BeginMenu("Aiuto"))` (subito prima di `ImGui::EndMainMenuBar();`) aggiungere:

```cpp
        if (ImGui::BeginMenu("Crediti"))
        {
            if (ImGui::MenuItem("Informazioni sugli autori"))
            {
                state.showCreditsWindow = true;
            }
            ImGui::EndMenu();
        }
```

- [ ] **Step 2: Dichiarare `renderCredits` in `HelpScreen.h`**

Aprire `HelpScreen.h` e dentro il namespace `HelpScreen` aggiungere accanto a `render`:

```cpp
    void renderCredits(AppState &state);
```

- [ ] **Step 3: Implementare `renderCredits` in `HelpScreen.cpp`**

Alla fine del file, dopo la funzione `render`, aggiungere:

```cpp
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
```

- [ ] **Step 4: Chiamare `renderCredits` in `main.cpp`**

Dopo `HelpScreen::render(state);` aggiungere:

```cpp
        HelpScreen::renderCredits(state);
```

- [ ] **Step 5: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila. Verifica manuale: menu "Crediti" apre una modale con autori placeholder e pulsante "Chiudi".

- [ ] **Step 6: Commit**

```bash
git add src/ui/MenuBar.cpp src/ui/HelpScreen.h src/ui/HelpScreen.cpp src/main.cpp
git commit -m "feat: menu Crediti con finestra modale autori"
```

---

## Task 10: Aggiornamento documentazione Aiuto

**Files:**
- Modify: `src/ui/HelpScreen.cpp`

- [ ] **Step 1: Aggiungere righe su temi e scorciatoie globali**

Dentro `HelpScreen::render`, dopo la riga `ImGui::TextWrapped("File: ...");` aggiungere:

```cpp
    ImGui::TextWrapped("Tema: dal menu Impostazioni puoi scegliere tra tema chiaro e scuro e personalizzare il colore di accento. Le preferenze vengono salvate e riapplicate al riavvio.");
    ImGui::TextWrapped("Scorciatoie globali: Ctrl+N, Ctrl+O e Ctrl+S funzionano in qualsiasi schermata, anche mentre scrivi nell'editor.");
    ImGui::TextWrapped("Esecutore: usa la freccia destra per avanzare di un'istruzione, la freccia sinistra per tornare indietro e la barra spaziatrice per avviare o mettere in pausa l'esecuzione automatica.");
```

- [ ] **Step 2: Build**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila. Verifica manuale: la finestra Aiuto mostra le nuove righe.

- [ ] **Step 3: Commit**

```bash
git add src/ui/HelpScreen.cpp
git commit -m "docs: guida aggiornata con temi e scorciatoie globali"
```

---

## Task 11: Verifica globale

**Files:**
- Tutti i file `src/**/*.{cpp,h}`

- [ ] **Step 1: Scansione commenti e ternari**

Cercare nel codice `src/`:
- commenti `//` e `/*` (Grep pattern `//` e `/\*`) — rimuovere ogni commento residuo introdotto.
- operatori ternari (Grep pattern `\?` con `:`) — verificare che nessuna nuova espressione `condizione ? a : b` sia stata introdotta. Le righe come `state.isPlaying = (state.isPlaying == false);` non sono ternari.

Expected: zero commenti, zero ternari nei file modificati/creati.

- [ ] **Step 2: Coerenza .h/.cpp**

Verificare che ogni funzione dichiarata nei nuovi header (`Settings.h`, `Theme.h`, `Texture.h`, `HelpScreen.h`) abbia definizione corrispondente e firme identiche.

- [ ] **Step 3: Memory leak / risorse**

Verificare assenza di `new`/`delete` raw non bilanciati introdotti. Le strutture dati restano `std::vector` (RAII). La texture OpenGL `backgroundTextureId` resta allocata per tutta la durata del programma (singola, liberata dall'OS alla chiusura): comportamento accettabile per una risorsa caricata una volta.

- [ ] **Step 4: Build completa di entrambi i target**

Run: `cmake --build build`
Expected: `TASM2_IDE` e `tasm2_tests` compilano senza warning di errore.

- [ ] **Step 5: Eseguire i test**

Run: eseguire `tasm2_tests`.
Expected: tutti i test PASS.

- [ ] **Step 6: Verifica manuale funzionale dell'app**

Avviare `TASM2_IDE` e verificare:
- Ctrl+N/O/S globali (anche durante editing).
- Cambio tema chiaro/scuro e colore accento riflesso ovunque; chiusura e riapertura mantengono le preferenze (`settings.ini` creato).
- Home con sfondo logo e pulsanti curati.
- Menu Crediti apre la modale.
- Aiuto mostra le nuove righe.

- [ ] **Step 7: Commit finale (se servono correzioni)**

```bash
git add -A
git commit -m "chore: verifica globale Task 8 - stile, coerenza header, build"
```

---

## Self-Review (autore del piano)

- Copertura spec: scorciatoie globali (Task 6), tema chiaro/scuro + accento (Task 4,5), persistenza (Task 2,3), home con immagine (Task 7,8), crediti (Task 9), docs (Task 10), verifica globale (Task 11). Tutte le sezioni dello spec hanno un task.
- Placeholder: nessun "TBD"/"TODO" lasciato; stb_image.h ottenuto via download in Task 7 Step 1.
- Coerenza tipi: `Settings::serialize/deserialize/load/save`, `Theme::apply/clearColor`, `Texture::loadFromFile`, `HelpScreen::renderCredits` usati con firme identiche tra header, definizione e chiamanti. Campi `AppState`: `themeMode`, `accentR/G/B`, `showCreditsWindow` coerenti ovunque.
