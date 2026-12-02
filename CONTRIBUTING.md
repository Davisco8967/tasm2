# Contribuire a TASM2

Grazie dell'interesse! TASM2 è un progetto scolastico, ma correzioni e idee sono benvenute.

## Segnalare un problema

Apri una [segnalazione](https://github.com/Davisco8967/tasm2/issues/new/choose) indicando l'edizione, la versione e, se puoi, il programma `.asm` che dà il problema.

## Proporre una modifica

1. Fai un fork del repository e crea un ramo per la modifica.
2. Compila e lancia i test (servono CMake 3.16+ e un compilatore C++17):
   ```sh
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build -j
   ctest --test-dir build
   ```
3. Se tocchi il motore (`src/parser`, `src/executor`), aggiungi un test in `tests/` e controlla che anche TASM2 Web dia gli stessi risultati: `node site/tools/test-engine.js` (vedi il README, sezione *Per sviluppatori*).
4. Apri una pull request verso `master` spiegando cosa cambia e perché.

Il motore è condiviso da tutte le edizioni (IDE, TASM2 Web, terminale, VS Code): una correzione lì vale ovunque.

## Stile

- Codice C++17, nomi in inglese, messaggi per l'utente in italiano.
- Gli errori mostrati agli studenti devono spiegare cosa non va e come correggerlo.

Inviando un contributo accetti che venga distribuito con la [licenza MIT](LICENSE) del progetto.
