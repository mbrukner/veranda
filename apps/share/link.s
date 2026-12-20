; Veranda File Share: the serial line during the session (DECISIONS V940-V959)
;
; In AT+VFILE's mode the X16 starts every exchange: it sends a frame and
; the modem answers with one at once. So the line is read only while an
; answer is awaited, and then with the interrupts off, in a tight loop of
; the 16C550's status: no interrupt work (the ROM's frame interrupt alone
; is longer than the FIFO's 16 bytes at 115200: NET.md) can make the FIFO
; overrun, at any rate the UART has (14.7456 MHz / 16 = 921600 at most).
; The answer is at most a frame (1,033 bytes): some 22 ms at 460800, 90 at
; 115200 with the interrupts off; the program asks for smaller frames at
; the slower rates. vrser's interrupt half (SerIrq) stays installed for
; the frames' count but leaves the UART alone (ser_on 0).
;
; The UART's registers are reached by absolute addresses written into the
; code at lk_init (V91: an indexed store's dummy read could take a byte
; out of RBR).
;
; CRC-32 (zlib's, the firmware's) by a 1 KB table: some 35 cycles a byte.
;
; MIT licence (see LICENSE).

.export _lk_init, _lk_setdiv, _lk_send, _lk_recv, _lk_drain, _lk_crc, _lk_c
.export _lk_tx, _lk_rx, _lk_t0, _lk_t1, _lk_t2, _lk_t3
.importzp ptr1, ptr2, tmp1, tmp2, tmp3

LK_MAX  = 1024 + 9              ; a frame at most

.segment "BSS"
_lk_tx:	.res LK_MAX
_lk_rx:	.res LK_MAX
_lk_t0:	.res 256                ; the CRC table's four bytes
_lk_t1:	.res 256
_lk_t2:	.res 256
_lk_t3:	.res 256
want:	.res 2                  ; bytes still to come
tout:	.res 1                  ; the wait for a byte, in units of 256 x y loops

.segment "DATA"
_lk_c:	.dword 0                ; the CRC's register (the caller starts it at $FFFFFFFF)

.segment "CODE"

; void __fastcall__ lk_init(unsigned char lo): the UART at $9F00 + lo
_lk_init:
	sta rb0+1
	sta rb1+1
	sta w0+1
	sta d0+1
	clc
	adc #5                  ; LSR
	sta s0+1
	sta s1+1
	sta s2+1
	sec
	sbc #2                  ; LCR
	sta l0+1
	sta l1+1
	dec a                   ; FCR
	sta f0+1
	dec a                   ; DLM
	sta m0+1
	rts

; void __fastcall__ lk_setdiv(unsigned int d): 8N1 at divisor d, the FIFOs
; on and emptied
_lk_setdiv:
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
	rts

; void lk_drain(void): what waits in the receive FIFO thrown away
_lk_drain:
s0:	lda $9F05
	lsr a
	bcc L_lk_drain_r
rb0:	lda $9F00
	bra _lk_drain
L_lk_drain_r:	rts

; void __fastcall__ lk_send(unsigned int n): lk_tx's first n bytes, 16 at
; a time into the FIFO when it is empty; given up when the FIFO has not
; emptied in some 20 ms (V1043: a UART that stopped; the frame then gets
; no answer and is sent again)
_lk_send:
	sta ptr2
	stx ptr2+1
	lda #<_lk_tx
	sta ptr1
	lda #>_lk_tx
	sta ptr1+1
	ldy #0
L_lk_send_blk:	lda ptr2
	ora ptr2+1
	beq L_lk_send_done
	stz tmp1
	lda #48                 ; (48 x 256 loops of some 13 cycles)
	sta tmp2
s1:	lda $9F05
	and #$20                ; THRE: the FIFO is empty
	bne L_lk_send_go
	dec tmp1
	bne s1
	dec tmp2
	bne s1
	rts
L_lk_send_go:	ldx #16
L_lk_send_b:	lda (ptr1),y
w0:	sta $9F00
	iny
	bne L_lk_send_n
	inc ptr1+1
L_lk_send_n:	lda ptr2
	bne L_lk_send_d
	dec ptr2+1
L_lk_send_d:	dec ptr2
	lda ptr2
	ora ptr2+1
	beq L_lk_send_done
	dex
	bne L_lk_send_b
	bra L_lk_send_blk
L_lk_send_done:	rts

; one byte from the line into a, c clear; c set when none came within
; tout units (some 0.42 ms each: 256 loops of 13 cycles)
getb:	ldx #0
	ldy tout
L_getb_w:
s2:	lda $9F05
	lsr a
	bcs L_getb_got
	dex
	bne L_getb_w
	dey
	bne L_getb_w
	sec
	rts
L_getb_got:
rb1:	lda $9F00
	clc
	rts

; unsigned int lk_recv(void): a frame into lk_rx, the interrupts off while
; it comes: the bytes stored ('V' .. its CRC), 0 when nothing came (some
; 300 ms, in 25 ms slices with the interrupts let in between), or fewer than a frame when it stopped (25 ms between bytes) or
; its length was past LK_MAX. The CRC and seq are the caller's to check.
_lk_recv:
	php
	sei
	lda #<_lk_rx
	sta ptr1
	lda #>_lk_rx
	sta ptr1+1
	lda #60                 ; the first byte: 12 slices of some 25 ms,
	sta tout                ; the interrupts let in between them (V951)
	lda #12
	sta tmp3
	stz tmp2                ; (256 bytes that are not a frame's start at most)
L_lk_recv_sof:	jsr getb
	bcc L_lk_recv_1
	cli                     ; (a waiting frame interrupt runs here: the mouse
	nop                     ; and the clock go on; an answer that starts in
	sei                     ; it may overrun the FIFO: its CRC fails, it is
	dec tmp3                ; asked for again)
	bne L_lk_recv_sof
L_lk_recv_none:	lda #0                  ; nothing
	tax
	plp
	rts
L_lk_recv_1:	cmp #'V'
	beq L_lk_recv_v
	dec tmp2                ; (what came before a frame: skipped)
	beq L_lk_recv_none
	bra L_lk_recv_sof
L_lk_recv_v:
	sta _lk_rx
	inc ptr1                ; (ptr1: where the next byte goes)
	lda #60                 ; between bytes: some 25 ms
	sta tout
	lda #4                  ; the header's 4 bytes
	sta want
	stz want+1
	jsr gets
	bcs L_lk_recv_short
	; the length: lk_rx[3], lk_rx[4]; at most LK_MAX - 9
	lda _lk_rx+4
	cmp #>(LK_MAX - 9)
	bcc L_lk_recv_ok
	bne L_lk_recv_long
	lda _lk_rx+3
	cmp #<(LK_MAX - 9) + 1
	bcs L_lk_recv_long
L_lk_recv_ok:	lda _lk_rx+3
	clc
	adc #4                  ; the CRC's 4
	sta want
	lda _lk_rx+4
	adc #0
	sta want+1
	jsr gets
L_lk_recv_short:	; the count stored: ptr1 - lk_rx
	lda ptr1
	sec
	sbc #<_lk_rx
	pha
	lda ptr1+1
	sbc #>_lk_rx
	tax
	pla
	plp
	rts
L_lk_recv_long:	lda #1
	ldx #0
	plp
	rts

; want bytes more, stored from ptr1 on (ptr1 left past the last one); c
; set when one did not come
gets:	lda want
	ora want+1
	bne L_gets_more
	clc                     ; all came
	rts
L_gets_more:	jsr getb
	bcs L_gets_r                  ; (c set: one did not come)
	sta (ptr1)
	inc ptr1
	bne L_gets_d0
	inc ptr1+1
L_gets_d0:	lda want
	bne L_gets_d
	dec want+1
L_gets_d:	dec want
	bra gets
L_gets_r:	rts

; void __fastcall__ lk_crc(const void *p, unsigned int n): lk_c updated
; with n bytes at p (zlib's CRC-32 without its first and last inversion:
; the caller starts lk_c at $FFFFFFFF and inverts it at the end)
_lk_crc:
	sta tmp1
	stx tmp2
	jsr popptr1
	ldy #0
L_lk_crc_lp:	lda tmp1
	ora tmp2
	beq L_lk_crc_end
	lda (ptr1),y
	eor _lk_c
	tax
	lda _lk_c+1
	eor _lk_t0,x
	sta _lk_c
	lda _lk_c+2
	eor _lk_t1,x
	sta _lk_c+1
	lda _lk_c+3
	eor _lk_t2,x
	sta _lk_c+2
	lda _lk_t3,x
	sta _lk_c+3
	iny
	bne L_lk_crc_n
	inc ptr1+1
L_lk_crc_n:	lda tmp1
	bne L_lk_crc_d
	dec tmp2
L_lk_crc_d:	dec tmp1
	bra L_lk_crc_lp
L_lk_crc_end:	rts

.import popptr1
