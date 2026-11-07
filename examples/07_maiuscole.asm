; Converte una frase in maiuscolo
; Concetti: LODSB/STOSB, CLD, confronti senza segno (JB/JA), AND sui bit
.MODEL SMALL
.STACK 100h

.DATA
frase     DB 'assembly 8086 e divertente!$'

.CODE
inizio:
    mov ax, @data
    mov ds, ax
    mov es, ax             ; STOSB scrive in ES:DI

    cld                    ; le istruzioni su stringhe vanno in avanti
    mov si, OFFSET frase   ; SI = da dove leggere
    mov di, si             ; DI = dove scrivere (la stessa stringa)
prossimo:
    lodsb                  ; AL = [SI], poi SI = SI + 1
    cmp al, '$'
    je fine
    cmp al, 'a'
    jb copia               ; prima di 'a': non è una minuscola
    cmp al, 'z'
    ja copia               ; dopo 'z': non è una minuscola
    and al, 11011111b      ; spegne il bit 5: 'a' (61h) diventa 'A' (41h)
copia:
    stosb                  ; [DI] = AL, poi DI = DI + 1
    jmp prossimo
fine:
    mov dx, OFFSET frase
    mov ah, 09h
    int 21h

    mov ah, 4Ch
    int 21h
END inizio
