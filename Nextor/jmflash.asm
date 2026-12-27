; z88dk-z80asm, Nextor DOS / MSX-DOS 2, Z80 at standard clock.
    org $100
    defc bdos=5
    defc filebuf=$4000
    defc imagesize=9216
    defc length=imagesize+16

    ld sp,stacktop
    ld de,title
    call print
    ld a,($80)
    ld l,a
    ld h,0
    ld bc,$81
    add hl,bc
    ld (hl),0
    ld hl,$81
    call token
    jp z,usage
    ld de,port1
    call same
    jr z,one
    ld de,port2
    call same
    jp nz,usage
    ld a,$20
    jr selectport
one:
    ld a,$10
selectport:
    ld (mask),a
    ld hl,(tail)
    call token
    jp z,usage
    ld de,info
    call same
    ld a,1
    jr z,parsed
    ld de,testopt
    call same
    ld a,8
    jr z,parsed
    ld de,back
    call same
    ld a,5
    jr z,parsed
    ld de,startapp
    call same
    ld a,6
    jr z,parsed
    ld de,checkopt
    call same
    ld a,7
    jr z,withfile
    ld de,probeopt
    call same
    jr nz,update
    ld a,9
withfile:
    push af
    ld hl,(tail)
    call token
    jp z,usage
    pop af
    jr filename
update:
    ld a,(hl)
    cp '/'
    jp z,usage
    ld a,2
filename:
    ld (path),hl
parsed:
    ld (action),a
    ld hl,(tail)
    call token
    jp nz,usage
    ld de,(path)
    ld a,d
    or e
    jr z,connect
    ld a,1
    ld c,$43
    call bdos
    or a
    jp nz,fileerror
    ld a,b
    ld (handle),a
    ld de,filebuf
    ld hl,length+1
    ld c,$48
    call bdos
    push af
    push hl
    ld a,(handle)
    ld b,a
    ld c,$45
    call bdos
    pop hl
    pop af
    or a
    jp nz,fileerror
    ld de,length
    or a
    sbc hl,de
    jp nz,badfile
    ld hl,filebuf
    ld de,signature
    ld b,6
    call compare
    jp nz,badfile
    ld hl,(filebuf+8)
    ld de,2
    or a
    sbc hl,de
    jp c,badfile
    ld de,imagesize-1
    sbc hl,de
    jp nc,badfile
    ld de,filebuf
    ld bc,14
    call verify16
    jp nz,badfile
    call crc32
    ld hl,checksum
    ld de,filebuf+10
    ld b,4
    call compare
    jp nz,badfile
    ld de,filemsg
    call print
    ld hl,filebuf+6
    call version
connect:
    ld de,querymsg
    call print
    ld a,r
    or 1
    ld (frame+2),a
readinfo:
    ld a,1
    call command
showinfo:
    ld a,(reply+14)
    or a
    jr z,missing
    ld de,devmsg
    call print
    ld hl,reply+8
    call version
    ld a,(reply+15)
    or a
    jr z,decide
    ld de,backupmsg
    call print
    jr decide
missing:
    ld de,missingmsg
    call print
decide:
    ld a,(uncertain)
    or a
    jr z,normal
    ; A valid BEGIN reply had backup=0. If an app existed, only a new
    ; committed record can make backup=1 again. For a blank device, require
    ; the first valid image. Check both version and CRC32 before RUN.
    ld a,(reply+14)
    cp 1
    jr nz,inconclusive
    ld a,(hadapp)
    ld hl,reply+15
    cp (hl)
    jr nz,inconclusive
    ld hl,filebuf+6
    ld de,reply+8
    ld b,2
    call compare
    jr nz,inconclusive
    ld hl,filebuf+10
    ld de,reply+10
    ld b,4
    call compare
    jr nz,inconclusive
    ld de,recoveredmsg
    call print
    jp installed
inconclusive:
    ld de,uncertainmsg
    call print
    ld a,7
    ld (action),a
normal:
    ld a,(action)
    cp 1
    jp z,success
    cp 8
    jp z,linktest
    cp 9
    jp z,probe
    cp 6
    jp z,launch
    cp 5
    jr nz,checkfile
    ld a,(reply+15)
    or a
    jp z,noback
    ld de,confirmback
    call confirm
    ld a,5
    call command
    jp installed
checkfile:
    ld de,installmsg
    ld a,(reply+14)
    or a
    jr z,different
    ld hl,(filebuf+6)
    ld bc,(reply+8)
    ld a,l
    cp c
    jr nz,byversion
    ld a,h
    cp b
byversion:
    ld de,older
    jr c,different
    ld de,newer
    jr nz,different
    ld hl,filebuf+10
    ld de,reply+10
    ld b,4
    call compare
    ld de,othercrc
    jr nz,different
    ld de,equalmsg
    call print
    ld a,(uncertain)
    or a
    ld b,3
    jp nz,finish
    ld a,(action)
    cp 7
    jp z,success
    jr ask
different:
    call print
    ld a,(action)
    cp 7
    ld b,2
    jp z,finish
ask:
    ld de,confirmupdate
    call confirm
    ld de,beginmsg
    call print
    ld hl,filebuf
    ld de,frame+3
    ld bc,16
    ldir
    ld a,2
    call command
    ld a,(reply+15)
    or a
    jp nz,unexpected
    ld a,(reply+14)
    cp 2
    jp nc,unexpected
    ld (hadapp),a
    ld de,pagesmsg
    jr startpages
probe:
    ; Protocol 1 rejects page indices >=72 before comparing or writing Flash.
    ; Never issue BEGIN. Each probe must return ORDER, including on a stale session.
    ld a,$80
    ld (frame+1),a
    ld de,probemsg
startpages:
    call print
    ld hl,filebuf+16
    ld (source),hl
sendpage:
    ld hl,(source)
    ld de,frame+3
    ld bc,128
    ldir
    ld (source),hl
    ld a,3
    call command
    ld a,'.'
    call putchar
    ld hl,frame+1
    inc (hl)
    ld a,(hl)
    and $7f
    cp 72
    jr z,commitpage
    cp 36
    jr nz,sendpage
    ld de,newline
    call print
    jr sendpage
commitpage:
    ld a,(action)
    cp 9
    ld de,probeok
    jp z,reportcount
    cp 2
    jp nz,usage
    ld de,commitmsg
    call print
    xor a
    ld (frame+1),a
    ld a,4
    call command
    ld a,5
    ld (reason),a
    ld a,(reply+14)
    or a
    jp z,wireerror
    ld hl,filebuf+6
    ld de,reply+8
    ld b,2
    call compare
    jp nz,wireerror
    ld hl,filebuf+10
    ld de,reply+10
    ld b,4
    call compare
    jp nz,wireerror
installed:
    ld de,verifiedmsg
    call print
    ld hl,reply+8
    call version
launch:
    ld de,launchmsg
    call print
    ld a,6
    call command
    ld de,runmsg
    call print
success:
    ld b,0
finish:
    ld c,$62
    call bdos
    jp 0

; Repeated INFO only. No BEGIN, DATA, COMMIT or RUN.
linktest:
    ld de,testmsg
    call print
    ld a,72
    ld (remaining),a
againinfo:
    ld hl,frame+2
    inc (hl)
    ld a,1
    call command
    ld a,'.'
    call putchar
    ld hl,remaining
    dec (hl)
    jr z,doneinfo
    ld a,(hl)
    cp 36
    jr nz,againinfo
    ld de,newline
    call print
    jr againinfo
doneinfo:
    ld de,testok
reportcount:
    call print
    ld a,(retries)
    call decimal
    ld de,newline
    call print
    ld a,(retries)
    or a
    jp z,success
    ld de,statsmsg
    call print
    ld hl,stats
    ld b,4
printstats:
    ld a,' '
    call putchar
    push bc
    ld a,(hl)
    call decimal
    pop bc
    inc hl
    djnz printstats
    ld de,newline
    call print
    jp success

; Return HL = next NUL-terminated argument, Z for end of line.
token:
    ld a,(hl)
    or a
    ret z
    cp 33
    jr nc,wordstart
    inc hl
    jr token
wordstart:
    push hl
scan:
    ld a,(hl)
    or a
    jr z,endword
    cp 33
    jr c,cut
    inc hl
    jr scan
cut:
    ld (hl),0
    inc hl
endword:
    ld (tail),hl
    pop hl
    ld a,(hl)
    or a
    ret
same:
    push hl
again:
    ld a,(hl)
    cp 'a'
    jr c,cased
    cp 'z'+1
    jr nc,cased
    sub 32
cased:
    ld c,a
    ld a,(de)
    cp c
    jr nz,matched
    inc hl
    inc de
    or a
    jr nz,again
matched:
    pop hl
    ret
compare:
    ld a,(de)
    cp (hl)
    ret nz
    inc de
    inc hl
    djnz compare
    ret

; Reflected CRC-32, little endian, polynomial EDB88320.
crc32:
    ld ix,filebuf+16
    ld bc,imagesize
    ld de,$ffff
    ld hl,$ffff
crcbyte:
    ld a,(ix+0)
    xor e
    ld e,a
    inc ix
    push bc
    ld b,8
crcbit:
    srl h
    rr l
    rr d
    rr e
    jr nc,skipxor
    ld a,h
    xor $ed
    ld h,a
    ld a,l
    xor $b8
    ld l,a
    ld a,d
    xor $83
    ld d,a
    ld a,e
    xor $20
    ld e,a
skipxor:
    djnz crcbit
    pop bc
    dec bc
    ld a,b
    or c
    jr nz,crcbyte
    ld (checksum),de
    ld (checksum+2),hl
    ld hl,checksum
    ld b,4
invert:
    ld a,(hl)
    cpl
    ld (hl),a
    inc hl
    djnz invert
    ret

verify16:
    call crc16
    ld a,(de)
    cp l
    ret nz
    inc de
    ld a,(de)
    cp h
    ret
crc16:
    ld hl,$ffff
crcloop:
    ld a,(de)
    inc de
    xor h
    ld h,a
    push bc
    ld b,8
bit16:
    add hl,hl
    jr nc,noxor
    ld a,h
    xor $10
    ld h,a
    ld a,l
    xor $21
    ld l,a
noxor:
    djnz bit16
    pop bc
    dec bc
    ld a,b
    or c
    jr nz,crcloop
    ret

; Only INFO and idempotent DATA may be retried after a lost response.
command:
    ld (frame),a
    ld bc,3
    cp 2
    jr nz,notbegin
    ld c,19
notbegin:
    cp 3
    jr nz,notdata
    ld c,131
notdata:
    ld a,c
    add a,2
    ld (count),a
    ld de,frame
    call crc16
    ld a,l
    ld (de),a
    inc de
    ld a,h
    ld (de),a
    ld a,3
    ld (attempts),a
retry:
    ld a,1
    ld (reason),a
    call exchange
    jr nz,failed
    ld a,(frame)
    cp 3
    jr nz,normalstatus
    ld a,(action)
    cp 9
    jr nz,normalstatus
    ld a,(reply+7)
    cp 3
    ret z
    or a
    jp z,unexpected
normalstatus:
    ld a,(reply+7)
    or a
    ret z
    cp 1
    jp nz,rejected
    ld a,4
    ld (reason),a
failed:
    ld a,(frame)
    cp 1
    jr z,repeatable
    cp 3
    jp nz,wireerror
repeatable:
    ld hl,attempts
    dec (hl)
    jp z,wireerror
    ld hl,retries
    inc (hl)
    ld a,(reason)
    ld e,a
    ld d,0
    ld hl,stats-1
    add hl,de
    inc (hl)
    ld bc,12000
cool:
    dec bc
    ld a,b
    or c
    jr nz,cool
    call pause
    jr retry

exchange:
    ; Restore R15 before every BDOS call, including console abort opportunities.
    di
    ld a,15
    out ($a0),a
    in a,($a2)
    ld (saved),a
    ld c,a
    ld a,(mask)
    ld b,a
    or $40
    cpl
    and c
    bit 5,b
    jr z,first
    or $40
first:
    ld (lowval),a
    out ($a1),a
    or b
    ld (highval),a
    ei
    call pause
    ; Hold pin 8 LOW long enough to discard an incomplete frame. This delay
    ; is interruptible. The previous R15 value may have held pin 8 high.
    ld bc,10000
flush:
    dec bc
    ld a,b
    or c
    jr nz,flush
    di
    ld a,15
    out ($a0),a
    ld a,(lowval)
    out ($a1),a
    call pause
    call transfer
    push af
    di
    ld a,15
    out ($a0),a
    ld a,(saved)
    out ($a1),a
    ei
    pop af
    ret
transfer:
    ; One continuous train per request, including the low intervals. No IRQ
    ; may steal the PSG or stretch the gap between two bits of a DATA page.
    ld b,160
    call pulse
    ld b,10
    call pulse
    ld b,32
    call pulse
    ld hl,frame
    ld a,(count)
    ld d,a
txbyte:
    ld c,(hl)
    inc hl
    ld e,8
txbit:
    sla c
    ld b,10
    jr nc,sendbit
    ld b,32
sendbit:
    call pulse
    dec e
    jr nz,txbit
    dec d
    jr nz,txbyte
    ; Catch quick replies without enabling an interrupt on the last bit.
    ; Keep the PSG exclusively for ~30 ms, or up to ~2.1 s for a copy
    ; and four CRC passes. Allow interrupts again on the fallback path.
    ld b,1
    ld de,1200
    ld a,(frame)
    cp 4
    jr z,exclusive
    cp 5
    jr nz,fastpoll
exclusive:
    ld b,2
longwindow:
    ld de,45000
fastpoll:
    ld a,14
    out ($a0),a
    in a,($a2)
    and 15
    ld (lastval),a
    cp 10
    jr z,ready
    dec de
    ld a,d
    or e
    jr nz,fastpoll
    djnz longwindow
    ei
    ld b,1
nextpoll:
    ld de,$ffff
poll:
    di
    ld a,14
    out ($a0),a
    in a,($a2)
    ei
    and 15
    ld (lastval),a
    cp 10
    jr z,ready
    dec de
    ld a,d
    or e
    jr nz,poll
    djnz nextpoll
    inc a
    ret
ready:
    di
    ld a,2
    ld (reason),a
    ld hl,reply
    ld d,18
rxbyte:
    call getnibble
    rlca
    rlca
    rlca
    rlca
    ld c,a
    call getnibble
    or c
    ld (hl),a
    inc hl
    dec d
    jr nz,rxbyte
    ld de,reply
    ld bc,16
    call verify16
    ret nz
    ld a,3
    ld (reason),a
    ld hl,reply
    ld de,answer
    ld b,4
    call compare
    ret nz
    ld de,frame
    ld b,3
    jp compare

pulse:
    ld a,15
    out ($a0),a
    ld a,(highval)
    out ($a1),a
highloop:
    djnz highloop
    ld a,(lowval)
    out ($a1),a
pause:
    ld b,9
lowloop:
    djnz lowloop
    ret
getnibble:
    ld a,15
    out ($a0),a
    ld a,(highval)
    out ($a1),a
    ld b,14
waitdata:
    djnz waitdata
    ld a,14
    out ($a0),a
    in a,($a2)
    and 15
    ld e,a
    ld a,15
    out ($a0),a
    ld a,(lowval)
    out ($a1),a
    call pause
    ld a,e
    ret

version:
    ld a,(hl)
    inc hl
    call decimal
    ld a,'.'
    call putchar
    ld a,(hl)
    call decimal
    ld de,newline
    jp print
decimal:
    ld b,0
    ld c,100
    call digit
    ld c,10
    call digit
    add a,'0'
    jp putchar
digit:
    ld e,'0'
subtract:
    cp c
    jr c,emit
    sub c
    inc e
    jr subtract
emit:
    push af
    ld a,e
    cp '0'
    jr nz,shown
    ld a,b
    or a
    jr z,omit
shown:
    ld b,1
    ld a,e
    call putchar
omit:
    pop af
    ret
putchar:
    push hl
    push bc
    push de
    ld e,a
    ld c,2
    call bdos
    pop de
    pop bc
    pop hl
    ret
print:
    ld c,9
    jp bdos
confirm:
    call print
    ld c,1
    call bdos
    and $df
    cp 'Y'
    jp nz,cancel
    ld de,newline
    jp print

usage:
    ld de,helpmsg
    jr error
badfile:
    ld de,invalidmsg
    jr error
fileerror:
    ld de,iomsg
    jr error
cancel:
    ld de,cancelmsg
    jr error
wireerror:
    ld de,wiremsg
    call print
    ld a,(frame)
    call decimal
    ld de,indexmsg
    call print
    ld a,(frame+1)
    and $7f
    call decimal
    ld de,reasonmsg
    call print
    ld a,(reason)
    call decimal
    ld de,pinmsg
    call print
    ld a,(lastval)
    call decimal
    ld de,newline
    call print
    ld a,(frame)
    cp 4
    jr nz,stopwire
    ; Never repeat COMMIT. Require a fresh echo, not a stale INFO.
    ld a,1
    ld (uncertain),a
    ld de,recheckmsg
    call print
    ld hl,frame+2
    inc (hl)
    jp readinfo
stopwire:
    ld de,stopmsg
    jr error
noback:
    ld de,nobackmsg
    jr error
unexpected:
    ld de,unexpectedmsg
    jr error
rejected:
    ld de,errormsg
    call print
    ld a,(reply+7)
    call decimal
    ld de,newline
error:
    call print
    ld b,1
    jp finish

port1: db "/P1",0
port2: db "/P2",0
info: db "/INFO",0
testopt: db "/TEST",0
probeopt: db "/PROBE",0
checkopt: db "/CHECK",0
back: db "/ROLLBACK",0
startapp: db "/RUN",0
signature: db "JM3!",1,3
answer: db "JM",1,3
title: db "JoyMegaAvr3 JMFLASH 1.0.3",13,10,"$"
helpmsg: db "JMFLASH /P1 or /P2 followed by",13,10
    db "  /INFO | /TEST | /CHECK file.JM3",13,10
    db "  /PROBE file.JM3 | file.JM3",13,10
    db "  /ROLLBACK | /RUN",13,10,"$"
newline: db 13,10,"$"
invalidmsg: db "Bad length, board, protocol or CRC.",13,10,"$"
iomsg: db "File open/read failed.",13,10,"$"
cancelmsg: db 13,10,"Cancelled.",13,10,"$"
querymsg: db "INFO",13,10,"$"
beginmsg: db "BEGIN",13,10,"$"
pagesmsg: db "DATA 72 pages",13,10,"$"
commitmsg: db 13,10,"COMMIT 72/72. Please wait.",13,10,"$"
launchmsg: db "RUN",13,10,"$"
testmsg: db "Testing 72 INFO requests",13,10,"$"
testok: db 13,10,"INFO OK. Retries $"
probemsg: db "PROBE 72 DATA frames. No write.",13,10,"$"
probeok: db 13,10,"PROBE OK. Retries $"
statsmsg: db "Timeout RXcrc Echo TXcrc",13,10,"$"
unexpectedmsg: db "Unexpected loader state. Stopped.",13,10,"$"
wiremsg: db 13,10,"No valid reply. CMD $"
indexmsg: db " IDX $"
reasonmsg: db " ERR $"
pinmsg: db " D $"
stopmsg: db "Check JOY and loader. Retry /INFO.",13,10,"$"
recheckmsg: db "Checking state without writing.",13,10,"$"
recoveredmsg: db "COMMIT verified via INFO.",13,10,"$"
uncertainmsg: db "COMMIT unconfirmed. Current image",13,10,"$"
errormsg: db "Loader error $"
filemsg: db "File      $"
devmsg: db "Installed $"
missingmsg: db "No valid application.",13,10,"$"
installmsg: db "Recovery image required.",13,10,"$"
backupmsg: db "Backup available.",13,10,"$"
nobackmsg: db "No backup.",13,10,"$"
older: db "File is OLDER.",13,10,"$"
newer: db "File is NEWER.",13,10,"$"
othercrc: db "Same version, different CRC32.",13,10,"$"
equalmsg: db "Same version and CRC32.",13,10,"$"
confirmback: db "Discard current version and restore backup (Y/N)? $"
confirmupdate: db "Replace backup and install file (Y/N)? $"
verifiedmsg: db 13,10,"Verified  $"
runmsg: db "Starting adapter.",13,10,"$"
tail: dw 0
path: dw 0
source: dw 0
checksum: ds 4
mask: db 0
action: db 0
handle: db 0
saved: db 0
lowval: db 0
highval: db 0
attempts: db 0
uncertain: db 0
hadapp: db 0
reason: db 0
lastval: db 0
remaining: db 0
retries: db 0
stats: db 0,0,0,0
count: db 0
frame: ds 133
reply: ds 18
    ds 384
stacktop:
    assert stacktop < filebuf
