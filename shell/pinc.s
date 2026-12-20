; Veranda shell: the pins' files kept with the kept desktop (DECISIONS
; V1024; pinsrd.c's pins_icons, overlay 20).
;
; A pure desktop (APPF_PURE) keeps its banks between its runs (V561);
; record 0's bank (bWin - 1) is free from DK_SPARE on, and the kernel
; zeroes the byte there whenever the desktop came from the card instead.
; There: a mark and cardChanges as it was (3 bytes), the trash's answer
; and cardChanges when it was asked (3: win.c's trash_full, V1027), then
; the pins' entries one after the other, in the pins' order: the pin (its folder,
; 0, its name, 0), its state (0 its file not there, 1 read), bytes 96 to
; 507 of its file (the tile block, the I3 offset, the info block), then
; its colour icon when look3.c's own read it from the file (its tile
; count n, then its 146 + 32 n bytes; $FF none kept), and $FF after the
; last. While the mark is there and cardChanges is the same, a pin whose
; entry holds the same pin is not read again, nor its colour icon; the
; first that differs and those after it are read and kept again. Entries
; that do not fit are not kept (read every time).
;
; unsigned char pc_open(void):  1 if the entries hold, 2 if the card changed
;                 since, 0 none (the pass begins)
; unsigned char pc_load(void):  the next pin (P) from its entry: its
;                 state + 1, buf's bytes 96 to 507 from it; 0 none
;                 (pcHit, the same)
; void __fastcall__ pc_save(unsigned char s):  that pin (buf from its
;                 file) into its entry, state s, unless it came from there
; void pc_seal(void):  the end, the mark and cardChanges written (the
;                 pass ends)
; unsigned char pc_stget(void), void pc_stput(void):  look3.c's own: the
;                 colour icon (buf) from the pin's entry (none kept: the
;                 pin's folder made current), else look3b.c's ic3_stget; into it when the entry was just written, and
;                 ic3_stput
.include "veranda.inc"

.export _pc_open, _pc_load, _pc_save, _pc_seal, _pcHit, _pc_stget, _pc_stput, _pc_trash
.import _bWin, _P, _buf, _bIc2, _bFiles, _ovl_bk, _ovl_fn, _ovl_go, _ic3_stget, _ic3_stput, _trash_full

PSZ    = 130                    ; sizeof(struct pin): PINDIR 62 + PINNAME 68 (pinsrd.c checks it)
PINDIR = 62
MARK   = $A5
HDR    = 6                      ; the header's bytes
LIM    = $C000 - (PSZ + 2)      ; the last end: an entry read there stays in the bank
DAT    = 96                     ; the file's bytes kept: DAT to 507
DLEN   = 508 - DAT
CK     = _buf + 512             ; the pin as kept, then its state
CE     = _buf + 768             ; an entry's bytes read (both past the I3 block's 658)

.segment "OVL20BSS"
_pcHit:	.res 1
pcOn:	.res 1                  ; the entries from off on hold
nosv:	.res 1                  ; no room left
i3w:	.res 1                  ; the pin's entry just written: its icon may follow
cl:	.res 1                  ; CK's length (the state not counted)
hdr:	.res 2                  ; cardChanges at pc_open
tr:	.res 3                  ; the trash's bytes (V1027)
off:	.res 2                  ; the next entry
ent:	.res 2                  ; the pin's entry
i3at:	.res 2                  ; the pin's icon byte; hi 0 none
n3:	.res 2                  ; an icon's length

.segment "OVERLAY20"

_pc_open:
	lda #$FF                ; (the trash: none kept)
	sta tr+2
	lda #<(DK_SPARE + HDR)
	sta off
	lda #>(DK_SPARE + HDR)
	sta off+1
	stz nosv
	stz i3w
	stz i3at+1
	lda cardChanges
	sta hdr
	lda cardChanges+1
	sta hdr+1
	jsr rdH
	ldx #0
	lda CE
	cmp #MARK
	bne @n
	ldy #2                  ; (the trash's answer kept: V1027)
@t:	lda CE+3,y
	sta tr,y
	dey
	bpl @t
	ldx #2
	lda CE+1
	cmp hdr
	bne @n
	lda CE+2
	cmp hdr+1
	bne @n
	ldx #1
@n:	txa
	and #1
	sta pcOn
	txa
	ldx #0
	rts

_pc_load:
	stz _pcHit
	stz i3w
	stz i3at+1
	lda off
	sta ent
	lda off+1
	sta ent+1
	lda pcOn
	beq @r
	jsr cmpk
	lda off
	ldx off+1
	ldy cl
	iny
	jsr rd
	ldy #0
@c:	lda CK,y
	cmp CE,y
	bne @m
	iny
	cpy cl
	bne @c
	lda CE,y                ; its state
	ina
	sta _pcHit
	tya
	ina
	jsr adv
	jsr fromOff
	lda #<(_buf + DAT)
	ldx #>(_buf + DAT)
	jsr toR1
	jsr xD
	lda off                 ; its icon
	sta i3at
	ldx off+1
	stx i3at+1
	ldy #1
	jsr rd
	lda #1
	jsr adv
	lda CE
	cmp #$FF
	beq @r
	jsr len3
	jsr add
	bra @r
@m:	stz pcOn
@r:	lda _pcHit
	ldx #0
	rts

_pc_save:
	ldx _pcHit
	bne pcR
	stz pcOn                ; (the entries after it move)
	ldx ent
	stx off
	ldx ent+1
	stx off+1
	ldx nosv
	bne pcR
	pha
	jsr cmpk
	pla
	sta CK,y
	lda cl                  ; room: off + cl + 1 + DLEN + 1
	clc
	adc #<(DLEN + 2)
	ldx #>(DLEN + 2)
	bcc @a
	inx
@a:	clc
	adc off
	pha
	txa
	adc off+1
	tax
	pla
	jsr fits
	bcs @no
	lda #<CK
	ldx #>CK
	jsr fromR0
	jsr toOff
	lda cl
	ina
	pha
	ldx #0
	jsr xfer
	pla
	jsr adv
	lda #<(_buf + DAT)
	ldx #>(_buf + DAT)
	jsr fromR0
	jsr toOff
	jsr xD
	lda off
	sta i3at
	ldx off+1
	stx i3at+1
	jsr toR1
	lda #$FF
	jsr put1
	lda #1
	sta i3w
	jmp adv
@no:	inc nosv
pcR:	rts

_pc_seal:
	stz _pcHit
	stz i3w
	stz i3at+1
	jsr toOff
	lda #$FF                ; the end
	jsr put1
	lda #MARK
	sta CE
	lda hdr
	sta CE+1
	lda hdr+1
	sta CE+2
	ldy #2
@t:	lda tr,y
	sta CE+3,y
	dey
	bpl @t
wrH:	lda #<CE                ; CE's HDR bytes the header
	ldx #>CE
	jsr fromR0
	lda #<DK_SPARE
	ldx #>DK_SPARE
	jsr toR1
	lda #HDR
	ldx #0
	jmp xfer

; (V1027) unsigned char pc_trash(void): files.c's trash_full, its answer
; kept with cardChanges: asked again only when the card changed (the
; header there: the pins' pass wrote it since the desktop came from the
; card, or its answer is none, $FF)
_pc_trash:
	jsr rdH
	lda CE
	cmp #MARK
	bne @a
	lda CE+5
	bmi @a
	lda CE+3
	cmp cardChanges
	bne @a
	lda CE+4
	cmp cardChanges+1
	bne @a
	lda CE+5
	ldx #0
	rts
@a:	lda #<_trash_full
	ldx #>_trash_full
	sta _ovl_fn
	stx _ovl_fn+1
	lda _bFiles
	sta _ovl_bk
	lda cardChanges         ; (before it: a change while it reads is seen next time)
	pha
	lda cardChanges+1
	pha
	jsr _ovl_go
	sta CE+5
	pla
	sta CE+4
	pla
	sta CE+3
	lda CE
	cmp #MARK
	bne @r                  ; (no header yet: nothing kept)
	jsr wrH
@r:	lda CE+5
	ldx #0
	rts

; the header into CE
rdH:	lda #<DK_SPARE
	ldx #>DK_SPARE
	ldy #HDR
	jmp rd

_pc_stget:
	lda i3at+1
	beq @f
	lda _pcHit
	beq @f
	lda i3at
	ldx i3at+1
	ldy #1
	jsr rd
	lda CE
	cmp #$FF
	beq @d
	jsr len3
	jsr i3n
	jsr fromR0
	lda #<_buf
	ldx #>_buf
	jsr toR1
	lda n3
	ldx n3+1
	jsr xfer
	lda #1
	ldx #0
	rts
@d:	lda #<_P                ; (its file not open: its folder current, for own's read)
	sta r0L
	lda #>_P
	sta r0H
	jsr ChDir
@f:	lda #<_ic3_stget
	ldx #>_ic3_stget
go:	sta _ovl_fn
	stx _ovl_fn+1
	lda _bIc2
	sta _ovl_bk
	jmp _ovl_go

_pc_stput:
	lda i3w
	beq @f
	stz i3w
	lda _buf+1
	cmp #3
	bne @f
	lda _buf
	cmp #17
	bcs @f
	jsr len3
	sec                     ; the end: i3at + 1 + n3
	lda i3at
	adc n3
	pha
	lda i3at+1
	adc n3+1
	tax
	pla
	jsr fits
	bcs @f
	sta off
	stx off+1
	lda i3at
	ldx i3at+1
	jsr toR1
	lda _buf
	jsr put1
	jsr i3n
	jsr toR1
	lda #<_buf
	ldx #>_buf
	jsr fromR0
	lda n3
	ldx n3+1
	jsr xfer
@f:	lda #<_ic3_stput
	ldx #>_ic3_stput
	bra go

; CK, cl: P as kept (its folder to its 0, its name to its 0)
cmpk:	ldx #0
	ldy #0
@d:	lda _P,x
	sta CK,y
	iny
	inx
	cmp #0
	beq @e
	cpx #PINDIR
	bne @d
@e:	ldx #PINDIR
@n:	lda _P,x
	sta CK,y
	iny
	inx
	cmp #0
	beq @f
	cpx #PSZ
	bne @n
@f:	sty cl
	rts

; n3 = 146 + 32 a
len3:	stz n3+1
	ldx #5
@s:	asl a
	rol n3+1
	dex
	bne @s
	clc
	adc #146
	sta n3
	bcc @r
	inc n3+1
@r:	lda n3
	ldx n3+1
	rts

; a/x = i3at + 1
i3n:	lda i3at
	ldx i3at+1
	ina
	bne @r
	inx
@r:	rts

; off += a (adv), a/x (add)
adv:	ldx #0
add:	clc
	adc off
	sta off
	txa
	adc off+1
	sta off+1
	rts

; carry set: a/x past LIM
fits:	cmp #<(LIM + 1)
	pha
	txa
	sbc #>(LIM + 1)
	pla
	rts

; y bytes at a/x into CE
rd:	jsr fromR0
	lda #<CE
	ldx #>CE
	jsr toR1
	tya
	ldx #0
	bra xfer

; a into r1's byte
put1:	sta CE
	lda #<CE
	ldx #>CE
	jsr fromR0
	lda #1
	ldx #0
	bra xfer

; DLEN bytes from r0 to r1, off past them
xD:	lda #<DLEN
	ldx #>DLEN
	jsr xfer
	lda #<DLEN
	ldx #>DLEN
	bra add

fromOff: lda off
	ldx off+1
fromR0:	sta r0L
	stx r0H
	rts
toOff:	lda off
	ldx off+1
toR1:	sta r1L
	stx r1H
	rts

; a/x bytes from r0 to r1; the bank record 0's (bWin - 1) for $A000 on
xfer:	sta r2L
	stx r2H
	ldx _bWin
	dex
	stx r3L
	stx r3H
	jmp BankCopy
