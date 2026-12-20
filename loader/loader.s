; Veranda: VERANDA.PRG (docs/PLAN.md 4.6)
;
; A BASIC line (10 SYS 2061), this loader and the resident core's image.
; The loader copies the resident core to $8800, shows the start screen's
; text phase (DECISIONS V620: Scene), reads VERANDA.SYS (the kernel bank
; images, 8 KB each) into the top KERNEL_BANKS RAM banks (V621: one OPEN,
; the build stamp from its first two bytes, the rest with MACPTR as LOAD
; reads it, the bar moving as the banks fill), copies the first
; KCOPY_BANKS into the banks below (their pristine copy, DECISIONS V50;
; bank C, the last, has none: V165), lowers MEMTOP below the copy and
; starts the kernel (bank S, Init), which shows the same scene at 640 x 480.

.include "kernel.inc"

.import kBankBase, kMemBanks, kMemTopX, kMemTopY, k_BankCopy
.import DispF, S_k_WRectangle, S_k_WFrameRectangle, S_k_WInvertRectangle, S_k_WRecoverRectangle
.import S_k_WImprintRectangle, S_k_WHorizontalLine, S_k_WInvertLine, S_k_WRecoverLine
.ifdef BENCH
.import BMark
.endif

.segment "LOADADDR"
	.word $0801

.segment "STUB"
	.word @next, 10         ; 10 SYS2061
	.byte $9E, "2061", 0
@next:	.word 0

.segment "CODE"

Start:
	ldx #BZP_LEN - 1        ; (V73) BASIC's zero page, for ToBASIC
@z:	lda BZP_START,x
	sta bzp,x
	dex
	bpl @z
	stz rom_bank            ; KERNAL ROM (Veranda runs with ROM bank 0)
	lda #0                  ; no LOAD messages on the text screen
	jsr k_setmsg
	sec
	jsr k_memtop            ; a = RAM banks (0: 256), x/y = MEMTOP
	; (V64) Veranda kept in memory (ToBASIC with TOBASIC_KEEP) left MEMTOP
	; at $8800 and RB: the banks it holds come back first (else each
	; start would lose 17)
	cpy #RB_TOPHI
	bne @m
	cpx #0
	bne @m
	sta ram_bank            ; (V1030) as RB's descriptor says it found it
	lda RB_BANKS            ; (bank GF above the kernel banks or not)
	ldx RB_BANKS+1
	ldy RB_BANKS+2
@m:	sta banks
	stx topX
	sty topY
	; (V1030) bank GF (the rectangles' fast rows: tools/kbuild.py) in the
	; top bank at 1 MB or more (128 banks; 0 is 256): programs lose one
	; bank of 107 or more there; at 512 KB they keep their 43 and bank G
	; draws the rectangles
	ldx #0
	cmp #128
	bcs @f
	cmp #0
	bne @g
@f:	inx
@g:	stx fast
	sec
	sbc #KERNEL_BANKS
	sec
	sbc fast
	sta base
	; the resident core: clear $8800-$9EFF, copy the image
	.assert RESIDENT_SIZE = $1700, error, "the clear loop: 23 pages, up to $9EFF"
	LoadW kPtr, RESIDENT
	ldx #>RESIDENT_SIZE
	ldy #0
	tya
@clr:	sta (kPtr),y
	iny
	bne @clr
	inc kPtr+1
	dex
	bne @clr
	LoadW kPtr, Image
	LoadW kPtr2, RESIDENT
	ldx #>(ImageEnd - Image + 255)
	ldy #0
@cp:	lda (kPtr),y
	sta (kPtr2),y
	iny
	bne @cp
	inc kPtr+1
	inc kPtr2+1
	dex
	bne @cp
	lda base
	sta kBankBase
	lda banks
	sta kMemBanks
	lda topX
	sta kMemTopX
	lda topY
	sta kMemTopY
	lda fast                ; (V1030) bank GF: the rectangles' stubs to it
	beq @gf0
	ldx #GFN * 2 - 2
@pf:	lda GfStub,x
	sta kPtr
	lda GfStub+1,x
	sta kPtr+1
	ldy #1
	lda #<DispF
	sta (kPtr),y
	iny
	lda #>DispF
	sta (kPtr),y
	dex
	dex
	bpl @pf
@gf0:
.ifdef BENCH
	lda #'1'                ; (the speed bench: the loader's stages)
	jsr BMark
.endif
	jsr Scene               ; (V620) the start screen, its text phase
.ifdef BENCH
	lda #'3'
	jsr BMark
.endif
	; VERANDA.SYS into the kernel banks (V621: as LOAD reads it, MACPTR
	; as much as the card gives at a time; the bar after each read)
	lda base
	sta ram_bank
	jsr Stamped             ; (V280) VERANDA.SYS of this VERANDA.PRG's build?
	bcc @rd0                ; (c set, a: 0 not found, 1 another build)
	jmp @no
@rd0:	LoadW kPtr, $A000
	lda #KERNEL_BANKS       ; (V1030) the banks it fills: bank GF's too, or
	clc                     ; not (its image last in the file)
	adc fast
	sta nB
@rd:	jsr Room                ; (as much as the device gives: up to 512; less
	bcs @done               ; before a bank that is not read)
	ldx kPtr
	ldy kPtr+1
	clc
	jsr k_macptr            ; (on into the next bank at $C000)
	bcs @slow
	txa
	adc kPtr
	sta kPtr
	tya
	adc kPtr+1
@wr:	cmp #$C0                ; (LOAD's fix-up: the address in $A000-$BFFF)
	bcc @w1
	sbc #$20
	bra @wr
@w1:	sta kPtr+1
	jsr LdBar
.ifdef SPL_STOP_LD
	lda ram_bank            ; (gate start's test loader: the end, with a
	sec                     ; dump, after 5 banks)
	sbc base
	cmp #5
	bcc @t5
	LoadB EMU_SAVE_ON_EXIT, 1
	jmp $FFFF
@t5:
.endif
	jsr k_readst
	and #$40                ; EOI: all read
	beq @rd
	bra @done
@slow:	jsr k_chrin             ; (a device without MACPTR: a byte at a time)
	sta (kPtr)
	inc kPtr
	bne @s1
	inc kPtr+1
	lda kPtr+1
	cmp #$C0
	bne @s1
	lda #$A0
	sta kPtr+1
	inc ram_bank
	jsr LdBar
	jsr Filled              ; (V1030: not past the banks it fills)
	beq @done
@s1:	jsr k_readst
	and #$40
	beq @slow
@done:	jsr Close
.ifdef BENCH
	lda #'2'
	jsr BMark
.endif
	lda base                ; BASIC's zero page into bank T (V73: before
	clc                     ; the copy, which keeps it)
	adc #BANK_T
	sta ram_bank
	ldx #BZP_LEN - 1
@b:	lda bzp,x
	sta RBI_BZP,x
	dex
	bpl @b
	; their pristine copy in the KCOPY_BANKS banks below them (the panic
	; box puts them back: DECISIONS V50)
	LoadW r0, $A000
	LoadW r1, $A000
	LoadW r2, KB_HALF * $2000   ; (in two parts: 9 banks are 72 KB, past r2)
	lda base
	sta r3L
	sec
	sbc #KCOPY_BANKS
	sta r3H
	jsr k_BankCopy
	lda #LD_COPY            ; (V622)
	jsr BarTo
	lda r3L                 ; the second half
	clc
	adc #KCOPY_BANKS / 2
	sta r3L
	lda r3H
	clc
	adc #KCOPY_BANKS / 2
	sta r3H
	jsr k_BankCopy
	lda #SPL_LOADER         ; (V622) where the kernel's start shows the bar
	jsr BarTo
	; BASIC must not use the kernel's banks or the copy
	lda base
	sec
	sbc #KCOPY_BANKS
	ldx topX
	ldy topY
	clc
	jsr k_memtop
.ifdef BENCH
	lda #'4'
	jsr BMark
.endif
	lda #0                  ; (not the resume from BASIC, V64)
	FARCALL k_Init          ; the kernel: does not return
@no:	pha                     ; (V620) the text screen as it was, then why
	jsr TextBack
	pla
	bne @stamp
	LoadW kPtr, MsgErr
	bra @say
@stamp:	LoadW kPtr, MsgStamp
@say:	ldy #0
@1:	lda (kPtr),y
	beq @2
	jsr k_chrout
	iny
	bne @1
@2:
.ifdef SPL_STOP_LD
	LoadB EMU_SAVE_ON_EXIT, 1       ; (gate start's test loader: the
	jmp $FFFF                       ; message, a dump)
.endif
	rts

;---------------------------------------------------------------
; (V280) VERANDA.SYS's build stamp, its two header bytes, against this
; VERANDA.PRG's (tools/kbuild.py writes both): an update cut short
; between the two leaves one of each build, and the kernel is not
; started then. V621: the file opened once (channel 2, its bytes from the
; first), left open after them for the banks. c clear: the same; c set:
; a = 0 not found, 1 another build (closed)
;---------------------------------------------------------------
Stamped:
	lda #SysNameEnd - SysName
	ldx #<SysName
	ldy #>SysName
	jsr k_setnam
	lda #2
	ldx #8
	ldy #2
	jsr k_setlfs
	jsr k_open
	bcs @nf
	ldx #2
	jsr k_chkin
	bcs @nf
	jsr k_chrin
	sta hdr
	jsr k_chrin
	sta hdr+1
	jsr k_readst            ; (not found: the first reads fail)
	bne @nf
	lda hdr                 ; (V291: carry set after the compares, not
	cmp Stamp               ; before: cmp sets it from the bytes' order,
	bne @no                 ; and a header byte below the stamp's read
	lda hdr+1               ; as the same)
	cmp Stamp+1
	bne @no
	clc
	rts
@nf:	jsr Close
	lda #0
	sec
	rts
@no:	jsr Close
	lda #1
	sec
	rts

Close:	jsr k_clrchn
	lda #2
	jmp k_close

;---------------------------------------------------------------
; (V620) the start screen's text phase, the same picture as the kernel's
; first at 640 x 480 (kernel/res/splash.s), so that the change to the
; bitmap does not show: the KERNAL's text screen (its map, its 1 bpp
; cells) at scale 1 (80 x 60 cells of 8 x 8 pixels); palette entry 0 (the
; backdrop: every cell's paper is 0, transparent) Sunroom's sage, entry 1
; its ink; "Veranda" in cells 36-42 of rows 26 and 27 (cells $84-$91:
; the kernel's word in the UI font, bold, pixel for pixel: SplWord, gate
; start compares them), the bar's frame in row 30, cells 24-55, one a
; column (cells $80-$83: its left end, its middle, its right end, a
; column filled). Built with the layers off, in whatever font the KERNAL
; has loaded (no switch: ISO's clears the screen, 30 ms). Kept for the
; error path: palette entries 0 and 1, the scale, the layers. The glyphs
; and the map are the KERNAL's: SysInit's ISO switch (or the error path's
; PETSCII one) loads the font again
;---------------------------------------------------------------
SPL_WCOL = SPL_WX / 8           ; "Veranda": cells 36-42, rows 26-27
SPL_WROW = (SPL_WB - 12) / 8
SPL_BCOL = SPL_X / 8            ; the bar: cells 24-55, row 30
SPL_BROW = (SPL_Y - 2) / 8
.assert (SPL_Y - 2) .mod 8 = 0, error, "the bar's frame: one cell row"

Scene:
	stz VERA_CTRL
	lda VERA_DC_VIDEO
	sta oVideo
	lda VERA_DC_HSCALE
	sta oScale
	lda VERA_DC_VSCALE
	sta oScale+1
	jsr Pal0                ; entries 0 and 1 kept, then sage and the ink
	ldx #0
@pk:	lda VERA_DATA0
	sta oPal,x
	inx
	cpx #4
	bne @pk
	jsr Pal0
	lda #<SPL_PAPER
	sta VERA_DATA0
	lda #>SPL_PAPER
	sta VERA_DATA0
	lda #<SPL_INK
	sta VERA_DATA0
	lda #>SPL_INK
	sta VERA_DATA0
	lda oVideo              ; the layers off: the sage backdrop alone
	and #%10001111
	sta VERA_DC_VIDEO
	; the map: its base, its rows' length (32 << w cells, 2 bytes each)
	lda VERA_L1_MAPBASE     ; (address bits 16-9)
	asl
	sta mapM
	lda #0
	rol
	sta mapH
	lda VERA_L1_CONFIG
	lsr
	lsr
	lsr
	lsr
	and #3
	clc
	adc #6
	sta rowSh
	; the cells: rows 0-59, columns 0-79, a space with paper 0, ink 1
	ldy #59
@r:	ldx #0
	phy
	jsr Cell
	ldx #80
@c:	lda #' '
	sta VERA_DATA0
	lda #$01
	sta VERA_DATA0
	dex
	bne @c
	ply
	dey
	bpl @r
	; the glyphs: the bar's four, the word's fourteen
	lda VERA_L1_TILEBASE    ; (address bits 16-11)
	asl
	and #$F8
	sta tileM
	lda VERA_L1_TILEBASE
	asl
	lda #0
	rol
	sta tileH
	lda #$80                ; cells $80-$91
	jsr Glyph
	ldx #0
@b:	lda BarGl,x
	sta VERA_DATA0
	inx
	cpx #32 + 14 * 8
	bne @b
	; the word, the bar's frame
	ldy #SPL_WROW
	lda #$84
	jsr Word
	ldy #SPL_WROW + 1
	lda #$84 + 7
	jsr Word
	ldx #SPL_BCOL
	ldy #SPL_BROW
	jsr Cell
	ldx #SPL_N
	lda #$80
@f:	sta VERA_DATA0
	ldy #$01
	sty VERA_DATA0
	lda #$81
	cpx #3
	bcs @f1
	lda #$82
@f1:	dex
	bne @f
	lda #128                ; scale 1, then the text layer on
	sta VERA_DC_HSCALE
	sta VERA_DC_VSCALE
	lda oVideo
	and #%10001111
	ora #%00100000
	sta VERA_DC_VIDEO
	rts

; the word's row y: cells a .. a + 6 from cell SPL_WCOL
Word:	pha
	ldx #SPL_WCOL
	jsr Cell
	pla
	ldy #7
@t:	sta VERA_DATA0
	ldx #$01
	stx VERA_DATA0
	ina
	dey
	bne @t
	rts

; port 0 at palette entry 0, increment 1
Pal0:	stz VERA_ADDR_L
	lda #>VRAM_PALETTE
	sta VERA_ADDR_M
	lda #^VRAM_PALETTE | VERA_INC1
	sta VERA_ADDR_H
	rts

; port 0 at glyph a, increment 1
Glyph:	stz kTmp+1
	asl
	rol kTmp+1
	asl
	rol kTmp+1
	asl
	rol kTmp+1
	sta VERA_ADDR_L
	lda kTmp+1
	clc
	adc tileM
	sta VERA_ADDR_M
	lda tileH
	adc #0
	ora #VERA_INC1
	sta VERA_ADDR_H
	rts

; port 0 at cell x, row y of the map, increment 1
Cell:	sty kTmp
	stz kTmp+1
	ldy rowSh
@s:	asl kTmp
	rol kTmp+1
	dey
	bne @s
	txa
	asl                     ; (c clear: x below 128)
	adc kTmp
	sta VERA_ADDR_L
	lda kTmp+1
	adc mapM
	sta VERA_ADDR_M
	lda mapH
	adc #0
	ora #VERA_INC1
	sta VERA_ADDR_H
	rts

; the bar's columns filled up to a (bars: how many are)
BarTo:	cmp bars
	beq @r
	bcc @r
	pha
	lda bars
	clc
	adc #SPL_BCOL
	tax
	ldy #SPL_BROW
	jsr Cell
	lda #$83
	sta VERA_DATA0
	inc bars
	pla
	bra BarTo
@r:	rts

; (V1030) the next read's count (a; 0: as much as the device gives, up
; to 512), less in the last bank to fill: nothing past it (at 512 KB the
; bank above the kernel's is not RAM); c set when it is full
Room:	jsr Filled
	bcs @r                  ; (c set: all filled)
	ina
	cmp nB
	bne @0
	lda kPtr+1              ; the last: $C000 - kPtr bytes left
	cmp #$BE
	bcc @0                  ; (512 or more)
	lda #0
	sec
	sbc kPtr
	tax
	lda #$C0
	sbc kPtr+1
	beq @x                  ; (under 256: that many)
	ldx #255
@x:	txa
	clc
	rts
@0:	lda #0
	clc
@r:	rts

; a = the banks filled (ram_bank - base), compared with nB (2 MB: base +
; nB is 256, bank 0)
Filled:	lda ram_bank
	sec
	sbc base
	cmp nB
	rts

; (V1030) the stubs that go to bank GF (tools/kbuild.py's GF_ROUTE)
GfStub:	.word S_k_WRectangle, S_k_WFrameRectangle, S_k_WInvertRectangle, S_k_WRecoverRectangle
	.word S_k_WImprintRectangle, S_k_WHorizontalLine, S_k_WInvertLine, S_k_WRecoverLine
GFN = (* - GfStub) / 2

; (V622) the bar as VERANDA.SYS's banks fill: how many are (ram_bank -
; base, 0-10) to columns, by the times measured
LdBar:	lda ram_bank
	sec
	sbc base
	cmp #KERNEL_BANKS + 1
	bcc @1
	lda #KERNEL_BANKS
@1:	tax
	lda LdCells,x
	bra BarTo

; (V620) the text screen as it was before the start screen (VERANDA.SYS
; not found, or not of this build): palette entries 0 and 1, the scale,
; PETSCII (the ROM's font again: the screen cleared in BASIC's colours),
; the layers
TextBack:
	stz VERA_CTRL
	jsr Pal0
	ldx #0
@p:	lda oPal,x
	sta VERA_DATA0
	inx
	cpx #4
	bne @p
	lda oScale
	sta VERA_DC_HSCALE
	lda oScale+1
	sta VERA_DC_VSCALE
	lda #$8F
	jsr k_chrout
	lda oVideo
	sta VERA_DC_VIDEO
	rts

banks:	.byte 0
topX:	.byte 0
topY:	.byte 0
base:	.byte 0
fast:	.byte 0                 ; (V1030) 1: bank GF in the top bank
nB:	.byte 0                 ; the banks VERANDA.SYS fills
bzp:	.res BZP_LEN
hdr:	.res 2
oVideo:	.byte 0                 ; (V620) for the error path
oScale:	.res 2
oPal:	.res 4
mapM:	.byte 0                 ; the text map: address bits 15-8, 16
mapH:	.byte 0
rowSh:	.byte 0                 ; a map row's bytes: 1 << rowSh
tileM:	.byte 0                 ; the font: address bits 15-8, 16
tileH:	.byte 0
bars:	.byte 0                 ; the bar's columns filled

LD_COPY = 7                     ; (V622) columns after the copy's first half
LdCells: .byte 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6   ; (V622) after 0-10 banks
BarGl:	.byte $FF, $FF, $C0, $C0, $C0, $C0, $FF, $FF     ; $80 the bar's left end,
	.byte $FF, $FF, 0, 0, 0, 0, $FF, $FF             ; $81 its middle,
	.byte $FF, $FF, 3, 3, 3, 3, $FF, $FF             ; $82 its right end,
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF     ; $83 a column filled
; $84-$91: the kernel's "Veranda" (the UI font, bold, at SPL_WX, baseline
; SPL_WB), cells 36-42 of row 26, then of row 27 (gate start checks it)
SplWord:
	.byte $00, $00, $00, $00, $06, $06, $03, $03
	.byte $00, $00, $00, $00, $18, $18, $30, $31
	.byte $00, $00, $00, $00, $00, $00, $00, $E7
	.byte $00, $00, $00, $00, $00, $00, $00, $CF
	.byte $00, $00, $00, $00, $00, $00, $00, $3E
	.byte $00, $00, $00, $00, $06, $06, $06, $3E
	.byte $00, $00, $00, $00, $00, $00, $00, $78
	.byte $03, $01, $01, $00, $00, $00, $00, $00
	.byte $33, $E3, $E3, $C3, $C1, $00, $00, $00
	.byte $37, $F6, $06, $36, $E6, $00, $00, $00
	.byte $01, $0F, $19, $1B, $0F, $00, $00, $00
	.byte $BB, $B3, $B3, $B3, $B3, $00, $00, $00
	.byte $66, $66, $66, $66, $3E, $00, $00, $00
	.byte $0C, $7C, $CC, $DC, $7C, $00, $00, $00
SysName:	.byte "VERANDA.SYS"
SysNameEnd:
MsgErr:		.byte "VERANDA.SYS NOT FOUND", 13, 0
MsgStamp:	.byte 13, "VERANDA.PRG AND VERANDA.SYS ARE NOT OF ONE BUILD", 13
		.byte "(AN UPDATE CUT SHORT?). TO PUT THE OLD SYSTEM FILES BACK:", 13
		.byte "LOAD", $22, "RESCUE", $22, " AND RUN, IN THIS FOLDER.", 13, 0

.assert ImageEnd - Image <= RESIDENT_SIZE, error, "the resident core is too big"

.segment "IMAGE"
Image:
	.incbin "resident.bin"
ImageEnd:

; (V280) the build stamp, VERANDA.PRG's last two bytes (tools/kbuild.py:
; the CRC-32 of the resident core and the kernel banks, its low 16 bits;
; VERANDA.SYS's header bytes are the same)
.segment "STAMP"
Stamp:	.word STAMP
