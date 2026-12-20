; Veranda resident core: small calls that need no bank

.include "kernel.inc"

.import kFx
.export ModeClear, k_Unsupported, k_GetVersion, k_LogText, IsEmu, kNotEmu, LogStr, LogNL, k_DrawLine, k_DrawPoint

VERSION_MAJOR = 0
VERSION_MINOR = 1

.segment "CODE"

; a dropped GEOS call (docs/API.md): x = UNSUPPORTED, c set
k_Unsupported:
	ldx #UNSUPPORTED
	sec
	rts

; a = API level, x.y = the version
k_GetVersion:
	lda #API_LEVEL
	ldx #VERSION_MAJOR
	ldy #VERSION_MINOR
	rts

; r0 = a 0-terminated string: a line on the emulator's console
k_LogText:
	jsr IsEmu
	bne @r
	ldx r0L
	ldy r0H
	jsr LogStr
	bra LogNL
@r:	rts

; z set when running in x16emu (a destroyed): bank S's EmuCheck read the
; emulator's detection bytes once, at the start (V106: on hardware
; $9FB0-$9FBF is an expansion card's, IO5; nothing else of it is touched
; there, and not even that later); kNotEmu 0 in x16emu
IsEmu:	lda kNotEmu
	rts

.segment "DATA"
kNotEmu: .byte 1
.segment "CODE"

; x/y = string (low/high): to the console (destroys a, y, kPtr)
LogStr:
	stx kPtr
	sty kPtr+1
	ldy #0
@1:	lda (kPtr),y
	beq @2
	sta EMU_STDOUT
	iny
	bne @1
@2:	rts

LogNL:
	lda #10
	sta EMU_STDOUT
	rts

;---------------------------------------------------------------
; ModeClear (bank S's SysInit, SetVideoMode): both screens to paper,
; $00000 .. VRAM_BG + 38400 (75 KB). a kept; x = 0, c clear.
; (V920) With VERA FX (kFx bit 7) its cache writes, 4 bytes a write,
; interrupts off meanwhile as for the kernel's fills (kernel/g/xfx.s):
; about 13 ms where the byte loop takes 50, at every program's start and
; the desktop's. In the core: bank S had no room for it.
;---------------------------------------------------------------
ModeClear:
	stz VERA_CTRL
	stz VERA_ADDR_L
	stz VERA_ADDR_M
	ldx #VERA_INC1
	stx VERA_ADDR_H
	.assert VRAM_BG + 38400 - VRAM_FG = 75 * 1024, error, "both screens: 75 KB"
	ldy #75                 ; 75 passes of 1 KB: 256 x 4 bytes, or with
	stz kTmp                ; FX 64 x 4 writes of 4
	php
.ifndef SAVER_PERF              ; (gate saver's test kernel: the byte loop, for its room)
	bit kFx
	bpl @l
	sei
	ldx #2 << 1             ; DCSEL 2: FX_CTRL, cache writes
	stx VERA_CTRL
	ldx #$40
	stx VERA_FX_CTRL
	ldx #6 << 1             ; DCSEL 6: the cache, 0
	stx VERA_CTRL
	ldx #3
@c:	stz VERA_FX_CACHE,x
	dex
	bpl @c
	stz VERA_CTRL
	ldx #$30                ; increment 4
	stx VERA_ADDR_H
	ldx #64
	stx kTmp
.endif
@l:	ldx kTmp
@b:	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	dex
	bne @b
	dey
	bne @l
.ifndef SAVER_PERF
	ldx kTmp                ; (64: FX)
	beq @e
	ldx #2 << 1             ; FX off
	stx VERA_CTRL
	stz VERA_FX_CTRL
	stz VERA_CTRL
	ldx #VERA_INC1 | 1      ; (as the byte loop leaves it: $12C00, step 1)
	stx VERA_ADDR_H
@e:
.endif
	plp
	ldx #0
	clc
	rts

.ifdef BENCH
; (V560, the speed bench's test kernel: tools/speed_bench.sh) a mark on the
; emulator's console, "@<a><the cycle counter: 4 bytes in hex, low byte
; first>" (V920: shorter, for the room); a, x, y changed. BIdle (V920): 1 when
; StartAppl ran, the main loop's next pass marks "@I"
.export BMark, BIdle
BENCH_STEP = $9EFF              ; the bench shell's step (the core's last byte)
BIdle:	.byte 0
BMark:	ldx #'@'                ; (V920: x, y changed: its callers do not need
	stx EMU_STDOUT          ; them; no newline after it)
	sta EMU_STDOUT
	ldx #0
@b:	lda EMU_CLOCK,x         ; (the first latches)
	pha
	lsr
	lsr
	lsr
	lsr
	jsr @d
	pla
	and #$0F
	jsr @d
	inx
	cpx #4
	bne @b
	rts
@d:	cmp #10
	bcc @1
	adc #'A' - '0' - 10 - 1
@1:	adc #'0'
	sta EMU_STDOUT
	rts
.endif

; the classic calls that take flags: N set recover, else C set ink, C clear
; paper. The flags would not survive the bank gate: a = the wide mode.
k_DrawLine:
	jsr FlagMode
	FARCALL DrawLineA
	rts
k_DrawPoint:
	jsr FlagMode
	FARCALL DrawPointA
	rts
FlagMode:
	php
	pla
	bmi @rec
	and #1                  ; DRAW_INK or DRAW_ERASE
	rts
@rec:	lda #DRAW_RECOVER
	rts
