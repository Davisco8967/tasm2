/* Static parts of the guide, the same topics as the desktop IDE's help (F1).
   Instruction and register notes come from the engine itself. */
(function (global) {
  'use strict';

  var TEMPLATE = [
    '.MODEL SMALL          ; un segmento dati e uno di codice',
    '.STACK 100h           ; 256 byte di stack',
    '',
    '.DATA',
    "messaggio DB 'Ciao!$' ; le variabili vanno qui",
    '',
    '.CODE',
    'inizio:',
    '    mov ax, @data     ; DS deve puntare ai dati:',
    '    mov ds, ax        ; sempre attraverso AX',
    '',
    '    ; ... il tuo programma ...',
    '    mov dx, OFFSET messaggio',
    '    mov ah, 09h       ; stampa fino al $',
    '    int 21h',
    '',
    '    mov ah, 4Ch       ; termina il programma',
    '    int 21h',
    "END inizio            ; l'esecuzione parte da 'inizio'",
    ''
  ].join('\n');

  var FLAGS = [
    ['cf', 'CF', 'Carry', 'Riporto o prestito nelle operazioni senza segno. Es. 255 + 1 su 8 bit. Usato da JC, JNC, JB, JA, ADC, SBB.'],
    ['zf', 'ZF', 'Zero', 'Il risultato è zero. Dopo CMP a, b vale 1 se a = b. Usato da JE/JZ e JNE/JNZ.'],
    ['sf', 'SF', 'Sign', 'Il risultato, letto con segno, è negativo (bit più alto a 1).'],
    ['of', 'OF', 'Overflow', 'Il risultato con segno non sta nel registro. Es. 127 + 1 su 8 bit. Usato da JO, JG, JL.'],
    ['pf', 'PF', 'Parity', 'Il byte basso del risultato ha un numero pari di bit a 1.'],
    ['af', 'AF', 'Auxiliary', 'Riporto dal bit 3 al bit 4, usato dall\'aritmetica BCD (AAA, DAA).'],
    ['df', 'DF', 'Direction', 'Verso delle istruzioni su stringhe: 0 avanti (CLD), 1 indietro (STD).'],
    ['if', 'IF', 'Interrupt', 'Interrupt hardware abilitati (STI) o disabilitati (CLI).'],
    ['tf', 'TF', 'Trap', 'Esecuzione passo-passo del processore (non usato dal simulatore).']
  ];

  var ADDRESSING = [
    ['mov ax, 5', 'Immediato: il valore è scritto nell\'istruzione.'],
    ['mov ax, bx', 'Registro: copia da un registro all\'altro.'],
    ['mov ax, totale', 'Diretto: legge la variabile totale.'],
    ['mov dx, OFFSET msg', 'Indirizzo: DX riceve la posizione di msg, non il suo contenuto (come LEA).'],
    ['mov al, [bx]', 'Indiretto: legge il byte all\'indirizzo contenuto in BX.'],
    ['mov al, vet[si]', 'Indicizzato: vet + SI. SI conta i byte, non gli elementi.'],
    ['mov ax, vet[2]', 'Con spiazzamento: per un vettore DW il secondo elemento è vet[2].'],
    ['mov al, [bx+si+1]', 'Base + indice + spiazzamento.'],
    ['mov ax, [bp+4]', 'Con BP si legge dallo stack: tipico per i parametri delle procedure.'],
    ['mov byte ptr [bx], 0', 'PTR indica la dimensione quando non si capisce (byte o word).']
  ];

  var DOS = [
    ['AH = 01h', 'Legge un tasto e lo mostra. Il codice ASCII arriva in AL (Invio = 13).'],
    ['AH = 02h', 'Stampa il carattere che si trova in DL.'],
    ['AH = 06h', 'Con DL = FFh legge un tasto senza aspettare (ZF = 1 se non c\'è), altrimenti stampa DL.'],
    ['AH = 07h / 08h', 'Leggono un tasto senza mostrarlo, in AL.'],
    ['AH = 09h', 'Stampa la stringa all\'indirizzo DS:DX, fino al carattere \'$\'.'],
    ['AH = 0Ah', 'Legge una riga in un buffer: [DX] = max caratteri, [DX+1] = letti, da [DX+2] il testo.'],
    ['AH = 4Ch', 'Termina il programma (AL = codice di uscita).']
  ];

  var MISTAKES = [
    ['Le stringhe stampano caratteri strani', 'Manca MOV AX, @data / MOV DS, AX all\'inizio, oppure manca il \'$\' alla fine della stringa.'],
    ['mov ds, @data', 'Non si può caricare un valore in DS direttamente: passa da AX.'],
    ['DIV dà overflow', 'Con DIV a 16 bit il dividendo è DX:AX: azzera DX (XOR DX, DX) prima di dividere.'],
    ['RET torna nel posto sbagliato', 'PUSH e POP nella procedura non sono bilanciati.'],
    ['mov var1, var2', 'Due operandi in memoria non sono permessi: usa un registro come appoggio.'],
    ['mov ax, bl', 'Gli operandi devono avere la stessa dimensione (16 bit contro 8 bit).'],
    ['shl ax, 3', 'Sull\'8086 il conteggio è 1 oppure CL: MOV CL, 3 poi SHL AX, CL.'],
    ['Confronto sbagliato con numeri negativi', 'Per numeri con segno usa JG/JL, non JA/JB.'],
    ['LOOP non si ferma', 'Se CX vale 0 prima di LOOP il ciclo viene ripetuto 65536 volte: controlla con JCXZ.'],
    ['Il programma va oltre la fine', 'Termina sempre con MOV AH, 4Ch e INT 21h.']
  ];

  var DATA_TYPES = [
    ['DB', 'Define Byte: dato a 8 bit (intervallo -128..255).', 'eta db 25'],
    ['DW', 'Define Word: dato a 16 bit (intervallo -32768..65535).', 'totale dw 1000'],
    ['DD', 'Define Doubleword: dato a 32 bit.', 'grande dd 100000'],
    ['Array', 'Più valori separati da virgola.', 'vett db 10, 20, 30'],
    ['DUP', 'Ripete un valore iniziale più volte.', 'buffer db 5 DUP(0)   ; cinque byte a zero']
  ];

  var MACRO_EXAMPLE = [
    'stampa MACRO testo',
    '    mov dx, offset testo',
    '    mov ah, 09h',
    '    int 21h',
    'ENDM',
    '',
    'stampa messaggio   ; testo viene sostituito con messaggio'
  ].join('\n');

  var DOS_EXAMPLE = [
    "mov dl, 'A'      ; stampa la lettera A",
    'mov ah, 02h',
    'int 21h',
    '',
    'mov ah, 01h      ; aspetta un tasto: il codice va in AL',
    'int 21h'
  ].join('\n');

  var PROCEDURE_EXAMPLE = [
    'Somma PROC              ; AX = primo + secondo',
    '    push bp',
    '    mov bp, sp          ; [BP+2] = ritorno',
    '    mov ax, [bp+6]      ; primo parametro',
    '    add ax, [bp+4]      ; secondo parametro',
    '    pop bp',
    '    ret 4               ; toglie i 2 parametri',
    'Somma ENDP',
    '',
    '    ; PUSH 3 non è valido sull\'8086: si passa da AX',
    '    mov ax, 3',
    '    push ax',
    '    mov ax, 4',
    '    push ax',
    '    call Somma          ; AX = 7'
  ].join('\n');

  var REGISTERS = ['AX', 'BX', 'CX', 'DX', 'SI', 'DI', 'BP', 'SP', 'IP', 'CS', 'DS', 'ES', 'SS'];

  var UNSUPPORTED = 'IN, OUT, LDS, LES, IRET, INTO, LOCK, WAIT, ESC';

  global.Tasm2Guide = {
    template: TEMPLATE,
    flags: FLAGS,
    addressing: ADDRESSING,
    dos: DOS,
    mistakes: MISTAKES,
    dataTypes: DATA_TYPES,
    macroExample: MACRO_EXAMPLE,
    dosExample: DOS_EXAMPLE,
    procedureExample: PROCEDURE_EXAMPLE,
    registers: REGISTERS,
    unsupported: UNSUPPORTED
  };
})(window);
