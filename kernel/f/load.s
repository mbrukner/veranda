; Veranda bank F: loading and starting applications (docs/APPFORMAT.md)
;
; LdApplic checks the info block (APPLICATION, "VRND", the API level),
; closes a record file, frees the RAM banks, loads the program (a
; sequential file's data; or record 0 of a VLIR file, its records 1-126
; into RAM banks as overlays), resets GEOS's state (AppReset, bank S:
; the video mode from the info block) and jumps to the start address with
; the stack empty and MainLoop as its return address (StartAppl).
;
; (V561) The desktop kept: EnterDeskTop's load (kDesk) takes the overlays'
; banks from the top down (bank W's BankAlloc), the last banks a program
; is given. A desktop whose info block says its banked overlays are never
; written (APPF_PURE: no initialised variables, no code that changes
; itself; their BSS is cleared at every start) is kept when it has come
; from the card (DkKeep): its overlays stay where they are (kDkLo their
; first bank), with the directory entry, the info block and LdVars in the
; bank of record 0, which nothing else uses; and record 0 is copied into
; the highest free banks under them (kDkC), which stay free. A bank of
; either given out (bank W's Tch) and that part is kept no more. The next
; EnterDeskTop finds the file and reads its info block as before; when
; both are the kept ones' (DkHit), the overlays' banks are taken again
; and, with the copy, the load reads nothing more from the card; without
; it, record 0 alone (and the copy is made again when banks are free).
; Not in the DIRTY_BANKS test kernel, which fills the free banks.

.include "kernel.inc"

.export k_GetFile, k_LdApplic, k_LoadOverlay
.import CvtName, CvtOpen, CvtClose, CvtSeek, CvtRead, CvtEntryName, k_FindFile, k_GetFHdrInfo
.import k_LdFile, k_CloseRecordFile, RecTable, recTab, RecN, RecLenL, RecLenH, RecT
.import gA, gT, gJump, FarGo, kBankBase, E_Short, E_Hooks, kDesk, kDkLo, kDkC, IsEmu, LogStr
.global S_k_BankFree
.import kXA, kXN, kXB, kVolume, k_StartAppl, k_BankCopy, k_ChDir, CallerBank, CloseAll, DocMap
.global S_k_BankAlloc, S_BanksInit, S_AppReset, S_DaRun, S_AudioReset, S_k_EnterDeskTop, S_k_TaskCtl
.export LdVars, LdVarsEnd       ; (the switcher keeps them per task: V83)

MAXREC = 127

.segment "BSS"

; (V561: the overlays' places are worked out from their lengths, OvWhere;
; a table of them, 3 bytes a record, was 381 bytes of this bank)
LdVars:
opt:	.res 1
ovN:	.res 1                  ; overlays: records 0 .. ovN - 1 (0 unused)
ovFirst: .res 1
ovBk:	.res 1                  ; $80: each in a bank of its own (flags bit 0)
ovNB:	.res 1                  ; (V1025) the banks Vlir took for them
ovLL:	.res MAXREC             ; length (ovLH $FF: empty)
ovLH:	.res MAXREC
LdVarsEnd:
; (V561) the desktop kept
dkV:	.res 1                  ; not 0: one is kept (while kDkLo is not 0)
dkOv:	.res 1                  ; its overlays' first bank
dkN:	.res 1                  ; and their count
dkM:	.res 1                  ; this load: $80 its overlays were kept,
				; $C0 record 0 too (nothing read), 0 neither

DK_SCR  = dbFileNames           ; the kept directory entry and info block, to compare
DK_META = 30 + 256              ; dirEntryBuf follows fileHeader
DK_VARS = $A200                 ; in bank dkOv after them: LdVars from ovN on
.assert dirEntryBuf = fileHeader + 256, error, "DkMeta copies both at once"
.assert DK_META <= DK_VARS - $A000, error, "DK_META"
.assert DK_VARS + LdVarsEnd - ovN <= DK_SPARE, error, "DK_SPARE (V1023)"

.segment "CODE"

; r6 name, r0L options (ST_LD_DATA: r3 a document's name, kept in
; dataLongName and, its short form if it is longer than 16, dataFileName:
; V82); x error (it returns only then)
k_GetFile:
	lda r0L
	sta opt
	bpl @1
	lda r3L                 ; the document's name (16 characters, or
	ldx r3H                 ; LONG_MAX with longNames; dataFileName:
	jsr DocMap              ; dataLongName's)
	sty kTmp                ; (the most)
	ldy #0
@c:	lda (kPtr),y
	cmp #$A0
	bne @c1
	lda #0
@c1:	cpy kTmp
	bne @c3
	lda #0
@c3:	sta dataLongName,y
	tax
	beq @c2
	iny
	bra @c
@c2:	tya                     ; Short (bank C's since V260, for room)
	ldy #<E_Short
	sta gA
	sty gT
	lda #BANK_C
	jsr FarGo
@1:	jsr k_FindFile
	bne @r
	lda dirEntryBuf + 22
	cmp #APPLICATION
	bne @da
	LoadW r9, dirEntryBuf
	lda opt
	sta r0L
	jmp k_LdApplic
@da:	cmp #DESK_ACC           ; (bank S: kernel/s/desk.s)
	bne Incomp
	lda opt                 ; (V168: ST_DA_ROOM)
	FARCALL DaRun
@r:	rts
Incomp:	ldx #INCOMPATIBLE
	rts

; r9 directory entry, r0L options
k_LdApplic:
	lda r0L
	sta opt
	jsr k_GetFHdrInfo
	beq @1
	rts
@1:	lda fileHeader + O_GHGEOS_TYPE
	cmp #APPLICATION
	bne Incomp
	ldx #3
@v:	lda fileHeader + 137,x
	cmp Vrnd,x
	bne @nv
	dex
	bpl @v
	lda fileHeader + 141
	cmp #API_LEVEL + 1
	bcs @new
	php                     ; the interrupt calls nothing of the old
	sei                     ; program's from now on: the load overwrites
	stz intFirstVector      ; it (V76; found on a real X16: Solitaire's
	stz intFirstVector+1    ; frame counter ran into the shell's bytes)
	stz intTopVector
	stz intTopVector+1
	stz intBotVector
	stz intBotVector+1
	stz mouseSource
	stz mouseSource+1
	lda #<E_Hooks           ; (V261) the key hook, IRQ and BRK vectors the
	sta gT                  ; kernel's (a program's own are loaded over)
	lda #BANK_S
	jsr FarGo
	plp
	FARCALL AudioReset      ; (V52: the old program's audio routine goes)
	jsr k_CloseRecordFile
	jsr CloseAll            ; the old program's streams, the listing (V68)
	FARCALL BanksInit
	stz ovN
	stz dkM
	lda fileHeader + O_GHSTR_TYPE
	bne @vlir
	jsr k_LdFile
	bne @fail
	bra Start
@vlir:	jsr Vlir
	bne @fail
	bra Start
@nv:	ldx #NOT_VERANDA
	rts
@new:	ldx #TOO_NEW
	rts
@fail:	lda #TC_FAIL            ; (V83: the desktop learns why)
	FARCALL k_TaskCtl
	FARCALL k_EnterDeskTop  ; (its memory is partly overwritten)
Vrnd:	.byte "VRND"

; the state, the video mode, the jump
Start:	jsr DkKeep              ; (V561)
	MoveW fileHeader + O_GHST_VEC, r7
	lda fileHeader + 142
	FARCALL AppReset
	lda opt
	sta r0L
	LoadW r2, kVolume
	LoadW r3, dataFileName
	jmp k_StartAppl

; a VLIR application: record 0 to the load address, the rest to banks
Vlir:	jsr DkHit               ; (V561) the desktop kept, record 0 too:
	bit dkM                 ; nothing to read, its overlays' BSS cleared
	bvc @go                 ; as at every start
	ldy #1
@z:	cpy ovN
	bcc @zc
	ldx #0
	rts
@zc:	jsr Clr
	iny
	bra @z
@go:	lda r9L
	ldx r9H
	jsr CvtEntryName
	lda #'r'
	jsr CvtOpen
	beq @1
	rts
@1:	lda #<508
	ldx #>508
	jsr CvtSeek
	LoadW kXA, recTab
	lda ram_bank
	sta kXB
	lda #<254
	ldx #>254
	jsr Rd                  ; (V268: a short file is refused)
	bne @bad
	jsr RecTable
	lda RecN
	sta ovN
	beq @bad
	lda RecLenH
	cmp #$FF
	beq @bad                ; record 0 must be there
	; banks for the overlays (and record 0's padding); banked: one a
	; record, and one for the last one's padding
	stz ovBk
	lda fileHeader + 143
	lsr
	ror ovBk
	bpl @pb
	ldy RecN                ; (V1025) the desktop's: one more only when the
	dey                     ; last one's padding (its whole blocks, Padded)
	jsr Padded              ; goes past its bank (a desktop's record more
	cmp #<$2001             ; costs no bank then); (V1032) a program's
	txa                     ; always: the spare bank after its last record
	sbc #>$2001             ; is theirs (V125, V390: Web's history,
	bit kDesk               ; Gemini's cbank[2])
	bmi @dk
	sec
@dk:	lda RecN
	adc #0
	bra @ba
@pb:	lda RecT+1
	lsr RecT+2
	ror
	lsr RecT+2
	ror
	lsr RecT+2
	ror
	lsr RecT+2
	ror
	lsr RecT+2
	ror
	ina
@ba:	sta ovNB
	bit dkM                 ; (V561: the kept overlays' banks, taken
	bpl @al                 ; again by DkHit)
	lda dkOv
	bra @got
@al:	FARCALL k_BankAlloc
	cpx #0
	beq @got
	jsr CvtClose
	ldx #NO_BANKS
	rts
@bad:	jsr CvtClose
	ldx #STRUCT_MISMAT
	rts
@got:	sta ovFirst
	; (V268) record 0 ends at $8800 at most (the resident core's): the
	; load address + its length - 1 below $8800
	lda fileHeader + O_GHST_ADDR
	clc
	adc RecLenL
	tax
	lda fileHeader + O_GHST_ADDR + 1
	adc RecLenH
	bcs @bad
	cpx #1                  ; (c clear: the low byte 0, one less)
	sbc #$88
	bcs @bad
	; record 0: its bytes to the load address, its padding to the banks
	MoveW fileHeader + O_GHST_ADDR, kXA
	stz kXB
	lda RecLenL
	ldx RecLenH
	jsr Rd                  ; (V268: z clear, the file was short)
	bne @bad
	bit dkM                 ; (V561: the overlays kept: record 0 was all)
	bmi @ov
	jsr Pad0
	bne @bad
	LoadW r0, DK_SPARE      ; (V1023) not kept: the desktop's pins' icons in
	lda #1                  ; record 0's bank forgotten (their mark; a
	sta r1L                 ; packed program's records go over it next)
	stz r1H
	lda ovFirst
	jsr Fill
	; the overlays, one after the other (flags bit 0: each in a bank of
	; its own, from its $A000: record y in bank ovFirst + y)
@ov:	ldy #1
@o:	cpy ovN
	beq @done
	lda RecLenH,y
	sta ovLH,y
	cmp #$FF
	beq @on
	bit ovBk
	bpl @ln
	cmp #>8192              ; (V268: 8192 bytes at most, a whole bank)
	bcc @ln
	bne @bad
	lda RecLenL,y
	bne @bad
@ln:	lda RecLenL,y
	sta ovLL,y
	bit dkM
	bmi @on
	phy
	jsr OvWhere
	ply
	phy
	jsr Padded              ; a/x = its bytes in whole blocks
	jsr Rd
	bne @short              ; (V268: a short file is refused)
	ply
@on:	jsr Clr                 ; (V260: banked, its bank's rest zeroed)
	tya                     ; (V620) the start screen's bar, SplTo checks splash
	                        ; (SPL_REC + 5/8 y: y / 2 + y / 8)
	lsr
	sta kTmp
	lsr
	lsr
	adc kTmp
	adc #SPL_REC
	FARCALL SplTo
	iny
	bra @o
@done:	jsr CvtClose
	ldx #0
	rts
@short:	ply
	jmp @bad

; (V260) banked: record y's bank zeroed after its bytes, from $A000 + its
; length to $BFFF (all of it for an empty record), so that an overlay's
; BSS starts at 0 (on a real X16, or the program started again, a bank
; holds what was there before). Only here: LoadOverlay and the switcher
; keep a bank as it is. y kept. (V1022) By the ROM's memory_fill (Fill),
; 11 cycles a byte (BankCopy carrying one 0 forward took about 18)
Clr:	bit ovBk
	bpl ClrR
	lda ovLL,y
	ldx ovLH,y
	inx                     ; (empty, $FF: from $A000)
	bne @1
	txa
	inx
@1:	dex
	sta r0L
	txa
	clc
	adc #$A0
	sta r0H
	lda #0                  ; r1 = $C000 - r0 (0 for 8192 bytes: nothing)
	sec
	sbc r0L
	sta r1L
	lda #$C0
	sbc r0H
	sta r1H
	tya
	clc
	adc ovFirst
; (V1022) r1 bytes from r0 in RAM bank a zeroed: the ROM's memory_fill run
; with that bank mapped through FarGo (gJump's high byte $FE for the one
; call, with interrupts off: an interrupt's FARCALL goes through gJump too)
Fill:	phy
	sec
	sbc kBankBase
	php
	sei
	ldx #>k_memory_fill
	stx gJump+2
	ldx #<k_memory_fill
	stx gT
	stz gA
	jsr FarGo
	lda #$A0
	sta gJump+2
	plp
	ply
ClrR:	rts

; record 0's padding into the overlay banks (overwritten later)
Pad0:	lda #$A0
	sta kXA+1
	stz kXA
	lda ovFirst
	sta kXB
	ldy #0
	jsr Padded
	sec                     ; whole blocks - the length
	sbc RecLenL
	pha
	txa
	sbc RecLenH
	tax
	pla
Rd:	jsr CvtRead             ; (V268) CvtRead -> a, z: the bytes not read
	lda kXN                 ; (0 unless the file ended)
	ora kXN+1
	rts

; record y's length rounded up to whole 254-byte blocks -> a/x
Padded:	lda RecLenL,y
	sta kTmp
	lda RecLenH,y
	sta kTmp+1
	lda #0
	tax
@1:	clc                     ; a/x += 254, kTmp -= 254 while kTmp > 0
	adc #254
	bcc @2
	inx
@2:	pha
	lda kTmp
	sec
	sbc #254
	sta kTmp
	lda kTmp+1
	sbc #0
	sta kTmp+1
	pla
	bcc @r                  ; it went below 0
	ldy kTmp
	bne @1
	ldy kTmp+1
	bne @1
@r:	rts

; overlay y's place: kXB, kXA (y kept). Banked: its own bank's $A000; else
; after the records before it, from ovFirst's $A000 on (V561: the sum of
; their lengths, not kept in a table of 3 bytes a record)
OvWhere:
	stz kXA
	tya
	bit ovBk
	bmi @bk
	sty kTmp
	stz kXA+1
	stz kXB
	ldx #1
@s:	cpx kTmp
	bcs @e
	lda ovLH,x
	cmp #$FF
	beq @n
	lda kXA
	clc
	adc ovLL,x
	sta kXA
	lda kXA+1
	adc ovLH,x
	sta kXA+1
	bcc @n
	inc kXB
@n:	inx
	bra @s
@e:	lda kXA+1               ; bits 8-12 the address, 13-23 the bank
	lsr
	lsr
	lsr
	lsr
	lsr
	sta kTmp
	lda kXB
	asl
	asl
	asl
	ora kTmp
	tax
	lda kXA+1
	and #$1F
	bra @a
@bk:	tax
	lda #0
@a:	ora #$A0
	sta kXA+1
	txa
	clc
	adc ovFirst
	sta kXB
	rts

; a record, r7 address; x error. r7 = 0: nothing copied, a and r1L the RAM
; bank, r0 the address where the record is kept (banked overlays: $A000)
k_LoadOverlay:
	tay
	beq @inv
	cpy ovN
	bcs @inv
	lda ovLH,y
	cmp #$FF
	beq @inv
	jsr OvWhere
	MoveW kXA, r0
	lda r7L
	ora r7H
	bne @cp
	lda kXB
	sta r1L
	ldx #0
	rts
@cp:	MoveW r7, r1
	lda ovLL,y
	sta r2L
	lda ovLH,y
	sta r2H
	lda kXB
	sta r3L
	jsr CallerBank          ; (r7 at $A000-$BFFF: in the caller's bank)
	sta r3H
	jsr k_BankCopy
	ldx #0
	rts
@inv:	ldx #INV_RECORD
	rts

;---------------------------------------------------------------
; (V561) the desktop kept in free RAM banks (the header's note)
;---------------------------------------------------------------
.ifdef DIRTY_BANKS
DkKeep:	stz kDesk
DkHit:	rts
.else
; Start: the desktop that has just come from the card is kept, if its
; overlays are pure and banked; record 0 too, where banks are free for it
DkKeep:	bit kDesk
	bpl DkR
	stz kDesk
	bit dkM
	bvs DkR                 ; (nothing was read)
	bmi @copy               ; (its overlays were kept)
	stz dkV
	lda fileHeader + 143
	and #APPF_PURE | 1
	cmp #APPF_PURE | 1
	bne DkR
	lda ovN
	beq DkR
	lda ovNB                ; (V1025: the banks Vlir took)
	sta dkN
	lda ovFirst
	sta dkOv
	sta kDkLo
	ldx #>fileHeader
	clc
	jsr DkMeta
	clc
	jsr DkVars
	dec dkV
@copy:	stz kDkC
	jsr DkLen               ; record 0's banks: where the highest free
	lda r2H                 ; run of them is; none taken, none given up
	lsr                     ; for it
	lsr
	lsr
	lsr
	lsr
	ina
	ldx #$C0
	stx kDesk
	FARCALL k_BankAlloc
	stz kDesk
	cpx #0
	bne DkR
	sta kDkC
	clc
	jsr DkRec0
DkR:	rts

; Vlir: dkM for this load. The desktop asked for is the kept one (its
; directory entry and info block): its overlays' banks taken again; with
; the copy, LdVars and record 0 as the card's load left them
DkHit:	bit kDesk
	bpl DkR
	lda dkV
	beq DkR
	lda kDkLo
	beq DkR
	ldx #>DK_SCR
	sec
	jsr DkMeta
	ldx #0
@c:	lda fileHeader,x
	cmp DK_SCR,x
	bne DkR
	lda fileHeader + DK_META - 256,x
	cmp DK_SCR + DK_META - 256,x
	bne DkR
	inx
	bne @c
	lda kDkC                ; (BankAlloc gives the banks out: Tch)
	pha
	lda dkN
	FARCALL k_BankAlloc     ; (kDesk: from the top down)
	ply
	cpx #0
	bne DkR
	cmp dkOv
	beq @hit
	FARCALL k_BankFree      ; (another place: all of it from the card)
	rts
@hit:	sta kDkLo
	sty kDkC
	lda #$80
	sta dkM
	jsr IsEmu               ; (x16emu's console, for the gates: "DESK KEPT")
	bne @q
	ldx #<MsgKept
	ldy #>MsgKept
	jsr LogStr
@q:	lda kDkC
	beq DkR                 ; (no copy: record 0 from the card)
	sec
	jsr DkVars
	sec
	jsr DkRec0
	lda #$C0
	sta dkM
	rts

MsgKept: .byte 10, "DESK KEPT", 10, 0

; r2 = record 0's bytes (the info block's end less its load address)
DkLen:	lda fileHeader + O_GHEND_ADDR
	sec
	sbc fileHeader + O_GHST_ADDR
	sta r2L
	lda fileHeader + O_GHEND_ADDR + 1
	sbc fileHeader + O_GHST_ADDR + 1
	sta r2H
	rts

; the three parts, c clear to keep them, c set to bring them back: the
; directory entry and the info block (x: the page they are at, or go
; to) and LdVars from ovN on, in the kept overlays' first bank (record
; 0's, unused); record 0, in the copy's banks
DkMeta:	stx r1H
	stz r1L
	LoadW r2, DK_META
	lda #$A0
	bra DkOvB
DkVars:	LoadW r1, ovN
	LoadW r2, LdVarsEnd - ovN
	lda #>DK_VARS
DkOvB:	ldy dkOv
	bra DkCp
DkRec0:	php
	MoveW fileHeader + O_GHST_ADDR, r1
	jsr DkLen
	plp
	lda #$A0
	ldy kDkC
; r1 the other side (in this bank or below $A000), r2 the count; the kept
; side: page a of bank y, on into the next banks
DkCp:	sta r0H
	stz r0L
	sty r3L
	lda ram_bank
	sta r3H
	bcs @go
	ldx #1                  ; to keep: the sides change places
@x:	lda r0L,x
	ldy r1L,x
	sta r1L,x
	sty r0L,x
	dex
	bpl @x
	lda r3L
	ldy r3H
	sta r3H
	sty r3L
@go:	jmp k_BankCopy
.endif
