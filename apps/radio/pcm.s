; pcm.s -- Veranda Radio's internet radio (DECISIONS V960-V979): the
; sound Veranda Zimodem's AT+VMP3 makes from a station's MP3 stream (IMA
; ADPCM, 504 samples in each 256-byte block), decoded into VERA's PCM
; FIFO as 16-bit mono samples at VERA's rate (21: 8,010.9 Hz; V1090, over
; the modem's fast link, 42: 16,021.7 Hz).
;
; The ring: pcm_nb RAM banks from pcm_bank (8, or 4 when there are not 8),
; pages $AA-$BF of each (22 a bank, 176 in all: 5.5 s at 16 kHz), a block a
; page, written by the main loop (inet.c: pcm_head counts the pages
; written, pcm_tail the pages decoded, both 8-bit: the difference is the
; ring's fill). Pages $A0-$A9 of every ring bank hold the decoder (overlay
; 4, copied there by inet.c), so that the decoder runs from the bank whose
; page it reads and carries on in the next bank's copy (the same bytes at
; the same address) when the ring moves on to it.
;
; Fed from the interrupt: PcmIrq is the program's intFirstVector while a
; station plays (vrnet's SerIrq first, then the decoder): every VERA line
; interrupt of SerIrq's grid (17 a frame) and the frame's own, so the
; FIFO is fed while the main loop is held (a dialog box, a directory, a
; redraw: V52's reason). (V1091) The FIFO is kept full (4 KB: 128 ms of
; sound at 16 kHz, 256 at 8; a quarter until then): each interrupt decodes
; until AUDIO_CTRL's bit 7 says full, at most pcm_n samples (32 at 16 kHz,
; where VERA takes 15 between two of them; 10 at 8 kHz, so that vrnet's
; polls keep their rhythm). The fast link's answers hold the interrupts
; off for 23 ms, 8 times a second at 16 kHz (V1102): the FIFO gives some 370 samples meanwhile,
; made up over the next dozen interrupts. VERA takes a byte less than the
; FIFO's 4,096, so the last sample's high byte finds it full: that byte is
; the next interrupt's first (pcm_half). (Waiting here for VERA to take a
; sample made room for one more, and so on to pcm_n: half the CPU.) The ring empty at a block's start: pcm_dry counts it and the
; decoder waits (the main loop buffers again).
;
; The decode: IMA ADPCM as the firmware's (veranda-zimodem's
; src/vmp3/vmp3.c, host/vmp3model.py): a block's first 4 bytes the
; predictor (16-bit) and the step index, then 252 bytes of codes, the low
; nibble first; each code's difference from imatab.inc (16 tables: low
; and high bytes for each magnitude, by step index), added or taken away
; with the overflow flag clamping to $7FFF/$8000, the index moved by
; IMA's table and held to 0-88; the predictor is the sample (16 bits:
; 35 dB against the decoder's own output where 8 bits gave 29).
;
; MIT licence (see LICENSE).

.include "x16hw.inc"

.export _pcm_on, _pcm_bank, _pcm_head, _pcm_tail, _pcm_dry, _pcm_n, _pcm_nb, _pcm_pages
.export _pcm_cb, _pcm_tp, _pcm_y, _pcm_half, _pcm_full, _pcm_live, _pcm_empty, _pcm_raw
.export _pcm_irq, PcmStop
.import _SerIrq, _st_ticks, _eng_ticks

PCM_P0 = $AA                    ; the ring's first page in each bank

.segment "ZEROPAGE"             ; (the interrupt's own: some 25 cycles a sample fewer)
pp:	.res 2                  ; the page being decoded
pcm_pl:	.res 1                  ; the predictor
pcm_ph:	.res 1
ix:	.res 1                  ; the step index
cur:	.res 1                  ; the byte being decoded
nib:	.res 1                  ; 0: the byte's low nibble next, 1: its high one
cnt:	.res 1                  ; samples left this interrupt
fr:	.res 1

.segment "BSS"
_pcm_on:	.res 1          ; the decoder feeds the FIFO
_pcm_bank:	.res 1          ; the ring's first bank (0: none)
_pcm_nb:	.res 1          ; its banks
_pcm_pages:	.res 1          ; its pages
_pcm_head:	.res 1          ; pages written (the main loop's)
_pcm_tail:	.res 1          ; pages decoded
_pcm_dry:	.res 1          ; times the ring was empty at a block's start
_pcm_n:		.res 1          ; samples an interrupt at most
_pcm_cb:	.res 1          ; the bank being decoded ...
_pcm_tp:	.res 1          ; ... its page ...
_pcm_y:		.res 1          ; ... the next byte (0: the block's start)
_pcm_half:	.res 1          ; a sample's low byte is in the FIFO, its high byte not yet
_pcm_full:	.res 1          ; (V1104) 1: an interrupt left the FIFO full (hq.c clears it after an answer)
_pcm_live:	.res 1          ; (V1104) 1: VERA plays (its rate set)
_pcm_empty:	.res 1          ; (V1104) interrupts that found the FIFO empty while VERA played
_pcm_raw:	.res 1          ; (V1105) 1: PCM8 or PCM16, the page's bytes as they are (pcm_n: bytes, not samples)
.ifdef RD_TEST
.export _pcm_empty_at
_pcm_empty_at:	.res 2          ; (the gate's: eng_ticks at the first)
.endif

.segment "CODE"

; the interrupt: vrnet's SerIrq (its line interrupt and the UART), then
; the decoder (the bank it reads mapped, the interrupted code's put back).
; (V1091) The decoder may take half the time to the next line interrupt: a
; line that has come meanwhile is taken here (SerIrq once more), since the
; kernel takes an interrupt that leaves VERA something pending for the
; frame's and does the whole frame's work (the mouse, the timers: they ran
; at twice their speed); a frame that has come meanwhile is counted.
_pcm_irq:
	lda VERA_ISR
	and #$01
	sta fr                  ; (1: the frame's own, which SerIrq counts now)
	jsr _SerIrq
	lda _pcm_on
	beq @x
	lda ram_bank
	pha
	lda _pcm_cb
	sta ram_bank
	jsr PcmDec
	pla
	sta ram_bank
	lda fr
	bne @x
	lda VERA_ISR
	and #$03
	beq @x
	jmp _SerIrq             ; (c set)
@x:	sec
	rts

; nothing more into the FIFO; the DAC held, the FIFO emptied (eng_stop)
PcmStop:
	stz _pcm_on
	stz _pcm_half
	stz AUDIO_RATE
	lda #$80
	sta AUDIO_CTRL
	rts

;---------------------------------------------------------------- overlay 4
; At $A000 of every ring bank (inet.c copies it there): PcmDec first.
.segment "OVERLAY4"

PcmDec:
	bit AUDIO_CTRL          ; (V1104: b6, the FIFO empty: an underrun, counted)
	bvc @f
	lda _pcm_live
	beq @f
.ifdef RD_TEST
	lda _pcm_empty
	bne @e
	lda _eng_ticks
	sta _pcm_empty_at
	lda _eng_ticks+1
	sta _pcm_empty_at+1
@e:
.endif
	inc _pcm_empty
@f:	lda _pcm_n
	sta cnt
	stz pp
	lda _pcm_tp
	sta pp+1
	ldy _pcm_y
	lda _pcm_raw
	beq @ima
	jmp Raw
@ima:
	lda _pcm_half
	bne Half
	tya
	bne Loop
Start:	lda _pcm_head           ; a block's start (y 0): is there one?
	cmp _pcm_tail
	bne @hdr
	inc _pcm_dry
	bra Out                 ; (this block's start again next time)
@hdr:	lda (pp),y              ; the predictor
	sta pcm_pl
	iny
	lda (pp),y
	sta pcm_ph
	iny
	lda (pp),y
	cmp #89
	bcc @i
	lda #88
@i:	sta ix
	ldy #4
	stz nib
Loop:	bit AUDIO_CTRL          ; (b7: the FIFO full)
	bmi Full
	lda nib
	bne @hi
	inc nib
	lda (pp),y
	sta cur
	and #$0F
	asl a
	tax
	jmp (Hand,x)
@hi:	stz nib
	iny                     ; (the byte's both codes done)
	lda cur
	and #$F0
	lsr a
	lsr a
	lsr a
	tax
	jmp (Hand,x)
Full:	lda #1
	sta _pcm_full
Out:	sty _pcm_y
	rts

Half:	bit AUDIO_CTRL          ; (the last interrupt's sample, its high byte)
	bmi Full
	stz _pcm_half
	bra High

; after a code: the sample into the FIFO (low byte first; no room for the
; high one: the next interrupt's), the page done: the next one
Tail:	bit AUDIO_CTRL
	bpl High
	inc _pcm_half
	bra Full
High:	lda pcm_ph
	sta AUDIO_DATA
	cpy #0
	beq @p
	dec cnt
	bne Loop
	bra Out
@p:	jsr Next
	ldy #0
	dec cnt
	bne Start
	bra Out

; (V1105) PCM8 and PCM16: the page's bytes into the FIFO as they come
; (8-bit samples, or 16-bit ones low byte first: VERA pairs them in the
; order written, the FIFO emptied at the start, so a byte that finds the
; FIFO full is simply the next interrupt's first); 20 cycles a byte
Raw:	tya
	bne @l
@s:	lda _pcm_head           ; a page's start: is there one?
	cmp _pcm_tail
	bne @l
	inc _pcm_dry
	bra Out
@l:	bit AUDIO_CTRL
	bmi Full
	lda (pp),y
	sta AUDIO_DATA
	iny
	beq @p
	dec cnt
	bne @l
	bra Out
@p:	jsr Next
	dec cnt
	bne @s
	bra Out

; the ring's next page: in this bank, or the next bank's first (mapped
; here: the code goes on in its copy there)
Next:	inc _pcm_tail
	inc _st_ticks           ; (the pages played: inet.c's time)
	bne @t
	inc _st_ticks+1
	bne @t
	inc _st_ticks+2
@t:	lda _pcm_tp
	inc a
	cmp #$C0
	bcc @s
	lda _pcm_cb
	inc a
	sec
	sbc _pcm_bank
	cmp _pcm_nb
	bcc @b
	lda #0
@b:	clc
	adc _pcm_bank
	sta _pcm_cb
	sta ram_bank
	lda #PCM_P0
@s:	sta _pcm_tp
	sta pp+1
	rts

; a code's handler: m its magnitude, neg its sign: the predictor moved, its
; low byte into the FIFO; the index moved by IMA's table, held to 0-88
.macro HAND m, neg
	.local @o, @z
	ldx ix
.if neg
	sec
	lda pcm_pl
	sbc .ident(.sprintf("L%d", m)),x
	sta pcm_pl
	lda pcm_ph
	sbc .ident(.sprintf("H%d", m)),x
	bvc @o
	stz pcm_pl
	lda #$80
.else
	clc
	lda pcm_pl
	adc .ident(.sprintf("L%d", m)),x
	sta pcm_pl
	lda pcm_ph
	adc .ident(.sprintf("H%d", m)),x
	bvc @o
	lda #$FF
	sta pcm_pl
	lda #$7F
.endif
@o:	sta pcm_ph
	lda pcm_pl
	sta AUDIO_DATA
.if m < 4
	dex
	bmi @z
	stx ix
	jmp Tail
@z:	stz ix
	jmp Tail
.else
	lda Held+(m-3)*2,x
	sta ix
	jmp Tail
.endif
.endmacro

H_0:	HAND 0, 0
H_1:	HAND 1, 0
H_2:	HAND 2, 0
H_3:	HAND 3, 0
H_4:	HAND 4, 0
H_5:	HAND 5, 0
H_6:	HAND 6, 0
H_7:	HAND 7, 0
H_8:	HAND 0, 1
H_9:	HAND 1, 1
H_10:	HAND 2, 1
H_11:	HAND 3, 1
H_12:	HAND 4, 1
H_13:	HAND 5, 1
H_14:	HAND 6, 1
H_15:	HAND 7, 1

Hand:	.word H_0, H_1, H_2, H_3, H_4, H_5, H_6, H_7
	.word H_8, H_9, H_10, H_11, H_12, H_13, H_14, H_15

Held:	.repeat 97, i                  ; min(i, 88)
	.if i < 88
	.byte i
	.else
	.byte 88
	.endif
	.endrepeat

.include "imatab.inc"
PcmEnd:
.assert PcmEnd <= PCM_P0 * 256, error, "the decoder runs into the ring's first page"
