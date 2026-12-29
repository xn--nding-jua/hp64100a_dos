; HPDISK.COM - emuliert eine HP 7945 (CS/80) an einer ISA-GPIB-Karte mit NEC uPD7210 (CEC488)
; Reines DOS, ab 386. Bauen: nasm -f bin -o HPDISK.COM hpdisk.asm
; Aufruf: HPDISK abbild [/P:2B8] [/A:0] [/R] [/Q] [/L:protokoll]
;         HPDISK neuesabbild /B [/P:2B8] [/A:0] [/L:protokoll]    echte Platte sichern, siehe backup.inc
        cpu 386
        org 100h
BUFSZ   equ 8000h               ; Datenpuffer (Segment cs+1000h)
LOGMAX  equ 0FE00h              ; Protokollpuffer (Segment cs+2000h)
; Register relativ zur Basis: lesen / schreiben
; 0 DIR/CDOR  1 ISR1/IMR1  2 ISR2/IMR2  3 SPSR/SPMR  4 ADSR/ADMR  5 CPTR/AUXMR  6 ADR0/ADR  7 ADR1/EOSR
DI_     equ 01h                 ; ISR1
DO_     equ 02h
ERR_    equ 04h
DEC_    equ 08h
END_    equ 10h
APT_    equ 40h
MJMN    equ 01h                 ; ADSR
TA_     equ 02h
LA_     equ 04h
TPAS    equ 08h
LPAS    equ 10h
NATN    equ 40h
GONE    equ 16                  ; so oft muss "nicht adressiert" gelesen werden

%macro  ind 1                   ; al = Register %1
        mov dx,[port]
%if %1
        add dx,%1
%endif
        in al,dx
%endmacro
%macro  outd 2                  ; Register %1 = %2
        mov dx,[port]
%if %1
        add dx,%1
%endif
        mov al,%2
        out dx,al
%endmacro
%macro  say 1
        mov dx,%1
        mov ah,9
        int 21h
%endmacro

start:  cld
        mov sp,0FFFEh
        mov di,bssbeg           ; DOS loescht .bss nicht: dort stehen sonst Dateinamen vom letzten Lauf
        mov cx,bssend-bssbeg    ; (args haelt das Abbild dann fuer doppelt angegeben und zeigt die Hilfe)
        xor al,al
        rep stosb
        mov ax,cs
        add ax,3000h
        cmp ax,[2]              ; genug Speicher?
        mov dx,mMem
        ja die
        mov ax,cs
        add ax,1000h
        mov [bufseg],ax
        add ax,1000h
        mov [logseg],ax
        say mHello
        call args
        cmp byte [image],0
        mov dx,mUsage
        je die
        ; Karte pruefen (Adressregister sind rueckl. lesbar)
        outd 5,2
        outd 6,55h
        outd 6,0AAh
        ind 6
        and al,7Fh
        cmp al,55h
        jne .nocard
        ind 7
        and al,7Fh
        cmp al,2Ah
        je .card
.nocard: say mNoCard
        mov ax,[port]
        call hex4
        mov dx,mCrLf
        jmp die
.card:  cmp byte [bak],0
        jne backup
        mov ax,3D02h
        cmp byte [ro],0
        je .o
        mov al,0
.o:     mov dx,image
        int 21h
        mov dx,mNoImg
        jc die
        mov [fh],ax
        mov bx,ax
        mov ax,4202h
        xor cx,cx
        xor dx,dx
        int 21h
        shl edx,16
        mov dx,ax
        shr edx,8
        mov [blocks],edx
        mov eax,edx
        mov dx,mSmall
        or eax,eax
        jz die
        dec eax
        call bswp
        mov [dDesc+32],eax      ; hoechste Blockadresse (6 Byte ab 30)
        cmp byte [logname],0
        je .nolog
        call openlog
.nolog: call chipinit
        call pon
        say mReady1
        mov eax,[blocks]
        call dec32
        say mReady2
        mov ax,[port]
        call hex4
        say mReady3
        movzx eax,byte [addr]
        call dec32
        say mReady4
        cmp byte [ro],0
        je .rw
        say mRo
.rw:    call ticks
        mov [last],ax

; ---------------------------------------------------------------- Hauptschleife
idle:   call getisr
        test al,APT_
        jnz apt
        test al,DEC_
        jnz devclr
        inc word [idlec]
        test word [idlec],3FFh
        jnz idle
        call housekeep
        jmp idle

devclr: mov byte [isr],0
        call reset_state
        mov byte [lkind],'C'
        mov byte [lsec],0
        mov word [lcnt],0
        call logline
        call pon
        jmp idle

housekeep:
        mov ah,1
        int 16h
        jz .nokey
        mov ah,0
        int 16h
        cmp al,27
        je quit
.nokey: call ticks
        sub ax,[last]
        cmp ax,3
        jb .r
        cmp byte [shown],0
        jne .n1
        mov byte [shown],1
        call show
.n1:    call ticks
        sub ax,[last]
        cmp ax,18
        jb .r
        cmp byte [dirty],0
        je .n2
        mov byte [dirty],0
        mov ah,68h              ; geschriebene Daten wirklich auf die Platte bringen
        mov bx,[fh]
        int 21h
.n2:    call flushlog
.r:     ret

quit:   call poff
        outd 5,2                ; Chip zuruecksetzen, Bus freigeben
        call show
        call flushlog
        mov bx,[fh]
        mov ah,3Eh
        int 21h
        mov bx,[lh]
        or bx,bx
        jz .q
        mov ah,3Eh
        int 21h
.q:     mov dx,mBye
        mov ah,9
        int 21h
        mov ax,4C00h
        int 21h
die:    mov ah,9
        int 21h
        mov ax,4C01h
        int 21h

openlog:
        mov ah,3Ch
        xor cx,cx
        mov dx,logname
        int 21h
        mov dx,mNoLog
        jc die
        mov [lh],ax
        ret

; ---------------------------------------------------------------- Chip
chipinit:
        outd 5,2                ; Reset
        ind 5
        ind 0
        ind 1
        ind 2
        outd 1,0                ; keine Interrupts, nur Abfrage
        outd 2,0
        outd 3,0
        outd 4,33h              ; Adressmodus 3: Sekundaeradressen meldet APT
        mov al,[addr]
        mov dx,[port]
        add dx,6
        out dx,al               ; Hauptadresse
        outd 6,0BFh             ; Nebenadresse: Talker 31 (= UNT, fuer HP "Identify")
        outd 7,0
        outd 5,28h              ; Zaehler fuer 8 MHz
        outd 5,80h              ; normaler Handshake
        outd 5,0A0h
        outd 5,0C0h
        outd 5,70h              ; Parallel Poll nicht vom Rechner konfiguriert
        outd 5,0                ; Reset aufheben (pon)
        outd 5,14h
        mov byte [isr],0
        ret
getisr: ind 1                   ; Lesen loescht die Bits im Chip, darum sammeln
        or al,[isr]
        mov [isr],al
        ret
pon:    outd 5,9                ; Parallel Poll: bereit
        mov ah,7
        sub ah,[addr]
        or ah,68h
        outd 5,ah
        ret
poff:   outd 5,1
        ret
key:    push es                 ; NZ = Taste gedrueckt (Notausstieg aus Warteschleifen)
        push 40h
        pop es
        mov ax,[es:1Ah]
        cmp ax,[es:1Ch]
        pop es
        ret
ticks:  push es
        push 40h
        pop es
        mov ax,[es:6Ch]
        pop es
        ret

; ---------------------------------------------------------------- Sekundaeradresse eingetroffen
apt:    call ticks
        mov [last],ax
        mov byte [shown],0
        ind 4
        mov bl,al
        mov [ladsr],al
        ind 5
        and al,1Fh
        mov [lsec],al
        mov byte [isr],0        ; Bus steht still, alles Alte ist erledigt
        test bl,MJMN
        jz .major
        test bl,TPAS
        jz .rej
        cmp al,[addr]
        jne .rej
        mov si,dIdent
        mov cx,2
        mov ax,cs
        call sendall
        mov byte [lkind],'I'
        call logline
        jmp idle
.rej:   outd 5,7                ; nicht fuer uns
        jmp idle
.major: test bl,LPAS
        jz .t
        test bl,TPAS
        jz listen
        cmp al,5
        je listen
        cmp al,12h
        je listen
.t:     test bl,TPAS
        jnz talk
        jmp .rej

; ---------------------------------------------------------------- Empfang
listen: call poff
        mov al,[lsec]
        cmp al,0Eh
        jne .cmd
        cmp byte [exec],'w'
        je dowrite
.cmd:   mov word [rmax],256
        mov ax,cs
        mov es,ax
        mov di,cmdbuf
        call recv
        mov byte [lkind],'L'
        call logline
        cmp byte [rend],'C'     ; Geraet geloescht
        je idle
        mov al,[lsec]
        cmp al,5
        je .c5
        cmp al,12h
        je .clr
        cmp al,10h
        je idle
        cmp al,0
        je .done                ; ROM: leere Adressierung
        mov al,10               ; Meldungsfolge
        call fail
        jmp .done
.clr:   call reset_state
        jmp .done
.c5:    call command
.done:  call pon
        jmp idle

; recv: es:di Puffer, [rmax] Platz -> [lcnt] Anzahl, [rend] Grund:
; E = EOI, V = Puffer voll, U = abgemeldet, A = naechste Sekundaeradresse, D = Byte nachgelesen, C = Clear, K = Taste
recv:   mov word [lcnt],0
        ind 0                   ; altes Datenbyte verwerfen
        mov byte [isr],0
        outd 5,0Fh              ; Sekundaeradresse annehmen
recvgo: mov si,GONE
.l:     ind 1
        or al,[isr]
        test al,DI_
        jz .nd
        mov ah,al
        and al,~(DI_|END_) & 0FFh
        mov [isr],al
        ind 0
        stosb
        inc word [lcnt]
        test ah,END_
        mov byte [rend],'E'
        jnz .r
        mov si,GONE
        mov cx,[lcnt]
        cmp cx,[rmax]
        jb .l
        mov byte [rend],'V'
        ret
.nd:    mov [isr],al
        mov byte [rend],'C'
        test al,DEC_
        jnz .r
        mov byte [rend],'A'
        test al,APT_
        jnz .last
        ind 4
        mov [ladsr2],al
        test al,LA_
        jnz .la
        mov byte [rend],'U'
        dec si
        jnz .l
        jmp .last
.la:    mov si,GONE
        mov byte [rend],'K'
        call key
        jz .l
.r:     ret
.last:  cmp word [lcnt],0       ; Host hat sich schon verabschiedet, nichts gemeldet:
        jne .r
        ind 0                   ; das Byte kann trotzdem im Datenregister stehen
        or al,al
        jz .r
        stosb
        mov byte [rend],'D'
        inc word [lcnt]
        ret

; Schreibdaten
dowrite:
        mov byte [exec],0
        call seek
        mov dword [total],0
        mov byte [wrerr],0
        mov word [rmax],BUFSZ
        mov es,[bufseg]
        xor di,di
        call recv
.next:  movzx eax,word [lcnt]
        add [total],eax
        mov ecx,[total]
        cmp ecx,[len]
        ja .skip                ; mehr als angekuendigt: nicht schreiben
        mov cx,ax
        or cx,cx
        jz .skip
        push ds
        mov bx,[fh]
        mov ds,[bufseg]
        xor dx,dx
        mov ah,40h
        int 21h
        pop ds
        mov byte [dirty],1
        jc .werr
        cmp ax,[lcnt]
        je .skip
.werr:  mov byte [wrerr],1
.skip:  cmp byte [rend],'V'
        jne .end
        mov word [lcnt],0
        xor di,di
        mov es,[bufseg]
        call recvgo
        jmp .next
.end:   mov byte [lkind],'W'
        mov eax,[total]
        mov [lcnt],ax
        call logline
        cmp byte [rend],'C'
        je idle
        mov eax,[total]
        cmp eax,[len]
        mov al,12               ; Laenge stimmt nicht
        jne .f
        cmp byte [wrerr],0
        mov al,35               ; nicht bereit
        jne .f
        mov eax,[total]
        add eax,255
        shr eax,8
        add [wrblk],eax
        add [lba],eax
        jmp .ok
.f:     call fail
.ok:    mov ax,cs
        mov es,ax
        call pon
        jmp idle

; ---------------------------------------------------------------- Senden
talk:   call poff
        mov al,[lsec]
        cmp al,10h
        je .q
        cmp al,0Eh
        jne .bad
        mov al,[exec]
        mov byte [exec],0
        cmp al,'r'
        je .read
        cmp al,'s'
        je .stat
        cmp al,'d'
        je .desc
.bad:   cmp byte [qstat],1      ; nach einem Fehler holt der Host trotzdem 1 Byte ab
        je .one
        mov al,10
        call fail
.one:   mov byte [byte1],1
        mov si,byte1
        mov cx,1
        jmp .small
.q:     mov al,[qstat]
        mov [byte1],al
        mov si,byte1
        mov cx,1
        mov ax,cs
        call sendall
        mov byte [lkind],'Q'
        movzx ax,byte [qstat]
        mov [lcnt],ax
        call logline
        jmp idle                ; danach keine Bereitmeldung
.stat:  mov byte [qstat],0
        mov si,status
        mov cx,20
        jmp .small
.desc:  mov si,dDesc
        mov cx,37
.small: mov ax,cs
        call sendall
        mov byte [lkind],'T'
        call logline
        cmp byte [lsec],0Eh
        jne .pp
        cmp si,status+20
        jne .pp
        call okstat
.pp:    call pon
        jmp idle
.read:  mov byte [first],1
        mov dword [total],0
.rl:    mov cx,[chunk]
        mov eax,[total]
        movzx ebx,cx
        add eax,ebx
        cmp eax,[len]
        setae [islast]
        mov [total],eax
        xor si,si
        mov ax,[bufseg]
        cmp byte [first],0
        je .cont
        call sendstart
        jmp .s1
.cont:  call sendmore
.s1:    mov byte [first],0
        cmp byte [rend],'E'
        jne .rend
        cmp byte [islast],0
        jne .rend
        call loadchunk
        jnc .rl
        mov al,41               ; Lesefehler mitten in den Daten: mit EOI abbrechen
        call fail
        mov byte [islast],1
        mov si,byte1
        mov cx,1
        mov ax,cs
        call sendmore
.rend:  mov eax,[total]
        mov [lcnt],ax
        add eax,255
        shr eax,8
        add [rdblk],eax
        add [lba],eax
        mov byte [lkind],'R'
        call logline
        call pon
        jmp idle

; ax:si Daten, cx Anzahl -> [rend]: E = alles gesendet, A = naechste Sekundaeradresse, U = abgemeldet, N = kein Empfaenger, C, K
; [lcnt] = gesendete Bytes
sendall: mov byte [islast],1
sendstart:
        push ax
        ind 1
        mov byte [isr],0
        outd 5,0Fh
        pop ax
        mov word [lcnt],0
sendmore:
        mov es,ax
        mov bx,cx               ; Rest
        call waitdo
        jc .x
.b:     cmp bx,1
        jne .nl
        cmp byte [islast],0
        je .nl
        outd 5,6                ; EOI mit dem letzten Byte
.nl:    and byte [isr],~DO_ & 0FFh
        mov al,[es:si]
        inc si
        mov dx,[port]
        out dx,al
        inc word [lcnt]
        dec bx
        jz .fin
        call waitdo
        jnc .b
.x:     ret
.fin:   cmp byte [islast],0
        je .ok
        call waitdo             ; letztes Byte abgenommen?
        jc .x
.ok:    mov byte [rend],'E'
        ret
waitdo: mov cx,GONE
        mov bp,4000
.l:     ind 1
        or al,[isr]
        mov [isr],al
        test al,DO_
        jnz .y
        mov byte [rend],'C'
        test al,DEC_
        jnz .n
        mov byte [rend],'A'
        test al,APT_
        jnz .n
        mov byte [rend],'N'
        test al,ERR_
        jnz .n
        ind 4
        mov [ladsr2],al
        test al,TA_
        jnz .ta
        mov byte [rend],'U'
        loop .l
.n:     stc
        ret
.ta:    or bx,bx                ; letztes Byte schon uebergeben und Host haelt ATN dauerhaft (Parallel Poll):
        jnz .k                  ; dann ist es abgenommen, auch wenn der Chip kein DO mehr meldet
        test al,NATN
        mov ax,4000             ; einige ms; kurze ATN-Impulse des ROMs zaehlen nicht
        jz .atn
        mov bp,ax
.atn:   dec bp
        jz .y
.k:     mov byte [rend],'K'
        call key
        jnz .n
        mov cx,GONE
        jmp .l
.y:     clc
        ret

; ---------------------------------------------------------------- CS/80
reset_state:
        mov dword [lba],0
        mov dword [len],0FFFFFFFFh
        mov byte [exec],0
        mov byte [qstat],0
okstat: pusha
        mov ax,cs
        mov es,ax
        mov di,status
        xor ax,ax
        mov cx,10
        rep stosw
        mov byte [status+1],0FFh
        popa
        ret
fail:   pusha                   ; al = Fehlerbit aus dem CS/80-Statusfeld (0..63)
        call okstat
        movzx bx,al
        mov cl,bl
        and cl,7
        shr bx,3
        mov al,80h
        shr al,cl
        or [status+2+bx],al
        mov eax,[lba]
        call bswp
        mov [status+12],eax
        mov byte [qstat],1
        mov byte [exec],0
        popa
        ret
bswp:   xchg al,ah              ; eax Bytefolge drehen (386-tauglich)
        rol eax,16
        xchg al,ah
        ret
seek:   mov eax,[lba]
        shl eax,8
        mov dx,ax
        shr eax,16
        mov cx,ax
        mov bx,[fh]
        mov ax,4200h
        int 21h
        ret
; naechstes Stueck von [len]-[total] in den Puffer; CF = Fehler
loadchunk:
        mov eax,[len]
        sub eax,[total]
        cmp eax,BUFSZ
        jbe .a
        mov eax,BUFSZ
.a:     mov cx,ax
        mov [chunk],ax
        push ds
        mov bx,[fh]
        mov ds,[bufseg]
        xor dx,dx
        mov ah,3Fh
        int 21h
        pop ds
        jc .e
        cmp ax,[chunk]
        jne .e
        clc
        ret
.e:     stc
        ret

command:
        cmp byte [qstat],1
        jne .q
        mov byte [qstat],0
.q:     mov byte [exec],0
        mov si,cmdbuf
        mov cx,[lcnt]
.n:     jcxz .done
        lodsb
        dec cx
        mov ah,al
        and ah,0F0h
        cmp ah,20h              ; Unit (0 = Platte, 15 = Steuerung)
        je .n
        cmp al,40h
        je .n
        cmp al,34h              ; NOP
        je .n
        cmp al,4
        je .n
        mov bx,optab
.o:     cmp byte [bx],0FFh
        je .illeg
        cmp [bx],al
        je .hit
        add bx,4
        jmp .o
.hit:   movzx dx,byte [bx+1]    ; Zahl der Parameterbytes
        cmp cx,dx
        jb .short
        sub cx,dx
        push si
        add si,dx
        pop di                  ; di -> Parameter
        push si
        push cx
        call [bx+2]
        pop cx
        pop si
        jnc .n
        ret
.short: mov al,9                ; unzulaessiger Parameter
        jmp fail
.illeg: mov al,5
        jmp fail
.done:  cmp byte [exec],'r'
        je .pre
        cmp byte [exec],'w'
        jne .ret
        cmp byte [ro],0
        mov al,36               ; Schreibschutz
        jne fail
        jmp range
.pre:   call range
        jc .ret
        call seek
        mov dword [total],0
        call loadchunk
        mov al,41
        jc fail
.ret:   ret
; [len] pruefen; FFFFFFFF = bis zum Ende. CF bei Fehler
range:  cmp dword [len],0
        je .none
        mov eax,[blocks]
        sub eax,[lba]
        cmp dword [len],0FFFFFFFFh
        jne .l
        shl eax,8
        mov [len],eax
.ok:    clc
        ret
.l:     mov edx,[len]
        dec edx
        shr edx,8
        cmp edx,eax
        jb .ok
        mov al,7
        call fail
        stc
        ret
.none:  mov byte [exec],0
        stc
        ret

optab:  db 00h,0
        dw oRead
        db 02h,0
        dw oWrite
        db 0Dh,0
        dw oStat
        db 35h,0
        dw oDesc
        db 10h,6
        dw oAddr
        db 11h,6
        dw oAddr3
        db 18h,4
        dw oLen
        db 0Eh,0
        dw oNop
        db 0Fh,0
        dw oNop
        db 38h,1
        dw oNop
        db 39h,2
        dw oNop
        db 3Ah,1
        dw oNop
        db 3Bh,1
        dw oNop
        db 3Eh,8
        dw oNop
        db 48h,1
        dw oNop
        db 0FFh
oNop:   clc
        ret
oRead:  mov byte [exec],'r'
        clc
        ret
oWrite: mov byte [exec],'w'
        clc
        ret
oStat:  mov byte [exec],'s'
        clc
        ret
oDesc:  mov byte [exec],'d'
        clc
        ret
oLen:   mov eax,[di]
        call bswp
        mov [len],eax
        clc
        ret
oAddr:  mov eax,[di+2]
        call bswp
        cmp word [di],0
        jne badadr
setadr: cmp eax,[blocks]
        jae badadr
        mov [lba],eax
        clc
        ret
badadr: mov al,7
        call fail
        stc
        ret
oAddr3: mov eax,[di-1]          ; Zylinder (3), Kopf (1), Sektor (2); 7 Koepfe x 32 Sektoren
        call bswp
        and eax,0FFFFFFh
        imul eax,eax,7
        movzx edx,byte [di+3]
        add eax,edx
        shl eax,5
        movzx edx,byte [di+5]
        add eax,edx
        jmp setadr

; ---------------------------------------------------------------- Protokoll
; Zeile: Tick Art Sek n=Anzahl Ende ADSR vorher/nachher  [Kommandobytes | b=Block]
logline:
        cmp word [lh],0
        je .r
        cmp word [logpos],LOGMAX
        jae .r
        pusha
        push es
        mov es,[logseg]
        mov di,[logpos]
        call ticks
        call lh4
        mov al,' '
        stosb
        mov al,[lkind]
        stosb
        mov al,[lsec]
        call lh2
        mov ax,'n='
        call lspw
        mov ax,[lcnt]
        call lh4
        mov al,' '
        stosb
        mov al,[rend]
        stosb
        mov ax,'a='
        call lspw
        mov al,[ladsr]
        call lh2
        mov al,'/'
        stosb
        mov al,[ladsr2]
        call lh2
        mov ax,'b='
        call lspw
        mov ax,[lba+2]
        call lh4
        mov ax,[lba]
        call lh4
        cmp byte [lkind],'S'    ; Antwort der Platte (nur Backup)
        je .d
        cmp byte [lkind],'L'
        jne .e
.d:     mov al,':'
        stosb
        mov cx,[lcnt]
        cmp cx,20
        jbe .c
        mov cx,20
.c:     jcxz .e
        mov si,[lptr]
.b:     mov al,' '
        stosb
        lodsb
        call lh2
        loop .b
.e:     mov ax,0A0Dh
        stosw
        mov [logpos],di
        pop es
        popa
        cmp word [logpos],LOGMAX-200
        jae flushlog
.r:     ret
lspw:   push ax
        mov al,' '
        stosb
        pop ax
        stosw
        ret
lh4:    push ax
        mov al,ah
        call lh2
        pop ax
lh2:    push ax
        shr al,4
        call .n
        pop ax
        and al,0Fh
.n:     add al,'0'
        cmp al,'9'
        jbe .s
        add al,7
.s:     stosb
        ret
flushlog:
        pusha
        mov cx,[logpos]
        mov bx,[lh]
        or bx,bx
        jz .r
        jcxz .r
        push ds
        mov ds,[logseg]
        xor dx,dx
        mov ah,40h
        int 21h
        pop ds
        mov word [logpos],0
        mov ah,68h
        mov bx,[lh]
        int 21h
.r:     popa
        ret

; ---------------------------------------------------------------- Bildschirm
show:   say mShow1
        mov eax,[rdblk]
        call dec32
        say mShow2
        mov eax,[wrblk]
        call dec32
        say mShow3
        mov eax,[lba]
        call dec32
        say mShow4
        ret
hex4:   push es
        push cs
        pop es
        mov di,numbuf
        call lh4
        mov byte [di],'$'
        pop es
        say numbuf
        ret
dec32:  mov di,numbuf+11
        mov byte [di],'$'
        mov ebx,10
.l:     xor edx,edx
        div ebx
        add dl,'0'
        dec di
        mov [di],dl
        or eax,eax
        jnz .l
        mov dx,di
        mov ah,9
        int 21h
        ret

; ---------------------------------------------------------------- Aufrufzeile
args:   mov si,81h
.n:     lodsb
        cmp al,' '
        je .n
        cmp al,9
        je .n
        cmp al,13
        je .r
        cmp al,'/'
        je .opt
        cmp al,'-'
        je .opt
        dec si
        mov di,image
        cmp byte [di],0
        jne .bad
        call word_
        jmp .n
.opt:   lodsb
        and al,0DFh
        cmp al,'R'
        je .ro
        cmp al,'B'
        je .bak
        cmp al,'Q'
        je .q
        mov ah,al
        lodsb
        cmp al,':'
        jne .bad
        cmp ah,'L'
        je .log
        cmp ah,'P'
        je .port
        cmp ah,'A'
        jne .bad
        lodsb
        sub al,'0'
        cmp al,7
        ja .bad
        mov [addr],al
        jmp .n
.ro:    mov byte [ro],1
        jmp .n
.bak:   mov byte [bak],1
        jmp .n
.q:     mov byte [qstat],2
        jmp .n
.log:   mov di,logname
        call word_
        jmp .n
.port:  xor bx,bx
        mov cx,4
.p:     lodsb
        cmp al,'0'
        jb .pe
        cmp al,'9'
        jbe .d
        and al,0DFh
        cmp al,'A'
        jb .pe
        cmp al,'F'
        ja .pe
        sub al,7
.d:     and al,0Fh
        cmp byte [si-1],'9'
        jbe .d2
        mov al,[si-1]
        and al,0DFh
        sub al,'A'-10
.d2:    shl bx,4
        or bl,al
        loop .p
        inc si
.pe:    dec si
        or bx,bx
        jz .bad
        mov [port],bx
        jmp .n
.r:     ret
.bad:   mov dx,mUsage
        jmp die
word_:  mov cx,100              ; Wort nach [di] kopieren
.l:     lodsb
        cmp al,' '
        jbe .e
        mov [di],al
        inc di
        loop .l
        inc si
.e:     dec si
        mov byte [di],0
        ret

%include "backup.inc"

; ---------------------------------------------------------------- Daten
port    dw 2B8h
addr    db 0
ro      db 0
qstat   db 0
isr     db 0
exec    db 0
rend    db ' '
islast  db 0
first   db 0
byte1   db 0
wrerr   db 0
dirty   db 0
shown   db 0
lkind   db 0
lsec    db 0
ladsr   db 0
ladsr2  db 0
        align 4
lba     dd 0
len     dd 0FFFFFFFFh
total   dd 0
blocks  dd 0
rdblk   dd 0
wrblk   dd 0
chunk   dw 0
lcnt    dw 0
rmax    dw 0
idlec   dw 0
last    dw 0
fh      dw 0
lh      dw 0
bufseg  dw 0
logseg  dw 0
logpos  dw 0
; Backup
bak     db 0
ppmask  db 0
abort   db 0
dead    db 0
tries   db 0
tries2  db 0
excode  db 0
lptr    dw cmdbuf
nblk    dw 0
nleft   dw 0
rcnt    dw 0
rmax2   dw 0
t0      dw 0
pp0     dw 0
pptmo   dw 0
        align 4
badcnt  dd 0
reccnt  dd 0
dIdent  db 02h,20h              ; HP 7945
status  db 0,0FFh
        times 18 db 0
; Describe: Controller (5), Unit (19), Volume (13) wie HP 7945
dDesc   db 80h,01h,00h,64h,04h
        db 00h,07h,94h,50h,01h,00h,01h
        times 12 db 0
        db 0,03h,0C7h,06h,00h,1Fh
        db 0,0,0,0,0,0,1
%if $-dDesc != 37
%error Describe muss 37 Byte lang sein
%endif
mHello  db 'HPDISK 1.1.1 - HP 7945 disk emulator and backup for uPD7210 GPIB cards',13,10,'$'
mUsage  db 'Emulate: HPDISK image [/P:2B8] [/A:0] [/R] [/Q] [/L:logfile]',13,10
        db 'Backup:  HPDISK newimage /B [/P:2B8] [/A:0] [/L:logfile]',13,10
        db '  /P: I/O port (hex)   /A: HP-IB address 0-7   /R read-only',13,10
        db '  /L: write a log      /Q  report power-on status like a real drive',13,10
        db '  /B  read a real drive into a new image file (the drive is never written)',13,10,'$'
mMem    db 'Not enough memory (200 KB needed)',13,10,'$'
mNoCard db 'No uPD7210 GPIB card at port $'
mNoImg  db 'Cannot open image file',13,10,'$'
mSmall  db 'Image file is empty',13,10,'$'
mNoLog  db 'Cannot create log file',13,10
mCrLf   db 13,10,'$'
mReady1 db 'Ready: $'
mReady2 db ' blocks, port $'
mReady3 db ', HP-IB address $'
mReady4 db '.  ESC = quit',13,10,'$'
mRo     db 'Read-only mode',13,10,'$'
mShow1  db 13,'Read $'
mShow2  db '  Written $'
mShow3  db '  Block $'
mShow4  db '      $'
mBye    db 13,10,'Closed.',13,10,'$'
mB1     db 'Backup of the drive at HP-IB address $'
mB2     db '.  ESC = abort',13,10,'$'
mB3     db 'Drive: HP $'
mB4     db ', $'
mB5     db ' blocks of 256 bytes',13,10,'$'
mP1     db 13,'Block $'
mP2     db ' of $'
mP3     db '  $'
mBad1   db 13,'Unreadable block $'
mBad2   db '                ',13,10,'$'
mDone1  db 13,10,'Backup complete: $'
mDone2  db ' bytes',13,10,'$'
mRec    db ' transfers with a drive warning (data is valid)',13,10,'$'
mBadN   db ' UNREADABLE BLOCKS - the image has gaps there',13,10,'$'
mNoCic  db 'The card cannot take control of the bus. Is another controller connected?',13,10,'$'
mNoDrv  db 'No answer. Check power, cable, /A: and system controller switch of the card',13,10,'$'
mNotCs  db 'The device at this address is not a CS/80 drive',13,10,'$'
mNoClr  db 'The drive does not become ready',13,10,'$'
mNoDesc db 'The drive does not report a usable size',13,10,'$'
mNoSpc  db 'Not enough free disk space for the image file',13,10,'$'
mExists db 'Image file already exists, it is never overwritten',13,10,'$'
mNoCre  db 'Cannot create image file',13,10,'$'
mWrErr  db 13,10,'Error writing the image file (disk full?)',13,10,'$'
mAbort  db 13,10,'Aborted',13,10,'$'
mDead   db 13,10,'The drive stopped responding or refuses to read',13,10,'$'
mPart1  db 'INCOMPLETE image, valid blocks: $'
mPart2  db 13,10,'$'
        section .bss
bssbeg:
idbuf   resb 4
qbyte   resb 2
hstat   resb 20
dbuf    resb 40
numbuf  resb 16
image   resb 104
logname resb 104
cmdbuf  resb 260
bssend:
