; Somma di due numeri
; Concetti: variabili DB, MOV, ADD, da cifra a carattere ASCII
.MODEL SMALL
.STACK 100h

.DATA
a       DB 3
b       DB 4
testo   DB 'La somma vale: $'

.CODE
inizio:
    mov ax, @data
    mov ds, ax

    mov al, a              ; AL = 3
    add al, b              ; AL = 3 + 4 = 7
    add al, '0'            ; 7 diventa il carattere '7' (codice ASCII 37h)
    mov bl, al             ; lo metto da parte: AH e AL servono a INT 21h

    mov dx, OFFSET testo
    mov ah, 09h
    int 21h

    mov dl, bl             ; servizio 02h: stampa il carattere in DL
    mov ah, 02h
    int 21h

    mov ah, 4Ch
    int 21h
END inizio
