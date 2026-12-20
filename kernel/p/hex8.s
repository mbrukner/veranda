; Veranda bank P: Hex8 (V1021: from bank F, for the room its change count
; took; bank F's Hex8 reaches it through FarGo, for FSize)

.include "kernel.inc"

.export Hex8

; 8 hex digits from the input channel into the 4 bytes at zero page x
; (low byte first; the 32 bits shifted in replace all of them: no clear)
Hex8:	ldy #8
@1:	phy
	phx
	jsr k_chrin
	plx
	sec
	sbc #'0'
	cmp #10
	bcc @2
	sbc #7                  ; 'A' -> 10
@2:	and #$0F
	pha
	ldy #4
@3:	asl 0,x
	rol 1,x
	rol 2,x
	rol 3,x
	dey
	bne @3
	pla
	ora 0,x
	sta 0,x
	ply
	dey
	bne @1
	rts
