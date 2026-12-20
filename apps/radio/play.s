; play.s -- Veranda Radio (apps/radio; DECISIONS V430-V439): the players,
; in main RAM, ticked from intTopVector (every VERA frame, 59.52 a second,
; the interrupt off, appBank mapped; the kernel has saved VERA, the RAM
; bank and r0-r15 and puts them back).
;
; Two players behind one door (eng_mode), so that a third (stage 2: a MOD
; engine) can sit beside them:
;   E_STREAM  ZSM version 1's commands from a ring of 2 RAM banks (16 KB),
;             filled by the main loop (from the modem's AT+VCHIP stream, a
;             ZSM fetched over the web, or a ZSM file on the card); the
;             YM2151 and VERA's PSG written directly. A step of 8.8 ticks a
;             frame (st_step: 256 for the modem's stream, made at the
;             frame's rate; a ZSM's own rate otherwise).
;   E_MIDI    MooingLemur's Melodius MIDI engine (MIDI Player's, linked from
;             apps/midiplay/vendor/melodius), the song whole in RAM banks;
;             its notes through the ROM's audio calls (ROM bank $0A, mapped
;             only with the interrupt off: it has no interrupt vectors).
;
; The stream's tick never waits for the main loop: when the ring holds
; less than the next command (an underrun) it counts one and the music
; stands still for that frame.
;
; YM2151 writes: the busy flag waited for, 10 cycles or more between the
; address and the value (V235; tools/check_ymwrite.py).
;
; MIT licence (see LICENSE). Melodius: MIT, Copyright (c) 2023 MooingLemur.

.include "veranda.inc"

.import midi_init, midi_parse, midi_play, midi_playtick, midi_restart
.import midi_is_playing, midi_stop, midi_set_master
.import ymnote
.import PcmStop
_ymnote = ymnote
.export _ymnote

.export _eng_mode, _eng_run, _eng_ticks, _eng_frames
.export _eng_init, _eng_irq_on, _eng_irq_off, _eng_reset, _eng_pause, _eng_go, _eng_stop
.export _eng_volume, _eng_midi_load, _eng_midi_playing
.export _rb_bank, _rb_head, _rb_tail, _rb_eof, _st_end, _st_under, _st_ticks, _st_step, _st_loops
.export _ym_kon, _vu_ym, _psg_sh, _psg_on
.ifdef RD_TEST
.export _t_gap_max, _t_boxt, _t_boxhook
.endif

ROMB    = $01
RAMB    = $00
YM_REG  = $9F40
YM_DATA = $9F41
VERA_ADDR_L = $9F20
VERA_ADDR_M = $9F21
VERA_ADDR_H = $9F22
VERA_DATA0  = $9F23
VERA_CTRL   = $9F25

E_STREAM = 1
E_MIDI   = 2
RBMASK   = $3F              ; the ring: 2 banks (bits 13 of the index), $3FFF

rp = r0                     ; the ring's pointer (the tick's own: r0 is saved by the kernel)

.segment "BSS"
_eng_mode:	.res 1
_eng_run:	.res 1
_eng_ticks:	.res 2          ; every interrupt's
_eng_frames:	.res 2          ; MIDI: frames played
_rb_bank:	.res 1          ; the ring's first RAM bank (2)
_rb_head:	.res 2          ; written so far (the main loop's, set with the interrupt off)
_rb_tail:	.res 2          ; read so far (the tick's)
_rb_eof:	.res 1          ; the main loop: nothing more comes
_st_end:	.res 1          ; the tick: the stream's end ($80) reached
_st_under:	.res 2          ; frames that found the ring short
_st_ticks:	.res 4          ; the stream's ticks played
_st_step:	.res 2          ; 8.8 ticks a frame
_st_loops:	.res 1          ; loop marks seen
acc:		.res 2
wait:		.res 1
need:		.res 1
avl:		.res 2
cmd:		.res 1
patt:		.res 1          ; the PSG's attenuation (volume)
yatt:		.res 1          ; the YM2151's (TL units)
_ym_kon:	.res 8          ; each channel's key state (its slots, $78 mask)
_vu_ym:		.res 8          ; set at a key-on; the window clears them
_psg_sh:	.res 64         ; the PSG's registers as the stream wrote them
_psg_on:	.res 1          ; voices the stream wrote (the highest + 1)
tl:		.res 32         ; TL ($60-$7F) as the stream wrote them
con:		.res 8          ; each channel's connection ($20-$27 bits 0-2)
yr:		.res 1
yv:		.res 1
bkeep:		.res 1
dcnt:		.res 1          ; writes until the serial port is read again
.ifdef RD_TEST
_t_gap_max:	.res 4
t_last:		.res 4
t_c0:		.res 4
t_fresh:	.res 1
_t_boxt:	.res 1          ; (frames in the firmware's box: its picture, then Return)
t_d:		.res 4
.endif

.segment "CODE"

;---------------------------------------------------------------- set-up
_eng_init:
	php
	sei
	jsr midi_init
	stz _eng_mode
	stz _eng_run
	lda #1
	sta _st_step+1
	stz _st_step
	plp
	rts

_eng_irq_on:
	php
	sei
.ifdef RD_TEST
	lda #1
	sta t_fresh
.endif
	lda #<Tick
	sta intTopVector
	lda #>Tick
	sta intTopVector+1
	plp
	rts

_eng_irq_off:
	php
	sei
	stz intTopVector
	stz intTopVector+1
	plp
	rts

;---------------------------------------------------------------- the tick
Tick:
	inc _eng_ticks
	bne @t
	inc _eng_ticks+1
@t:
.ifdef RD_TEST
	jsr TGap
.endif
	lda _eng_run
	beq @r
	lda _eng_mode
	cmp #E_MIDI
	bne @s
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	jsr midi_playtick
	pla
	sta ROMB
	inc _eng_frames
	bne @r
	inc _eng_frames+1
	bra @r
@s:	cmp #E_STREAM
	bne @r
	lda _st_end
	bne @r
	clc                     ; the frame's ticks: acc + step, its whole part
	lda acc
	adc _st_step
	sta acc
	lda acc+1
	adc _st_step+1
	sta acc+1
@l:	lda acc+1
	beq @r
	jsr STick
	bcs @u
	dec acc+1
	lda _st_end
	beq @l
	bra @r
@u:	stz acc+1               ; (short: this frame stands still)
	inc _st_under
	bne @r
	inc _st_under+1
@r:	rts

; the ring's byte at tail + x into a (r0 not moved)
Peek:	txa
	clc
	adc _rb_tail
	sta rp
	lda _rb_tail+1
	adc #0
	bra Map
; rp, the bank: the ring's byte at tail
Here:	lda _rb_tail
	sta rp
	lda _rb_tail+1
Map:	and #RBMASK
	pha
	lsr
	lsr
	lsr
	lsr
	lsr                     ; (bit 13: the second bank)
	clc
	adc _rb_bank
	sta RAMB
	pla
	and #$1F
	ora #$A0
	sta rp+1
	rts

; the next byte (the tail moved on)
Rd:	lda (rp)
	pha
	inc _rb_tail
	bne @1
	inc _rb_tail+1
@1:	inc rp
	bne @2
	inc rp+1
	lda rp+1
	cmp #$C0
	bne @2
	jsr Here
@2:	pla
	rts

; one tick of the stream: c set when the ring is short (nothing done)
STick:	lda wait
	beq @go
	dec wait
	jmp Ticked
@go:	sec                     ; avl = head - tail
	lda _rb_head
	sbc _rb_tail
	sta avl
	lda _rb_head+1
	sbc _rb_tail+1
	sta avl+1
	bne @big                ; (256 or more: any command fits)
	lda avl
	bne @have
	jmp Short
@have:	ldx #0
	jsr Peek
	sta cmd
	cmp #$40
	bcc @two
	beq @ext
	cmp #$80
	bcs @one
	and #$3F                ; YM: 1 + 2n
	asl
	inc a
	bra @nd
@one:	lda #1
	bra @nd
@two:	lda #2
	bra @nd
@ext:	lda avl
	cmp #2
	bcs @e2
	jmp Short
@e2:	ldx #1
	jsr Peek
	and #$3F
	clc
	adc #2
@nd:	sta need
	lda avl
	cmp need
	bcs @big
	jmp Short
@big:	jsr Here
	jsr Rd
	sta cmd
	cmp #$40
	bcc @psg
	beq @x
	cmp #$80
	beq @end
	bcs @dly
	and #$3F                ; YM2151: n pairs
	tay
	beq @next
@ym:	phy
	jsr Rd
	tax
	jsr Rd
	jsr YmW
	jsr Drain
	ply
	dey
	bne @ym
	bra @next
@psg:	jsr Rd
	tay
	ldx cmd
	jsr PsgW
	jsr Drain
	bra @next
@x:	jsr Rd                  ; EXTCMD: channel 3 'L' counts a loop
	sta need
	and #$3F
	tay
	beq @next
	jsr Rd
	cmp #'L'
	bne @x2
	lda need
	and #$C0
	cmp #$C0
	bne @x2
	inc _st_loops
@x2:	dey
	beq @next
@x3:	jsr Rd
	dey
	bne @x3
@next:	jmp STick               ; (on to the next command: the room checked again)
@end:	lda #1
	sta _st_end
	clc
	rts
@dly:	and #$7F
	dec a
	sta wait
Ticked:	inc _st_ticks
	bne @t
	inc _st_ticks+1
	bne @t
	inc _st_ticks+2
	bne @t
	inc _st_ticks+3
@t:	clc
	rts
Short:	lda _rb_eof             ; (nothing more will come: the end)
	beq @s
	lda #1
	sta _st_end
	clc
	rts
@s:	sec
	rts

; Every 12 writes the serial port's FIFO is read (vrnet's SerIrq, the
; program's intFirstVector): a tick of many YM2151 writes (150 cycles each,
; the busy flag) runs with the interrupt off longer than the UART's 16-byte
; FIFO lasts at 57,600 baud (about 22,000 cycles), and a byte lost cuts its
; packet short (V433)
Drain:	dec dcnt
	bpl @r
	lda #11
	sta dcnt
	lda intFirstVector
	ora intFirstVector+1
	beq @r
	lda RAMB
	pha
	lda rp
	pha
	lda rp+1
	pha
	jsr @j
	pla
	sta rp+1
	pla
	sta rp
	pla
	sta RAMB
@r:	rts
@j:	jmp (intFirstVector)

;---------------------------------------------------------------- the chips
; the YM2151: register x, value a (the busy flag waited for; 10 cycles
; between the address and the value)
YmOut:
@b:	bit YM_DATA
	bmi @b
	stx YM_REG
	nop
	nop
	nop
	nop
	nop
	sta YM_DATA
	rts

; a write of the stream's: x the register, a the value. The window's
; meters see key-ons; the volume lowers the carriers' TL.
YmW:	cpx #$08
	bne @c
	pha
	and #7
	tax
	pla
	pha
	and #$78
	sta _ym_kon,x
	beq @k
	lda #1
	sta _vu_ym,x
@k:	pla
	ldx #$08
	jmp YmOut
@c:	cpx #$20
	bcc @o
	cpx #$28
	bcs @tl
	pha                     ; the connection
	and #7
	sta con-$20,x
	pla
	jsr YmOut
	lda yatt
	beq @r
	txa                     ; its TLs again with the new carriers
	and #7
	jmp ChTL
@tl:	cpx #$60
	bcc @o
	sta tl-$60,x
	ldy yatt
	beq @o
	jsr TLv
@o:	jmp YmOut
@r:	rts

; a = TL x's value with the volume (x $60-$7F kept)
TLv:	stx yr
	txa
	and #7
	tay
	lda con,y
	tay
	lda CarMask,y
	sta yv
	txa
	lsr
	lsr
	lsr
	and #3                  ; (the slot: 0 M1, 1 M2, 2 C1, 3 C2)
	tay
	lda yv
	and SlotBit,y
	beq @m                  ; (a modulator: as written)
	lda tl-$60,x
	and #$7F
	clc
	adc yatt
	bpl @ok
	lda #$7F
@ok:	ldx yr
	rts
@m:	lda tl-$60,x
	ldx yr
	rts
CarMask: .byte $08, $08, $08, $08, $0C, $0E, $0E, $0F
SlotBit: .byte $01, $02, $04, $08

; channel a's four TLs written again
ChTL:	clc
	adc #$60
	tax
	ldy #4
@1:	phy
	jsr TLv
	sta yv
	lda yv
	jsr YmOut
	txa
	clc
	adc #8
	tax
	ply
	dey
	bne @1
	rts

; the PSG: register x (0-63), value y; the volume lowers a voice's level
PsgW:	tya
	sta _psg_sh,x
	txa
	lsr
	lsr
	inc a
	cmp _psg_on
	bcc @n
	sta _psg_on
@n:	txa
	and #3
	cmp #2
	bne @w
	tya                     ; (a volume: less the attenuation)
	jsr PsgLv
	tay
@w:	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	lda #$01
	sta VERA_ADDR_H
	lda #$F9
	sta VERA_ADDR_M
	txa
	ora #$C0
	sta VERA_ADDR_L
	sty VERA_DATA0
	rts

; a: a volume register's value -> with the attenuation
PsgLv:	pha
	and #$3F
	sec
	sbc patt
	bcs @1
	lda #0
@1:	sta yv
	pla
	and #$C0
	ora yv
	rts

;---------------------------------------------------------------- the main loop's calls
; void eng_reset(void): (before a stream) the YM2151's registers and the
; PSG's 0 (the stream counts on it: a VGM's first 0 is not sent), keys
; off, the shadows cleared, the ring empty
_eng_reset:
	php
	sei
	stz _eng_run
	plp
	ldx #7
@k:	txa
	phx
	ldx #$08
	jsr YmOut
	plx
	stz _ym_kon,x
	stz _vu_ym,x
	stz con,x
	dex
	bpl @k
	ldx #$0F
	lda #0
	jsr YmOut
	ldx #$18
	jsr YmOut
	ldx #$19
	jsr YmOut
	lda #$80
	jsr YmOut
	lda #0
	ldx #$1B
	jsr YmOut
	ldx #$20
@y:	lda #0
	jsr YmOut
	inx
	bne @y
	ldx #31
@t:	stz tl,x
	dex
	bpl @t
	php
	sei
	ldx #63
	ldy #0
@p:	phx
	phy
	jsr PsgW
	ply
	plx
	dex
	bpl @p
	stz _psg_on
	stz _rb_head
	stz _rb_head+1
	stz _rb_tail
	stz _rb_tail+1
	stz _rb_eof
	stz _st_end
	stz _st_under
	stz _st_under+1
	ldx #3
@s:	stz _st_ticks,x
	dex
	bpl @s
	stz _st_loops
	stz acc
	stz acc+1
	stz wait
	lda #E_STREAM
	sta _eng_mode
	plp
	rts

; void eng_pause(void): the ticks stop; the keys off, the PSG silent (its
; levels kept)
_eng_pause:
	php
	sei
	stz _eng_run
	lda _eng_mode
	cmp #E_MIDI
	bne @s
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	jsr midi_stop
	pla
	sta ROMB
	plp
	rts
@s:	jsr Quiet
	plp
	rts

Quiet:	ldx #7
@k:	txa
	phx
	ldx #$08
	jsr YmOut
	plx
	stz _ym_kon,x
	dex
	bpl @k
	ldx #62
@p:	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	lda #$01
	sta VERA_ADDR_H
	lda #$F9
	sta VERA_ADDR_M
	txa
	ora #$C0
	sta VERA_ADDR_L
	stz VERA_DATA0
	dex
	dex
	dex
	dex
	bpl @p
	rts

; void eng_go(void): playing (from where it was)
_eng_go:
	php
	sei
	lda _eng_mode
	beq @x
	cmp #E_MIDI
	bne @s
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	lda #1
	jsr midi_play
	pla
	sta ROMB
	bra @on
@s:	jsr PsgAgain
@on:	lda #1
	sta _eng_run
@x:	plp
	rts

; the PSG's levels as the stream left them (with the volume): the voices
; it has written only
PsgAgain:
	lda _psg_on
	asl
	asl
	sta yr
	ldx #2
@1:	cpx yr
	bcs @r
	ldy _psg_sh,x
	phx
	jsr PsgW
	plx
	inx
	inx
	inx
	inx
	bra @1
@r:	rts

; void eng_stop(void): nothing plays, everything silent
_eng_stop:
	php
	sei
	jsr _eng_pause
	jsr Quiet
	jsr PcmStop             ; (V960) internet radio's PCM silent too
	stz _eng_mode
	plp
	rts

; void eng_volume(unsigned char v): 0 (silent) to 10: 3 dB a step (the
; YM2151's carriers' TL 4 units, the PSG's level 6, MIDI Melodius's master)
_eng_volume:
	cmp #11
	bcc @1
	lda #10
@1:	tax
	php
	sei
	lda MAtt,x
	phx
	jsr midi_set_master
	plx
	lda YAtt,x              ; (the same volume: nothing written)
	cmp yatt
	bne @2
	lda PAtt,x
	cmp patt
	beq @x
@2:	lda YAtt,x
	sta yatt
	lda PAtt,x
	sta patt
	lda _eng_mode
	cmp #E_STREAM
	bne @x
	lda #7
@c:	pha
	jsr ChTL
	pla
	dec a
	bpl @c
	lda _eng_run
	beq @x
	jsr PsgAgain
@x:	plp
	rts
YAtt:	.byte $7F, 36, 32, 28, 24, 20, 16, 12, 8, 4, 0
PAtt:	.byte $3F, 54, 48, 42, 36, 30, 24, 18, 12, 6, 0
MAtt:	.byte $7F, 36, 32, 28, 24, 20, 16, 12, 8, 4, 0

; unsigned char eng_midi_load(unsigned char bank): 0, else 1 (not a MIDI
; file Melodius plays)
_eng_midi_load:
	php
	sei
	ldx RAMB
	stx bkeep
	stz _eng_run
	ldx #$00
	ldy #$A0
	jsr midi_parse
	bcs @err
	jsr midi_restart
	lda #E_MIDI
	sta _eng_mode
	stz _eng_frames
	stz _eng_frames+1
	lda #0
	bra @x
@err:	stz _eng_mode
	lda #1
@x:	ldx bkeep
	stx RAMB
	plp
	ldx #0
	rts

_eng_midi_playing:
	jsr midi_is_playing
	ldx #0
	rts

.ifdef RD_TEST
;---------------------------------------------------------------- the test build's measures
; (the firmware's box) DoDlgBox clears intTopVector and appMain while a
; box is open (kernel/u/dlg.s, V68), so the test's frames there come from
; mouseSource (called in every interrupt): a frame of the emulator's GIF at
; 30 ($9FB5 = 2), Return at 40 (the ROM's kbdbuf_put, as tests/term_play.s),
; the X16 mouse given back; the pointer stays where it is
_t_boxhook:
	inc _t_boxt
	lda _t_boxt
	cmp #30
	bne @1
	lda #2
	sta $9FB5
	lda #30
@1:	cmp #40
	bne @2
	stz $9FB5               ; (the GIF's recording paused)
	lda #13
	jsr $FEC3
	stz mouseSource
	stz mouseSource+1
@2:	lda mouseXPos
	sta r0
	lda mouseXPos+1
	sta r0+1
	lda mouseYPosW
	sta r1
	lda mouseYPosW+1
	sta r1+1
	lda #0
	sec
	rts

; the most cycles between two ticks while playing (the emulator's counter $9FB8)
TGap:	ldx #0
@c:	lda $9FB8,x
	sta t_c0,x
	inx
	cpx #4
	bne @c
	sec
	ldx #0
	ldy #4
@d:	lda t_c0,x
	sbc t_last,x
	sta t_d,x
	inx
	dey
	bne @d
	ldx #3
@n1:	lda t_c0,x
	sta t_last,x
	dex
	bpl @n1
	lda t_fresh
	stz t_fresh
	bne @r
	lda _eng_run
	beq @r
	bit t_d+3               ; (a counter read across its carry: not a gap)
	bmi @r
	ldx #3
@g:	lda t_d,x
	cmp _t_gap_max,x
	bne @g1
	dex
	bpl @g
	rts
@g1:	bcc @r
	ldx #3
@g2:	lda t_d,x
	sta _t_gap_max,x
	dex
	bpl @g2
@r:	rts
.endif
