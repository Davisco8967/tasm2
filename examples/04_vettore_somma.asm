; Somma di un vettore: somma gli elementi e stampa il totale in decimale
; Concetti: array DW, indirizzamento con SI, procedure, DIV, stack
.MODEL SMALL
.STACK 100h

.DATA
vettore   DW 120, 45, 300, 7, 28
QUANTI    EQU 5                  ; numero di elementi
testo     DB 'Totale: $'

.CODE
; StampaNumero: stampa in decimale il numero senza segno contenuto in AX
StampaNumero PROC
    push ax                ; salva i registri che la procedura modifica
    push bx
    push cx
    push dx
    mov bx, 10             ; si divide per 10 per trovare le cifre
    xor cx, cx             ; CX conta le cifre
dividi:
    xor dx, dx             ; il dividendo è DX:AX, quindi DX deve valere 0
    div bx                 ; AX = quoziente, DX = resto (l'ultima cifra)
    push dx                ; le cifre escono al contrario: le metto sullo stack
    inc cx
    cmp ax, 0
    jne dividi
stampa:
    pop dx                 ; riprendo le cifre nell'ordine giusto
    add dl, '0'
    mov ah, 02h
    int 21h
    loop stampa
    pop dx                 ; ripristino i registri in ordine inverso
    pop cx
    pop bx
    pop ax
    ret
StampaNumero ENDP

inizio:
    mov ax, @data
    mov ds, ax

    xor ax, ax             ; AX accumula la somma
    xor si, si             ; SI = posizione in byte dentro il vettore
    mov cx, QUANTI
somma:
    add ax, vettore[si]
    add si, 2              ; ogni elemento DW occupa 2 byte
    loop somma

    push ax                ; INT 21h/09h cambia AH: salvo la somma
    mov dx, OFFSET testo
    mov ah, 09h
    int 21h
    pop ax
    call StampaNumero

    mov ah, 4Ch
    int 21h
END inizio
