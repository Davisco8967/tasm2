#include "ui/HelpScreen.h"
#include "docs/Documentation.h"
#include <imgui/imgui.h>
#include <vector>
#include <string>

static void codeBlock(const char *identifier, const char *text)
{
    int lineCount = 1;
    for (const char *cursor = text; *cursor != '\0'; cursor = cursor + 1)
    {
        if (*cursor == '\n')
        {
            lineCount = lineCount + 1;
        }
    }
    float height = lineCount * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().WindowPadding.y * 2.0f;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::BeginChild(identifier, ImVec2(0.0f, height), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::TextUnformatted(text);
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

static void definitionRow(const char *term, const char *meaning)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(term);
    ImGui::TableSetColumnIndex(1);
    ImGui::TextWrapped("%s", meaning);
}

static bool beginDefinitionTable(const char *identifier, const char *firstHeader, const char *secondHeader)
{
    if (ImGui::BeginTable(identifier, 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn(firstHeader, ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 11.0f);
        ImGui::TableSetupColumn(secondHeader, ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        return true;
    }
    return false;
}

static const char *modifierKey()
{
#if defined(__APPLE__) && !defined(__EMSCRIPTEN__)
    return "Cmd";
#else
    return "Ctrl";
#endif
}

void HelpScreen::render(AppState &state)
{
    if (state.showHelpWindow == false)
    {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 52.0f, ImGui::GetFontSize() * 38.0f), ImGuiCond_FirstUseEver);
    bool open = true;
    ImGui::Begin("Aiuto", &open);

    ImGui::TextUnformatted("TASM2 IDE - Guida all'Assembly 8086");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::CollapsingHeader("Per iniziare", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::BulletText("Crea un nuovo file: parte da un modello di programma già pronto.");
        ImGui::BulletText("Oppure apri un esempio commentato dal menu File > Apri un esempio.");
        ImGui::BulletText("Scrivi il codice nell'editor: gli errori compaiono subito sotto la barra laterale.");
        ImGui::BulletText("Sposta il cursore su un'istruzione per leggerne la spiegazione a destra.");
        ImGui::BulletText("Premi ESEGUI (F5) e segui il programma un'istruzione alla volta.");
        ImGui::Spacing();
        if (beginDefinitionTable("Shortcuts", "Tasti", "Azione"))
        {
            std::string modifier = modifierKey();
            definitionRow((modifier + "+N / O / S").c_str(), "Nuovo file, apri, salva");
            definitionRow((modifier + "+Shift+S").c_str(), "Salva con nome");
            definitionRow("F5", "Esegui il programma");
            definitionRow("F6", "Mostra o nasconde il diagramma di flusso");
            definitionRow("F1", "Apri questa guida");
            definitionRow("Freccia destra", "Esecutore: esegue l'istruzione successiva");
            definitionRow("Freccia sinistra", "Esecutore: torna indietro di un'istruzione");
            definitionRow("Barra spaziatrice", "Esecutore: avvia o mette in pausa l'esecuzione automatica");
            ImGui::EndTable();
        }
    }

    if (ImGui::CollapsingHeader("Struttura di un programma"))
    {
        ImGui::TextWrapped("Ogni programma ha tre parti: lo stack, i dati (.DATA) e il codice (.CODE). "
                           "Il codice inizia con l'etichetta indicata in END e deve terminare con il servizio 4Ch di INT 21h.");
        ImGui::Spacing();
        codeBlock("ProgramSkeleton",
                  ".MODEL SMALL          ; un segmento dati e uno di codice\n"
                  ".STACK 100h           ; 256 byte di stack\n"
                  "\n"
                  ".DATA\n"
                  "messaggio DB 'Ciao!$' ; le variabili vanno qui\n"
                  "\n"
                  ".CODE\n"
                  "inizio:\n"
                  "    mov ax, @data     ; DS deve puntare ai dati:\n"
                  "    mov ds, ax        ; sempre attraverso AX\n"
                  "\n"
                  "    ; ... il tuo programma ...\n"
                  "\n"
                  "    mov ah, 4Ch       ; termina il programma\n"
                  "    int 21h\n"
                  "END inizio            ; l'esecuzione parte da 'inizio'");
    }

    if (ImGui::CollapsingHeader("Registri"))
    {
        ImGui::TextWrapped("L'8086 ha 14 registri da 16 bit. AX, BX, CX e DX si possono usare anche a metà: "
                           "AH è la parte alta (8 bit) di AX, AL la parte bassa.");
        ImGui::Spacing();
        if (beginDefinitionTable("Registers", "Registro", "A cosa serve"))
        {
            const char *names[] = {"AX", "BX", "CX", "DX", "SI", "DI", "BP", "SP", "IP", "CS", "DS", "ES", "SS"};
            for (size_t index = 0; index < sizeof(names) / sizeof(names[0]); index = index + 1)
            {
                std::string note;
                Documentation::lookupRegister(names[index], note);
                definitionRow(names[index], note.c_str());
            }
            ImGui::EndTable();
        }
    }

    if (ImGui::CollapsingHeader("Flag"))
    {
        ImGui::TextWrapped("I flag sono bit che descrivono il risultato dell'ultima operazione. "
                           "I salti condizionati (JE, JG, JA, ...) li leggono per decidere se saltare.");
        ImGui::Spacing();
        if (beginDefinitionTable("FlagsTable", "Flag", "Significato"))
        {
            definitionRow("CF (Carry)", "Riporto o prestito nelle operazioni senza segno. Es. 255 + 1 su 8 bit.");
            definitionRow("ZF (Zero)", "Il risultato è zero. Dopo CMP a, b vale 1 se a = b.");
            definitionRow("SF (Sign)", "Il risultato, letto con segno, è negativo (bit più alto a 1).");
            definitionRow("OF (Overflow)", "Il risultato con segno non sta nel registro. Es. 127 + 1 su 8 bit.");
            definitionRow("PF (Parity)", "Il byte basso del risultato ha un numero pari di bit a 1.");
            definitionRow("AF (Auxiliary)", "Riporto dal bit 3 al bit 4, usato dall'aritmetica BCD.");
            definitionRow("DF (Direction)", "Verso delle istruzioni su stringhe: 0 avanti (CLD), 1 indietro (STD).");
            definitionRow("IF (Interrupt)", "Interrupt hardware abilitati (STI) o disabilitati (CLI).");
            ImGui::EndTable();
        }
        ImGui::Spacing();
        ImGui::TextWrapped("Con segno o senza? Dopo CMP usa JG/JL/JGE/JLE per numeri con segno e JA/JB/JAE/JBE per numeri senza segno.");
    }

    if (ImGui::CollapsingHeader("Modi di indirizzamento"))
    {
        ImGui::TextWrapped("Un operando può essere un valore, un registro o una posizione di memoria. "
                           "Per la memoria si possono usare solo BX, BP, SI e DI, al massimo un registro base (BX o BP) più uno indice (SI o DI).");
        ImGui::Spacing();
        if (beginDefinitionTable("Addressing", "Esempio", "Significato"))
        {
            definitionRow("mov ax, 5", "Immediato: il valore è scritto nell'istruzione.");
            definitionRow("mov ax, bx", "Registro: copia da un registro all'altro.");
            definitionRow("mov ax, totale", "Diretto: legge la variabile totale.");
            definitionRow("mov dx, OFFSET msg", "Indirizzo: DX riceve la posizione di msg, non il suo contenuto (come LEA).");
            definitionRow("mov al, [bx]", "Indiretto: legge il byte all'indirizzo contenuto in BX.");
            definitionRow("mov al, vet[si]", "Indicizzato: vet + SI. SI conta i byte, non gli elementi.");
            definitionRow("mov ax, vet[2]", "Con spiazzamento: per un vettore DW il secondo elemento è vet[2].");
            definitionRow("mov al, [bx+si+1]", "Base + indice + spiazzamento.");
            definitionRow("mov ax, [bp+4]", "Con BP si legge dallo stack: tipico per i parametri delle procedure.");
            definitionRow("mov byte ptr [bx], 0", "PTR indica la dimensione quando non si capisce (byte o word).");
            ImGui::EndTable();
        }
    }

    if (ImGui::CollapsingHeader("Tipi di dato"))
    {
        ImGui::TextWrapped("Le variabili si dichiarano nel segmento .data con una direttiva di tipo.");
        ImGui::Spacing();
        ImGui::BulletText("DB - Define Byte: dato a 8 bit (intervallo -128..255).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  eta db 25");
        ImGui::Unindent();
        ImGui::BulletText("DW - Define Word: dato a 16 bit (intervallo -32768..65535).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  totale dw 1000");
        ImGui::Unindent();
        ImGui::BulletText("DD - Define Doubleword: dato a 32 bit.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  grande dd 100000");
        ImGui::Unindent();
        ImGui::BulletText("Array: più valori separati da virgola.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  vett db 10, 20, 30");
        ImGui::Unindent();
        ImGui::BulletText("DUP: ripete un valore iniziale più volte.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  buffer db 5 DUP(0)   ; cinque byte a zero");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextWrapped("Un valore che supera l'intervallo del tipo viene segnalato come errore di overflow.");
    }

    if (ImGui::CollapsingHeader("Macro"))
    {
        ImGui::TextWrapped("Una macro è un blocco di codice riusabile, espanso testualmente a ogni chiamata.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Definizione:");
        ImGui::Indent();
        ImGui::TextUnformatted("NOME MACRO parametro1, parametro2");
        ImGui::TextUnformatted("    ... istruzioni ...");
        ImGui::TextUnformatted("ENDM");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextUnformatted("Esempio:");
        ImGui::Indent();
        ImGui::TextUnformatted("stampa MACRO testo");
        ImGui::TextUnformatted("    mov dx, offset testo");
        ImGui::TextUnformatted("    mov ah, 09h");
        ImGui::TextUnformatted("    int 21h");
        ImGui::TextUnformatted("ENDM");
        ImGui::TextUnformatted("stampa messaggio   ; chiamata: testo viene sostituito con messaggio");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::BulletText("I parametri sono posizionali e sostituiti come parole intere.");
        ImGui::BulletText("Le macro possono essere annidate (fino a 50 livelli di profondità).");
    }

    if (ImGui::CollapsingHeader("Servizi INT 21h (DOS)"))
    {
        ImGui::TextWrapped("Prima di INT 21h si mette in AH il numero del servizio.");
        ImGui::Spacing();
        if (beginDefinitionTable("DosServices", "Servizio", "Cosa fa"))
        {
            definitionRow("AH = 01h", "Legge un tasto e lo mostra. Il codice ASCII arriva in AL (Invio = 13).");
            definitionRow("AH = 02h", "Stampa il carattere che si trova in DL.");
            definitionRow("AH = 06h", "Con DL = FFh legge un tasto senza aspettare (ZF = 1 se non c'è), altrimenti stampa DL.");
            definitionRow("AH = 07h / 08h", "Leggono un tasto senza mostrarlo, in AL.");
            definitionRow("AH = 09h", "Stampa la stringa all'indirizzo DS:DX, fino al carattere '$'.");
            definitionRow("AH = 0Ah", "Legge una riga in un buffer: [DX] = max caratteri, [DX+1] = letti, da [DX+2] il testo.");
            definitionRow("AH = 4Ch", "Termina il programma (AL = codice di uscita).");
            ImGui::EndTable();
        }
        ImGui::Spacing();
        codeBlock("DosExample",
                  "mov dl, 'A'      ; stampa la lettera A\n"
                  "mov ah, 02h\n"
                  "int 21h\n"
                  "\n"
                  "mov ah, 01h      ; aspetta un tasto: il codice va in AL\n"
                  "int 21h");
    }

    if (ImGui::CollapsingHeader("Procedure e stack"))
    {
        ImGui::TextWrapped("Lo stack è una pila: PUSH mette una word in cima e diminuisce SP di 2, POP la toglie e aumenta SP di 2. "
                           "L'ultimo valore messo è il primo a uscire, quindi le POP vanno in ordine inverso alle PUSH.");
        ImGui::Spacing();
        ImGui::TextWrapped("CALL salva sullo stack l'indirizzo di ritorno e salta alla procedura; RET lo riprende. "
                           "I parametri si passano con PUSH e si leggono con [BP+4], [BP+6]...");
        ImGui::Spacing();
        codeBlock("ProcedureExample",
                  "Somma PROC              ; AX = primo + secondo\n"
                  "    push bp\n"
                  "    mov bp, sp          ; [BP+2] = ritorno\n"
                  "    mov ax, [bp+6]      ; primo parametro\n"
                  "    add ax, [bp+4]      ; secondo parametro\n"
                  "    pop bp\n"
                  "    ret 4               ; toglie i 2 parametri\n"
                  "Somma ENDP\n"
                  "\n"
                  "    ; PUSH 3 non è valido sull'8086: si passa da AX\n"
                  "    mov ax, 3\n"
                  "    push ax\n"
                  "    mov ax, 4\n"
                  "    push ax\n"
                  "    call Somma          ; AX = 7");
    }

    if (ImGui::CollapsingHeader("Errori comuni"))
    {
        if (beginDefinitionTable("CommonMistakes", "Problema", "Soluzione"))
        {
            definitionRow("Le stringhe stampano caratteri strani", "Manca MOV AX, @data / MOV DS, AX all'inizio, oppure manca il '$' alla fine della stringa.");
            definitionRow("mov ds, @data", "Non si può caricare un valore in DS direttamente: passa da AX.");
            definitionRow("DIV dà overflow", "Con DIV a 16 bit il dividendo è DX:AX: azzera DX (XOR DX, DX) prima di dividere.");
            definitionRow("RET torna nel posto sbagliato", "PUSH e POP nella procedura non sono bilanciati.");
            definitionRow("mov var1, var2", "Due operandi in memoria non sono permessi: usa un registro come appoggio.");
            definitionRow("mov ax, bl", "Gli operandi devono avere la stessa dimensione (16 bit contro 8 bit).");
            definitionRow("shl ax, 3", "Sull'8086 il conteggio è 1 oppure CL: MOV CL, 3 poi SHL AX, CL.");
            definitionRow("Confronto sbagliato con numeri negativi", "Per numeri con segno usa JG/JL, non JA/JB.");
            definitionRow("LOOP non si ferma", "Se CX vale 0 prima di LOOP il ciclo viene ripetuto 65536 volte: controlla con JCXZ.");
            definitionRow("Il programma va oltre la fine", "Termina sempre con MOV AH, 4Ch e INT 21h.");
            ImGui::EndTable();
        }
    }

    if (ImGui::CollapsingHeader("Riferimento istruzioni"))
    {
        ImGui::TextWrapped("Tutte le istruzioni supportate, divise per argomento. Apri una voce per vedere i dettagli e un esempio.");
        std::vector<std::string> categories = Documentation::categories();
        std::vector<std::string> mnemonics = Documentation::allOpcodeMnemonics();
        for (size_t category = 0; category < categories.size(); category = category + 1)
        {
            if (ImGui::TreeNode(categories[category].c_str()) == false)
            {
                continue;
            }
            for (size_t index = 0; index < mnemonics.size(); index = index + 1)
            {
                Documentation::OpcodeDoc doc;
                if (Documentation::lookupOpcode(mnemonics[index], doc) == false || doc.category != categories[category])
                {
                    continue;
                }
                std::string label = doc.signature + "  -  " + doc.description;
                if (ImGui::TreeNode(mnemonics[index].c_str(), "%s", label.c_str()))
                {
                    ImGui::TextWrapped("Risultato: %s", doc.resultHandling.c_str());
                    ImGui::TextWrapped("Flag: %s", doc.flags.c_str());
                    std::string identifier = "Example" + mnemonics[index];
                    codeBlock(identifier.c_str(), doc.example.c_str());
                    ImGui::TreePop();
                }
            }
            ImGui::TreePop();
        }
        ImGui::Spacing();
        ImGui::TextDisabled("Non supportate dal simulatore: IN, OUT, LDS, LES, IRET, INTO, LOCK, WAIT, ESC.");
    }

    ImGui::End();

    if (open == false)
    {
        state.showHelpWindow = false;
    }
}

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
        ImGui::Text("TASM2 IDE %s", TASM2_VERSION);
        ImGui::Separator();
        ImGui::TextUnformatted("Simulatore ed editor Assembly 8086");
        ImGui::Spacing();
        ImGui::TextUnformatted("Autori:");
        ImGui::BulletText("Earl Denver Balitaan Manalili");
        ImGui::BulletText("Davide Scozzi");
        ImGui::TextUnformatted("della 3ª Binfv 2025/2026 dell'");
        ImGui::TextUnformatted("IIS Pacinotti-Archimede di Roma");
        ImGui::Spacing();
        ImGui::TextUnformatted("Licenza MIT - github.com/Davisco8967/tasm2");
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
