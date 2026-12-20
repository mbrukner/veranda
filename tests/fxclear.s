; gate fx (DECISIONS V920): SetVideoMode's clear of both screens (the
; core's ModeClear: VERA FX cache writes, or the byte loop with -D NOFX).
; VRAM $00000-$12FFF filled with $A5 through port 0, then SetVideoMode
; (640 x 480); the console gets "CLEAR <cycles>" (hex, the emulator's
; counter around the call) and "CLEAR ADDR <ADDR_H>"; then the VRAM dump:
; $00000-$12BFF (both screens) must be 0, $12C00-$12FFF (VRAM_TILEPAL's
; first KB, past the screens) still $A5.

.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.segment "CODE"

Start:	stz VERA_CTRL
	stz VERA_ADDR_L
	stz VERA_ADDR_M
	LoadB VERA_ADDR_H, VERA_INC1
	lda #$A5
	ldy #$13 * 4            ; $13000 bytes: 76 x 1 KB
	ldx #0
@f:	sta VERA_DATA0
	sta VERA_DATA0
	sta VERA_DATA0
	sta VERA_DATA0
	dex
	bne @f
	dey
	bne @f
	jsr Clock
	ldx #3
@k:	lda clk,x
	sta clk0,x
	dex
	bpl @k
	lda #MODE_640x480
	jsr SetVideoMode
	lda VERA_ADDR_H
	sta adh
	jsr Clock
	sec                     ; clk -= clk0
	ldx #0
	ldy #4
@s:	lda clk,x
	sbc clk0,x
	sta clk,x
	inx
	dey
	bne @s
	LoadW r0, Msg
	jsr Out
	ldx #3
@h:	lda clk,x
	jsr Hex
	dex
	bpl @h
	LoadW r0, Msg2
	jsr Out
	lda adh
	jsr Hex
	lda #10
	sta EMU_STDOUT
	jmp $FFFF

; the emulator's cycle counter into clk (the first read latches)
Clock:	ldx #0
@1:	lda EMU_CLOCK,x
	sta clk,x
	inx
	cpx #4
	bne @1
	rts

Out:	ldy #0
@1:	lda (r0),y
	beq @2
	sta EMU_STDOUT
	iny
	bne @1
@2:	rts

Hex:	pha
	lsr
	lsr
	lsr
	lsr
	jsr @d
	pla
	and #$0F
@d:	cmp #10
	bcc @1
	adc #'A' - '0' - 10 - 1
@1:	adc #'0'
	sta EMU_STDOUT
	rts

.segment "RODATA"
Msg:	.byte 10, "CLEAR ", 0
Msg2:	.byte 10, "CLEAR ADDR ", 0

.segment "BSS"
clk:	.res 4
clk0:	.res 4
adh:	.res 1
