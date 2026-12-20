; Veranda resident core: the start screen at 640 x 480 (DECISIONS V620)
;
; SplCol (bank S's, V920: from here for the room; SysInit with c clear: Init and ResumeInit; both
; screens just cleared, before the bitmap shows; V626): palette entries 0
; and 1 Sunroom's sage and ink, splash $80 (DefColors keeps them while it
; is set: the settings' colours never show over the start screen).
; Splash (then, the bitmap shown): the
; picture of VERANDA.PRG's text phase (loader/loader.s) in Veranda's own
; drawing, the same pixels: Sunroom's sage and ink in entries 0 and 1,
; "Veranda" in the UI font, bold, centred above the bar's frame, the bar
; filled to SPL_LOADER columns (where VERANDA.PRG left it; back from
; BASIC it starts there too), the pointer under it. splash bit 7: bank
; G's SplTo fills the bar from here on; bank S's SetVideoMode and
; AppReset keep the screen and its colours for the desktop's first start
; (the shell ends it: shell/spl.s, main.c); another program or mode
; clears it, and so does Init before TEST.PRG. In the core: i_PutString's
; word below $A000, and no bank has the room

.include "kernel.inc"

.export Splash

.segment "CODE"

Splash:
.if .not (.defined(SAVER_PERF) .or .defined(BENCH))
	lda #FONT_UI
	FARCALL k_UseFont
	LoadB currentMode, SET_BOLD
	jsr i_PutString
	.word SPL_WX
	.byte SPL_WB
	.byte "Veranda", 0
	jsr i_FrameRectangle    ; the frame: 2 pixels round the inside
	.byte SPL_Y - 2, SPL_Y + 5
	.word SPL_X, SPL_X + SPL_N * 8 - 1
	.byte $FF
	jsr i_FrameRectangle
	.byte SPL_Y - 1, SPL_Y + 4
	.word SPL_X + 1, SPL_X + SPL_N * 8 - 2
	.byte $FF
	LoadW mouseYPosW, SPL_PY        ; (the pointer under the bar, not on it)
	lda #SPL_LOADER
	FARCALL SplTo
.ifdef SPL_STOP_K
	LoadB EMU_SAVE_ON_EXIT, 1       ; (gate start's test kernel: the end,
	jmp $FFFF                       ; with a dump)
.endif
.endif
	rts
