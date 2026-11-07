; Procedura con parametri: i valori passano alla procedura sullo stack
; Concetti: PUSH dei parametri, BP, [BP+n], RET n, AAM
.MODEL SMALL
.STACK 100h

.DATA
risultato DW ?
testo     DB 'Il massimo vale: $'

.CODE
; Massimo: mette in AX il maggiore tra due numeri con segno.
; Stack dopo  push bp / mov bp, sp :
;   [BP+6] = primo parametro
;   [BP+4] = secondo parametro
;   [BP+2] = indirizzo di ritorno (messo da CALL)
;   [BP]   = vecchio valore di BP
Massimo PROC
    push bp
    mov bp, sp
    mov ax, [bp+6]         ; primo parametro
    cmp ax, [bp+4]         ; confronto con segno
    jge fine_massimo       ; se il primo è maggiore o uguale ho finito
    mov ax, [bp+4]
fine_massimo:
    pop bp
    ret 4                  ; torna e toglie dallo stack i 2 parametri (4 byte)
Massimo ENDP

inizio:
    mov ax, @data
    mov ds, ax

    mov ax, -15
    push ax                ; primo parametro
    mov ax, 42
    push ax                ; secondo parametro
    call Massimo
    mov risultato, ax

    mov dx, OFFSET testo
    mov ah, 09h
    int 21h

    mov ax, risultato      ; AX = 42
    aam                    ; AH = 4 (decine), AL = 2 (unità)
    add ax, 3030h          ; trasforma entrambe le cifre in caratteri
    mov bx, ax
    mov dl, bh
    mov ah, 02h
    int 21h
    mov dl, bl
    int 21h

    mov ah, 4Ch
    int 21h
END inizio
