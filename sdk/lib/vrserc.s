; vrser: the serial driver's main-line half (vrser.h; DECISIONS V98).
; Veranda Term's (net.c's ser_* functions, V41, V91, V94), made
; independent of Term's settings so that Term and vrnet share it; C until
; V710 (vrserc.c), assembly since for room: the network programs' main
; RAM had no space for finding the modem (vrprobe.s) beside it. The same
; calls and register writes in the same order (ser_open's LCR $83, not $80,
; with DLAB: the word length set a write early). MIT licence (see
; LICENSE), Veranda's own.
;
; The chip's registers are written only outside the interrupt's own
; stores (THR, IER, MCR are written absolutely there: V91); the stores
; here are (zp) stores (wr), never an indexed store, whose dummy read of
; RBR would take a byte; the reads are indexed (rd).

.export _ser_asleep, _ser_div, _ser_at, _ser_setdiv, _ser_script, _ser_open
.export _ser_stop, _ser_pause, _ser_resume, _ser_aside, _ser_wake, _ser_msr
.export _ser_byte, _ser_txroom, _ser_sent
.import _ser_on, _ser_lo, _ser_mcr, _ser_ier, _ser_flow, _ser_fast
.import _ser_rxhead, _ser_rxtail, _ser_txhead, _ser_txtail, _ser_txbuf
.import popax, popa, popptr1, udiv16
.importzp ptr1, ptr4

VERA_IEN  = $9F26
VERA_LINE = $9F28

.segment "BSS"
_ser_asleep: .res 1
dv:	.res 2                  ; ser_open's and ser_setdiv's divisor
lo:	.res 1
ia:	.res 1                  ; ser_open's ier
ch:	.res 1                  ; ser_byte's byte

.segment "CODE"

; wr: a to register y of the UART at $9F00 + ser_lo, by a (zp) store
wr:	pha
	tya
	clc
	adc _ser_lo
	sta ptr1
	lda #$9F
	sta ptr1+1
	pla
	sta (ptr1)
	rts

; rd: register y to a (x changed)
rd:	tya
	clc
	adc _ser_lo
	tax
	lda $9F00,x
	rts

; unsigned int __fastcall__ ser_div(unsigned int x, unsigned int b):
; (x + b / 2) / b, at least 1
_ser_div:
	sta ptr4
	stx ptr4+1
	jsr popptr1             ; (x)
	lda ptr4+1
	lsr a
	tax
	lda ptr4
	ror a
	clc
	adc ptr1
	sta ptr1
	txa
	adc ptr1+1
	sta ptr1+1
	jsr udiv16              ; (cc65's: ptr1 / ptr4 in ptr1)
	lda ptr1
	ora ptr1+1
	bne @1
	inc ptr1
@1:	lda ptr1
	ldx ptr1+1
	rts

; unsigned char __fastcall__ ser_at(unsigned char lo): 1 if a 16C550's
; scratch register answers at $9F07 + lo
_ser_at:
	clc
	adc #7
	sta ptr1
	lda #$9F
	sta ptr1+1
	lda #$55
	sta (ptr1)
	cmp (ptr1)
	bne @no
	lda #$AA
	sta (ptr1)
	cmp (ptr1)
	bne @no
	lda #1
	.byte $2C               ; (bit abs: over the next lda)
@no:	lda #0
	ldx #0
	rts

; void __fastcall__ ser_setdiv(unsigned int d): the divisor (V94: the
; modem's rate looked for); the FIFOs cleared; IER as it was (DLM, not
; IER, is written under DLAB)
_ser_setdiv:
	sta dv
	stx dv+1
	sei                     ; (the poll writes THR: DLL under DLAB)
	jsr setdiv
	cli
	rts
; DLAB, the divisor dv, 8N1, the FIFOs on and cleared (receive trigger 8)
setdiv:	lda #$83
	ldy #3
	jsr wr
	lda dv
	ldy #0
	jsr wr
	lda dv+1
	iny
	jsr wr
	lda #$03
	ldy #3
	jsr wr
	lda #$87
	dey
	jmp wr

; VERA's line interrupt on (a not 0) or off; on: the first of vrser.s's
; grid of lines, 60 (8 a frame, V94) or 30 (16)
lines_on:
	sei
	tax
	beq @off
	lda _ser_fast
	beq @60
	lda #30
	.byte $2C
@60:	lda #60
	sta VERA_LINE
	lda VERA_IEN
	and #$7F
	ora #$02
	bra @set
@off:	lda VERA_IEN
	and #$7D
@set:	sta VERA_IEN
	cli
	rts

rings:	jsr _ser_stop
	sei
	stz _ser_rxhead
	stz _ser_rxhead+1
	stz _ser_rxtail
	stz _ser_rxtail+1
	stz _ser_txhead
	stz _ser_txtail
	stz _ser_flow
	cli
	rts

; void ser_script(void)
_ser_script:
	jsr rings
	lda #2
	sta _ser_on
	rts

; unsigned char __fastcall__ ser_open(unsigned char lo, unsigned int d,
; unsigned char ier): 0 ok, 1 no UART answers there
_ser_open:
	sta ia
	jsr popax
	sta dv
	stx dv+1
	jsr popa
	sta lo
	jsr rings
	lda lo
	jsr _ser_at
	tax
	bne @ok
	lda #1
	rts
@ok:	lda lo
	sta _ser_lo
	lda #0                  ; no interrupts while it is set up
	ldy #1
	jsr wr
	jsr setdiv              ; ($83, not $80, under DLAB: the same 8N1 after)
	; DTR, RTS, OUT2 (never AFE: CTS stays low on TexElec's card, V91)
	lda #$0B
	sta _ser_mcr
	ldy #4
	jsr wr
	; the chip's own interrupt only when asked: by default the UART never
	; interrupts (IER 0, polled from VERA's line interrupt), the set-up
	; Packet16 runs on TexElec's card (V94)
	lda ia
	sta _ser_ier
	ldy #5
	jsr rd
	ldy #0
	jsr rd
	ldy #6
	jsr rd
	lda #1
	sta _ser_on
	lda _ser_ier
	ldy #1
	jsr wr
	lda #1
	jsr lines_on
	lda #0
	tax
	rts

; void ser_stop(void): off, DTR down (the modem may hang up)
_ser_stop:
	lda #0
	jsr quiet
	stz _ser_on
	bra off

; void ser_pause(void): around a desk accessory (the application's memory
; is put aside, with the interrupt routine): no interrupts, RTS down, DTR
; kept
_ser_pause:
	lda #$01
	jsr quiet
off:	lda #0
	jmp lines_on

; the 16C550 on: IER 0, MCR a
quiet:	ldx _ser_on
	dex
	bne @r
	pha
	lda #0
	ldy #1
	jsr wr
	pla
	ldy #4
	jmp wr
@r:	rts

; void ser_resume(void)
_ser_resume:
	lda _ser_on
	cmp #1
	bne @1
	lda _ser_mcr
	bit _ser_flow           ; preserve a full ring's pause across the switcher
	bpl @ready
	and #$FD
@ready:	ldy #4
	jsr wr
	lda _ser_ier
	ldy #1
	jsr wr
	ldy #5
	jsr rd
@1:	lda _ser_on
	beq @2
	lda #1
	jmp lines_on
@2:	rts

; (V91) the switcher is about to put the program aside or ask whether it
; may quit it (asideVector, from the main loop): the kernel stops calling
; SerIrq next, so the UART's interrupt (on the bus's IRQ line by default,
; a level the chip holds) and VERA's line interrupt go off first, as
; around a desk accessory; the main loop arms them again when the
; program runs again (ser_wake)
_ser_aside:
	jsr _ser_pause
	lda #1
	sta _ser_asleep
	rts

_ser_wake:
	lda _ser_asleep
	beq @0
	stz _ser_asleep
	jsr _ser_resume
	lda #1
@0:	ldx #0
	rts

; unsigned char ser_msr(void)
_ser_msr:
	lda _ser_on
	cmp #1
	bne @b
	ldy #6
	jsr rd
	.byte $2C
@b:	lda #$B0
	ldx #0
	rts

; void __fastcall__ ser_byte(unsigned char c): a byte to send (waits while
; the ring is full; the interrupt empties it)
_ser_byte:
	sta ch
	ldx _ser_txhead
	inx
@w:	cpx _ser_txtail
	bne @room
	lda _ser_on
	bne @w
	rts
@room:	ldy _ser_txhead
	lda ch
	sta _ser_txbuf,y
	stx _ser_txhead
	lda _ser_on             ; (V94: else the next poll sends it)
	cmp #1
	bne @r
	lda _ser_ier
	beq @r
	sei
	ora #$02                ; the transmit interrupt
	ldy #1
	jsr wr
	cli
@r:	rts

; unsigned char ser_txroom(void)
_ser_txroom:
	lda _ser_txtail
	clc
	sbc _ser_txhead         ; (tail - head - 1)
	ldx #0
	rts

; unsigned char ser_sent(void): 1 everything sent (the ring and the chip:
; LSR's TEMT)
_ser_sent:
	lda _ser_txhead
	cmp _ser_txtail
	bne @no
	lda _ser_on
	cmp #1
	bne @yes
	ldy #5
	jsr rd
	and #$40
	beq @no
@yes:	lda #1
	.byte $2C
@no:	lda #0
	ldx #0
	rts
