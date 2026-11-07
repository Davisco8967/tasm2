# TASM2

IDE e simulatore didattico per l'**Assembly 8086**, pensato per chi inizia a studiare l'assembly a scuola.
Scrivi il programma, leggi le spiegazioni mentre digiti ed eseguilo un'istruzione alla volta, guardando registri, flag, stack e memoria. Puoi anche tornare indietro di un'istruzione.

Progetto di Earl Denver Balitaan Manalili e Davide Scozzi, 3ª Binfv 2025/2026, IIS Pacinotti-Archimede di Roma.

## Edizioni

| Edizione | Per chi | Dove si trova |
|---|---|---|
| **TASM2 IDE** (Windows, macOS, Linux) | L'ambiente completo con editor e simulatore grafico | Release: `TASM2-IDE-*` |
| **TASM2 Web** | Si apre nel browser, senza installare nulla (va anche su Chromebook) | Release: `tasm2-web.zip` |
| **`tasm2`** (CLI) | Esegue, controlla e traccia i programmi da terminale | Release: `tasm2-cli-*` |
| **`tasm2-tui`** | Debugger passo-passo nel terminale, utile anche via SSH | Release: `tasm2-cli-*` |
| **Estensione VS Code** | Colori, errori spiegati, documentazione al passaggio del mouse, pulsante Esegui | Release: `tasm2-asm8086.vsix` |

Tutte le edizioni usano lo stesso motore (parser ed esecutore in `src/parser` e `src/executor`). Una correzione al motore vale quindi per tutte.

## Cosa sa fare

- Le istruzioni 8086 usate a scuola, con il comportamento e i flag del processore reale: trasferimento, aritmetica, logica, scorrimenti, salti, cicli, procedure, stack, istruzioni su stringhe con `REP`, BCD, `XLAT`.
- Le direttive TASM: `.MODEL`, `.STACK`, `.DATA`, `.CODE`, `DB/DW/DD`, `DUP`, `EQU`, `=`, `PROC/ENDP`, `END inizio`, `MACRO/ENDM`, `OFFSET`, `BYTE/WORD PTR`, e la sintassi ideal (`DATASEG`, `CODESEG`, `STARTUPCODE`, `EXITCODE`).
- I servizi `INT 21h` 01h, 02h, 06h, 07h, 08h, 09h, 0Ah e 4Ch.
- Errori spiegati in italiano, come quelli di TASM, con un suggerimento su come correggerli (es. *"Dimensioni diverse: AX è a 16 bit, BL è a 8 bit"*).
- Una guida integrata (F1): struttura del programma, registri, flag, modi di indirizzamento, servizi DOS, procedure e stack, errori comuni.
- 10 programmi di esempio commentati, raggiungibili da *File > Apri un esempio* e dalla schermata iniziale.

Non sono supportate le istruzioni `IN`, `OUT`, `LDS`, `LES`, `IRET`, `INTO`, `LOCK`, `WAIT` ed `ESC`.

## Riga di comando

```sh
tasm2 run programma.asm      # esegue; l'input da tastiera arriva da stdin
tasm2 check programma.asm    # solo controllo errori (--json per gli editor)
tasm2 trace programma.asm    # registri e flag dopo ogni istruzione (--format dec|bin)
tasm2 doc LOOP               # spiega un'istruzione, un registro o una direttiva
tasm2-tui programma.asm      # debugger nel terminale
```

Codici di uscita: `0` ok, `1` errori nel codice, `2` errore durante l'esecuzione.

## Compilare dai sorgenti

Servono CMake 3.16+ e un compilatore C++17. GLFW e FTXUI vengono scaricati in automatico.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build          # test del motore + esecuzione degli esempi
```

- **Linux**: installa prima `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`. I dialoghi Apri/Salva usano `zenity` o `kdialog`.
- **Web**: `emcmake cmake -S . -B build-web && cmake --build build-web`, poi servi la cartella con `python3 -m http.server`.
- **Estensione VS Code**: `cd vscode && npx @vscode/vsce package`.
- Opzioni CMake: `TASM2_GUI`, `TASM2_CLI`, `TASM2_TUI`, `TASM2_TESTS` (tutte `ON` di default).

## Note

- **macOS**: l'app non è firmata da Apple. La prima volta aprila con tasto destro → *Apri*.
- Le impostazioni vengono salvate in `%APPDATA%\TASM2` (Windows), `~/Library/Application Support/TASM2` (macOS), `~/.config/tasm2` (Linux) o nel browser.
- Ogni push su `master` compila e testa il progetto su Linux e Windows. Un tag `v*` compila tutte le edizioni, macOS compreso, e pubblica una Release.
