# Task 8 — Finiture, Sistema Tema e Debugging Finale

Data: 2026-05-28

## Obiettivo

Rifinire TASM2_IDE: scorciatoie file globali, sistema tema chiaro/scuro con
colore di accento personalizzabile e persistente, restyling della schermata
Home con immagine di sfondo, finestra Crediti, aggiornamento documentazione e
verifica globale del codice.

## Regole di stile (tassative)

- Nessun commento nel codice.
- Nessun operatore ternario.
- Condizioni e variabili scritte per esteso.
- Costrutti semplici, file divisi in `.cpp` e `.h`.
- Identificatori in inglese, stringhe a schermo in italiano.

## Componenti

### 1. Scorciatoie globali (`src/ui/Shortcuts.cpp`)

Le scorciatoie file (Ctrl+N nuovo, Ctrl+O apri, Ctrl+S salva) devono funzionare
in qualsiasi schermata e anche mentre l'editor di testo ha il focus.

- Spostare la gestione di Ctrl+N / Ctrl+O / Ctrl+S PRIMA del guard
  `if (io.WantTextInput) return;`.
- Lasciare dopo il guard solo le scorciatoie dell'esecutore (frecce, Space).
- Rimuovere i blocchi vuoti Ctrl+C / Ctrl+V / Ctrl+X (codice morto; l'editor
  gestisce internamente copia/incolla).

### 2. Sistema tema (`src/ui/Theme.h`, `src/ui/Theme.cpp` — nuovi)

- `enum ThemeMode { THEME_DARK, THEME_LIGHT };`
- Stato in `AppState`: `ThemeMode themeMode;` e `ImVec4 accentColor;`.
- `Theme::apply(AppState &state)`: chiamato ad ogni frame prima del rendering UI.
  - Applica `ImGui::StyleColorsDark` o `ImGui::StyleColorsLight` in base a `themeMode`.
  - Sovrascrive con `accentColor` i colori: `ImGuiCol_Button`, `ImGuiCol_ButtonHovered`,
    `ImGuiCol_ButtonActive`, `ImGuiCol_Header`, `ImGuiCol_HeaderHovered`,
    `ImGuiCol_FrameBgActive`, `ImGuiCol_CheckMark`, `ImGuiCol_SliderGrab`,
    `ImGuiCol_SliderGrabActive`, `ImGuiCol_TabActive`, `ImGuiCol_TextSelectedBg`.
  - Le varianti hovered/active derivano da `accentColor` con luminosita aumentata/ridotta.
- `Theme::clearColor(AppState &state)`: ritorna `ImVec4` per `glClearColor`
  (scuro o chiaro) usato in `main.cpp`.

### 3. Persistenza impostazioni (`src/app/Settings.h`, `src/app/Settings.cpp` — nuovi)

- File `settings.ini` nella cartella di lavoro dell'eseguibile.
- Formato `chiave=valore`, una per riga. Chiavi:
  - `themeMode` (intero: 0 scuro, 1 chiaro)
  - `accentR`, `accentG`, `accentB` (float 0..1)
  - `encoding` (intero)
  - `autoPlaySpeed` (float)
  - `splitMainRegisters` (intero 0/1)
- `Settings::load(AppState &state)`: legge il file se esiste, applica i valori,
  ignora righe non valide, usa default per chiavi mancanti.
- `Settings::save(const AppState &state)`: scrive tutte le chiavi.
- `load` chiamato dentro `initAppState`. `save` chiamato quando l'utente cambia
  un'impostazione nel menu e alla conferma di uscita.

### 4. Restyling Home (`src/ui/WelcomeScreen.cpp`, `src/ui/Texture.{h,cpp}` — nuovi, `external/stb/stb_image.h`)

- Aggiungere `external/stb/stb_image.h` (header singolo public domain) e
  includerlo in CMake (`include_directories`).
- `Texture::loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height)`:
  usa `stbi_load`, `glGenTextures`, `glBindTexture`, `glTexImage2D`
  (funzioni GL 1.1 gia disponibili via `opengl32`). Ritorna `bool` successo.
- `WelcomeScreen`: carica `Logo_esteso.png` una sola volta (texture statica nel
  file, caricata al primo render). Disegna l'immagine a tutta finestra tramite
  `ImGui::GetWindowDrawList()->AddImage` con tinta alpha ridotta (circa 0.15)
  per l'effetto trasparenza di sfondo.
- Pulsanti "Crea nuovo file" e "Apri file":
  - dimensione maggiore, font ingrandito o titolo + sottotitolo descrittivo,
  - colore di accento e stati hover curati tramite `ImGui::PushStyleColor`,
  - centrati verticalmente e orizzontalmente.
- Se l'immagine non si carica, la Home resta funzionante senza sfondo.

### 5. Crediti e documentazione (`src/ui/MenuBar.cpp`, `src/ui/HelpScreen.{h,cpp}`)

- Stato in `AppState`: `bool showCreditsWindow;`.
- `MenuBar`: nuova voce di menu "Crediti" che imposta `showCreditsWindow = true`.
- `HelpScreen` (o nuova funzione `HelpScreen::renderCredits`): se
  `showCreditsWindow` true, mostra una finestra modale piccola con titolo
  programma e nomi autori placeholder (es. "Autore 1", "Autore 2") e pulsante
  "Chiudi".
- Aggiornare i `TextWrapped` della guida: aggiungere note su temi chiaro/scuro,
  colore di accento e scorciatoie file globali.

### 6. Verifica globale

- Scansionare tutti i file `src/**/*.{cpp,h}`:
  - zero commenti, zero operatori ternari,
  - coerenza dichiarazioni `.h` / definizioni `.cpp`,
  - usi di vettori senza leak (sono `std::vector`, RAII; verificare assenza di
    `new`/`delete` raw non bilanciati),
  - nessun include mancante o ciclico.
- Build pulita di `TASM2_IDE` e `tasm2_tests`.

## Strategia di test (TDD dove applicabile)

- Logica testabile a unita: `Settings` serialize/parse.
  - Test round-trip: salva uno stato, ricarica, verifica uguaglianza dei campi.
  - Test parse robusto: righe malformate ignorate, default applicati.
- UI (tema, home, crediti, shortcut) non testabile a unita: verifica manuale a
  build ed esecuzione.

## File toccati

Nuovi:
- `src/ui/Theme.h`, `src/ui/Theme.cpp`
- `src/app/Settings.h`, `src/app/Settings.cpp`
- `src/ui/Texture.h`, `src/ui/Texture.cpp`
- `external/stb/stb_image.h`

Modificati:
- `src/app/AppState.h`, `src/app/AppState.cpp`
- `src/ui/Shortcuts.cpp`
- `src/ui/MenuBar.cpp`
- `src/ui/WelcomeScreen.cpp`
- `src/ui/HelpScreen.h`, `src/ui/HelpScreen.cpp`
- `src/main.cpp`
- `CMakeLists.txt`
- `tests/test_logic.cpp`

## Fuori scopo

- Nessun refactoring non collegato.
- Nessun salvataggio della posizione/dimensione finestra.
- Nessun tema oltre chiaro/scuro.
