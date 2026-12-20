; vrnet's CRC-8 (Dallas/Maxim, vrnet.c's table) over a packet's payload,
; in assembly (DECISIONS V210: every byte of a download goes through it;
; the C loop took some 60 cycles a byte, this one some 17). MIT licence
; (see LICENSE).
;
;   unsigned char __fastcall__ net_crc8(unsigned char n)
;       over STAGE's first n bytes ($A100) with the table CRCTAB ($A000),
;       vrnet's bank mapped (its step); 0 for none

.export _net_crc8
.importzp tmp1

CRCTAB = $A000
STAGE  = $A100

.segment "CODE"

_net_crc8:
	sta tmp1
	tay
	beq @r                  ; (A 0)
	lda #0
	ldy #0
@l:	eor STAGE,y
	tax
	lda CRCTAB,x
	iny
	cpy tmp1
	bne @l
@r:	ldx #0
	rts

; (V677) vrresend.s's one entry, through a vector (a call through a C
; function pointer costs cc65 some 30 bytes a place):
;   unsigned char __fastcall__ net__rshook(signed char ev)
; jumps to net__rs: vrresend.s's handler once net_resend_on has set it,
; else 0 (nothing taken: the socket fails, the packet is kept, no ATL)

.export _net__rshook, _net__rs

.segment "DATA"

_net__rs:
	.word rs_none

.segment "CODE"

_net__rshook:
	jmp (_net__rs)
rs_none:
	lda #0
	tax
	rts


; (V890) vrnet.c's num(), in assembly (the C one was 115 bytes):
;   unsigned int net__num(void)
; the number at net__lp (spaces before it skipped; at most 65535, as the
; ids), net__lp after it; within a line of vrnet's (80 bytes: Y)

.export _net__num
.import _net__lp
.importzp ptr1, tmp2, tmp3

_net__num:
	lda _net__lp
	sta ptr1
	lda _net__lp+1
	sta ptr1+1
	ldy #0
	stz tmp2                        ; (v: tmp2, tmp3)
	stz tmp3
@sp:	lda (ptr1),y
	cmp #' '
	bne @l
	iny
	bra @sp
@l:	lda (ptr1),y
	sec
	sbc #'0'
	cmp #10
	bcs @e
	pha
	asl tmp2                        ; (v * 2)
	rol tmp3
	lda tmp2
	ldx tmp3
	asl tmp2                        ; (v * 8)
	rol tmp3
	asl tmp2
	rol tmp3
	clc                             ; (v * 10)
	adc tmp2
	sta tmp2
	txa
	adc tmp3
	sta tmp3
	pla
	clc
	adc tmp2
	sta tmp2
	bcc @n
	inc tmp3
@n:	iny
	bra @l
@e:	tya
	clc
	adc ptr1
	sta _net__lp
	lda ptr1+1
	adc #0
	sta _net__lp+1
	lda tmp2
	ldx tmp3
	rts
