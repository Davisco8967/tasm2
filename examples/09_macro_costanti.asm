; Macro e costanti
; Concetti: EQU, MACRO con parametri, codice riusabile
.MODEL SMALL
.STACK 100h

ACAPO          EQU 13, 10
FINE_PROGRAMMA EQU 4Ch

; stampa: scrive la stringa indicata (deve finire con '$')
stampa MACRO testo
    mov dx, OFFSET testo
    mov ah, 09h
    int 21h
ENDM

; stampaCarattere: scrive un solo carattere
stampaCarattere MACRO carattere
    mov dl, carattere
    mov ah, 02h
    int 21h
ENDM

.DATA
riga1 DB 'Le macro vengono espanse', ACAPO, '$'
riga2 DB 'prima di eseguire il programma.', ACAPO, '$'

.CODE
inizio:
    mov ax, @data
    mov ds, ax

    stampa riga1
    stampa riga2
    stampaCarattere '*'
    stampaCarattere '*'
    stampaCarattere '*'

    mov ah, FINE_PROGRAMMA
    int 21h
END inizio
