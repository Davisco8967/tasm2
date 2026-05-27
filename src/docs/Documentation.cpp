#include "docs/Documentation.h"
#include "parser/Tokens.h"

namespace
{
    struct OpcodeEntry
    {
        const char *mnemonic;
        const char *signature;
        const char *description;
        const char *resultHandling;
    };

    const OpcodeEntry opcodeTable[] = {
        {"MOV", "MOV dest, src", "Copia il valore di src in dest.", "dest riceve il valore, src resta invariato."},
        {"XCHG", "XCHG op1, op2", "Scambia il contenuto dei due operandi.", "op1 e op2 si scambiano il valore."},
        {"PUSH", "PUSH src", "Inserisce src in cima allo stack.", "SP viene decrementato e il valore salvato."},
        {"POP", "POP dest", "Estrae il valore in cima allo stack in dest.", "dest riceve il valore, SP viene incrementato."},
        {"LEA", "LEA dest, src", "Carica l'indirizzo (offset) di src in dest.", "dest riceve l'offset, non il contenuto della memoria."},
        {"ADD", "ADD dest, src", "Somma src a dest.", "Il risultato va in dest; aggiorna CF, ZF, SF, OF."},
        {"ADC", "ADC dest, src", "Somma src e il carry a dest.", "Il risultato va in dest; usa e aggiorna CF."},
        {"SUB", "SUB dest, src", "Sottrae src da dest.", "Il risultato va in dest; aggiorna i flag."},
        {"SBB", "SBB dest, src", "Sottrae src e il borrow (CF) da dest.", "Il risultato va in dest; usa e aggiorna CF."},
        {"INC", "INC dest", "Incrementa dest di 1.", "Il risultato va in dest; aggiorna i flag tranne CF."},
        {"DEC", "DEC dest", "Decrementa dest di 1.", "Il risultato va in dest; aggiorna i flag tranne CF."},
        {"MUL", "MUL src", "Moltiplicazione senza segno di AL o AX per src.", "Il risultato va in AX oppure in DX:AX."},
        {"IMUL", "IMUL src", "Moltiplicazione con segno di AL o AX per src.", "Il risultato va in AX oppure in DX:AX."},
        {"DIV", "DIV src", "Divisione senza segno di AX o DX:AX per src.", "Quoziente in AL/AX, resto in AH/DX."},
        {"IDIV", "IDIV src", "Divisione con segno di AX o DX:AX per src.", "Quoziente in AL/AX, resto in AH/DX."},
        {"NEG", "NEG dest", "Calcola il complemento a due (cambio di segno) di dest.", "Il risultato va in dest; aggiorna i flag."},
        {"CMP", "CMP op1, op2", "Confronta op1 con op2 come una sottrazione non salvata.", "Aggiorna i flag; gli operandi restano invariati."},
        {"AND", "AND dest, src", "AND bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"OR", "OR dest, src", "OR bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"XOR", "XOR dest, src", "XOR bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"NOT", "NOT dest", "Complemento a uno: inverte tutti i bit di dest.", "Il risultato va in dest; i flag restano invariati."},
        {"TEST", "TEST op1, op2", "AND bit a bit senza salvare il risultato.", "Aggiorna i flag; gli operandi restano invariati."},
        {"SHL", "SHL dest, count", "Scorrimento logico a sinistra di dest di count posizioni.", "Il risultato va in dest; l'ultimo bit uscito va in CF."},
        {"SHR", "SHR dest, count", "Scorrimento logico a destra di dest di count posizioni.", "Il risultato va in dest; l'ultimo bit uscito va in CF."},
        {"SAR", "SAR dest, count", "Scorrimento aritmetico a destra che mantiene il segno.", "Il risultato va in dest; aggiorna CF."},
        {"ROL", "ROL dest, count", "Rotazione a sinistra di dest di count posizioni.", "Il risultato va in dest; il bit ruotato va anche in CF."},
        {"ROR", "ROR dest, count", "Rotazione a destra di dest di count posizioni.", "Il risultato va in dest; il bit ruotato va anche in CF."},
        {"RCL", "RCL dest, count", "Rotazione a sinistra attraverso il carry.", "Il risultato va in dest; coinvolge il flag CF."},
        {"RCR", "RCR dest, count", "Rotazione a destra attraverso il carry.", "Il risultato va in dest; coinvolge il flag CF."},
        {"JMP", "JMP label", "Salto incondizionato all'etichetta.", "L'esecuzione prosegue dall'etichetta indicata."},
        {"JE", "JE label", "Salta se uguale (ZF = 1).", "Salto condizionato in base ai flag."},
        {"JNE", "JNE label", "Salta se diverso (ZF = 0).", "Salto condizionato in base ai flag."},
        {"JZ", "JZ label", "Salta se zero (ZF = 1).", "Salto condizionato in base ai flag."},
        {"JNZ", "JNZ label", "Salta se non zero (ZF = 0).", "Salto condizionato in base ai flag."},
        {"JG", "JG label", "Salta se maggiore, con segno.", "Salto condizionato in base ai flag."},
        {"JGE", "JGE label", "Salta se maggiore o uguale, con segno.", "Salto condizionato in base ai flag."},
        {"JL", "JL label", "Salta se minore, con segno.", "Salto condizionato in base ai flag."},
        {"JLE", "JLE label", "Salta se minore o uguale, con segno.", "Salto condizionato in base ai flag."},
        {"JA", "JA label", "Salta se sopra, senza segno.", "Salto condizionato in base ai flag."},
        {"JAE", "JAE label", "Salta se sopra o uguale, senza segno.", "Salto condizionato in base ai flag."},
        {"JB", "JB label", "Salta se sotto, senza segno.", "Salto condizionato in base ai flag."},
        {"JBE", "JBE label", "Salta se sotto o uguale, senza segno.", "Salto condizionato in base ai flag."},
        {"JC", "JC label", "Salta se carry (CF = 1).", "Salto condizionato in base ai flag."},
        {"JNC", "JNC label", "Salta se non carry (CF = 0).", "Salto condizionato in base ai flag."},
        {"JO", "JO label", "Salta se overflow (OF = 1).", "Salto condizionato in base ai flag."},
        {"JNO", "JNO label", "Salta se non overflow (OF = 0).", "Salto condizionato in base ai flag."},
        {"JS", "JS label", "Salta se segno negativo (SF = 1).", "Salto condizionato in base ai flag."},
        {"JNS", "JNS label", "Salta se segno positivo (SF = 0).", "Salto condizionato in base ai flag."},
        {"LOOP", "LOOP label", "Decrementa CX e salta all'etichetta se CX diverso da 0.", "Ripete il ciclo finche' CX non raggiunge 0."},
        {"CALL", "CALL label", "Chiama una procedura all'etichetta.", "Salva l'indirizzo di ritorno sullo stack e salta."},
        {"RET", "RET", "Ritorna da una procedura.", "Ripristina l'indirizzo di ritorno dallo stack."},
        {"INT", "INT num", "Genera un'interruzione software numero num.", "Esegue il servizio associato (es. INT 21h)."},
        {"NOP", "NOP", "Nessuna operazione.", "Non produce effetti; consuma un ciclo."},
        {"HLT", "HLT", "Arresta il processore.", "Ferma l'esecuzione del programma."}};

    struct NoteEntry
    {
        const char *name;
        const char *note;
    };

    const NoteEntry registerTable[] = {
        {"AX", "Accumulatore a 16 bit. Usato in operazioni aritmetiche e di I/O."},
        {"BX", "Registro base a 16 bit. Spesso usato per l'indirizzamento in memoria."},
        {"CX", "Registro contatore a 16 bit. Usato da LOOP e dalle istruzioni di scorrimento."},
        {"DX", "Registro dati a 16 bit. Usato in moltiplicazione, divisione e I/O."},
        {"AL", "Parte bassa (8 bit) del registro AX."},
        {"AH", "Parte alta (8 bit) del registro AX."},
        {"BL", "Parte bassa (8 bit) del registro BX."},
        {"BH", "Parte alta (8 bit) del registro BX."},
        {"CL", "Parte bassa (8 bit) del registro CX. Usato come contatore di scorrimento."},
        {"CH", "Parte alta (8 bit) del registro CX."},
        {"DL", "Parte bassa (8 bit) del registro DX."},
        {"DH", "Parte alta (8 bit) del registro DX."},
        {"SI", "Indice sorgente a 16 bit. Usato nelle operazioni su stringhe e array."},
        {"DI", "Indice destinazione a 16 bit. Usato nelle operazioni su stringhe e array."},
        {"BP", "Base pointer a 16 bit. Riferimento ai dati nello stack frame."},
        {"SP", "Stack pointer a 16 bit. Punta alla cima dello stack."},
        {"CS", "Registro di segmento del codice."},
        {"DS", "Registro di segmento dei dati."},
        {"ES", "Registro di segmento extra."},
        {"SS", "Registro di segmento dello stack."},
        {"IP", "Instruction pointer: offset della prossima istruzione."}};

    const NoteEntry directiveTable[] = {
        {".DATA", "Inizio del segmento dati: qui si dichiarano variabili e costanti."},
        {".CODE", "Inizio del segmento codice: qui si scrivono le istruzioni."},
        {".STACK", "Definisce la dimensione dello stack, es. .stack 100h."},
        {"DB", "Define Byte: dichiara dati da 8 bit."},
        {"DW", "Define Word: dichiara dati da 16 bit."},
        {"DUP", "Duplica un valore: es. 10 DUP(0) crea 10 elementi pari a 0."}};
}

bool Documentation::lookupOpcode(const std::string &mnemonic, OpcodeDoc &out)
{
    std::string upper = Tokens::toUpper(mnemonic);
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (upper == opcodeTable[index].mnemonic)
        {
            out.mnemonic = opcodeTable[index].mnemonic;
            out.signature = opcodeTable[index].signature;
            out.description = opcodeTable[index].description;
            out.resultHandling = opcodeTable[index].resultHandling;
            return true;
        }
    }
    return false;
}

bool Documentation::lookupRegister(const std::string &name, std::string &out)
{
    std::string upper = Tokens::toUpper(name);
    int count = (int)(sizeof(registerTable) / sizeof(registerTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (upper == registerTable[index].name)
        {
            out = registerTable[index].note;
            return true;
        }
    }
    return false;
}

bool Documentation::lookupDirective(const std::string &name, std::string &out)
{
    std::string upper = Tokens::toUpper(name);
    int count = (int)(sizeof(directiveTable) / sizeof(directiveTable[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (upper == directiveTable[index].name)
        {
            out = directiveTable[index].note;
            return true;
        }
    }
    return false;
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
