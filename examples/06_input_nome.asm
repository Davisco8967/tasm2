; Input del nome: legge il nome dell'utente e lo saluta
; Concetti: INT 21h servizio 0Ah (lettura di una riga), struttura del buffer
.MODEL SMALL
.STACK 100h

.DATA
domanda   DB 'Come ti chiami? $'
saluto    DB 13, 10, 'Ciao, $'
; Buffer per il servizio 0Ah:
;   1° byte = numero massimo di caratteri (compreso l'Invio)
;   2° byte = caratteri letti davvero (lo scrive il DOS)
;   poi i caratteri, seguiti dal codice 13 (Invio)
buffer    DB 21, ?, 21 DUP('$')

.CODE
inizio:
    mov ax, @data
    mov ds, ax

    mov dx, OFFSET domanda
    mov ah, 09h
    int 21h

    mov dx, OFFSET buffer
    mov ah, 0Ah
    int 21h

    ; metto '$' al posto dell'Invio per poter stampare il nome con 09h
    mov bl, buffer+1          ; numero di caratteri letti
    mov bh, 0
    mov buffer[bx+2], '$'

    mov dx, OFFSET saluto
    mov ah, 09h
    int 21h
    mov dx, OFFSET buffer+2   ; il nome inizia dal terzo byte
    int 21h

    mov ah, 4Ch
    int 21h
END inizio
