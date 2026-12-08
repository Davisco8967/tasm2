; Mini BASIC in italiano: un linguaggio di programmazione scritto in Assembly
; Concetti: interprete, parole chiave come token, espressioni con procedure
;           ricorsive, pile per PER e CHIAMA, memoria del programma con REP MOVSB
;
; Avvia (Vai alla fine) e scrivi nella console, una riga alla volta:
;   STAMPA 2 + 3 * 4          senza numero davanti: la esegue subito
;   10 STAMPA "CIAO"          con il numero davanti: entra nel programma
;   ESEGUI                    avvia il programma, ELENCO lo mostra
;   DEMO                      programmi pronti: indovina il numero, primi, ...
;   AIUTO                     tutte le istruzioni, ESCI per finire
;
; Come funziona:
; 1. ogni riga scritta diventa una riga di "token": le parole chiave
;    (STAMPA, SE, PER, ...) diventano un solo byte, da 80h in su;
; 2. le righe con il numero vanno nella memoria "programma", in ordine,
;    ognuna come  [lunghezza] [numero di riga] [testo] 0;
; 3. l'esecuzione legge il testo con SI, un'istruzione alla volta;
;    le espressioni le calcolano tre procedure che si chiamano a vicenda:
;    espressione -> termine -> fattore -> (espressione fra parentesi).
.MODEL SMALL
.STACK 400h

MAXPROG   EQU 3000          ; byte per il programma
MAXPER    EQU 8             ; PER aperti uno dentro l'altro
MAXCHIAMA EQU 8             ; CHIAMA aperte una dentro l'altra
NDEMO     EQU 5

; Token: il byte che prende il posto di ogni parola chiave (in ordine alfabetico)
T_AIUTO    EQU 80h
T_ALLORA   EQU 81h
T_CASO     EQU 82h
T_CHIAMA   EQU 83h
T_CHIEDI   EQU 84h
T_DEMO     EQU 85h
T_ELENCO   EQU 86h
T_ESCI     EQU 87h
T_ESEGUI   EQU 88h
T_FINE     EQU 89h
T_NOTA     EQU 8Ah
T_NUOVO    EQU 8Bh
T_PASSO    EQU 8Ch
T_PER      EQU 8Dh
T_PROSSIMO EQU 8Eh
T_SE       EQU 8Fh
T_STAMPA   EQU 90h
T_TORNA    EQU 91h
T_VAI      EQU 92h

; Messaggi: la posizione nella tabella "messaggi" (i corti prima: si trovano prima)
M_ERRORE    EQU 0
M_ALLARIGA  EQU 1
M_DUEPUNTI  EQU 2
M_NUMERO    EQU 3
M_CARICATO  EQU 4
M_CARICATO2 EQU 5
M_CIAO      EQU 6
M_FERMATO   EQU 7
E_SINTASSI  EQU 8
E_RIGA      EQU 9
E_ZERO      EQU 10
E_TROPPO    EQU 11
E_PROSSIMO  EQU 12
E_TORNA     EQU 13
E_ANNIDATI  EQU 14
E_PIENO     EQU 15
E_PARENTESI EQU 16
E_PER       EQU 17
E_NUMRIGA   EQU 18
E_DEMO      EQU 19
E_ALLORA    EQU 20
E_PERA      EQU 21
M_DEMO      EQU 22
M_AIUTO     EQU 23
M_BENVENUTO EQU 24

.DATA
; Le parole chiave in ordine alfabetico, ognuna con il suo token davanti.
; Sta per prima: cosi' "programma" non e' all'indirizzo 0, che vuol dire "nessuna riga".
parole    DB T_AIUTO, 'AIUTO', 0, T_ALLORA, 'ALLORA', 0, T_CASO, 'CASO', 0, T_CHIAMA, 'CHIAMA', 0
          DB T_CHIEDI, 'CHIEDI', 0, T_DEMO, 'DEMO', 0, T_ELENCO, 'ELENCO', 0, T_ESCI, 'ESCI', 0
          DB T_ESEGUI, 'ESEGUI', 0, T_FINE, 'FINE', 0, T_NOTA, 'NOTA', 0, T_NUOVO, 'NUOVO', 0
          DB T_PASSO, 'PASSO', 0, T_PER, 'PER', 0, T_PROSSIMO, 'PROSSIMO', 0, T_SE, 'SE', 0
          DB T_STAMPA, 'STAMPA', 0, T_TORNA, 'TORNA', 0, T_VAI, 'VAI', 0
          DB 0
; Per ogni lettera da A a Z: dove comincia in "parole" la prima parola con quella iniziale
; (255 = nessuna). Cosi' non si confronta ogni lettera con tutte le parole.
iniziali  DB 0, 255, 15, 37, 43, 65, 255, 255, 255, 255, 255, 255, 255
          DB 71, 255, 84, 255, 255, 106, 118, 255, 125, 255, 255, 255, 255

riga      DB 80, 0, 82 DUP(0)        ; riga letta con INT 21h / 0Ah
codice    DB 100 DUP(0)              ; la riga scritta, trasformata in token
programma DB MAXPROG DUP(0)          ; le righe del programma, in ordine
variabili DW 26 DUP(0)               ; da A a Z
pilaPer   DW 40 DUP(0)               ; per ogni PER: variabile, limite, passo, riga, testo
pilaCh    DW 16 DUP(0)               ; per ogni CHIAMA: riga, testo

fineProg  DW 0                       ; primo byte libero dopo il programma
corrente  DW 0                       ; riga in esecuzione (0 = riga scritta adesso)
nPer      DW 0                       ; PER aperti
nCh       DW 0                       ; CHIAMA aperte
numero    DW 0                       ; numero di riga cercato (per gli errori)
seme      DW 1234                    ; per i numeri a caso
pilaBase  DW 0                       ; SP all'avvio: dopo un errore si riparte da qui
ultimo    DB 10                      ; ultimo carattere scritto

; Messaggi, ognuno chiuso da $ come vuole INT 21h / 09h
messaggi  DB "Errore", '$'
          DB " alla riga ", '$'
          DB ": ", '$'
          DB "Scrivi un numero intero (o premi solo Invio per fermare il programma).", 13, 10, '$'
          DB 'Caricato "', '$'
          DB '": scrivi ELENCO per leggerlo, ESEGUI per avviarlo.', 13, 10, '$'
          DB "Ciao!", 13, 10, '$'
          DB "Programma fermato.", 13, 10, '$'
          DB "non capisco questa istruzione", '$'
          DB "non trovo la riga ", '$'
          DB "divisione per zero", '$'
          DB "numero troppo grande (si arriva a 32767)", '$'
          DB "PROSSIMO senza PER", '$'
          DB "TORNA senza CHIAMA", '$'
          DB "troppi PER o CHIAMA uno dentro l'altro", '$'
          DB "programma troppo lungo", '$'
          DB "manca una parentesi )", '$'
          DB "PER senza PROSSIMO", '$'
          DB "il numero di riga va da 1 a 32767", '$'
          DB "non c'e': scrivi DEMO per l'elenco", '$'
          DB "dopo la condizione ci vuole ALLORA:  SE X > 5 ALLORA ...", '$'
          DB "il PER si scrive cosi':  PER I = 1 A 10", '$'
          DB "Programmi pronti: scrivi DEMO e il numero, poi ESEGUI.", 13, 10
          DB "  DEMO 1   Indovina il numero", 13, 10
          DB "  DEMO 2   Numeri primi", 13, 10
          DB "  DEMO 3   Piramide di asterischi", 13, 10
          DB "  DEMO 4   Numeri di Fibonacci", 13, 10
          DB "  DEMO 5   Lancia i dadi", 13, 10, '$'
          DB "Scrivi un'istruzione e premi Invio: viene eseguita subito.", 13, 10
          DB 'Con un numero davanti entra nel programma:  10 STAMPA "CIAO"', 13, 10, 13, 10
          DB '  STAMPA "Ciao"; X        scrive (; o , in fondo: resta sulla riga)', 13, 10
          DB '  CHIEDI "Quanti", N      chiede un numero', 13, 10
          DB "  X = 3 * (Y + 1)         variabili da A a Z, numeri interi", 13, 10
          DB "  SE X > 5 ALLORA ...     confronti  =  <>  <  >  <=  >=", 13, 10
          DB "  VAI 100                 salta alla riga 100", 13, 10
          DB "  PER I = 1 A 10 ... PROSSIMO I     ripete (anche con PASSO 2)", 13, 10
          DB "  CHIAMA 500 ... TORNA    sottoprogramma", 13, 10
          DB "  CASO(6)                 numero a caso da 1 a 6", 13, 10
          DB "  NOTA ...  FINE          commento, fine del programma", 13, 10
          DB "  + - * / %               operazioni (% e' il resto)", 13, 10, 13, 10
          DB "Comandi: ESEGUI  ELENCO  NUOVO  DEMO  ESCI", 13, 10
          DB "Con : metti piu' istruzioni sulla stessa riga.", 13, 10, '$'
          DB "TASM2 BASIC: un linguaggio di programmazione scritto in Assembly 8086.", 13, 10
          DB "Scrivi AIUTO per le istruzioni o DEMO per un programma pronto.", 13, 10, '$'

; Programmi pronti: il titolo, le righe, poi una riga vuota.
demo      DB 'Indovina il numero', 0
          DB '10 NOTA Il computer pensa un numero, tu lo indovini', 0
          DB '20 N = CASO(100): T = 0', 0
          DB '30 STAMPA "Ho pensato un numero da 1 a 100."', 0
          DB '40 CHIEDI "Prova", X', 0
          DB '50 T = T + 1', 0
          DB '60 SE X < N ALLORA STAMPA "Troppo piccolo!": VAI 40', 0
          DB '70 SE X > N ALLORA STAMPA "Troppo grande!": VAI 40', 0
          DB '80 STAMPA "Indovinato in "; T; " tentativi!"', 0
          DB '90 CHIEDI "Un', 39, 'altra partita? (1 = si, 0 = no)", R', 0
          DB '100 SE R = 1 ALLORA VAI 20', 0, 0
          DB 'Numeri primi', 0
          DB '10 NOTA I numeri primi fino a N: prova a dividere per D', 0
          DB '20 CHIEDI "Fino a", N', 0
          DB '30 PER I = 2 A N', 0
          DB '40 D = 2', 0
          DB '50 SE D * D > I ALLORA STAMPA I; " ";: VAI 80', 0
          DB '60 SE I % D = 0 ALLORA VAI 80', 0
          DB '70 D = D + 1: VAI 50', 0
          DB '80 PROSSIMO I', 0
          DB '90 STAMPA', 0, 0
          DB 'Piramide di asterischi', 0
          DB '10 NOTA Una piramide: spazi, poi asterischi', 0
          DB '20 CHIEDI "Quanti piani", N', 0
          DB '30 PER I = 1 A N', 0
          DB '40 PER J = 1 A N - I: STAMPA " ";: PROSSIMO J', 0
          DB '50 PER J = 1 A 2 * I - 1: STAMPA "*";: PROSSIMO J', 0
          DB '60 STAMPA', 0
          DB '70 PROSSIMO I', 0, 0
          DB 'Numeri di Fibonacci', 0
          DB "10 NOTA Ogni numero e' la somma dei due prima", 0
          DB '20 A = 0: B = 1', 0
          DB '30 PER I = 1 A 20', 0
          DB '40 STAMPA A; " ";', 0
          DB '50 C = A + B: A = B: B = C', 0
          DB '60 PROSSIMO I', 0
          DB '70 STAMPA', 0, 0
          DB 'Lancia i dadi', 0
          DB "10 NOTA Lancia due dadi finche' escono uguali", 0
          DB '20 L = 0', 0
          DB '30 CHIAMA 100: L = L + 1', 0
          DB '40 STAMPA "Lancio "; L; ": "; A; " e "; B', 0
          DB '50 SE A <> B ALLORA VAI 30', 0
          DB '60 STAMPA "Doppio "; A; " al lancio numero "; L; "!"', 0
          DB '70 FINE', 0
          DB '100 A = CASO(6): B = CASO(6)', 0
          DB '110 TORNA', 0, 0

.CODE
inizio:
    mov ax, @data
    mov ds, ax
    mov es, ax                 ; REP MOVSB e STOSB scrivono in ES:DI
    cld
    mov pilaBase, sp
    mov ax, OFFSET programma
    mov fineProg, ax
    mov al, M_BENVENUTO
    call messaggio

; ===================================================== il ciclo principale
; Legge una riga: se comincia con un numero la mette nel programma,
; altrimenti la esegue subito.
pronto:
    mov sp, pilaBase
    mov corrente, 0
    mov nPer, 0
    mov nCh, 0
    call acapoSeServe
    mov al, '>'
    call scrivi
    mov al, ' '
    call scrivi
    call leggiRiga
    mov si, OFFSET riga + 2
    mov di, OFFSET codice
    call tokenizza
    mov si, OFFSET codice
    call spazi
    mov al, [si]
    cmp al, 0
    je pronto                  ; riga vuota
    cmp al, '0'
    jb istruzione
    cmp al, '9'
    ja istruzione
    call memorizzaRiga
    jmp pronto

; ===================================================== esecuzione
; vaiRecord: BX = riga del programma da cui continuare
vaiRecord:
    cmp bx, fineProg
    jae fine_corsa             ; il programma e' finito
    mov corrente, bx
    lea si, [bx+3]             ; il testo viene dopo lunghezza e numero

; istruzione: SI punta all'inizio di un'istruzione
istruzione:
    call spazi
    mov al, [si]
    cmp al, 0
    je fine_riga
    cmp al, ':'
    jne istr_tipo
    inc si
    jmp istruzione
istr_tipo:
    cmp al, 'A'
    jb istr_token
    cmp al, 'Z'
    ja istr_token
    jmp cmdAssegna             ; comincia con una lettera: X = ...
istr_token:
    cmp al, T_STAMPA
    je cmdStampa
    cmp al, T_SE
    je cmdSe
    cmp al, T_VAI
    je cmdVai
    cmp al, T_PER
    je cmdPer
    cmp al, T_PROSSIMO
    je cmdProssimo
    cmp al, T_CHIEDI
    je cmdChiedi
    cmp al, T_CHIAMA
    je cmdChiama
    cmp al, T_TORNA
    je cmdTorna
    cmp al, T_NOTA
    je fine_riga               ; il resto della riga e' un commento
    cmp al, T_FINE
    je fine_corsa
    cmp al, T_ESEGUI
    je cmdEsegui
    cmp al, T_ELENCO
    je cmdElenco
    cmp al, T_NUOVO
    je cmdNuovo
    cmp al, T_AIUTO
    je cmdAiuto
    cmp al, T_DEMO
    je cmdDemo
    cmp al, T_ESCI
    je cmdEsci
    jmp errSintassi

; Dopo ogni istruzione: ':' ne separa un'altra, 0 chiude la riga.
dopoIstr:
    call spazi
    mov al, [si]
    cmp al, ':'
    jne dopo_fine
    inc si
    jmp istruzione
dopo_fine:
    cmp al, 0
    jne errSintassi

fine_riga:
    mov bx, corrente
    cmp bx, 0
    je fine_corsa              ; era una riga scritta adesso
    mov cl, [bx]
    xor ch, ch
    add bx, cx                 ; la riga dopo
    jmp vaiRecord

fine_corsa:
    jmp pronto

; ----------------------------------------------------- X = espressione
cmdAssegna:
    call leggiVariabile
    push bx
    call spazi
    cmp byte ptr [si], '='
    jne errSintassi
    inc si
    call espressione
    pop bx
    mov [bx], ax
    jmp dopoIstr

; ----------------------------------------------------- STAMPA "testo"; X, Y
cmdStampa:
    inc si
st_elemento:
    call spazi
    mov al, [si]
    cmp al, 0
    je st_acapo
    cmp al, ':'
    je st_acapo
    cmp al, '"'
    jne st_numero
    call scriviStringa
    jmp st_separatore
st_numero:
    call espressione
    call scriviNumero
st_separatore:
    call spazi
    mov al, [si]
    cmp al, ';'
    je st_attacca
    cmp al, ','
    jne st_acapo
    mov al, ' '                ; la virgola lascia uno spazio
    call scrivi
st_attacca:
    inc si
    call spazi
    mov al, [si]
    cmp al, 0                  ; ; o , in fondo: si resta sulla stessa riga
    je st_fine
    cmp al, ':'
    je st_fine
    jmp st_elemento
st_acapo:
    call acapo
st_fine:
    jmp dopoIstr

; ----------------------------------------------------- CHIEDI "domanda", X
cmdChiedi:
    inc si
    call spazi
    cmp byte ptr [si], '"'
    jne ch_variabile
    call scriviStringa
    call spazi
    mov al, [si]
    cmp al, ','
    je ch_salta
    cmp al, ';'
    jne ch_variabile
ch_salta:
    inc si
    call spazi
ch_variabile:
    call leggiVariabile
    jc errSintassi
    push bx
    push si
ch_domanda:
    mov al, '?'
    call scrivi
    mov al, ' '
    call scrivi
    call leggiRiga
    cmp byte ptr [riga+1], 0   ; solo Invio: ferma il programma
    je ch_ferma
    mov si, OFFSET riga + 2
    call leggiIntero
    jnc ch_ok
    mov al, M_NUMERO
    call messaggio
    jmp ch_domanda
ch_ok:
    pop si
    pop bx
    mov [bx], ax
    jmp dopoIstr
ch_ferma:
    mov al, M_FERMATO
    call messaggio
    jmp pronto

; ----------------------------------------------------- SE condizione ALLORA ...
cmdSe:
    inc si
    call condizione
    call spazi
    cmp byte ptr [si], T_ALLORA
    jne errAllora
    inc si
    cmp ax, 0
    je fine_riga               ; falsa: si salta il resto della riga
    call spazi
    mov al, [si]
    cmp al, '0'                ; SE ... ALLORA 100  vuol dire  VAI 100
    jb istruzione
    cmp al, '9'
    ja istruzione
    call espressione
    jmp vaiARiga

; ----------------------------------------------------- VAI 100  (anche VAI A 100)
cmdVai:
    inc si
    call spazi
    cmp byte ptr [si], 'A'
    jne vai_numero
    mov di, si                 ; "A" seguita da un numero e' la parola "a"
vai_guarda:
    inc di
    cmp byte ptr [di], ' '
    je vai_guarda
    cmp byte ptr [di], '0'
    jb vai_numero
    cmp byte ptr [di], '9'
    ja vai_numero
    mov si, di
vai_numero:
    call espressione
vaiARiga:
    mov numero, ax
    call cercaRiga
    jne errRiga
    jmp vaiRecord

; ----------------------------------------------------- PER I = 1 A 10 PASSO 2
cmdPer:
    inc si
    call spazi
    call leggiVariabile
    jc errPerA
    push bx
    call spazi
    cmp byte ptr [si], '='
    jne errPerA
    inc si
    call espressione
    pop bx
    mov [bx], ax               ; valore iniziale
    push bx
    call spazi
    cmp byte ptr [si], 'A'
    jne errPerA
    inc si
    call espressione
    push ax                    ; limite
    mov ax, 1                  ; passo, se non e' scritto
    call spazi
    cmp byte ptr [si], T_PASSO
    jne per_passo
    inc si
    call espressione
per_passo:
    mov dx, ax                 ; DX = passo
    pop cx                     ; CX = limite
    pop bx                     ; BX = variabile
    call togliPer              ; un PER sulla stessa variabile ricomincia da capo
    mov ax, [bx]
    cmp dx, 0
    jl per_giu
    cmp ax, cx
    jg saltaPer                ; gia' oltre il limite: zero giri
    jmp per_apri
per_giu:
    cmp ax, cx
    jl saltaPer
per_apri:
    mov ax, nPer
    cmp ax, MAXPER
    jae errAnnidati
    call cornice               ; DI = posto nella pila dei PER
    mov [di], bx
    mov [di+2], cx
    mov [di+4], dx
    mov ax, corrente
    mov [di+6], ax             ; da qui riparte ogni giro
    mov [di+8], si
    inc nPer
    jmp dopoIstr

; Zero giri: cerca il PROSSIMO giusto (contando i PER interni) e continua dopo.
saltaPer:
    xor cx, cx
sp_giro:
    mov al, [si]
    cmp al, 0
    je sp_riga_dopo
    cmp al, T_NOTA
    je sp_riga_dopo
    inc si
    cmp al, '"'
    je sp_stringa
    cmp al, T_PER
    je sp_per
    cmp al, T_PROSSIMO
    jne sp_giro
    cmp cx, 0
    je sp_trovato
    dec cx
    jmp sp_giro
sp_per:
    inc cx
    jmp sp_giro
sp_stringa:
    mov al, [si]
    cmp al, 0
    je sp_giro
    inc si
    cmp al, '"'
    jne sp_stringa
    jmp sp_giro
sp_riga_dopo:
    mov bx, corrente
    cmp bx, 0
    je errPer
    mov dl, [bx]
    xor dh, dh
    add bx, dx
    cmp bx, fineProg
    jae errPer
    mov corrente, bx
    lea si, [bx+3]
    jmp sp_giro
sp_trovato:
    call spazi
    call leggiVariabile        ; PROSSIMO I: salta anche la variabile
    jmp dopoIstr

; ----------------------------------------------------- PROSSIMO I
cmdProssimo:
    inc si
    call spazi
    xor bx, bx
    call leggiVariabile        ; senza variabile BX resta 0
pr_cerca:
    mov ax, nPer
    cmp ax, 0
    je errProssimo
    dec ax
    call cornice
    cmp bx, 0
    je pr_giro
    cmp [di], bx
    je pr_giro
    mov nPer, ax               ; chiude un PER interno rimasto aperto
    jmp pr_cerca
pr_giro:
    mov bx, [di]
    mov ax, [bx]
    add ax, [di+4]
    jo pr_finito
    mov [bx], ax
    cmp word ptr [di+4], 0
    jl pr_giu
    cmp ax, [di+2]
    jg pr_finito
    jmp pr_ancora
pr_giu:
    cmp ax, [di+2]
    jl pr_finito
pr_ancora:
    mov ax, [di+6]             ; torna subito dopo il PER
    mov corrente, ax
    mov si, [di+8]
    jmp dopoIstr
pr_finito:
    dec nPer
    jmp dopoIstr

; ----------------------------------------------------- CHIAMA 500 e TORNA
cmdChiama:
    inc si
    call espressione
    cmp nCh, MAXCHIAMA
    jae errAnnidati
    mov di, nCh
    shl di, 1
    shl di, 1
    add di, OFFSET pilaCh
    mov dx, corrente
    mov [di], dx               ; dove tornare
    mov [di+2], si
    inc nCh
    jmp vaiARiga

cmdTorna:
    inc si
    cmp nCh, 0
    je errTorna
    dec nCh
    mov di, nCh
    shl di, 1
    shl di, 1
    add di, OFFSET pilaCh
    mov ax, [di]
    mov corrente, ax
    mov si, [di+2]
    jmp dopoIstr

; ----------------------------------------------------- comandi
cmdEsegui:
    call azzera
    mov bx, OFFSET programma
    jmp vaiRecord

cmdNuovo:
    mov ax, OFFSET programma
    mov fineProg, ax
    call azzera
    jmp pronto

cmdElenco:
    inc si
    push si
    mov bx, OFFSET programma
el_giro:
    cmp bx, fineProg
    jae el_fine
    mov ax, [bx+1]
    call scriviNumero
    mov al, ' '
    call scrivi
    lea si, [bx+3]
    call scriviTesto
    call acapo
    mov cl, [bx]
    xor ch, ch
    add bx, cx
    jmp el_giro
el_fine:
    pop si
    jmp dopoIstr

cmdAiuto:
    inc si
    mov al, M_AIUTO
    call messaggio
    jmp dopoIstr

cmdEsci:
    call acapoSeServe
    mov al, M_CIAO
    call messaggio
    mov ah, 4Ch
    int 21h

; DEMO da solo mostra l'elenco, DEMO 2 carica il secondo programma.
cmdDemo:
    inc si
    call spazi
    mov al, [si]
    cmp al, 0
    je dm_elenco
    cmp al, ':'
    je dm_elenco
    call espressione
    cmp ax, 1
    jl errDemo
    cmp ax, NDEMO
    jg errDemo
    push ax
    mov ax, OFFSET programma   ; come NUOVO
    mov fineProg, ax
    call azzera
    pop cx                     ; CX = numero della demo
    mov si, OFFSET demo
dm_cerca:
    dec cx
    jz dm_trovato
    call saltaZero             ; il titolo
dm_salta:
    cmp byte ptr [si], 0
    je dm_prossimo
    call saltaZero             ; una riga
    jmp dm_salta
dm_prossimo:
    inc si                     ; la riga vuota in fondo
    jmp dm_cerca
dm_trovato:
    mov al, M_CARICATO
    call messaggio
dm_titolo:
    mov al, [si]
    inc si
    cmp al, 0
    je dm_righe
    call scrivi
    jmp dm_titolo
dm_righe:
    mov al, M_CARICATO2
    call messaggio
dm_riga:
    cmp byte ptr [si], 0
    je dm_fine
    mov di, OFFSET codice
    call tokenizza             ; come se la riga fosse scritta da te
    inc si
    push si
    mov si, OFFSET codice
    call memorizzaRiga
    pop si
    jmp dm_riga
dm_fine:
    jmp pronto
dm_elenco:
    mov al, M_DEMO
    call messaggio
    jmp dopoIstr

; ===================================================== errori
errSintassi:
    mov al, E_SINTASSI
    jmp errore
errRiga:
    mov al, E_RIGA
    jmp errore
errZero:
    mov al, E_ZERO
    jmp errore
errTroppo:
    mov al, E_TROPPO
    jmp errore
errProssimo:
    mov al, E_PROSSIMO
    jmp errore
errTorna:
    mov al, E_TORNA
    jmp errore
errAnnidati:
    mov al, E_ANNIDATI
    jmp errore
errPieno:
    mov al, E_PIENO
    jmp errore
errParentesi:
    mov al, E_PARENTESI
    jmp errore
errPer:
    mov al, E_PER
    jmp errore
errNumRiga:
    mov al, E_NUMRIGA
    jmp errore
errAllora:
    mov al, E_ALLORA
    jmp errore
errPerA:
    mov al, E_PERA
    jmp errore
errDemo:
    mov al, E_DEMO

; Si arriva qui da qualunque punto, anche dentro tante CALL:
; si rimette a posto SP, si scrive il messaggio e si torna al prompt.
errore:
    mov sp, pilaBase
    push ax
    call acapoSeServe
    mov al, M_ERRORE
    call messaggio
    mov bx, corrente
    cmp bx, 0
    je er_testo
    mov al, M_ALLARIGA
    call messaggio
    mov ax, [bx+1]
    call scriviNumero
er_testo:
    mov al, M_DUEPUNTI
    call messaggio
    pop ax
    push ax
    call messaggio
    pop ax
    cmp al, E_RIGA
    jne er_fine
    mov ax, numero
    call scriviNumero
er_fine:
    call acapo
    jmp pronto

; ===================================================== espressioni
; Ognuna lascia il valore in AX e porta SI dopo quello che ha letto
; (e dopo gli spazi che seguono: li salta fattore, una volta sola).

; espressione = termine + termine - termine ...
espressione PROC
    call termine
es_giro:
    mov dl, [si]
    cmp dl, '+'
    je es_piu
    cmp dl, '-'
    je es_meno
    ret
es_piu:
    inc si
    push ax
    call termine
    pop bx
    add ax, bx
    jo errTroppo
    jmp es_giro
es_meno:
    inc si
    push ax
    call termine
    mov bx, ax
    pop ax
    sub ax, bx
    jo errTroppo
    jmp es_giro
espressione ENDP

; termine = fattore * fattore / fattore % fattore ...
termine PROC
    call fattore
te_giro:
    mov dl, [si]
    cmp dl, '*'
    je te_per
    cmp dl, '/'
    je te_diviso
    cmp dl, '%'
    je te_diviso
    ret
te_per:
    inc si
    push ax
    call fattore
    pop bx
    imul bx                    ; DX:AX = AX * BX
    jo errTroppo               ; non sta in 16 bit
    jmp te_giro
te_diviso:
    inc si
    push dx                    ; DL = '/' oppure '%'
    push ax
    call fattore
    mov bx, ax
    pop ax
    pop cx
    cmp bx, 0
    je errZero
    cmp bx, -1                 ; -32768 / -1 non sta in 16 bit
    je te_meno_uno
    cwd
    idiv bx                    ; AX = quoziente, DX = resto
    cmp cl, '%'
    jne te_giro
    mov ax, dx
    jmp te_giro
te_meno_uno:
    neg ax
    jo errTroppo
    cmp cl, '%'
    jne te_giro
    xor ax, ax
    jmp te_giro
termine ENDP

; fattore = variabile, numero, (espressione), -fattore, CASO(n)
fattore PROC
    call spazi
    mov dl, [si]
    cmp dl, 'A'
    jb fa_numero
    cmp dl, 'Z'
    ja fa_numero
    inc si                     ; variabile: il valore sta in variabili + 2 * (lettera - 'A')
    mov bl, dl
    sub bl, 'A'
    xor bh, bh
    shl bx, 1
    mov ax, variabili[bx]
    call spazi
    ret
fa_numero:
    cmp dl, '0'
    jb fa_altro
    cmp dl, '9'
    ja fa_altro
    call leggiNumero
    call spazi
    ret
fa_altro:
    cmp dl, '('
    je fa_parentesi
    cmp dl, '-'
    je fa_meno
    cmp dl, '+'
    je fa_piu
    cmp dl, T_CASO
    je fa_caso
    jmp errSintassi
fa_parentesi:
    inc si
    call espressione           ; ricorsione: le parentesi si possono annidare
    cmp byte ptr [si], ')'
    jne errParentesi
    inc si
    call spazi
    ret
fa_meno:
    inc si
    call fattore
    neg ax
    ret
fa_piu:
    inc si
    call fattore
    ret
fa_caso:
    inc si
    call fattore               ; CASO(n): n e' un fattore, di solito fra parentesi
    cmp ax, 1
    jl fa_caso_zero
    mov bx, ax
    mov ax, seme               ; seme = seme * 25173 + 13849
    mov cx, 25173
    mul cx
    add ax, 13849
    mov seme, ax
    mul bx                     ; DX = seme * n / 65536: da 0 a n-1
    mov ax, dx
    inc ax
    ret
fa_caso_zero:
    xor ax, ax
    ret
fattore ENDP

; condizione: espressione, confronto, espressione. AX = 1 se vera, 0 se falsa.
condizione PROC
    call espressione
    push ax
    mov al, [si]
    mov cx, 1                  ; CX: 1 =  2 <>  3 <  4 <=  5 >  6 >=
    cmp al, '='
    je co_letto
    cmp al, '<'
    jne co_maggiore
    mov cx, 3
    cmp byte ptr [si+1], '>'
    jne co_minuguale
    mov cx, 2
    inc si
    jmp co_letto
co_minuguale:
    cmp byte ptr [si+1], '='
    jne co_letto
    mov cx, 4
    inc si
    jmp co_letto
co_maggiore:
    cmp al, '>'
    jne errSintassi
    mov cx, 5
    cmp byte ptr [si+1], '='
    jne co_letto
    mov cx, 6
    inc si
co_letto:
    inc si
    push cx
    call espressione
    pop cx
    pop bx                     ; BX = a sinistra, AX = a destra
    cmp cx, 1
    je co_uguale
    cmp cx, 2
    je co_diverso
    cmp cx, 3
    je co_minore
    cmp cx, 4
    je co_minuguale2
    cmp cx, 5
    je co_maggiore2
    cmp bx, ax                 ; >=
    jge co_vera
    jmp co_falsa
co_uguale:
    cmp bx, ax
    je co_vera
    jmp co_falsa
co_diverso:
    cmp bx, ax
    jne co_vera
    jmp co_falsa
co_minore:
    cmp bx, ax
    jl co_vera
    jmp co_falsa
co_minuguale2:
    cmp bx, ax
    jle co_vera
    jmp co_falsa
co_maggiore2:
    cmp bx, ax
    jg co_vera
co_falsa:
    xor ax, ax
    ret
co_vera:
    mov ax, 1
    ret
condizione ENDP

; ===================================================== lettura del testo
; spazi: porta SI oltre gli spazi
spazi PROC
sz_giro:
    cmp byte ptr [si], ' '
    jne sz_fine
    inc si
    jmp sz_giro
sz_fine:
    ret
spazi ENDP

; leggiVariabile: una lettera da A a Z. BX = il suo indirizzo, CF = 0.
; Se non c'e' una lettera: CF = 1, SI e BX restano come prima.
leggiVariabile PROC
    mov al, [si]
    cmp al, 'A'
    jb lv_no
    cmp al, 'Z'
    ja lv_no
    inc si
    sub al, 'A'
    xor ah, ah
    shl ax, 1                  ; ogni variabile e' una parola: 2 byte
    add ax, OFFSET variabili
    mov bx, ax
    clc
    ret
lv_no:
    stc
    ret
leggiVariabile ENDP

; leggiNumero: le cifre in SI diventano AX (al massimo 32767)
leggiNumero PROC
    xor ax, ax
ln_giro:
    mov cl, [si]
    cmp cl, '0'
    jb ln_fine
    cmp cl, '9'
    ja ln_fine
    inc si
    mov bx, 10
    mul bx                     ; DX:AX = AX * 10
    jc errTroppo
    sub cl, '0'
    xor ch, ch
    add ax, cx
    jc errTroppo
    cmp ax, 32767
    ja errTroppo
    jmp ln_giro
ln_fine:
    ret
leggiNumero ENDP

; leggiIntero: la risposta a CHIEDI, per esempio  -12 . AX = il numero.
; CF = 1 se non e' un numero intero valido (qui niente errori: si richiede).
leggiIntero PROC
    call spazi
    xor di, di                 ; DI = 1 se negativo
    cmp byte ptr [si], '-'
    jne li_cifre
    inc si
    inc di
li_cifre:
    mov al, [si]
    cmp al, '0'
    jb li_no
    cmp al, '9'
    ja li_no
    xor bx, bx                 ; BX = il valore fin qui
li_giro:
    mov al, [si]
    cmp al, '0'
    jb li_fine
    cmp al, '9'
    ja li_fine
    inc si
    sub al, '0'
    xor ah, ah
    mov cx, ax
    mov ax, bx
    mov dx, 10
    mul dx
    jc li_no
    add ax, cx
    jc li_no
    cmp ax, 32767
    ja li_no
    mov bx, ax
    jmp li_giro
li_fine:
    call spazi
    cmp byte ptr [si], 13
    jne li_no
    mov ax, bx
    cmp di, 0
    je li_ok
    neg ax
li_ok:
    clc
    ret
li_no:
    stc
    ret
leggiIntero ENDP

; tokenizza: copia la riga da SI (finisce con 0 o 13) in DI, in maiuscolo,
; con le parole chiave al posto di un byte. Le stringhe "..." e il testo dopo
; NOTA restano come sono. Alla fine SI e' sul carattere che chiude la riga.
tokenizza PROC
tk_giro:
    mov al, [si]
    cmp al, 0
    je tk_fine
    cmp al, 13
    je tk_fine
    cmp al, '"'
    je tk_stringa
    cmp al, 80h                ; lettere accentate e simili: non valgono fuori dalle stringhe
    jb tk_minuscola
    mov al, '?'
tk_minuscola:
    cmp al, 'a'
    jb tk_lettera
    cmp al, 'z'
    ja tk_lettera
    sub al, 32                 ; 'a' - 'A' = 32
tk_lettera:
    cmp al, 'A'
    jb tk_copia
    cmp al, 'Z'
    ja tk_copia
    call cercaParola
    jc tk_copia
    stosb                      ; il token
    cmp al, T_NOTA
    je tk_resto
    jmp tk_giro
tk_copia:
    stosb
    inc si
    jmp tk_giro
tk_stringa:
    movsb                      ; le virgolette
tk_str_giro:
    mov al, [si]
    cmp al, 0
    je tk_fine
    cmp al, 13
    je tk_fine
    movsb
    cmp al, '"'
    jne tk_str_giro
    jmp tk_giro
tk_resto:
    mov al, [si]
    cmp al, 0
    je tk_fine
    cmp al, 13
    je tk_fine
    movsb
    jmp tk_resto
tk_fine:
    mov byte ptr [di], 0
    ret
tokenizza ENDP

; cercaParola: in SI c'e' una parola chiave (maiuscole o minuscole)?
; AL = la prima lettera, gia' maiuscola.
; Si': AL = token, SI dopo la parola, CF = 0. No: AL e SI come prima, CF = 1.
cercaParola PROC
    push bx
    push cx
    push dx
    push di
    mov dl, al
    mov bl, al
    sub bl, 'A'
    xor bh, bh
    mov bl, iniziali[bx]       ; dove cominciano le parole con questa iniziale
    cmp bl, 255
    je cp_no
    mov di, bx
    add di, OFFSET parole
cp_parola:
    cmp [di+1], dl             ; finite le parole con questa iniziale?
    jne cp_no
    mov dh, [di]               ; il token
    inc di
    push si
cp_confronta:
    mov al, [di]
    cmp al, 0
    je cp_si                   ; parola finita: trovata
    mov ah, [si]
    cmp ah, 'a'
    jb cp_maiuscola
    cmp ah, 'z'
    ja cp_maiuscola
    sub ah, 32
cp_maiuscola:
    cmp al, ah
    jne cp_diversa
    inc di
    inc si
    jmp cp_confronta
cp_diversa:
    pop si
    xor al, al                 ; salta al token della parola dopo
    mov cx, 0FFFFh
    repne scasb
    jmp cp_parola
cp_si:
    pop cx                     ; il vecchio SI non serve piu'
    mov al, dh
    pop di
    pop dx
    pop cx
    pop bx
    clc
    ret
cp_no:
    mov al, dl
    pop di
    pop dx
    pop cx
    pop bx
    stc
    ret
cercaParola ENDP

; ===================================================== memoria del programma
; cercaRiga: AX = numero di riga. BX = quella riga (o la prima dopo),
; ZF = 1 se la riga c'e'.
cercaRiga PROC
    mov bx, OFFSET programma
cr_giro:
    cmp bx, fineProg
    jae cr_manca
    cmp [bx+1], ax
    jge cr_fine                ; trovata (ZF = 1) o superata (ZF = 0)
    mov cl, [bx]
    xor ch, ch
    add bx, cx
    jmp cr_giro
cr_manca:
    cmp bx, 0                  ; BX non e' 0: ZF = 0
cr_fine:
    ret
cercaRiga ENDP

; memorizzaRiga: SI = "numero testo" in token. Inserisce la riga al suo posto,
; sostituisce quella con lo stesso numero, o la cancella se il testo e' vuoto.
memorizzaRiga PROC
    call spazi
    call leggiNumero
    cmp ax, 0
    je errNumRiga
    mov numero, ax
    call spazi
    mov di, si                 ; quanto e' lungo il testo?
    xor al, al
    mov cx, 0FFFFh
    repne scasb                ; DI dopo lo 0
    dec di
    sub di, si
    mov dx, di                 ; DX = lunghezza del testo
    mov ax, numero
    call cercaRiga
    jne mr_nuova
    push si                    ; c'era gia': la toglie spostando giu' il resto
    mov cl, [bx]
    xor ch, ch
    mov si, bx
    add si, cx
    mov di, bx
    mov cx, fineProg
    sub cx, si
    rep movsb
    mov fineProg, di
    pop si
mr_nuova:
    cmp dx, 0
    je mr_fine                 ; "10" da solo cancella la riga 10
    mov ax, dx
    add ax, 4                  ; lunghezza, numero (2 byte) e 0 finale
    mov cx, fineProg
    add cx, ax
    mov di, OFFSET programma
    add di, MAXPROG
    cmp cx, di
    ja errPieno
    push si                    ; fa spazio: sposta su il resto, dall'ultimo byte
    mov si, fineProg
    dec si
    mov di, si
    add di, ax
    mov cx, fineProg
    sub cx, bx
    std
    rep movsb
    cld
    add fineProg, ax
    pop si
    mov [bx], al               ; scrive la riga nel buco
    mov cx, numero
    mov [bx+1], cx
    lea di, [bx+3]
    mov cx, dx
    rep movsb
    mov byte ptr [di], 0
mr_fine:
    ret
memorizzaRiga ENDP

; azzera: variabili a 0, pile vuote
azzera PROC
    mov di, OFFSET variabili
    mov cx, 26
    xor ax, ax
    rep stosw
    mov nPer, 0
    mov nCh, 0
    ret
azzera ENDP

; togliPer: chiude il PER aperto sulla variabile BX (e quelli dentro), se c'e'
togliPer PROC
    push ax
    push di
    mov ax, nPer
tp_giro:
    cmp ax, 0
    je tp_fine
    dec ax
    call cornice
    cmp [di], bx
    jne tp_giro
    mov nPer, ax
tp_fine:
    pop di
    pop ax
    ret
togliPer ENDP

; cornice: DI = indirizzo del PER numero AX nella pila (10 byte ciascuno)
cornice PROC
    push ax
    mov di, ax
    shl di, 1                  ; 2 * AX
    shl ax, 1
    shl ax, 1
    shl ax, 1                  ; 8 * AX
    add di, ax
    add di, OFFSET pilaPer
    pop ax
    ret
cornice ENDP

; saltaZero: porta SI dopo il prossimo byte 0 (non cambia CX)
saltaZero PROC
    push cx
    push di
    mov di, si
    xor al, al
    mov cx, 0FFFFh
    repne scasb
    mov si, di
    pop di
    pop cx
    ret
saltaZero ENDP

; ===================================================== scrittura
; scrivi: il carattere in AL (non cambia nessun registro)
scrivi PROC
    push ax
    push dx
    mov ultimo, al
    mov dl, al
    mov ah, 02h
    int 21h
    pop dx
    pop ax
    ret
scrivi ENDP

acapo PROC
    push ax
    mov al, 13
    call scrivi
    mov al, 10
    call scrivi
    pop ax
    ret
acapo ENDP

; acapoSeServe: va a capo solo se la riga e' cominciata
acapoSeServe PROC
    cmp ultimo, 10
    je as_fine
    call acapo
as_fine:
    ret
acapoSeServe ENDP

; messaggio: scrive il messaggio numero AL della tabella "messaggi"
messaggio PROC
    push cx
    push dx
    push di
    mov di, OFFSET messaggi
    mov cl, al
    xor ch, ch
    mov al, '$'
    cmp cx, 0
    je ms_scrivi
ms_salta:
    push cx
    mov cx, 0FFFFh
    repne scasb                ; DI dopo il prossimo $
    pop cx
    loop ms_salta
ms_scrivi:
    mov dx, di
    mov ah, 09h
    int 21h
    mov cx, 0FFFFh
    repne scasb
    mov al, [di-2]             ; l'ultimo carattere scritto, prima del $
    mov ultimo, al
    pop di
    pop dx
    pop cx
    ret
messaggio ENDP

; scriviNumero: AX con il segno, in decimale (non cambia BX, CX, DX)
scriviNumero PROC
    push ax
    push bx
    push cx
    push dx
    cmp ax, 0
    jge sn_positivo
    push ax
    mov al, '-'
    call scrivi
    pop ax
    neg ax
sn_positivo:
    xor cx, cx
    mov bx, 10
sn_dividi:
    xor dx, dx
    div bx                     ; le cifre escono dall'ultima: si mettono in pila
    push dx
    inc cx
    cmp ax, 0
    jne sn_dividi
sn_cifra:
    pop ax
    add al, '0'
    call scrivi
    loop sn_cifra
    pop dx
    pop cx
    pop bx
    pop ax
    ret
scriviNumero ENDP

; scriviStringa: SI sulle virgolette; scrive fino alle virgolette che chiudono
scriviStringa PROC
    inc si
ss_giro:
    mov al, [si]
    cmp al, 0
    je ss_fine
    inc si
    cmp al, '"'
    je ss_fine
    call scrivi
    jmp ss_giro
ss_fine:
    ret
scriviStringa ENDP

; scriviTesto: scrive una riga del programma rimettendo le parole al posto dei token
scriviTesto PROC
tx_giro:
    mov al, [si]
    cmp al, 0
    je tx_fine
    inc si
    cmp al, '"'
    je tx_stringa
    cmp al, 80h
    jb tx_carattere
    call scriviParola
    cmp al, T_NOTA
    jne tx_giro
tx_resto:
    mov al, [si]
    cmp al, 0
    je tx_fine
    inc si
    call scrivi
    jmp tx_resto
tx_carattere:
    call scrivi
    jmp tx_giro
tx_stringa:
    call scrivi
tx_str_giro:
    mov al, [si]
    cmp al, 0
    je tx_fine
    inc si
    call scrivi
    cmp al, '"'
    jne tx_str_giro
    jmp tx_giro
tx_fine:
    ret
scriviTesto ENDP

; scriviParola: AL = token, scrive la parola chiave (non cambia AL)
scriviParola PROC
    push ax
    push bx
    push cx
    push di
    mov bl, al
    mov di, OFFSET parole
pa_cerca:
    cmp [di], bl               ; il token di questa parola
    je pa_trovata
    inc di
    xor al, al                 ; salta la parola
    mov cx, 0FFFFh
    repne scasb
    jmp pa_cerca
pa_trovata:
    inc di
pa_scrivi:
    mov al, [di]
    cmp al, 0
    je pa_fine
    call scrivi
    inc di
    jmp pa_scrivi
pa_fine:
    pop di
    pop cx
    pop bx
    pop ax
    ret
scriviParola ENDP

; leggiRiga: legge una riga in "riga" e la usa per mescolare il seme dei numeri a caso
leggiRiga PROC
    mov dx, OFFSET riga
    mov ah, 0Ah
    int 21h
    mov bx, OFFSET riga
    mov cl, [bx+1]
    xor ch, ch
    add bx, 2
    cmp cx, 0
    je lr_fine
lr_giro:
    mov ax, seme               ; seme = seme * 33 + carattere
    shl ax, 1
    shl ax, 1
    shl ax, 1
    shl ax, 1
    shl ax, 1
    add ax, seme
    mov dl, [bx]
    xor dh, dh
    add ax, dx
    mov seme, ax
    inc bx
    loop lr_giro
lr_fine:
    call acapo                 ; l'eco della riga non va a capo da solo
    ret
leggiRiga ENDP

END inizio
