; vrnet: STARTTLS (DECISIONS V890; vrnet.h's net_starttls): a plain
; connection made TLS in place by Veranda Zimodem 1.1's
; "AT+VTLS=STARTTLS,<id>" (mail on ports 587 and 143; TLS.md of
; veranda-zimodem). Its own object, linked only by a program that calls
; net_starttls; as vrnettls.s, through vrnet's one vector (net__rs) in
; front of what was there. MIT licence (see LICENSE).
;
; net_starttls: the socket NET_DIAL (what is written waits), its nv 1.
; Then, nothing under way (RS_SEND): its channel made the modem's current
; one (ATC<id>) if it is not; "AT+VTLS=STARTTLS,<id>" as a select
; (K_SELECT, osk the socket: its OK sets cur, which is right, the
; firmware's current connection unchanged; its ERROR, after "TLS ERROR
; <code>", fails the socket, NET_ETLS - code; its timeout NET_ETIMEOUT),
; 15 s for the handshake, nv 2; once answered OK: NET_OPEN.

.export _net_starttls
.import _net__sk, _net__rs, _net__cmd_id, _net__cur, _net__tlsc, _net__osk, _net__olen
.import pushax

NSOCK    = 4                    ; NET_SOCKS
SKSZ     = 16                   ; sizeof (struct sock) (vrnetp.h)
S_ST     = 0
S_ID     = 2
S_TXH    = 10
S_TXT    = 11
S_NV     = 13
NET_DIAL = 2
NET_OPEN = 3
ENOSOCK  = $FD                  ; NET_ENOSOCK (-3)
ESTATE   = $F6                  ; NET_ESTATE (-10)
RS_SEND  = 2
K_SELECT = 1
T_TLS    = 900                  ; the handshake: 15 s (frames), as ATC's

.segment "BSS"

prev:    .res 2                 ; what net__rs held

.segment "RODATA"

s_start: .asciiz "AT+VTLS=STARTTLS,"
s_atc:   .asciiz "ATC"

.segment "CODE"

; signed char __fastcall__ net_starttls(signed char s)
_net_starttls:
	cmp #NSOCK
	bcs @nosock                     ; (and below 0)
	asl a
	asl a
	asl a
	asl a
	tax
	lda _net__sk+S_ST,x
	cmp #NET_OPEN
	bne @state
	lda _net__sk+S_TXH,x
	cmp _net__sk+S_TXT,x
	bne @state                      ; (what was written not all sent)
	lda #1
	sta _net__sk+S_NV,x
	lda #NET_DIAL
	sta _net__sk+S_ST,x
	lda prev+1                      ; (stlhook in net__rs, once: then prev is never 0; never a loop of two hooks)
	bne @ok
	lda _net__rs
	sta prev
	lda _net__rs+1
	sta prev+1
	lda #<stlhook
	sta _net__rs
	lda #>stlhook
	sta _net__rs+1
@ok:	lda #0                          ; NET_OK
	tax
	rts
@nosock:
	lda #ENOSOCK
	ldx #$FF
	rts
@state:	lda #ESTATE
	ldx #$FF
	rts

; net__rshook(ev): RS_SEND ours first; everything else (and RS_SEND when
; nothing is ours to do) to prev
stlhook:
	cmp #RS_SEND
	bne @o
	ldx #0
@l:	lda _net__sk+S_ST,x
	cmp #NET_DIAL
	bne @nx
	lda _net__sk+S_NV,x
	beq @nx
	cmp #2
	bne @go
	stz _net__sk+S_NV,x             ; (answered OK: TLS from now on)
	lda #NET_OPEN
	sta _net__sk+S_ST,x
	bra @nx
@go:	txa
	lsr a
	lsr a
	lsr a
	lsr a
	sta _net__osk                   ; (the operation's socket)
	lda _net__sk+S_ID,x
	cmp _net__cur
	bne @sel
	lda _net__sk+S_ID+1,x
	cmp _net__cur+1
	bne @sel
	lda #2
	sta _net__sk+S_NV,x
	stz _net__tlsc
	lda #<s_start
	ldy #>s_start
	jsr cmdsel
	lda #<T_TLS
	sta _net__olen
	lda #>T_TLS
	sta _net__olen+1
	bra @yes
@sel:	lda #<s_atc                     ; (its channel the modem's current one first)
	ldy #>s_atc
	jsr cmdsel
@yes:	lda #1
	ldx #0
	rts
@nx:	txa
	clc
	adc #SKSZ
	tax
	cpx #NSOCK * SKSZ
	bne @l
	lda #RS_SEND
@o:	jmp (prev)

; cmd_id(A/Y, the id of the socket at offset X, K_SELECT)
cmdsel:
	phx
	pha
	tya
	tax
	pla
	jsr pushax
	plx
	lda _net__sk+S_ID+1,x
	pha
	lda _net__sk+S_ID,x
	plx
	jsr pushax
	lda #K_SELECT
	jmp _net__cmd_id
