; Conta da 0 a 9 con LOOP
; Concetti: LOOP e il registro CX, INC, stampa di un carattere
.MODEL SMALL
.STACK 100h

.CODE
inizio:
    mov cx, 10             ; LOOP ripete il ciclo CX volte
    mov dl, '0'            ; primo carattere da stampare
ciclo:
    mov ah, 02h            ; stampa il carattere in DL
    int 21h
    inc dl                 ; carattere successivo: '0' -> '1' -> ...
    loop ciclo             ; CX = CX - 1; se CX non vale 0 torna a ciclo

    mov ah, 4Ch
    int 21h
END inizio
