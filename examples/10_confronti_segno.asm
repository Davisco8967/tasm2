; Confronti con segno e senza segno
; Concetti: CMP, JL/JG (con segno), JA/JB (senza segno), flag SF, OF, CF
.MODEL SMALL
.STACK 100h

.DATA
msgSegno    DB 'Con segno:   -1 e minore di 1', 13, 10, '$'
msgNoSegno  DB 'Senza segno: FFFFh e maggiore di 1', 13, 10, '$'

.CODE
inizio:
    mov ax, @data
    mov ds, ax

    mov bx, 1
    mov ax, -1             ; in esadecimale -1 si scrive FFFFh

    cmp ax, bx
    jl  minore             ; con segno: -1 < 1, quindi salta
    jmp secondo
minore:
    mov dx, OFFSET msgSegno
    mov ah, 09h
    int 21h

secondo:
    mov ax, -1             ; INT 21h ha cambiato AH: ricarico AX
    cmp ax, bx
    ja  maggiore           ; senza segno: FFFFh = 65535 > 1, quindi salta
    jmp fine
maggiore:
    mov dx, OFFSET msgNoSegno
    mov ah, 09h
    int 21h

fine:
    mov ah, 4Ch
    int 21h
END inizio
