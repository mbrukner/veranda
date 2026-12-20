; vrnet: TLS connections without the certificate check (DECISIONS V890;
; vrnet.h's net_nocheck_on). Its own object, so that only a program that
; calls net_nocheck_on links it (in assembly: the same in C, with
; STARTTLS, was some 700 bytes of main RAM). It puts tlshook below in
; vrnet's one vector (net__rs, vrnetcrc.s), in front of what was there
; (vrresend.s's after net_resend_on, vrnetstl.s's, else its "0"):
; schedule asks it first (RS_SEND, nothing under way) before its own work,
; so vrnet.c itself does not grow. MIT licence (see LICENSE).
;
; Before a TLS socket's ATCS, "AT+VTLS=NEXT0": Veranda Zimodem 1.1 makes
; the next ATCS alone without the check (Gemini's self-signed capsules;
; TLS.md of veranda-zimodem). Stock Zimodem and Veranda Zimodem 1.0 answer
; ERROR, 1.1 OK: either ends the command (kind K_NEXT) before the dial is
; sent, so that ERROR is never taken for the dial's; after an ERROR nothing
; more is sent (that firmware checks no certificate anyway). schedule
; dials the first socket waiting (NET_OPENING) in the order of the
; sockets: NEXT0 is sent when that one is TLS (its HOST begins with vrnet's
; S), and on the next pass, if it is still the one to dial, it is dialled
; then (an XON or an ATT never comes between: they come after the dial in
; schedule; vrresend.s's ATL, which may, is not a dial: NEXT0 is simply
; sent again). Else (closed meanwhile, or another one first)
; "AT+VTLS=NEXT1" takes the NEXT0 back, so that it is never left armed for
; a connection it was not meant for.

.export _net_nocheck_on
.import _net__sk, _net__rs, _net__cmd_id, _net__reply
.import pushax

NSOCK    = 4                    ; NET_SOCKS
SKSZ     = 16                   ; sizeof (struct sock) (vrnetp.h)
S_ST     = 0
HOST     = $B600                ; vrnetp.h's HOST(s): $B600 + s * 64 (the sockets' bank: schedule maps it)
NET_OPENING = 1
RS_SEND  = 2
K_NEXT   = 4

.segment "BSS"

prev:    .res 2                 ; what net__rs held
nocheck: .res 1                 ; 1: NEXT0 before a TLS dial (0: ERROR answered)
pend:    .res 1                 ; the socket + 1 whose NEXT0 has been answered
first:   .res 1                 ; the first socket waiting to dial, + 1 (0: none)

.segment "RODATA"

s_next:  .asciiz "AT+VTLS=NEXT"

.segment "CODE"

; void net_nocheck_on(void): tlshook in net__rs, once, what was there kept
_net_nocheck_on:
	lda #1
	sta nocheck
	lda prev+1                      ; (once: then prev is never 0; never a loop of two hooks)
	bne @r
	lda _net__rs
	sta prev
	lda _net__rs+1
	sta prev+1
	lda #<tlshook
	sta _net__rs
	lda #>tlshook
	sta _net__rs+1
@r:	rts

; net__rshook(ev): RS_SEND ours first; everything else (and RS_SEND when
; nothing is ours to do) to prev
tlshook:
	cmp #RS_SEND
	bne @o
	ldx nocheck
	bne @s
@o:	jmp (prev)                      ; (A the event as it came)
@s:
	ldx #0                          ; (the first socket waiting to dial)
	ldy #1
@f:	lda _net__sk+S_ST,x
	cmp #NET_OPENING
	beq @ff
	txa
	clc
	adc #SKSZ
	tax
	iny
	cpy #NSOCK + 1
	bne @f
	ldy #0
@ff:	sty first
	ldy pend
	beq @np
	stz pend
	lda _net__reply
	cmp #2
	bne @r1
	stz nocheck                     ; (ERROR: no AT+VTLS here)
	bra @p
@r1:	cpy first
	bne @n1
	jsr istls
	beq @p                          ; (its ATCS now)
@n1:	lda #1                          ; AT+VTLS=NEXT1
	bra cmdnext
@np:	lda first
	beq @p
	jsr istls
	bne @p
	lda first
	sta pend
	lda #0                          ; AT+VTLS=NEXT0
	bra cmdnext
@p:	lda #RS_SEND
	jmp (prev)

; Z set if socket first - 1 is TLS: its HOST begins with S
istls:
	lda first
	dec a
	lsr a                           ; (* 64: the two bits rotated to the top)
	ror a
	ror a
	tax
	lda HOST,x
	cmp #'S'
	rts

; cmd_id("AT+VTLS=NEXT", A, K_NEXT); 1 (a command started)
cmdnext:
	pha
	lda #<s_next
	ldx #>s_next
	jsr pushax
	pla
	ldx #0
	jsr pushax
	lda #K_NEXT
	jsr _net__cmd_id
	lda #1
	ldx #0
	rts
