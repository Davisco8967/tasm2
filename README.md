<p align="center"><img src="resources/tasm2.png" width="96" alt="Logo TASM2"></p>

<h1 align="center">TASM2</h1>

<p align="center">
IDE e simulatore didattico per l'<b>Assembly 8086</b>, pensato per chi inizia a studiare l'assembly a scuola.
</p>

<p align="center">
<a href="https://github.com/Davisco8967/tasm2/releases/latest"><img src="https://img.shields.io/github/v/release/Davisco8967/tasm2?label=versione" alt="Ultima versione"></a>
<a href="https://github.com/Davisco8967/tasm2/actions/workflows/build.yml"><img src="https://github.com/Davisco8967/tasm2/actions/workflows/build.yml/badge.svg" alt="Compilazione e test"></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/licenza-MIT-blue" alt="Licenza MIT"></a>
</p>

Scrivi il programma, leggi le spiegazioni mentre digiti ed eseguilo un'istruzione alla volta, guardando registri, flag, stack e memoria. Puoi anche tornare indietro di un'istruzione e vedere il diagramma di flusso del programma.

Progetto di **Earl Denver Balitaan Manalili** e **Davide Scozzi**, 3ª Binfv 2025/2026, IIS Pacinotti-Archimede di Roma.

<p align="center">
<a href="https://davisco8967.github.io/tasm2/"><b>🌐 Sito di TASM2</b></a> · <a href="https://davisco8967.github.io/tasm2/app/"><b>▶ Prova TASM2 Web</b></a> (anche dal telefono)
</p>

<p align="center"><img src="site/assets/img/ide-run.webp" width="860" alt="TASM2 IDE durante l'esecuzione passo passo: registri, flag, codice con l'istruzione corrente, stack, variabili e console"></p>

## Scarica

**Non sai cosa scegliere? Scarica l'IDE per il tuo sistema.** È un solo file e non serve nient'altro.

| Il tuo sistema | TASM2 IDE (consigliato) | Programmi da terminale |
|---|---|---|
| 🪟 **Windows** 10/11 | [TASM2-IDE-windows-x64.zip](https://github.com/Davisco8967/tasm2/releases/latest/download/TASM2-IDE-windows-x64.zip) | [tasm2-cli-windows-x64.zip](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-cli-windows-x64.zip) |
| 🍎 **macOS** (Intel e Apple Silicon) | [TASM2-IDE-macos-universal.zip](https://github.com/Davisco8967/tasm2/releases/latest/download/TASM2-IDE-macos-universal.zip) | [tasm2-cli-macos-universal.tar.gz](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-cli-macos-universal.tar.gz) |
| 🐧 **Linux** (64 bit) | [TASM2-IDE-linux-x86_64.AppImage](https://github.com/Davisco8967/tasm2/releases/latest/download/TASM2-IDE-linux-x86_64.AppImage) | [tasm2-cli-linux-x86_64.tar.gz](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-cli-linux-x86_64.tar.gz) |

Altre edizioni, uguali per tutti i sistemi:

| Edizione | Download |
|---|---|
| 🌐 **TASM2 Web**, nel browser e sul telefono ([aprila online](https://davisco8967.github.io/tasm2/app/)) | [tasm2-web.zip](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-web.zip) |
| 🖥️ **IDE nel browser**, la stessa finestra dell'IDE per computer | [tasm2-web-ide.zip](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-web-ide.zip) |
| 🧩 **Estensione VS Code** | [tasm2-asm8086.vsix](https://github.com/Davisco8967/tasm2/releases/latest/download/tasm2-asm8086.vsix) |

Le versioni precedenti sono nella pagina [Releases](https://github.com/Davisco8967/tasm2/releases).

### Quale scegliere?

- **TASM2 IDE**: editor, simulatore grafico, guida ed esempi in un'unica finestra. È la scelta giusta per quasi tutti.
- **TASM2 Web**: si apre con un link, anche sul telefono, e funziona offline. Pensata per la classe: tasti dell'assembly sopra la tastiera, programmi condivisi con un codice QR, testo grande per la LIM. Utile ovunque non puoi installare programmi.
- **IDE nel browser**: la finestra dell'IDE per computer dentro il browser, per chi la preferisce su Chromebook.
- **Programmi da terminale**: `tasm2` esegue e controlla i programmi; `tasm2-tui` è un debugger passo-passo nel terminale (funziona anche via SSH).
- **Estensione VS Code**: per chi scrive già codice in Visual Studio Code. Ha bisogno dei programmi da terminale.

Tutte le edizioni usano lo stesso motore: un programma si comporta allo stesso modo ovunque.

## Installazione passo passo

<details>
<summary><b>🪟 TASM2 IDE su Windows</b></summary>

1. Scarica `TASM2-IDE-windows-x64.zip`.
2. Tasto destro sul file → **Estrai tutto**.
3. Apri la cartella estratta e fai doppio clic su `TASM2_IDE.exe`.
4. Se compare *"Windows ha protetto il PC"*: clic su **Ulteriori informazioni** → **Esegui comunque**. Succede perché il programma non è firmato.

</details>

<details>
<summary><b>🍎 TASM2 IDE su macOS</b></summary>

1. Scarica `TASM2-IDE-macos-universal.zip` e aprilo: compare `TASM2 IDE.app`.
2. Trascina `TASM2 IDE.app` nella cartella **Applicazioni**.
3. La prima volta: tasto destro sull'app → **Apri** → **Apri**.
4. Se macOS la blocca ancora: **Impostazioni di Sistema** → **Privacy e sicurezza** → in basso **Apri comunque**.

L'app non è firmata da Apple, per questo serve il passo 3 solo la prima volta.

</details>

<details>
<summary><b>🐧 TASM2 IDE su Linux</b></summary>

1. Scarica `TASM2-IDE-linux-x86_64.AppImage`.
2. Rendilo eseguibile: tasto destro → Proprietà → *Consenti esecuzione*, oppure da terminale:
   ```sh
   chmod +x TASM2-IDE-linux-x86_64.AppImage
   ```
3. Doppio clic sul file.
4. Se non parte su Ubuntu 22.04 o successivi, installa una libreria mancante:
   ```sh
   sudo apt install libfuse2
   ```

I dialoghi Apri/Salva usano `zenity` o `kdialog`, già presenti nella maggior parte delle distribuzioni.

</details>

<details>
<summary><b>🌐 TASM2 Web</b></summary>

Non serve installarla: apri **https://davisco8967.github.io/tasm2/app/**. Dal menu del browser scegli *Installa app* o *Aggiungi a schermata Home* per averla come un'app che funziona anche senza connessione.

Per usarla senza internet fin da subito:

1. Scarica `tasm2-web.zip` ed estrailo in una cartella.
2. Fai doppio clic su `index.html`.

I programmi restano salvati nel browser; per tenerli al sicuro usa *Scarica .asm*.

</details>

<details>
<summary><b>🖥️ IDE nel browser</b></summary>

1. Scarica `tasm2-web-ide.zip` ed estrailo in una cartella.
2. Apri un terminale in quella cartella e avvia un piccolo server:
   ```sh
   python3 -m http.server
   ```
3. Nel browser apri **http://localhost:8000**.

Il doppio clic su `index.html` non basta: questa edizione si carica solo da un server.

</details>

<details>
<summary><b>⌨️ Programmi da terminale (<code>tasm2</code> e <code>tasm2-tui</code>)</b></summary>

**Windows**

1. Scarica `tasm2-cli-windows-x64.zip` ed estrailo, per esempio in `C:\tasm2`.
2. Menu Start → cerca *"variabili d'ambiente"* → **Variabili d'ambiente**.
3. Seleziona **Path** → **Modifica** → **Nuovo** → scrivi `C:\tasm2` → **OK**.
4. Apri un **nuovo** Prompt dei comandi e prova `tasm2 doc MOV`.

**macOS e Linux**

1. Scarica `tasm2-cli-macos-universal.tar.gz` oppure `tasm2-cli-linux-x86_64.tar.gz`.
2. Estrai l'archivio e sposta i programmi in una cartella del PATH:
   ```sh
   tar -xzf tasm2-cli-*.tar.gz
   sudo mv tasm2 tasm2-tui /usr/local/bin/
   ```
3. Solo su macOS, sblocca i programmi non firmati:
   ```sh
   sudo xattr -d com.apple.quarantine /usr/local/bin/tasm2 /usr/local/bin/tasm2-tui
   ```
4. Prova `tasm2 doc MOV`.

</details>

<details>
<summary><b>🧩 Estensione VS Code</b></summary>

1. Installa prima i **programmi da terminale** (sezione sopra): l'estensione li usa per controllare ed eseguire il codice.
2. Scarica `tasm2-asm8086.vsix`.
3. In VS Code: pannello **Estensioni** → menu **⋯** in alto → **Installa da VSIX...** → scegli il file.
4. Apri un file `.asm`:
   - gli errori compaiono sottolineati quando salvi;
   - passando il mouse su un'istruzione o un registro leggi la spiegazione;
   - ▶ (Ctrl+F5) esegue il programma, 🐞 apre il debugger passo-passo;
   - il comando **TASM2: Diagramma di flusso** apre il diagramma accanto al codice.
5. Se compare *"programma tasm2 non trovato"*: **Impostazioni** → cerca `tasm2.path` e scrivi il percorso completo di `tasm2` (e `tasm2.tuiPath` per `tasm2-tui`).

</details>

## Cosa sa fare

- Le istruzioni 8086 usate a scuola, con il comportamento e i flag del processore reale: trasferimento, aritmetica, logica, scorrimenti, salti, cicli, procedure, stack, istruzioni su stringhe con `REP`, BCD, `XLAT`.
- Le direttive TASM: `.MODEL`, `.STACK`, `.DATA`, `.CODE`, `DB/DW/DD`, `DUP` (anche annidati), `EQU`, `=`, `PROC/ENDP`, `END inizio`, `MACRO/ENDM`, `OFFSET`, `BYTE/WORD PTR`, i segmenti scritti per esteso (`DATI SEGMENT`, `ASSUME`, `PILA SEGMENT STACK`, `ENDS`) e la sintassi ideal (`DATASEG`, `CODESEG`, `STARTUPCODE`, `EXITCODE`).
- Le espressioni costanti come `N*2`, `(N+1)*2`, `'a'+1`, `tab[N-1]` e il contatore `$` (`LUNG EQU $ - msg`).
- I servizi `INT 21h` 01h, 02h, 06h, 07h, 08h, 09h, 0Ah e 4Ch.
- Errori spiegati in italiano, come quelli di TASM, con un suggerimento su come correggerli (es. *"Dimensioni diverse: AX è a 16 bit, BL è a 8 bit"*).
- Una guida integrata (F1): struttura del programma, registri, flag, modi di indirizzamento, servizi DOS, procedure e stack, errori comuni.
- Il diagramma di flusso del programma (F6 nell'IDE, scheda *Diagramma* in TASM2 Web), con i simboli usati a scuola: ovale per inizio e fine, rettangolo per le operazioni, rombo per le decisioni, parallelogramma per input e output, rettangolo con doppi lati per le procedure. Si legge in pseudocodice o in Assembly, segue l'esecuzione passo passo e si esporta come immagine.
- 10 programmi di esempio commentati, raggiungibili da *File > Apri un esempio* e dalla schermata iniziale.

Non sono supportate le istruzioni `IN`, `OUT`, `LDS`, `LES`, `IRET`, `INTO`, `LOCK`, `WAIT` ed `ESC`.

## Riga di comando

```sh
tasm2 run programma.asm      # esegue; l'input da tastiera arriva da stdin
tasm2 check programma.asm    # solo controllo errori (--json per gli editor)
tasm2 trace programma.asm    # registri e flag dopo ogni istruzione (--format dec|bin)
tasm2 doc LOOP               # spiega un'istruzione, un registro o una direttiva
tasm2 flow programma.asm > diagramma.svg   # diagramma di flusso (--asm, --theme dark)
tasm2-tui programma.asm      # debugger nel terminale
```

Codici di uscita: `0` ok, `1` errori nel codice, `2` errore durante l'esecuzione.

Le impostazioni vengono salvate in `%APPDATA%\TASM2` (Windows), `~/Library/Application Support/TASM2` (macOS), `~/.config/tasm2` (Linux) o nel browser.

## Per sviluppatori: compilare dai sorgenti

Servono CMake 3.16+ e un compilatore C++17. GLFW e FTXUI vengono scaricati in automatico.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build          # test del motore + esecuzione degli esempi
```

- **Linux**: installa prima `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`.
- **Web**: `emcmake cmake -S . -B build-web && cmake --build build-web` produce l'IDE nel browser (`index.html`) e il motore di TASM2 Web (`tasm2-engine.js`).
- **Sito e TASM2 Web** (cartella `site/`): copia il motore in `site/app/engine/`, poi `node site/tools/test-engine.js` controlla che dia gli stessi risultati della CLI sugli esempi. Per vederlo: `cd site && python3 -m http.server`. Il motore parla con l'interfaccia attraverso `src/web/EngineApi.cpp`.
- **Estensione VS Code**: `cd vscode && npx @vscode/vsce package`.
- Opzioni CMake: `TASM2_GUI`, `TASM2_CLI`, `TASM2_TUI`, `TASM2_TESTS` (tutte `ON` di default).

Il motore (parser ed esecutore) è in `src/parser` e `src/executor`: una correzione lì vale per tutte le edizioni.

**Pubblicare una nuova versione**: ogni push su `master` compila e testa il progetto su Linux e Windows. Un tag `v*` (es. `git tag v1.2.0 && git push origin v1.2.0`) compila tutte le edizioni, macOS compreso, e pubblica una Release con i file da scaricare.

**Il sito**: il workflow *Sito* pubblica `site/` su GitHub Pages a ogni push su `master` che tocca il sito o il motore. Va attivato una volta sola: *Settings → Pages → Source: GitHub Actions*.

## Segnalazioni e contributi

Hai trovato un errore o hai un'idea? Apri una [segnalazione](https://github.com/Davisco8967/tasm2/issues/new/choose) e allega, se puoi, il programma `.asm` che dà il problema. Per proporre modifiche al codice leggi [CONTRIBUTING.md](CONTRIBUTING.md).

## Autori

- **Earl Denver Balitaan Manalili**
- **Davide Scozzi**

3ª Binfv, anno scolastico 2025/2026, IIS Pacinotti-Archimede di Roma.

## Licenza

TASM2 è distribuito con licenza [MIT](LICENSE): puoi usarlo, modificarlo e ridistribuirlo citando gli autori. Le librerie e i font inclusi hanno le proprie licenze, elencate in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
