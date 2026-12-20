; hqlink.s -- Veranda Radio's fast link (hq.c, overlay 7; DECISIONS
; V1090-V1099): the serial line during AT+VMP3=<rate>'s session, as
; Veranda File Share's link.s (V940): the X16 asks, the modem answers with
; one frame at once ('V', type, seq, length (2), payload, CRC-32), and the
; answer is read in a tight loop with the interrupts off, at any rate the
; UART has.
;
; Differences from link.s: it runs from overlay 7's RAM bank, its buffers
; and the CRC's table in the same bank; the CRC-32 is worked out as the
; bytes come (some 75 cycles a byte of the 174 a byte takes at 460,800
; baud), so a frame is known good when its last byte is in; the wait for
; an answer's first byte is in slices of some 6 ms, the interrupts let in
; between them (pcm.s feeds VERA's FIFO from them).
;
; The UART's registers are reached by absolute addresses written into the
; code at lk_init (V91: an indexed store's dummy read could take a byte
; out of RBR).
;
; MIT licence (see LICENSE).

.export _lk_init, _lk_div, _lk_send, _lk_recv, _lk_quiet, _lk_seal
.export _lk_tx, _lk_rx
.importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3

LK_RX = 1024 + 9                ; an answer at most (hq.c asks for no more; V1102: 1024, the firmware's VL_MAXPAY)
LK_TX = 5 + 5 + 164 + 4         ; the hello with the station's address
LK_GAP = 9                      ; a byte of an answer not come within this (x 0.55 ms): cut short

c0 = ptr3                       ; the CRC's register
c1 = ptr3+1
c2 = ptr4
c3 = ptr4+1

.segment "OVL7BSS"
_lk_tx:	.res LK_TX
_lk_rx:	.res LK_RX
t0:	.res 256                ; the CRC table's four bytes
t1:	.res 256
t2:	.res 256
t3:	.res 256

.segment "OVERLAY7"

.ifdef RD_TM
; (V1100, gate radio's hqcpu: RD_TM, a test build of its own) the emulator's cycle counter ($9FB8-$9FBB,
; read low byte first: that read latches it): the cycles of the wait for
; an answer's first byte (the interrupts off; their moments not counted),
; of its bytes, of lk_send, in tm_acc for tests/radio_play.c; the frames
; with their CRC right
.export _tm_acc
.segment "BSS"
_tm_acc:	.res 16         ; wait, rx, send (4 bytes each), good frames (2), 2 spare
.segment "OVL7BSS"
tm_s:	.res 4
tm_d:	.res 4
tm_cat:	.res 1
.segment "OVERLAY7"
tm_go:	php
	sei
	lda $9FB8
	sta tm_s
	lda $9FB9
	sta tm_s+1
	lda $9FBA
	sta tm_s+2
	lda $9FBB
	sta tm_s+3
	plp
	rts
tm_add:	php                     ; x: 0 wait, 4 rx, 8 send
	sei
	sec
	lda $9FB8
	sbc tm_s
	sta tm_d
	lda $9FB9
	sbc tm_s+1
	sta tm_d+1
	lda $9FBA
	sbc tm_s+2
	sta tm_d+2
	lda $9FBB
	sbc tm_s+3
	sta tm_d+3
	clc
	lda _tm_acc,x
	adc tm_d
	sta _tm_acc,x
	lda _tm_acc+1,x
	adc tm_d+1
	sta _tm_acc+1,x
	lda _tm_acc+2,x
	adc tm_d+2
	sta _tm_acc+2,x
	lda _tm_acc+3,x
	adc tm_d+3
	sta _tm_acc+3,x
	plp
	rts
tm_rx:	ldx #0
	jsr tm_add
	lda #4
	sta tm_cat
	jmp tm_go
tm_end:	pha                     ; (a: lk_recv's answer)
	ldx tm_cat
	jsr tm_add
	pla
	cmp #1
	bne @r
	inc _tm_acc+12
	bne @r
	inc _tm_acc+13
@r:	rts
.macro TM_GO
	jsr tm_go
.endmacro
.macro TM_ADD k
	ldx #k
	jsr tm_add
.endmacro
.else
.macro TM_GO
.endmacro
.macro TM_ADD k
.endmacro
.endif

; void __fastcall__ lk_init(unsigned char lo): the UART at $9F00 + lo, the
; CRC's table made
_lk_init:
	sta rb0+1
	sta rb1+1
	sta rb2+1
	sta rb3+1
	sta w0+1
	sta d0+1
	clc
	adc #5                  ; LSR
	sta s0+1
	sta s1+1
	sta s2+1
	sta s3+1
	sta s5+1
	sec
	sbc #2                  ; LCR
	sta l0+1
	sta l1+1
	dec a                   ; FCR
	sta f0+1
	dec a                   ; DLM
	sta m0+1
	ldx #0                  ; the table: c = x, 8 times (c >> 1) ^ (c & 1 ? $EDB88320 : 0)
@x:	stx c0
	stz c1
	stz c2
	stz c3
	ldy #8
@b:	lsr c3
	ror c2
	ror c1
	ror c0
	bcc @n
	lda c0
	eor #$20
	sta c0
	lda c1
	eor #$83
	sta c1
	lda c2
	eor #$B8
	sta c2
	lda c3
	eor #$ED
	sta c3
@n:	dey
	bne @b
	lda c0
	sta t0,x
	lda c1
	sta t1,x
	lda c2
	sta t2,x
	lda c3
	sta t3,x
	inx
	bne @x
	rts

; void __fastcall__ lk_div(unsigned int d): 8N1 at divisor d, the FIFOs on
; and emptied
_lk_div:
	php
	sei
	pha
	lda #$80
l0:	sta $9F03
	pla
d0:	sta $9F00               ; DLL
m0:	stx $9F01               ; DLM
	lda #$03
l1:	sta $9F03
	lda #$07
f0:	sta $9F02
	plp
	rts

; void lk_quiet(void): what comes thrown away until the line has been
; silent for some 1 ms (40 ms at most)
_lk_quiet:
	lda #0
	sta tmp1                ; (the bytes taken: at most 8 x 256)
	lda #8
	sta tmp2
q_n:	ldx #0
	ldy #3
s0:	lda $9F05
	lsr a
	bcs q_got
	dex
	bne s0
	dey
	bne s0
q_r:	rts
q_got:
rb0:	lda $9F00
	dec tmp1
	bne q_n
	dec tmp2
	bne q_n
	bra q_r

; one byte into the CRC (a; x used)
.macro CRC
	eor c0
	tax
	lda c1
	eor t0,x
	sta c0
	lda c2
	eor t1,x
	sta c1
	lda c3
	eor t2,x
	sta c2
	lda t3,x
	sta c3
.endmacro

crcinit:
	lda #$FF
	sta c0
	sta c1
	sta c2
	sta c3
	rts

; void __fastcall__ lk_seal(unsigned char n): lk_tx's frame with n bytes of
; payload: 'V', the length and the CRC put in (type and seq are there)
_lk_seal:
	sta _lk_tx+3
	stz _lk_tx+4
	clc
	adc #4
	sta tmp1                ; (the bytes the CRC covers)
	lda #'V'
	sta _lk_tx
	jsr crcinit
	ldy #0
@l:	lda _lk_tx+1,y
	CRC
	iny
	cpy tmp1
	bne @l
	ldx #0
@c:	lda c0,x                ; (ptr3, ptr4: four bytes together)
	eor #$FF
	sta _lk_tx+1,y
	iny
	inx
	cpx #4
	bne @c
	rts
.assert ptr4 = ptr3 + 2, error, "the CRC's four bytes are not together"

; void lk_send(void): lk_tx's frame out, what waited in the receive FIFO
; thrown away first; 16 bytes at a time when the transmit FIFO is empty,
; given up when it does not empty in some 20 ms
_lk_send:
	TM_GO
s3:	lda $9F05
	lsr a
	bcc s_go
rb2:	lda $9F00
	bra s3
s_go:	lda _lk_tx+3            ; (9 + the payload, 173 at most)
	clc
	adc #9
	sta tmp3
	ldy #0
s_blk:	stz tmp1
	lda #48                 ; (48 x 256 loops of some 13 cycles)
	sta tmp2
s1:	lda $9F05
	and #$20                ; THRE: the FIFO is empty
	bne s_f
	dec tmp1
	bne s1
	dec tmp2
	bne s1
	bra s_r
s_f:	ldx #16
s_b:	lda _lk_tx,y
w0:	sta $9F00
	iny
	cpy tmp3
	beq s_r
	dex
	bne s_b
	bra s_blk
s_r:	TM_ADD 8
	rts

; a byte from the line into a, c clear; c set when none came within tmp1
; units of some 0.4 ms (256 loops of 13 cycles)
getb:	ldx #0
	ldy tmp1
s2:	lda $9F05
	lsr a
	bcs g_got
	dex
	bne s2
	dey
	bne s2
	sec
	rts
g_got:
rb1:	lda $9F00
	clc
	rts

; unsigned char __fastcall__ lk_recv(unsigned char slices): an answer into
; lk_rx, the interrupts off while it comes: 1 a frame, its CRC right; 0
; nothing came in slices x 6 ms; 2 something damaged, cut short or too long
_lk_recv:
	sta tmp3
	php
	sei
	stz ptr2                ; (bytes that are no frame's start: 256 at most)
.ifdef RD_TM
	stz tm_cat
	TM_GO
.endif
	jsr crcinit
	lda #15                 ; the first byte: some 6 ms, then the interrupts in
	sta tmp1
@sof:	jsr getb
	bcc @1
	TM_ADD 0
	cli
	nop
	sei
	TM_GO
	dec tmp3
	bne @sof
	lda #0
	bra @end
@1:	cmp #'V'
	beq @v
	dec ptr2
	bne @sof
@bad:	lda #2
@end:
.ifdef RD_TM
	jsr tm_end
.endif
	ldx #0
	plp
	rts
@v:
.ifdef RD_TM
	jsr tm_rx
.endif
	lda #LK_GAP
	sta tmp1
	lda #<(_lk_rx+1)
	sta ptr1
	lda #>(_lk_rx+1)
	sta ptr1+1
	lda #4                  ; the header's 4 bytes
	jsr gets
	bcs @bad
	lda _lk_rx+4            ; the length: 1024 at most
	cmp #4
	bcc @ok
	bne @bad
	lda _lk_rx+3
	bne @bad
@ok:	ldx _lk_rx+4            ; the payload: whole pages, then the rest with the CRC's 4
	stx ptr2+1
	beq @rest
@pg:	lda #0
	jsr gets
	bcs @bad
	dec ptr2+1
	bne @pg
@rest:	lda _lk_rx+3
	clc
	adc #4
	bcc @one
	pha                     ; (252-255 and the CRC: two goes)
	lda #0
	jsr gets
	pla
	bcs @bad
	tax
	beq @chk
	txa
@one:	jsr gets
	bcs @bad
@chk:	lda c0                  ; a frame and its CRC leave $DEBB20E3
	cmp #$E3
	bne @bad
	lda c1
	cmp #$20
	bne @bad
	lda c2
	cmp #$BB
	bne @bad
	lda c3
	cmp #$DE
	bne @bad
	lda #1
	bra @end

; a bytes (0: 256) more, stored from ptr1 on and into the CRC (ptr1 left
; past them); c set when one did not come within LK_GAP x 0.55 ms.
; (V1102) 72 cycles a byte as it comes (the 174 of 460,800 baud, the 87 of
; 921,600): y runs from 256 - a to 0, the store's address (written into
; the code) ptr1 - y; a byte not there: 17 cycles a look, 256 looks
; (tmp3) a unit
gets:	eor #$FF
	inc a                   ; (256 - a: 0 for 256)
	tay
	sta tmp2
	sec
	lda ptr1
	sbc tmp2
	sta st0+1
	sta ptr1
	lda ptr1+1
	sbc #0
	sta st0+2
	inc a
	sta ptr1+1              ; (past them: the address + 256)
g_b:	lda #LK_GAP
	sta tmp1
	stz tmp3
s5:	lda $9F05
	lsr a
	bcc g_m
rb3:	lda $9F00
st0:	sta $FFFF,y
	CRC
	iny
	bne g_b
	clc
	rts
g_m:	inc tmp3
	bne s5
	dec tmp1
	bne s5
	sec
	rts
