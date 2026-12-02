#include "docs/Documentation.h"
#include "parser/Tokens.h"

namespace
{
    struct OpcodeEntry
    {
        const char *mnemonic;
        const char *category;
        const char *signature;
        const char *description;
        const char *resultHandling;
        const char *flags;
        const char *example;
    };

    const char *CAT_MOVE = "Trasferimento dati";
    const char *CAT_ARITH = "Aritmetica";
    const char *CAT_LOGIC = "Logica e bit";
    const char *CAT_SHIFT = "Scorrimento e rotazione";
    const char *CAT_JUMP = "Salti";
    const char *CAT_LOOP = "Cicli";
    const char *CAT_PROC = "Procedure e stack";
    const char *CAT_STRING = "Stringhe";
    const char *CAT_FLAGS = "Flag e conversioni";
    const char *CAT_BCD = "Aritmetica BCD";
    const char *CAT_SYSTEM = "Interrupt e controllo";

    const char *JUMP_RESULT = "Se la condizione è vera salta all'etichetta, altrimenti prosegue con la riga successiva.";

    const OpcodeEntry opcodeTable[] = {
        {"MOV", CAT_MOVE, "MOV dest, src", "Copia il valore di src in dest.", "dest riceve il valore, src resta invariato. I due operandi devono avere la stessa dimensione e non possono essere entrambi in memoria.", "Nessuno", "mov ax, 5        ; AX = 5\nmov bl, al       ; BL = AL"},
        {"XCHG", CAT_MOVE, "XCHG op1, op2", "Scambia il contenuto dei due operandi.", "op1 e op2 si scambiano il valore.", "Nessuno", "xchg ax, bx      ; scambia AX e BX"},
        {"LEA", CAT_MOVE, "LEA reg16, memoria", "Carica l'indirizzo (offset) di un operando in memoria, non il suo contenuto.", "reg16 riceve l'offset. Equivale a MOV reg, OFFSET var ma accetta anche [BX+SI+2].", "Nessuno", "lea si, vettore  ; SI = indirizzo di vettore"},
        {"XLAT", CAT_MOVE, "XLAT", "Legge da una tabella: AL = byte all'indirizzo BX + AL.", "AL viene sostituito dal valore della tabella.", "Nessuno", "lea bx, tabella\nmov al, 3\nxlat             ; AL = tabella[3]"},
        {"ADD", CAT_ARITH, "ADD dest, src", "Somma src a dest.", "dest = dest + src.", "CF, ZF, SF, OF, PF, AF", "add ax, 10       ; AX = AX + 10"},
        {"ADC", CAT_ARITH, "ADC dest, src", "Somma src e il carry (CF) a dest. Serve per le somme su più word.", "dest = dest + src + CF.", "CF, ZF, SF, OF, PF, AF", "add ax, cx\nadc dx, bx       ; somma a 32 bit DX:AX + BX:CX"},
        {"SUB", CAT_ARITH, "SUB dest, src", "Sottrae src da dest.", "dest = dest - src.", "CF, ZF, SF, OF, PF, AF", "sub cx, 1        ; CX = CX - 1"},
        {"SBB", CAT_ARITH, "SBB dest, src", "Sottrae src e il prestito (CF) da dest.", "dest = dest - src - CF.", "CF, ZF, SF, OF, PF, AF", "sub ax, cx\nsbb dx, bx       ; sottrazione a 32 bit"},
        {"INC", CAT_ARITH, "INC dest", "Incrementa dest di 1.", "dest = dest + 1. CF non viene modificato.", "ZF, SF, OF, PF, AF (non CF)", "inc si           ; SI = SI + 1"},
        {"DEC", CAT_ARITH, "DEC dest", "Decrementa dest di 1.", "dest = dest - 1. CF non viene modificato.", "ZF, SF, OF, PF, AF (non CF)", "dec cx           ; CX = CX - 1"},
        {"NEG", CAT_ARITH, "NEG dest", "Cambia segno a dest (complemento a due).", "dest = 0 - dest. CF = 1 se dest era diverso da 0.", "CF, ZF, SF, OF, PF, AF", "mov al, 5\nneg al           ; AL = -5 = FBh"},
        {"CMP", CAT_ARITH, "CMP op1, op2", "Confronta op1 con op2 facendo op1 - op2 senza salvare il risultato.", "Gli operandi restano invariati: cambiano solo i flag, da usare con un salto condizionato.", "CF, ZF, SF, OF, PF, AF", "cmp al, 'A'\nje uguale        ; salta se AL = 'A'"},
        {"MUL", CAT_ARITH, "MUL src", "Moltiplicazione senza segno di AL (8 bit) o AX (16 bit) per src.", "8 bit: AX = AL * src. 16 bit: DX:AX = AX * src.", "CF e OF = 1 se la parte alta (AH o DX) non è zero", "mov al, 6\nmov bl, 7\nmul bl           ; AX = 42"},
        {"IMUL", CAT_ARITH, "IMUL src", "Moltiplicazione con segno di AL o AX per src.", "8 bit: AX = AL * src. 16 bit: DX:AX = AX * src.", "CF e OF = 1 se il risultato non sta nella sola parte bassa", "mov al, -3\nmov bl, 4\nimul bl          ; AX = -12"},
        {"DIV", CAT_ARITH, "DIV src", "Divisione senza segno. 8 bit: AX / src. 16 bit: DX:AX / src.", "8 bit: quoziente in AL, resto in AH. 16 bit: quoziente in AX, resto in DX. Ricorda di azzerare AH o DX prima!", "Indefiniti", "mov ax, 17\nmov bl, 5\ndiv bl           ; AL = 3, AH = 2"},
        {"IDIV", CAT_ARITH, "IDIV src", "Divisione con segno. 8 bit: AX / src. 16 bit: DX:AX / src.", "Quoziente in AL/AX, resto in AH/DX. Usa CBW o CWD per estendere il segno del dividendo.", "Indefiniti", "mov ax, -17\ncwd\nmov bx, 5\nidiv bx          ; AX = -3, DX = -2"},
        {"AND", CAT_LOGIC, "AND dest, src", "AND bit a bit: il bit risultato vale 1 solo se vale 1 in entrambi.", "dest = dest AND src. Utile per azzerare bit (maschere).", "CF = 0, OF = 0, ZF, SF, PF", "and al, 0Fh      ; tiene solo i 4 bit bassi"},
        {"OR", CAT_LOGIC, "OR dest, src", "OR bit a bit: il bit risultato vale 1 se vale 1 in almeno uno.", "dest = dest OR src. Utile per accendere bit.", "CF = 0, OF = 0, ZF, SF, PF", "or al, 20h       ; lettera maiuscola -> minuscola"},
        {"XOR", CAT_LOGIC, "XOR dest, src", "XOR bit a bit: il bit risultato vale 1 se i due bit sono diversi.", "dest = dest XOR src. XOR di un registro con se stesso lo azzera.", "CF = 0, OF = 0, ZF, SF, PF", "xor ax, ax       ; AX = 0"},
        {"NOT", CAT_LOGIC, "NOT dest", "Complemento a uno: inverte tutti i bit di dest.", "dest = NOT dest.", "Nessuno", "not al           ; 0Fh diventa F0h"},
        {"TEST", CAT_LOGIC, "TEST op1, op2", "AND bit a bit senza salvare il risultato.", "Cambiano solo i flag: si usa per controllare se dei bit sono accesi.", "CF = 0, OF = 0, ZF, SF, PF", "test al, 1\njz pari          ; salta se AL è pari"},
        {"SHL", CAT_SHIFT, "SHL dest, 1 / SHL dest, CL", "Scorrimento logico a sinistra: equivale a moltiplicare per 2 a ogni passo. Sinonimo: SAL.", "L'ultimo bit uscito va in CF, a destra entrano zeri.", "CF, ZF, SF, PF, OF (con count 1)", "mov cl, 3\nshl ax, cl       ; AX = AX * 8"},
        {"SHR", CAT_SHIFT, "SHR dest, 1 / SHR dest, CL", "Scorrimento logico a destra: equivale a dividere per 2 (numeri senza segno).", "L'ultimo bit uscito va in CF, a sinistra entrano zeri.", "CF, ZF, SF, PF, OF (con count 1)", "shr ax, 1        ; AX = AX / 2"},
        {"SAR", CAT_SHIFT, "SAR dest, 1 / SAR dest, CL", "Scorrimento aritmetico a destra: divide per 2 mantenendo il segno.", "Il bit del segno viene ricopiato a sinistra; l'ultimo bit uscito va in CF.", "CF, ZF, SF, PF, OF = 0", "mov al, -8\nsar al, 1        ; AL = -4"},
        {"ROL", CAT_SHIFT, "ROL dest, 1 / ROL dest, CL", "Rotazione a sinistra: il bit che esce a sinistra rientra a destra.", "Il bit ruotato va anche in CF.", "Solo CF e OF", "rol al, 1        ; 81h diventa 03h"},
        {"ROR", CAT_SHIFT, "ROR dest, 1 / ROR dest, CL", "Rotazione a destra: il bit che esce a destra rientra a sinistra.", "Il bit ruotato va anche in CF.", "Solo CF e OF", "ror al, 1        ; 01h diventa 80h"},
        {"RCL", CAT_SHIFT, "RCL dest, 1 / RCL dest, CL", "Rotazione a sinistra attraverso il carry (dest e CF formano un anello).", "CF entra a destra, il bit uscito a sinistra va in CF.", "Solo CF e OF", "rcl bx, 1"},
        {"RCR", CAT_SHIFT, "RCR dest, 1 / RCR dest, CL", "Rotazione a destra attraverso il carry.", "CF entra a sinistra, il bit uscito a destra va in CF.", "Solo CF e OF", "rcr bx, 1"},
        {"JMP", CAT_JUMP, "JMP etichetta", "Salto incondizionato: continua sempre dall'etichetta indicata.", "L'esecuzione prosegue dall'etichetta.", "Nessuno", "jmp fine"},
        {"JE", CAT_JUMP, "JE etichetta", "Salta se uguale (ZF = 1). Sinonimo: JZ.", JUMP_RESULT, "Legge ZF", "cmp ax, bx\nje uguali"},
        {"JNE", CAT_JUMP, "JNE etichetta", "Salta se diverso (ZF = 0). Sinonimo: JNZ.", JUMP_RESULT, "Legge ZF", "cmp al, '$'\njne continua"},
        {"JZ", CAT_JUMP, "JZ etichetta", "Salta se il risultato era zero (ZF = 1).", JUMP_RESULT, "Legge ZF", "dec cx\njz finito"},
        {"JNZ", CAT_JUMP, "JNZ etichetta", "Salta se il risultato non era zero (ZF = 0).", JUMP_RESULT, "Legge ZF", "dec cx\njnz ciclo"},
        {"JG", CAT_JUMP, "JG etichetta", "Salta se maggiore, confronto CON segno. Sinonimo: JNLE.", JUMP_RESULT, "Legge ZF, SF, OF", "cmp ax, -1\njg positivo"},
        {"JGE", CAT_JUMP, "JGE etichetta", "Salta se maggiore o uguale, con segno. Sinonimo: JNL.", JUMP_RESULT, "Legge SF, OF", "cmp ax, 0\njge non_negativo"},
        {"JL", CAT_JUMP, "JL etichetta", "Salta se minore, con segno. Sinonimo: JNGE.", JUMP_RESULT, "Legge SF, OF", "cmp ax, 0\njl negativo"},
        {"JLE", CAT_JUMP, "JLE etichetta", "Salta se minore o uguale, con segno. Sinonimo: JNG.", JUMP_RESULT, "Legge ZF, SF, OF", "cmp ax, 10\njle piccolo"},
        {"JA", CAT_JUMP, "JA etichetta", "Salta se sopra (maggiore), confronto SENZA segno. Sinonimo: JNBE.", JUMP_RESULT, "Legge CF, ZF", "cmp al, '9'\nja non_cifra"},
        {"JAE", CAT_JUMP, "JAE etichetta", "Salta se sopra o uguale, senza segno. Sinonimi: JNB, JNC.", JUMP_RESULT, "Legge CF", "cmp al, '0'\njae forse_cifra"},
        {"JB", CAT_JUMP, "JB etichetta", "Salta se sotto (minore), senza segno. Sinonimi: JNAE, JC.", JUMP_RESULT, "Legge CF", "cmp al, 'a'\njb non_minuscola"},
        {"JBE", CAT_JUMP, "JBE etichetta", "Salta se sotto o uguale, senza segno. Sinonimo: JNA.", JUMP_RESULT, "Legge CF, ZF", "cmp al, 'z'\njbe minuscola"},
        {"JC", CAT_JUMP, "JC etichetta", "Salta se c'è carry (CF = 1).", JUMP_RESULT, "Legge CF", "add ax, bx\njc riporto"},
        {"JNC", CAT_JUMP, "JNC etichetta", "Salta se non c'è carry (CF = 0).", JUMP_RESULT, "Legge CF", "shr al, 1\njnc era_pari"},
        {"JO", CAT_JUMP, "JO etichetta", "Salta se c'è overflow con segno (OF = 1).", JUMP_RESULT, "Legge OF", "add al, bl\njo errore"},
        {"JNO", CAT_JUMP, "JNO etichetta", "Salta se non c'è overflow (OF = 0).", JUMP_RESULT, "Legge OF", "add al, bl\njno ok"},
        {"JS", CAT_JUMP, "JS etichetta", "Salta se il risultato è negativo (SF = 1).", JUMP_RESULT, "Legge SF", "sub ax, bx\njs negativo"},
        {"JNS", CAT_JUMP, "JNS etichetta", "Salta se il risultato è positivo o zero (SF = 0).", JUMP_RESULT, "Legge SF", "sub ax, bx\njns positivo"},
        {"JP", CAT_JUMP, "JP etichetta", "Salta se la parità è pari (PF = 1). Sinonimo: JPE.", JUMP_RESULT, "Legge PF", "or al, al\njp parita_pari"},
        {"JNP", CAT_JUMP, "JNP etichetta", "Salta se la parità è dispari (PF = 0). Sinonimo: JPO.", JUMP_RESULT, "Legge PF", "or al, al\njnp parita_dispari"},
        {"JCXZ", CAT_JUMP, "JCXZ etichetta", "Salta se CX vale 0. Utile prima di un ciclo LOOP per non ripeterlo 65536 volte.", JUMP_RESULT, "Nessuno", "jcxz salta_ciclo"},
        {"LOOP", CAT_LOOP, "LOOP etichetta", "Decrementa CX e salta all'etichetta se CX è diverso da 0.", "Ripete il ciclo CX volte. I flag non cambiano.", "Nessuno", "mov cx, 5\nciclo:\n  ...\n  loop ciclo     ; ripete 5 volte"},
        {"LOOPE", CAT_LOOP, "LOOPE etichetta", "Decrementa CX e salta se CX diverso da 0 E ZF = 1. Sinonimo: LOOPZ.", "Ripete finché CX non è 0 e i confronti danno 'uguale'.", "Legge ZF", "loope cerca"},
        {"LOOPNE", CAT_LOOP, "LOOPNE etichetta", "Decrementa CX e salta se CX diverso da 0 E ZF = 0. Sinonimo: LOOPNZ.", "Ripete finché CX non è 0 e i confronti danno 'diverso'.", "Legge ZF", "loopne cerca"},
        {"PUSH", CAT_PROC, "PUSH src16", "Inserisce una word (16 bit) in cima allo stack.", "SP = SP - 2, poi il valore viene scritto in [SS:SP].", "Nessuno", "push ax          ; salva AX"},
        {"POP", CAT_PROC, "POP dest16", "Estrae la word in cima allo stack.", "dest riceve il valore, poi SP = SP + 2. L'ordine delle POP è inverso a quello delle PUSH.", "Nessuno", "pop ax           ; ripristina AX"},
        {"PUSHF", CAT_PROC, "PUSHF", "Salva il registro dei flag sullo stack.", "SP = SP - 2 e i flag vengono copiati in cima allo stack.", "Nessuno", "pushf"},
        {"POPF", CAT_PROC, "POPF", "Ripristina il registro dei flag dallo stack.", "Tutti i flag prendono il valore salvato.", "Tutti", "popf"},
        {"CALL", CAT_PROC, "CALL procedura", "Chiama una procedura: salva l'indirizzo di ritorno sullo stack e salta.", "La procedura deve terminare con RET.", "Nessuno", "call stampa_numero"},
        {"RET", CAT_PROC, "RET / RET n", "Ritorna dalla procedura all'istruzione dopo la CALL.", "Estrae l'indirizzo di ritorno dallo stack. Con RET n toglie anche n byte di parametri.", "Nessuno", "ret              ; fine procedura\nret 4            ; e scarta 2 parametri"},
        {"MOVSB", CAT_STRING, "MOVSB / MOVSW", "Copia un byte (o word con MOVSW) da [SI] a [DI].", "SI e DI avanzano (o tornano indietro se DF = 1). Con REP ripete CX volte.", "Nessuno", "cld\nlea si, origine\nlea di, copia\nmov cx, 10\nrep movsb"},
        {"MOVSW", CAT_STRING, "MOVSW", "Copia una word da [SI] a [DI].", "SI e DI cambiano di 2. Con REP ripete CX volte.", "Nessuno", "rep movsw"},
        {"LODSB", CAT_STRING, "LODSB / LODSW", "Carica in AL (o AX) il valore puntato da SI.", "SI avanza di 1 (o 2).", "Nessuno", "lea si, testo\nlodsb            ; AL = primo carattere"},
        {"LODSW", CAT_STRING, "LODSW", "Carica in AX la word puntata da SI.", "SI avanza di 2.", "Nessuno", "lodsw"},
        {"STOSB", CAT_STRING, "STOSB / STOSW", "Scrive AL (o AX) all'indirizzo puntato da DI.", "DI avanza di 1 (o 2). Con REP riempie un'area di memoria.", "Nessuno", "lea di, buffer\nmov al, ' '\nmov cx, 20\nrep stosb        ; 20 spazi"},
        {"STOSW", CAT_STRING, "STOSW", "Scrive AX all'indirizzo puntato da DI.", "DI avanza di 2.", "Nessuno", "rep stosw"},
        {"CMPSB", CAT_STRING, "CMPSB / CMPSW", "Confronta [SI] con [DI] come una CMP.", "SI e DI avanzano. Con REPE confronta finché sono uguali.", "CF, ZF, SF, OF, PF, AF", "mov cx, 5\nrepe cmpsb\nje identiche"},
        {"CMPSW", CAT_STRING, "CMPSW", "Confronta la word in [SI] con quella in [DI].", "SI e DI avanzano di 2.", "CF, ZF, SF, OF, PF, AF", "repe cmpsw"},
        {"SCASB", CAT_STRING, "SCASB / SCASW", "Confronta AL (o AX) con [DI].", "DI avanza. Con REPNE cerca un carattere in una stringa.", "CF, ZF, SF, OF, PF, AF", "mov al, '$'\nmov cx, 80\nrepne scasb      ; cerca il '$'"},
        {"SCASW", CAT_STRING, "SCASW", "Confronta AX con la word in [DI].", "DI avanza di 2.", "CF, ZF, SF, OF, PF, AF", "repne scasw"},
        {"CLC", CAT_FLAGS, "CLC", "Azzera il flag di carry.", "CF = 0.", "CF", "clc"},
        {"STC", CAT_FLAGS, "STC", "Imposta il flag di carry.", "CF = 1.", "CF", "stc"},
        {"CMC", CAT_FLAGS, "CMC", "Inverte il flag di carry.", "CF = NOT CF.", "CF", "cmc"},
        {"CLD", CAT_FLAGS, "CLD", "Azzera il flag di direzione: le istruzioni su stringhe avanzano.", "DF = 0 (SI e DI aumentano).", "DF", "cld"},
        {"STD", CAT_FLAGS, "STD", "Imposta il flag di direzione: le istruzioni su stringhe vanno all'indietro.", "DF = 1 (SI e DI diminuiscono).", "DF", "std"},
        {"CLI", CAT_FLAGS, "CLI", "Disabilita gli interrupt hardware.", "IF = 0.", "IF", "cli"},
        {"STI", CAT_FLAGS, "STI", "Abilita gli interrupt hardware.", "IF = 1.", "IF", "sti"},
        {"LAHF", CAT_FLAGS, "LAHF", "Copia in AH i flag SF, ZF, AF, PF e CF.", "AH = byte basso del registro dei flag.", "Nessuno", "lahf"},
        {"SAHF", CAT_FLAGS, "SAHF", "Copia AH nei flag SF, ZF, AF, PF e CF.", "I flag prendono i bit di AH.", "SF, ZF, AF, PF, CF", "sahf"},
        {"CBW", CAT_FLAGS, "CBW", "Estende AL con segno in AX (Convert Byte to Word).", "AH = FFh se AL è negativo, altrimenti AH = 0. Si usa prima di IDIV a 8 bit.", "Nessuno", "mov al, -5\ncbw              ; AX = FFFBh"},
        {"CWD", CAT_FLAGS, "CWD", "Estende AX con segno in DX:AX (Convert Word to Doubleword).", "DX = FFFFh se AX è negativo, altrimenti DX = 0. Si usa prima di IDIV a 16 bit.", "Nessuno", "mov ax, -100\ncwd\nidiv bx"},
        {"AAA", CAT_BCD, "AAA", "Corregge AL dopo una somma tra cifre BCD non compattate (0-9).", "Se AL > 9 aggiunge 6, incrementa AH e imposta CF.", "AF, CF", "mov ax, 0009h\nadd al, 8\naaa              ; AX = 0107h"},
        {"AAS", CAT_BCD, "AAS", "Corregge AL dopo una sottrazione tra cifre BCD non compattate.", "Se serve sottrae 6 e decrementa AH.", "AF, CF", "sub al, bl\naas"},
        {"AAM", CAT_BCD, "AAM", "Divide AL per 10: separa le due cifre decimali.", "AH = AL / 10, AL = AL mod 10. Comodo per stampare numeri di due cifre.", "ZF, SF, PF", "mov al, 47\naam              ; AH = 4, AL = 7"},
        {"AAD", CAT_BCD, "AAD", "Unisce due cifre: AL = AH * 10 + AL, AH = 0.", "Si usa prima di una DIV su numeri BCD.", "ZF, SF, PF", "mov ax, 0407h\naad              ; AL = 47"},
        {"DAA", CAT_BCD, "DAA", "Corregge AL dopo una somma tra numeri BCD compattati (due cifre per byte).", "AL torna un numero BCD valido, CF segnala il riporto.", "CF, AF, ZF, SF, PF", "mov al, 38h\nadd al, 45h\ndaa              ; AL = 83h"},
        {"DAS", CAT_BCD, "DAS", "Corregge AL dopo una sottrazione tra numeri BCD compattati.", "AL torna un numero BCD valido, CF segnala il prestito.", "CF, AF, ZF, SF, PF", "sub al, bl\ndas"},
        {"INT", CAT_SYSTEM, "INT numero", "Chiama un servizio del sistema (interrupt software). Il simulatore supporta INT 21h e INT 20h.", "INT 21h esegue il servizio scelto con AH (vedi la guida 'Servizi INT 21h').", "Nessuno", "mov ah, 4Ch\nint 21h          ; termina il programma"},
        {"NOP", CAT_SYSTEM, "NOP", "Nessuna operazione.", "Non produce effetti.", "Nessuno", "nop"},
        {"HLT", CAT_SYSTEM, "HLT", "Ferma il processore.", "Il programma si arresta.", "Nessuno", "hlt"}};

    struct AliasEntry
    {
        const char *alias;
        const char *target;
    };

    const AliasEntry aliasTable[] = {
        {"SAL", "SHL"}, {"JNLE", "JG"}, {"JNL", "JGE"}, {"JNGE", "JL"}, {"JNG", "JLE"},
        {"JNBE", "JA"}, {"JNB", "JAE"}, {"JNAE", "JB"}, {"JNA", "JBE"}, {"JPE", "JP"}, {"JPO", "JNP"},
        {"LOOPZ", "LOOPE"}, {"LOOPNZ", "LOOPNE"}, {"XLATB", "XLAT"}};

    struct NoteEntry
    {
        const char *name;
        const char *note;
    };

    const NoteEntry registerTable[] = {
        {"AX", "Accumulatore a 16 bit (AH parte alta, AL parte bassa). Usato da MUL, DIV e dai servizi INT 21h."},
        {"BX", "Registro base a 16 bit. Può contenere un indirizzo: MOV AL, [BX]."},
        {"CX", "Registro contatore a 16 bit. LOOP lo decrementa, REP lo usa come numero di ripetizioni."},
        {"DX", "Registro dati a 16 bit. Contiene la parte alta di MUL/DIV a 16 bit e l'offset della stringa per INT 21h/09h."},
        {"AL", "Parte bassa (8 bit) di AX. Usato per i caratteri: INT 21h/01h restituisce qui il tasto letto."},
        {"AH", "Parte alta (8 bit) di AX. Prima di INT 21h contiene il numero del servizio (es. 09h, 4Ch)."},
        {"BL", "Parte bassa (8 bit) del registro BX."},
        {"BH", "Parte alta (8 bit) del registro BX."},
        {"CL", "Parte bassa (8 bit) di CX. È l'unico registro usabile come contatore negli scorrimenti: SHL AX, CL."},
        {"CH", "Parte alta (8 bit) del registro CX."},
        {"DL", "Parte bassa (8 bit) di DX. INT 21h/02h stampa il carattere contenuto in DL."},
        {"DH", "Parte alta (8 bit) del registro DX."},
        {"SI", "Source Index a 16 bit: indirizzo di origine per array e istruzioni su stringhe (LODSB, MOVSB)."},
        {"DI", "Destination Index a 16 bit: indirizzo di destinazione per le istruzioni su stringhe (STOSB, MOVSB)."},
        {"BP", "Base Pointer a 16 bit: [BP+n] legge dallo stack, ad esempio i parametri di una procedura."},
        {"SP", "Stack Pointer a 16 bit: punta alla cima dello stack. PUSH lo diminuisce di 2, POP lo aumenta di 2."},
        {"CS", "Code Segment: segmento del codice. Non si modifica con MOV."},
        {"DS", "Data Segment: segmento dei dati. All'inizio del programma: MOV AX, @data poi MOV DS, AX."},
        {"ES", "Extra Segment: segmento usato da DI nelle istruzioni su stringhe."},
        {"SS", "Stack Segment: segmento dello stack."},
        {"IP", "Instruction Pointer: indica la prossima istruzione. Cambia solo con salti, CALL e RET."}};

    const NoteEntry directiveTable[] = {
        {".MODEL", "Sceglie il modello di memoria, di solito .MODEL SMALL (un segmento dati e uno di codice)."},
        {".DATA", "Inizio del segmento dati: qui si dichiarano variabili e costanti."},
        {".CODE", "Inizio del segmento codice: qui si scrivono le istruzioni."},
        {".STACK", "Definisce la dimensione dello stack in byte, es. .STACK 100h."},
        {"DB", "Define Byte: dichiara dati da 8 bit. Es. nome DB 'Ciao$' oppure eta DB 16."},
        {"DW", "Define Word: dichiara dati da 16 bit. Es. totale DW 1000."},
        {"DD", "Define Doubleword: dichiara dati da 32 bit."},
        {"DUP", "Ripete un valore: vettore DB 10 DUP(0) crea 10 byte a zero; DUP(?) li lascia non inizializzati."},
        {"EQU", "Definisce una costante: N EQU 10. Ogni N nel codice viene sostituito con 10. Accetta espressioni (N*2, (N+1)*2) e $, la posizione corrente nei dati: LUNG EQU $ - msg vale la lunghezza di msg."},
        {"PROC", "Inizio di una procedura: nome PROC. Si chiama con CALL nome e termina con RET."},
        {"ENDP", "Fine di una procedura: nome ENDP."},
        {"END", "Fine del programma. END inizio indica l'etichetta da cui parte l'esecuzione."},
        {"OFFSET", "Restituisce l'indirizzo di una variabile: MOV DX, OFFSET messaggio."},
        {"PTR", "Specifica la dimensione di un operando in memoria: MOV BYTE PTR [BX], 5 oppure WORD PTR."},
        {"MACRO", "Inizio di una macro: nome MACRO parametri ... ENDM. Viene espansa a ogni utilizzo."},
        {"ENDM", "Fine di una macro."},
        {"@DATA", "Indirizzo del segmento dati: MOV AX, @data poi MOV DS, AX."},
        {"REP", "Prefisso: ripete l'istruzione su stringa CX volte (es. REP MOVSB)."},
        {"REPE", "Prefisso: ripete CMPSB/SCASB finché gli elementi sono uguali e CX non è 0. Sinonimo: REPZ."},
        {"REPNE", "Prefisso: ripete CMPSB/SCASB finché gli elementi sono diversi e CX non è 0. Sinonimo: REPNZ."}};

    const char *resolveAlias(const std::string &upper)
    {
        int count = (int)(sizeof(aliasTable) / sizeof(aliasTable[0]));
        for (int index = 0; index < count; index = index + 1)
        {
            if (upper == aliasTable[index].alias)
            {
                return aliasTable[index].target;
            }
        }
        return nullptr;
    }

    bool lookupNote(const NoteEntry *table, int count, const std::string &name, std::string &out)
    {
        std::string upper = Tokens::toUpper(name);
        for (int index = 0; index < count; index = index + 1)
        {
            if (upper == table[index].name)
            {
                out = table[index].note;
                return true;
            }
        }
        return false;
    }
}

bool Documentation::lookupOpcode(const std::string &mnemonic, OpcodeDoc &out)
{
    std::string upper = Tokens::toUpper(mnemonic);
    std::string target = upper;
    const char *aliasTarget = resolveAlias(upper);
    if (aliasTarget != nullptr)
    {
        target = aliasTarget;
    }
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (target == opcodeTable[index].mnemonic)
        {
            out.mnemonic = upper;
            out.category = opcodeTable[index].category;
            out.signature = opcodeTable[index].signature;
            out.description = opcodeTable[index].description;
            out.resultHandling = opcodeTable[index].resultHandling;
            out.flags = opcodeTable[index].flags;
            out.example = opcodeTable[index].example;
            if (aliasTarget != nullptr)
            {
                out.description = upper + " è un sinonimo di " + target + ". " + out.description;
            }
            return true;
        }
    }
    return false;
}

bool Documentation::lookupRegister(const std::string &name, std::string &out)
{
    return lookupNote(registerTable, (int)(sizeof(registerTable) / sizeof(registerTable[0])), name, out);
}

bool Documentation::lookupDirective(const std::string &name, std::string &out)
{
    return lookupNote(directiveTable, (int)(sizeof(directiveTable) / sizeof(directiveTable[0])), name, out);
}

std::vector<std::string> Documentation::allOpcodeMnemonics()
{
    std::vector<std::string> result;
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        result.push_back(opcodeTable[index].mnemonic);
    }
    return result;
}

std::vector<std::string> Documentation::categories()
{
    std::vector<std::string> result;
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        bool known = false;
        for (size_t existing = 0; existing < result.size(); existing = existing + 1)
        {
            if (result[existing] == opcodeTable[index].category)
            {
                known = true;
            }
        }
        if (known == false)
        {
            result.push_back(opcodeTable[index].category);
        }
    }
    return result;
}
