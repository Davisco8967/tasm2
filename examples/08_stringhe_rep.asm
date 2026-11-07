; Stringhe con REP: copia una stringa e cerca un carattere
; Concetti: REP MOVSB, REPNE SCASB, CX come contatore, EQU
.MODEL SMALL
.STACK 100h

.DATA
origine   DB 'Pacinotti-Archimede$'
LUNGHEZZA EQU 20                    ; 19 caratteri + '$'
copia     DB LUNGHEZZA DUP(?)
trovato   DB 'Il trattino e in posizione: $'

.CODE
inizio:
    mov ax, @data
    mov ds, ax
    mov es, ax
    cld

    ; 1) copia "origine" in "copia", un byte alla volta
    lea si, origine
    lea di, copia
    mov cx, LUNGHEZZA
    rep movsb              ; ripete MOVSB finché CX non vale 0

    mov dx, OFFSET copia
    mov ah, 09h
    int 21h

    ; 2) cerca il carattere '-' dentro "copia"
    lea di, copia
    mov al, '-'
    mov cx, LUNGHEZZA
    repne scasb            ; avanza finché [DI] è diverso da AL
    lea bx, copia          ; ora DI punta al carattere dopo il trattino
    sub di, bx             ; DI = posizione del trattino, contando da 1

    mov dl, 13             ; a capo
    mov ah, 02h
    int 21h
    mov dl, 10
    int 21h
    mov dx, OFFSET trovato
    mov ah, 09h
    int 21h

    mov ax, di
    aam                    ; AH = decine, AL = unità
    add ax, 3030h
    mov bx, ax
    mov dl, bh
    mov ah, 02h
    int 21h
    mov dl, bl
    int 21h

    mov ah, 4Ch
    int 21h
END inizio
