; Ciao mondo: stampa un messaggio sullo schermo
; Concetti: struttura di un programma, OFFSET, INT 21h servizio 09h
.MODEL SMALL
.STACK 100h

.DATA
messaggio DB 'Ciao, mondo!', 13, 10, '$'   ; 13, 10 = a capo; '$' chiude la stringa

.CODE
inizio:
    mov ax, @data              ; DS deve puntare al segmento dati:
    mov ds, ax                 ; si passa sempre da un registro generale

    mov dx, OFFSET messaggio   ; DX = indirizzo della stringa
    mov ah, 09h                ; servizio 09h: stampa fino al '$'
    int 21h

    mov ah, 4Ch                ; servizio 4Ch: termina il programma
    int 21h
END inizio
