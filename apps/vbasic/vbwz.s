; VeraBASIC Run: overlay 8, the windows' order (DECISIONS V780, V781);
; the editor's Run and the console too (V840). Included after vbdlg.s.
;
; A program's windows (WINDOW #1 .. #4) lie one over another in the order
; they were opened (wz_o, the bottom first). Nothing of a window's pixels
; is kept in RAM; the back screen keeps what the top one covers:
;
;   wz_tb 0: the back screen is the screen (everything drawn to both);
;   wz_tb 1: the back screen is the screen without the top window: the
;            top window is drawn to the foreground only, every other one
;            to both, so the back screen under the top window stays as it
;            would be with the top window gone.
;
; A window opened goes on top: the top window before it is copied to the
; back screen first (ImprintRectangle), then wz_tb is 1. The top window
; closed with wz_tb 1 comes off with RecoverRectangle: what it covered is
; back as it is now (V780). Any other close (a window under another, or the
; top one when wz_tb is 0: after it was opened again) erases it to the
; desk and draws the chrome of the windows it uncovers again, their bodies
; there cleared (wz_close, then overlay 6 with wz_hole).
;
; Drawing into a window under another (wz_run, the drawing statements of
; overlays 7 and 8 and the chrome's title and status bar) is clipped to
; the window's visible part (V781): its body (or the chrome's rectangle)
; less the windows over it, as at most MAXP rectangles, the statement run
; once with the kernel's clip on each. With wz_tb 1 it runs twice: on the
; back screen less the windows between (not the top one), then on the
; foreground less all of them. The colours (PAPER, CARDS, a title band's),
; COPY and SCROLL are not clipped (the kernel's clip does not reach them).
;
; Between statements dispBufferOn is the foreground alone while wz_tb is
; 1, so that the kernel's menus and dialog boxes keep what they cover on
; the save-under stack, not on the back screen.
;
; MIT licence (LICENSE).

MAXP	= 8                     ; pieces of a visible part

.segment "OVL8BSS"
wz_n:	.res 1                  ; open windows in wz_o
wz_o:	.res 4                  ; their indices (0-3), the bottom first
wz_tb:	.res 1                  ; 1: the back screen lacks the top window
wz_w:	.res 1                  ; the window drawn into ($FF: the screen)
wz_p:	.res 1                  ; its place in wz_o
wz_fn:	.res 2                  ; the statement's routine (bank _vx_wb)
wz_i:	.res 1
wz_pn:	.res 1                  ; the pieces: left, right, top, bottom (words)
; the rest only within a call (a statement's; wz_close's, wz_hole's and
; wz_colours's within WINDOW CLOSE): in the editor's builds (V840) over
; vbfloat.s's variables, since overlay 8 has no room for both there and
; float5 runs only while a line is tokenized, never inside a statement
.struct WZ
        pc      .res ::MAXP * 8
        qn      .res 1
        q       .res ::MAXP * 8
        j       .res 1          ; wz_less's
        k       .res 1
        t       .res 1          ; wz_off's, wz_x8's
        hc      .res 4          ; (wz_close) its cards: left, right, top, bottom
        rep     .res 1          ; the windows whose chrome comes again (bits)
        e       .res 1          ; wz_rect: the shadow taken in (1)
        cx      .res 5          ; wz_crect: x, w, y, h, colour
; words reached by offsets from wz_v (wz_cmp, wz_cpy, wz_inc, wz_dec)
        r       .res 8          ; a rectangle cut away (left, right, top, bottom)
        cur     .res 8          ; the piece being cut
        f       .res 8          ; a fragment
        m       .res 4          ; the rows both have (top, bottom)
        h       .res 8          ; (wz_close) the area the window left
        b       .res 9          ; the rectangle the pieces start from; 1: clipped
.endstruct
.ifdef VB_IDE
WZS	= F5::bn
.assert .sizeof(WZ) <= F5::f5bss_n, error, "vbwz.s: its variables are more than vbfloat.s's"
.else
WZS:	.res .sizeof(WZ)
.endif
wz_pc	= WZS + WZ::pc
wz_qn	= WZS + WZ::qn
wz_q	= WZS + WZ::q
wz_j	= WZS + WZ::j
wz_k	= WZS + WZ::k
wz_t	= WZS + WZ::t
wz_hc	= WZS + WZ::hc
wz_rep	= WZS + WZ::rep
wz_e	= WZS + WZ::e
wz_cx	= WZS + WZ::cx
wz_v	= wz_r
wz_r	= WZS + WZ::r
wz_cur	= WZS + WZ::cur
wz_f	= WZS + WZ::f
wz_m	= WZS + WZ::m
wz_h	= WZS + WZ::h
wz_b	= WZS + WZ::b
VR	= 0
VC	= 8
VF	= 16
VM	= 24
VH	= 28

.segment "OVERLAY8"

ST_BOTH	= ST_WR_FORE | ST_WR_BACK

; carry set if word o1 >= word o2 (offsets from wz_v)
.macro CMPV o1, o2
	ldx #o1
	ldy #o2
	jsr wz_cmp
.endmacro
; word o2 = word o1
.macro CPYV o1, o2
	ldx #o1
	ldy #o2
	jsr wz_cpy
.endmacro

wz_cmp:	lda wz_v,x
	cmp wz_v,y
	lda wz_v+1,x
	sbc wz_v+1,y
	rts
wz_cpy:	lda wz_v,x
	sta wz_v,y
	lda wz_v+1,x
	sta wz_v+1,y
	rts
; word y = word x + 1
wz_inc:	clc
	lda wz_v,x
	adc #1
	sta wz_v,y
	lda wz_v+1,x
	adc #0
	sta wz_v+1,y
	rts
; word y = word x - 1
wz_dec:	sec
	lda wz_v,x
	sbc #1
	sta wz_v,y
	lda wz_v+1,x
	sbc #0
	sta wz_v+1,y
	rts

; a program starts
wz_reset:
	stz wz_n
; (V840) the debugger's Continue: its break put the whole screen on the
; back screen (vbdbg.s), so the back screen is the screen
wz_flat0:
	stz wz_tb
; dispBufferOn between statements
wz_idle:
	lda #ST_BOTH
	sta _vx_db
wz_idb:	lda #ST_BOTH
	ldx wz_tb
	beq @s
	lda #ST_WR_FORE
@s:	sta dispBufferOn
	rts

;---------------------------------------------------------------
; the order
;---------------------------------------------------------------
; x = window a's place in wz_o, carry set; carry clear if not there
wz_find:
	ldx #0
@l:	cpx wz_n
	bcs @no
	cmp wz_o,x
	beq @y
	inx
	bra @l
@y:	sec
	rts
@no:	clc
	rts

; window a out of the order
wz_drop:
	jsr wz_find
	bcc @r
@l:	inx
	cpx wz_n
	bcs @d
	lda wz_o,x
	sta wz_o-1,x
	bra @l
@d:	dec wz_n
@r:	rts

; a = the top window
wz_top:	ldx wz_n
	lda wz_o-1,x
	rts

; x = window a's offset in _vx_wins (a * 7)
wz_off:	sta wz_t
	asl a
	asl a
	asl a
	sec
	sbc wz_t
	tax
	rts

; wz_r = window a's rectangle in pixels (wz_e 1: with its shadow), on
; the screen
wz_rect:
	jsr wz_off
	lda _vx_wins,x          ; left = x * 8
	jsr wz_x8
	sta wz_r
	sty wz_r+1
	lda _vx_wins,x          ; right = (x + w) * 8 - 1 (+ 4)
	clc
	adc _vx_wins+2,x
	jsr wz_end
	cpy #>640               ; (the screen: 639, 479)
	bcc @x
	cmp #<640
	bcc @x
	lda #<639
@x:	sta wz_r+2
	sty wz_r+3
	lda _vx_wins+1,x        ; top = y * 8
	jsr wz_x8
	sta wz_r+4
	sty wz_r+5
	lda _vx_wins+1,x        ; bottom
	clc
	adc _vx_wins+3,x
	jsr wz_end
	cpy #>480
	bcc @y
	cmp #<480
	bcc @y
	lda #<479
@y:	sta wz_r+6
	sty wz_r+7
	rts
; a/y = a * 8
wz_x8:	ldy #0
	sty wz_t
	asl a
	rol wz_t
	asl a
	rol wz_t
	asl a
	rol wz_t
	ldy wz_t
	rts
; a/y = a * 8 - 1, + 3 with the shadow (wz_e and the window's flag; x kept)
wz_end:	jsr wz_x8
	sta wz_cx
	lda wz_e
	beq @m
	lda _vx_wins+6,x
	and #4                  ; VW_SHADOW
	beq @m
	lda wz_cx
	clc
	adc #3
	bcc @r
	iny
	rts
@m:	lda wz_cx
	bne @d
	dey
@d:	dec a
@r:	rts

;---------------------------------------------------------------
; the pieces
;---------------------------------------------------------------
; the pieces = wz_b
wz_start:
	ldx #7
@c:	lda wz_b,x
	sta wz_pc,x
	dex
	bpl @c
	lda #1
	sta wz_pn
	rts

; the pieces less the windows from place a to place x - 1 of wz_o (their
; shadows too)
wz_less:
	sta wz_j
	stx wz_k
@l:	lda wz_j
	cmp wz_k
	bcs @r
	tax
	lda wz_o,x
	ldx #1
	stx wz_e
	jsr wz_rect
	jsr wz_sub
	inc wz_j
	bra @l
@r:	rts

; the pieces less wz_r
wz_sub:	stz wz_qn
	stz wz_i
@l:	lda wz_i
	cmp wz_pn
	bcs @d
	asl a
	asl a
	asl a
	tax
	ldy #0
@c:	lda wz_pc,x
	sta wz_cur,y
	inx
	iny
	cpy #8
	bne @c
	jsr wz_cut
	inc wz_i
	bra @l
@d:	lda wz_qn
	sta wz_pn
	asl a
	asl a
	asl a
	tax
	beq @e
@m:	dex
	lda wz_q,x
	sta wz_pc,x
	txa
	bne @m
@e:	rts

; wz_cur less wz_r into wz_q
wz_cut:	CMPV VC+2, VR           ; cur.right < r.left: apart
	bcc @all
	CMPV VR+2, VC           ; r.right < cur.left
	bcc @all
	CMPV VC+6, VR+4         ; cur.bottom < r.top
	bcc @all
	CMPV VR+6, VC+4         ; r.bottom < cur.top
	bcs @cut
@all:	ldx #7
@a:	lda wz_cur,x
	sta wz_f,x
	dex
	bpl @a
	jmp wz_put
@cut:	; the rows both have: the lower top, the higher bottom
	CPYV VC+4, VM
	CMPV VR+4, VC+4
	bcc @t
	CPYV VR+4, VM
@t:	CPYV VC+6, VM+2
	CMPV VC+6, VR+6
	bcc @b
	CPYV VR+6, VM+2
@b:	; above it: cur.top .. r.top - 1, the whole width
	CMPV VC+4, VR+4
	bcs @nt
	jsr wz_fw
	CPYV VC+4, VF+4
	ldx #VR+4
	ldy #VF+6
	jsr wz_dec
	jsr wz_put
@nt:	; below it: r.bottom + 1 .. cur.bottom
	CMPV VR+6, VC+6
	bcs @nb
	jsr wz_fw
	ldx #VR+6
	ldy #VF+4
	jsr wz_inc
	CPYV VC+6, VF+6
	jsr wz_put
@nb:	; left of it: cur.left .. r.left - 1, the rows both have
	CMPV VC, VR
	bcs @nl
	jsr wz_fm
	CPYV VC, VF
	ldx #VR
	ldy #VF+2
	jsr wz_dec
	jsr wz_put
@nl:	; right of it: r.right + 1 .. cur.right
	CMPV VR+2, VC+2
	bcs wz_r1
	jsr wz_fm
	ldx #VR+2
	ldy #VF
	jsr wz_inc
	CPYV VC+2, VF+2
	; fall through
; wz_f into wz_q (more than MAXP: left out, so never drawn over a window)
wz_put:	lda wz_qn
	cmp #MAXP
	bcs wz_r1
	asl a
	asl a
	asl a
	tay
	ldx #0
@c:	lda wz_f,x
	sta wz_q,y
	iny
	inx
	cpx #8
	bne @c
	inc wz_qn
wz_r1:	rts
; a fragment the piece's width
wz_fw:	ldx #3
@c:	lda wz_cur,x
	sta wz_f,x
	dex
	bpl @c
	rts
; a fragment on the rows both have
wz_fm:	ldx #3
@c:	lda wz_m,x
	sta wz_f+4,x
	dex
	bpl @c
	rts

;---------------------------------------------------------------
; a statement run in the window in use (overlay 6's xsp: r14 the
; routine, _vx_wb its bank, _vx_cw the window in use (0 the screen),
; _vx_wl not 0 for a drawing statement)
;---------------------------------------------------------------
wz_run:	jsr wz_fn14
	ldx #8                  ; from WINDOW USE's clip
@c:	lda _vx_clip,x
	sta wz_b,x
	dex
	bpl @c
	lda _vx_cw
	dec a
	sta wz_w
	lda _vx_wl
	beq wz_once
	lda wz_b+8
	beq wz_once             ; (no clip: the screen)
	bra wz_core

; the chrome of window t0 (overlay 6: r14 o1_wtitle or o1_wstatus, bank 7):
; its rectangle less the windows over it
wz_chrome:
	jsr wz_fn7
	lda t0
	sta wz_w
	stz wz_e
	jsr wz_rect
	ldx #7
@c:	lda wz_r,x
	sta wz_b,x
	dex
	bpl @c
	stz wz_b+8              ; (not covered: no clip, as before)
	; fall through

; window wz_w (wz_b its area): drawn on its visible part
wz_core:
	lda wz_w
	jsr wz_find
	bcc wz_once             ; (not open: as before)
	stx wz_p
	inx
	cpx wz_n
	bcs wz_once             ; the top one
	lda wz_tb
	beq @one
	lda #ST_WR_BACK         ; the back screen: less the windows between
	sta _vx_db
	ldx wz_n
	dex
	jsr wz_vis
	lda #ST_WR_FORE
	bra @fg
@one:	lda #ST_BOTH
@fg:	sta _vx_db              ; the foreground (and the back screen): less all
	ldx wz_n
	jsr wz_vis
	jmp wz_idle

; once, with WINDOW USE's clip (overlays 7 and 8 as before); the top
; window with wz_tb 1 on the foreground only
wz_once:
	ldx wz_tb
	beq @b
	jsr wz_top
	cmp wz_w
	bne @b
	lda #ST_WR_FORE
	bra @s
@b:	lda #ST_BOTH
@s:	sta _vx_db
	lda wz_b+8
	beq @n
	ldx #3
@c:	lda wz_b,x
	sta leftMargin,x
	lda wz_b+4,x
	sta windowTopW,x
	dex
	bpl @c
	lda #1
	sta clipOn
@n:	jsr wz_call
	jsr unclip8
	jmp wz_idle

; the pieces of wz_b less the windows from place wz_p + 1 to x - 1, the
; routine once on each
wz_vis:	phx
	jsr wz_start
	plx
	lda wz_p
	inc a
	jsr wz_less
	stz wz_i
@l:	lda wz_i
	cmp wz_pn
	bcc @p
	rts
@p:	asl a                   ; the kernel's clip = the piece (wz_b stays:
	asl a                   ; a second pass starts from it)
	asl a
	tax
	ldy #0
@c:	lda wz_pc,x
	sta leftMargin,y
	lda wz_pc+4,x
	sta windowTopW,y
	inx
	iny
	cpy #4
	bne @c
	lda #1
	sta clipOn
	lda wz_i
	pha
	jsr wz_call
	pla
	sta wz_i
	jsr unclip8
	inc wz_i
	bra @l

wz_call:
	lda wz_fn
	ldx wz_fn+1
	ldy _vx_wb
	jmp bcall
; wz_fn = r14 (in bank 7: wz_fn7)
wz_fn7:	lda _vx_ovl7
	sta _vx_wb
wz_fn14:
	lda r14
	sta wz_fn
	lda r14+1
	sta wz_fn+1
	rts

; ICON id, x, y, picture$, procedure (overlay 6: _vx_cw the window in use):
; once, as wz_once
wz_icon:
	lda #<d_icon
	sta wz_fn
	lda #>d_icon
	sta wz_fn+1
	lda _vx_ovl8
	sta _vx_wb
	lda _vx_cw
	dec a
	sta wz_w
	stz wz_b+8
	jmp wz_once

;---------------------------------------------------------------
; WINDOW #t0 opened (t1 1: it was open): it goes on top
;---------------------------------------------------------------
wz_open:
	jsr wz_flat
	lda t0
	jsr wz_drop
	ldx wz_n
	lda t0
	sta wz_o,x
	inc wz_n
	lda t1
	bne wz_r2               ; (open again: drawn to both, wz_tb 0)
	inc wz_tb
	lda #ST_WR_FORE         ; o1_win draws to the foreground only
	sta _vx_db
	rts

; wz_tb 0: the top window copied to the back screen
wz_flat:
	lda wz_tb
	beq wz_r2
	stz wz_tb
	jsr wz_top
	ldx #1
	stx wz_e
	jsr wz_rect
	jsr wz_regs
	jmp WImprintRectangle

; r3, r4, r11, r12 = wz_r (the clip off)
wz_regs:
	jsr unclip8
	ldx #3
@c:	lda wz_r,x
	sta r3,x
	lda wz_r+4,x
	sta r11,x
	dex
	bpl @c
wz_r2:	rts

;---------------------------------------------------------------
; WINDOW CLOSE #t0: its area back. Out: x = wz_rep, the windows (bits)
; whose chrome overlay 6 draws again (o1_win, through wz_hole), then
; wz_colours
;---------------------------------------------------------------
wz_close:
	stz wz_rep
	lda #1
	sta wz_e
	lda t0
	jsr wz_rect
	ldx #7
@h:	lda wz_r,x
	sta wz_h,x
	sta wz_b,x
	dex
	bpl @h
	lda t0                  ; its cards (with the shadow's)
	jsr wz_off
	lda _vx_wins,x
	sta wz_hc
	clc
	adc _vx_wins+2,x
	sta wz_hc+1
	lda _vx_wins+1,x
	sta wz_hc+2
	clc
	adc _vx_wins+3,x
	sta wz_hc+3
	lda _vx_wins+6,x
	and #4
	beq @ns
	inc wz_hc+1
	inc wz_hc+3
@ns:	lda wz_tb               ; the top one, its covered part on the back screen
	beq @erase
	jsr wz_top
	cmp t0
	bne @erase
	stz wz_tb
	jsr wz_drop
	jsr wz_regs
	jsr WRecoverRectangle
	bra @col
@erase:	jsr wz_flat
	lda t0
	jsr wz_find
	stx wz_p
	; erased to the desk where no window is over it
	lda #<wz_erase
	sta wz_fn
	lda #>wz_erase
	sta wz_fn+1
	lda _vx_ovl8
	sta _vx_wb
	ldx wz_n
	jsr wz_vis
	; the windows under it that it touched: their chrome again
	ldx wz_p
@u:	dex
	bmi @ud
	phx
	lda wz_o,x
	pha
	ldx #1
	stx wz_e
	jsr wz_rect
	CMPV VR+2, VH           ; (do they meet?)
	bcc @nx
	CMPV VH+2, VR
	bcc @nx
	CMPV VR+6, VH+4
	bcc @nx
	CMPV VH+6, VR+4
@nx:	pla
	bcc @nm
	tax
	lda wz_bit,x
	ora wz_rep
	sta wz_rep
@nm:	plx
	bra @u
@ud:	lda t0
	jsr wz_drop
	lda wz_rep
	bne @r                  ; (overlay 6 draws them, then wz_colours)
@col:	jsr wz_colours
@r:	jsr wz_idle
	ldx wz_rep
	rts
wz_bit:	.byte 1, 2, 4, 8
; a piece erased (wz_vis's routine), on both screens
wz_erase:
	lda #ST_BOTH
	sta dispBufferOn
	lda #0
	jsr SetPattern
	ldx #3
@c:	lda leftMargin,x
	sta r3,x
	lda windowTopW,x
	sta r11,x
	dex
	bpl @c
	jmp WRectangle

; overlay 6, for a window of wz_rep (t0): its chrome (r14 o1_win) on the
; area the closed one left, less the windows over it
wz_hole:
	jsr wz_fn7
	lda #1
	sta wz_e
	lda t0
	sta wz_w
	jsr wz_rect
	ldx #0                  ; wz_b = wz_r and wz_h: the larger left and
@m:	lda wz_r,x              ; top, the smaller right and bottom
	cmp wz_h,x
	lda wz_r+1,x
	sbc wz_h+1,x
	txa
	and #2
	beq @x
	bcc @r
	bra @h
@x:	bcs @r
@h:	lda wz_h,x
	sta wz_b,x
	lda wz_h+1,x
	bra @s
@r:	lda wz_r,x
	sta wz_b,x
	lda wz_r+1,x
@s:	sta wz_b+1,x
	inx
	inx
	cpx #8
	bne @m
	lda wz_w
	jsr wz_find
	stx wz_p
	lda #ST_BOTH
	sta _vx_db
	ldx wz_n
	jsr wz_vis
	jmp wz_idle

;---------------------------------------------------------------
; the colours of the area a window left (wz_hc): the desk, then each
; window's bands there, the bottom one first (vr_win's colours); after
; chrome drawn again (wz_rep) every window whole
;---------------------------------------------------------------
wz_r3:	rts
wz_colours:
	jsr _theme_look2
	tax
	beq wz_r3
	lda wz_hc               ; the desk
	sta wz_cx
	lda wz_hc+1
	sec
	sbc wz_hc
	sta wz_cx+1
	lda wz_hc+2
	sta wz_cx+2
	lda wz_hc+3
	sec
	sbc wz_hc+2
	sta wz_cx+3
	lda _theme+1
	jsr wz_crect0
	lda wz_rep
	beq @a
	stz wz_hc
	stz wz_hc+2
	lda #80
	sta wz_hc+1
	lda #60
	sta wz_hc+3
@a:	stz wz_p
@w:	lda wz_p
	cmp wz_n
	bcs wz_r3
	tax
	lda wz_o,x
	jsr wz_wcol
	inc wz_p
	bra @w

; window a's colours (in wz_hc)
wz_wcol:
	jsr wz_off
	stx wz_i
	lda #0                  ; the whole: the paper
	ldy _vx_wins+1,x
	jsr wz_cw
	lda _vx_wins+3,x
	jsr wz_crect
	ldx wz_i                ; the toolbar
	lda _vx_wins+1,x
	inc a
	inc a
	tay
	lda #2                  ; CHROME
	jsr wz_cw
	lda _vx_wins+4,x
	jsr wz_crect
	ldx wz_i                ; the status bar
	lda _vx_wins+1,x
	clc
	adc _vx_wins+3,x
	sec
	sbc _vx_wins+5,x
	tay
	lda #2                  ; CHROME
	jsr wz_cw
	lda _vx_wins+5,x
	jsr wz_crect
	ldx wz_i                ; the title band: the accent, or chrome behind
	lda _vx_wins+6,x
	and #8                  ; VW_BACK
	bne @k
	lda _theme
	bne @c
	lda #5                  ; TITLE
	bra @c
@k:	lda #2                  ; CHROME
@c:	ldy _vx_wins+1,x
	jsr wz_cw
	lda #2
	; fall through
; theme_rect(wz_cx, its height a) within wz_hc (a 0: nothing)
wz_crect:
	sta wz_cx+3
	tax
	beq wz_r4
	lda wz_cx+4
; with the colour a
wz_crect0:
	sta wz_cx+4
	ldx #0                  ; across, then down
	jsr wz_clipc
	bcs wz_r4
	ldx #2
	jsr wz_clipc
	bcs wz_r4
	lda wz_cx+1             ; (80 cards at most, as w_close had it)
	cmp #81
	bcc @5
	lda #80
	sta wz_cx+1
@5:	ldx #0
@p:	lda wz_cx,x
	phx
	jsr pusha
	plx
	inx
	cpx #4
	bne @p
	lda wz_cx+4
	jmp _theme_rect
wz_r4:	rts
; wz_cx[x], wz_cx[x + 1] (start, length) within wz_hc[x], wz_hc[x + 1]
; (start, end); carry set if nothing is left
wz_clipc:
	lda wz_cx,x             ; the end: min(start + length, hc end)
	clc
	adc wz_cx+1,x
	cmp wz_hc+1,x
	bcc @1
	lda wz_hc+1,x
@1:	sta wz_cx+1,x
	lda wz_cx,x             ; the start: max(start, hc start)
	cmp wz_hc,x
	bcs @2
	lda wz_hc,x
@2:	sta wz_cx,x
	lda wz_cx+1,x
	sec
	sbc wz_cx,x
	sta wz_cx+1,x
	beq @no
	bcs @ok
@no:	sec
	rts
@ok:	clc
	rts
; wz_cx = window wz_i's x, w, row y and colour a (x = wz_i)
wz_cw:	sta wz_cx+4
	sty wz_cx+2
	ldx wz_i
	lda _vx_wins,x
	sta wz_cx
	lda _vx_wins+2,x
	sta wz_cx+1
	rts
