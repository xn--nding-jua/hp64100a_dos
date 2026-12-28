; HPDISK /B: Abbild einer echten CS/80-Platte (HP 7945) ueber den HP-IB ziehen.
; Der uPD7210 arbeitet hier als System-Controller. An die Platte gehen nur diese Kommandos:
; Identify, Clear (08), Set Release (3B), Request Status (0D), Describe (35), Set Address (10), Set Length (18), Locate and Read (00).
; Ein Schreibkommando kommt in diesem Teil nicht vor.
OWN     equ 21                  ; eigene HP-IB-Adresse des PC
CHUNK   equ 128                 ; Bloecke je Lesekommando (= BUFSZ)
TBYTE   equ 91                  ; Zeitgrenzen in 1/18,2 s: ein Byte (5 s)
TCMD    equ 364                 ; Platte bereit nach Kommando (20 s)
TSPIN   equ 1092                ; Platte bereit nach Clear (60 s, kann noch hochlaufen)

backup: cmp byte [logname],0
        je .nolog
        call openlog
.nolog: say mB1
        movzx eax,byte [addr]
        call dec32
        say mB2
        mov cl,[addr]
        mov al,80h
        shr al,cl
        mov [ppmask],al
        call hinit
        call hreset
        jc .nocic
        ind 4
        test al,80h             ; Controller-in-Charge?
        jnz .cic
.nocic: mov dx,mNoCic
        jmp bdie
.cic:
        ; Identify: UNL, eigene Hoereradresse, UNT, Sekundaeradresse = Geraeteadresse
        mov cx,cs
        mov es,cx
        mov di,idbuf
        mov word [rmax],2
        mov al,3Fh
        call hbyte
        jc .noid
        mov al,20h+OWN
        call hbyte
        jc .noid
        mov al,5Fh
        call hbyte
        jc .noid
        mov al,[addr]
        or al,60h
        mov [lsec],al
        call hbyte
        jc .noid
        call hrecd
        mov word [lptr],idbuf
        mov al,'S'
        call hlog
        cmp word [lcnt],2
        jne .noid
        cmp byte [idbuf],2      ; 02xx = CS/80
        mov dx,mNotCs
        jne bdie
        jmp .id
.noid:  mov dx,mNoDrv
        jmp bdie
.id:    call hclear
        mov dx,mNoClr
        jc bdie
        ; Describe
        mov word [cmdbuf],3520h
        mov cx,2
        mov di,dbuf
        mov word [rmax],37
        call hexec
        mov dx,mNoDesc
        jc bdie
        cmp word [lcnt],37
        jne bdie
        call hqstat
        mov dx,mNoDesc
        jc bdie
        or al,al
        jnz bdie
        cmp word [dbuf+9],0001h ; 256 Byte je Block (hoeherwertiges Byte zuerst)
        jne bdie
        cmp word [dbuf+30],0
        jne bdie
        mov eax,[dbuf+32]
        call bswp
        inc eax
        jz bdie
        cmp eax,800000h         ; ueber 2 GB kann DOS nicht
        jae bdie
        mov [blocks],eax
        say mB3
        mov ax,[dbuf+6]         ; Modell als BCD: 07 94 50
        xchg al,ah
        mov dl,[dbuf+8]
        shl ax,4
        shr dl,4
        or al,dl
        call hex4
        say mB4
        mov eax,[blocks]
        call dec32
        say mB5
        call space
        mov dx,mNoSpc
        jc bdie
        mov ah,5Bh              ; neu anlegen, nie etwas ueberschreiben
        xor cx,cx
        mov dx,image
        int 21h
        jnc .cr
        cmp ax,50h
        mov dx,mExists
        je bdie
        mov dx,mNoCre
        jmp bdie
.cr:    mov [fh],ax

bloop:  call bshow
        call esc_
        jc babort
        mov eax,[blocks]
        sub eax,[lba]
        jz bdone
        cmp eax,CHUNK
        jbe .n
        mov eax,CHUNK
.n:     mov [nblk],ax
        call readn
        jc .slow
        call wrbuf
        jc bwerr
        movzx eax,word [nblk]
        add [lba],eax
        jmp bloop
        ; Fehler im Stueck: Block fuer Block, je 4 Versuche
.slow:  mov ax,[nblk]
        mov [nleft],ax
        mov word [nblk],1
.one:   mov byte [tries],4
.try:   cmp byte [abort],0
        jne babort
        cmp byte [dead],0
        jne bdead
        call readn
        jnc .w
        dec byte [tries]
        jnz .try
        cmp byte [abort],0
        jne babort
        cmp byte [dead],0
        jne bdead
        test byte [hstat+6],10h ; "nicht bereit" ist kein defekter Block
        jnz bdead
        inc dword [badcnt]
        call fill
        say mBad1
        mov eax,[lba]
        call dec32
        say mBad2
        mov al,'X'
        call hlog
.w:     call wrbuf
        jc bwerr
        inc dword [lba]
        dec word [nleft]
        jz bloop
        call bshow
        jmp .one

bdone:  mov bx,[fh]
        mov word [fh],0
        mov ah,3Eh
        int 21h
        jc bwerr
        say mDone1
        mov eax,[blocks]
        shl eax,8
        call dec32
        say mDone2
        cmp dword [reccnt],0
        je .nr
        mov eax,[reccnt]
        call dec32
        say mRec
.nr:    mov al,0
        cmp dword [badcnt],0
        je .q
        mov eax,[badcnt]
        call dec32
        say mBadN
        mov al,2
.q:     jmp bquit

bwerr:  mov dx,mWrErr
        jmp bpart
babort: mov dx,mAbort
        jmp bpart
bdead:  mov dx,mDead
bpart:  mov ah,9
        int 21h
        say mPart1
        mov eax,[lba]
        call dec32
        mov dx,mPart2
bdie:   mov ah,9
        int 21h
        mov al,1
; al = Rueckgabewert
bquit:  mov [cs:excode],al
        outd 5,2                ; Chip zuruecksetzen, Bus freigeben
        call flushlog
        mov bx,[fh]
        or bx,bx
        jz .l
        mov ah,3Eh
        int 21h
.l:     mov bx,[lh]
        or bx,bx
        jz .q
        mov ah,3Eh
        int 21h
.q:     mov al,[excode]
        mov ah,4Ch
        int 21h

bshow:  say mP1
        mov eax,[lba]
        call dec32
        say mP2
        mov eax,[blocks]
        call dec32
        say mP3
        ret

; genug Platz auf dem Ziellaufwerk? CF = nein
space:  xor dl,dl
        cmp byte [image+1],':'
        jne .d
        mov dl,[image]
        and dl,1Fh
.d:     mov ah,36h
        int 21h
        cmp ax,0FFFFh
        je .ok                  ; unbekannt: Fehler kommt dann beim Anlegen
        movzx eax,ax
        movzx ecx,cx
        movzx ebx,bx
        mul ecx
        mul ebx
        shrd eax,edx,8
        shr edx,8
        jnz .ok
        cmp eax,[blocks]
        ret                     ; CF = zu klein
.ok:    clc
        ret

; [nblk] Bloecke aus dem Puffer ins Abbild. CF = Fehler
wrbuf:  mov cx,[nblk]
        shl cx,8
        mov bx,[fh]
        push cx
        push ds
        mov ds,[bufseg]
        xor dx,dx
        mov ah,40h
        int 21h
        pop ds
        pop cx
        jc .r
        cmp ax,cx               ; weniger geschrieben = Platte voll
.r:     ret

; unlesbarer Block: gelieferte Bytes behalten, Rest 0
fill:   mov es,[bufseg]
        mov di,[rcnt]
        mov cx,256
        sub cx,di
        jbe .r
        xor al,al
        rep stosb
.r:     mov ax,cs
        mov es,ax
        ret

; ---------------------------------------------------------------- CS/80 als Host
; [nblk] Bloecke ab [lba] in den Puffer. CF = Fehler; [dead] = Platte antwortet nicht mehr, [rcnt] = gelieferte Bytes
readn:  mov word [rcnt],0
        mov di,cmdbuf
        mov ax,4020h            ; Unit 0, Volume 0
        stosw
        mov al,10h              ; Blockadresse, 6 Byte
        stosb
        xor ax,ax
        stosw
        mov eax,[lba]
        call bswp
        stosd
        mov al,18h              ; Laenge in Byte
        stosb
        movzx eax,word [nblk]
        shl eax,8
        mov [rmax],ax
        call bswp
        stosd
        mov al,0                ; Locate and Read
        stosb
        push di
        mov di,hstat
        xor ax,ax
        mov cx,10
        rep stosw
        pop cx
        sub cx,cmdbuf
        xor di,di
        mov es,[bufseg]
        call hexec
        mov ax,cs
        mov es,ax
        mov ax,[lcnt]
        jc .tr
        mov [rcnt],ax
        call hqstat
        jc .tr
        or al,al
        jnz .st
        call .full
        jne .bad
        ret                     ; CF = 0
.st:    call hstatus
        jc .tr
        mov eax,[hstat+2]       ; Reject, Fault
        or ax,ax
        jnz .rej
        shr eax,16
        or ax,[hstat+6]         ; Access
        jnz .err
        call .full              ; nur Hinweise (z. B. "mit Wiederholung gelesen"): Daten sind gueltig
        jne .bad
        inc dword [reccnt]
        clc
        ret
.full:  mov ax,[nblk]           ; Z = alle Daten da
        shl ax,8
        cmp ax,[rcnt]
        ret
.rej:   mov byte [dead],1       ; Kommando abgelehnt: Weiterlesen ist sinnlos
.bad:   stc
        ret
.err:   cmp word [hstat+4],0    ; Fault, z. B. interne Wartung: kurz warten
        je .bad
        mov ax,36
        call wait_
        test byte [hstat+5],2   ; Netzausfall: Platte neu aufsetzen
        jz .bad
.tr:    cmp byte [abort],0      ; Uebertragung gestoert: Bus und Platte zuruecksetzen
        jne .bad
        call hclear
        jnc .bad
        mov byte [dead],1
        stc
        ret

; Kommando cmdbuf (cx Byte) senden, dann [rmax] Byte nach es:di holen, danach auf "bereit" warten
hexec:  mov ax,[rmax]
        mov [rmax2],ax
        push di
        push es
        call hcommand
        pop es
        pop di
        mov word [lcnt],0
        jc .r
        mov bl,0Eh
        call hrecv
        pushf
        mov al,'R'
        cmp word [rmax2],256
        jae .l
        mov [lptr],di
        mov ax,[lcnt]
        sub [lptr],ax
        mov al,'S'
.l:     call hlog
        popf
        jc .r
        mov ax,TCMD
        call hppoll
.r:     ret
; Kommando cmdbuf (cx Byte) an Sekundaeradresse 5 und auf "bereit" warten
hcommand:
        mov bl,5
hmsg:   mov si,cmdbuf
        mov [lptr],si
        call hsend
        pushf
        mov al,'L'
        call hlog
        popf
        jc .r
        mov ax,TCMD
        cmp bl,12h
        jne .w
        mov ax,TSPIN
.w:     call hppoll
.r:     ret
; QSTAT -> al
hqstat: mov ax,cs
        mov es,ax
        mov di,qbyte
        mov word [rmax],1
        mov bl,10h
        call hrecv
        jc .r
        mov al,'Q'
        push word [lcnt]
        movzx cx,byte [qbyte]
        mov [lcnt],cx
        call hlog
        pop word [lcnt]
        mov al,[qbyte]
        clc
        ret
.r:     mov al,'Q'
        call hlog
        stc
        ret
; Request Status -> hstat (loescht den Fehler in der Platte)
hstatus:
        mov word [cmdbuf],0D20h
        mov cx,2
        mov ax,cs
        mov es,ax
        mov di,hstat
        mov word [rmax],20
        call hexec
        jc .r
        cmp word [lcnt],20
        jne .r1
        call hqstat
        ret
.r1:    stc
.r:     ret
; Bus und Platte in Grundstellung. CF = Platte antwortet nicht
hclear: call hreset
        jc .r
        mov word [cmdbuf],0820h ; Unit 0, Channel Independent Clear
        mov cx,2
        mov bl,12h
        call hmsg
        jc .r
        mov byte [tries2],4
.q:     call hqstat
        jc .r
        or al,al
        jz .ok
        call hstatus            ; Einschaltstatus oder alten Fehler abholen
        jc .r
        dec byte [tries2]
        jnz .q
        stc
.r:     ret
.ok:    mov dword [cmdbuf],0C03B342Fh   ; Unit 15: Wartungspausen selbst einteilen (wie der CS/80-Treiber von NetBSD)
        mov cx,4
        call hcommand
        jc .r
        call hqstat
        jc .r
        or al,al
        jz .r
        call hstatus            ; kennt die Platte nicht: egal
        ret

; ---------------------------------------------------------------- uPD7210 als Controller
hinit:  outd 5,2                ; Reset
        ind 5
        ind 0
        ind 1
        ind 2
        outd 1,0
        outd 2,0
        outd 3,0
        outd 4,31h              ; Adressmodus 1
        outd 6,OWN
        outd 6,0E0h             ; keine Nebenadresse
        outd 7,0
        outd 5,28h              ; Zaehler fuer 8 MHz
        outd 5,80h              ; normaler Handshake
        outd 5,0A0h
        outd 5,0C0h
        outd 5,70h              ; selbst nicht auf Parallel Poll antworten
        outd 5,0                ; Reset aufheben (pon)
        ret
; Interface Clear: danach ist der Chip Controller mit ATN aktiv
hreset: outd 5,1Eh
        mov ax,3
        call wait_
        ind 2
        outd 5,16h
        ind 2
        ind 4
        mov [ladsr],al
        test al,NATN
        jnz .n
        clc                     ; Schreibbereitschaft (CO) kann schon waehrend IFC gemeldet und gelesen sein
        ret
.n:     mov byte [rend],'H'
        stc
        ret
; Kommandobyte al bei ATN senden und Abnahme abwarten
hbyte:  mov dx,[port]
        out dx,al
; auf CO warten
hco:    push cx
        call tstart
.l:     mov cx,200
.s:     ind 2
        test al,8
        jnz .ok
        loop .s
        call texp
        jnc .l
.ok:    pop cx                  ; CF: aus test bzw. texp
        ret
; auf DO warten; Fehler N = niemand hoert zu
hdo:    push cx
        call tstart
.l:     mov cx,200
.s:     ind 1
        test al,ERR_
        jnz .n
        test al,DO_
        jnz .ok
        loop .s
        call texp
        jnc .l
        pop cx
        ret
.n:     mov byte [rend],'N'
        stc
.ok:    pop cx
        ret
; warten, bis ATN aktiv ist
hatn:   push cx
        mov cx,1000
.l:     ind 4
        test al,NATN
        jz .r
        loop .l
        stc
.r:     pop cx
        ret
htca:   outd 5,11h              ; Take Control
        call hatn
        jc .r
        call hco
.r:     ret
; Nachricht: si Daten, cx Anzahl, bl Sekundaeradresse, EOI am Ende. bl bleibt erhalten, [lcnt] = Anzahl
hsend:  mov [lsec],bl
        mov [lcnt],cx
        mov byte [rend],'E'
        mov al,3Fh              ; UNL
        call hbyte
        jc .r
        mov al,40h+OWN          ; PC spricht
        call hbyte
        jc .r
        mov al,[addr]
        or al,20h
        call hbyte
        jc .r
        mov al,bl
        or al,60h
        call hbyte
        jc .r
        ind 4
        mov [ladsr],al
        ind 1                   ; Altes verwerfen
        outd 5,10h              ; ATN weg
.n:     call hdo
        jc .e
        cmp cx,1
        jne .b
        outd 5,6                ; EOI mit dem letzten Byte
.b:     lodsb
        mov dx,[port]
        out dx,al
        loop .n
        call hdo                ; letztes Byte abgenommen?
        jc .e
        call htca
        jc .r
        mov al,3Fh
        call hbyte
.r:     ret
.e:     call htca
        stc
        ret
; Empfang: es:di Puffer, [rmax] Platz, bl Sekundaeradresse -> [lcnt], di hinter den Daten
hrecv:  mov [lsec],bl
        mov word [lcnt],0
        mov al,3Fh
        call hbyte
        jc hsend.r
        mov al,20h+OWN          ; PC hoert
        call hbyte
        jc hsend.r
        mov al,[addr]
        or al,40h
        call hbyte
        jc hsend.r
        mov al,bl
        or al,60h
        call hbyte
        jc hsend.r
hrecd:  mov word [lcnt],0
        ind 0
        outd 5,13h              ; Listen (laut NEC vor gts, damit tcs moeglich ist)
        ind 4
        mov [ladsr],al
        ind 1
        outd 5,10h              ; ATN weg, Platte sendet
        xor si,si               ; Anzahl
.n:     xor bp,bp
.p:     mov cx,200
.s:     ind 1
        test al,DI_
        jnz .d
        loop .s
        or bp,bp                ; Uhr nur beim Warten lesen, das haelt die Schleife schnell
        jnz .c
        inc bp
        call tstart
.c:     call texp
        jnc .p
        mov [lcnt],si
        push word [rend]
        call htca
        pop word [rend]
        stc
        ret
.d:     inc si
        mov byte [rend],'E'
        test al,END_
        jnz .last
        cmp si,[rmax]
        jae .full
        ind 0
        stosb
        jmp .n
.full:  mov byte [rend],'V'
        ; Take Control synchron, solange das letzte Byte noch im Chip liegt: so kann ATN keinen Handshake zerschneiden
.last:  mov [lcnt],si
        outd 5,12h
        call hatn
        jnc .r
        outd 5,11h
        call hatn
.r:     ind 0
        stosb
        call hco
        jc .x
        mov al,5Fh              ; UNT
        call hbyte
.x:     ret
; Parallel Poll, bis die Platte bereit ist. ax = Zeitgrenze
hppoll: mov [pptmo],ax
        call ticks
        mov [pp0],ax
.l:     ind 2
        outd 5,1Dh
        call hco
        jc .r
        ind 5
        test al,[ppmask]
        jnz .r                  ; CF = 0
        call esc_
        jc .r
        call ticks
        sub ax,[pp0]
        cmp ax,[pptmo]
        jb .l
        mov byte [rend],'P'
        mov word [lcnt],0
        mov al,'X'
        call hlog
        stc
.r:     ret

; ---------------------------------------------------------------- Zeit und Taste
tstart: push ax
        call ticks
        mov [t0],ax
        pop ax
        ret
; CF = 5 s vorbei (T) oder ESC (K)
texp:   call esc_
        jc .r
        push ax
        call ticks
        sub ax,[t0]
        cmp ax,TBYTE
        pop ax
        cmc
        jnc .r
        mov byte [rend],'T'
.r:     ret
; CF = ESC gedrueckt (merkt sich [abort])
esc_:   push ax
        mov ah,1
        int 16h
        jz .n
        mov ah,0
        int 16h
        cmp al,27
        jne .n
        mov byte [abort],1
.n:     pop ax
        cmp byte [abort],1
        cmc
        jnc .r
        mov byte [rend],'K'
.r:     ret
; ax Ticks warten
wait_:  push bx
        mov bx,ax
        call tstart
.l:     call ticks
        sub ax,[t0]
        cmp ax,bx
        jbe .l
        pop bx
        ret
hlog:   mov [lkind],al
        call logline
        ret
