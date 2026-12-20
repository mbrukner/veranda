/* The FujiNet Game System on Veranda: the window's shared parts (fj.h),
   on sysui (the Look 3 window, its toolbar, the boxes: Veranda Shop's).
   MIT licence (see LICENSE). */
#include <string.h>
#include <vr.h>
#include <theme.h>
#include "../../sysui/sysui.h"
#include "fj.h"


void __fastcall__ fj_window(const char *title)
{
    dispBufferOn = ST_WR_FORE;
    SetPattern(0);
    WRectangle(0, 0, 639, 15);
    theme_load();
    theme_palette();
    ui_window(title);
}

void __fastcall__ fj_status(const char *left, const char *right)
{
    ui_status(left, right);
    FJLOG("SAY ", left ? left : "");
}

unsigned int __fastcall__ fj_text(unsigned int x, unsigned int y, const char *s, unsigned char bold)
{
    return ui_text(x, y, s, bold);
}

char *__fastcall__ fj_num(char *p, unsigned long v)
{
    return ui_num(p, v);
}

void __fastcall__ fj_area(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char c)
{
    SetPattern(0);
    WRectangle((unsigned int)x << 3, (unsigned int)y << 3, ((unsigned int)(x + w) << 3) - 1,
               ((unsigned int)(y + h) << 3) - 1);
    theme_rect(x, w, y, h, c);
}

unsigned char fj_ask_name(void)
{
    static char b[20];
    strcpy(b, fjc.name);
    for (;;) {
        if (!ui_ask("Your name at the tables (1 to 8 letters or digits):", b, FJ_NAME_MAX))
            return 0;
        if (fj_name_ok(b))
            break;
        ui_message("That name cannot be used.", "Use 1 to 8 letters (A-Z), digits and spaces.");
    }
    strcpy(fjc.name, b);
    if (fj_cfg_save())
        ui_message("The name could not be saved.", "It is used until the program quits.");
    return 1;
}

/*---------------------------------------------------------------- the menus */
struct item { const char *text; unsigned char type; void *p; };
struct menu1 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[1]; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };

#define IH 14
static struct menu3 mapp = { 14, 14 + 3 * IH, 0, 0, VERTICAL | 3, {
    { 0, MENU_ACTION, 0 }, { "Your name...\tN", MENU_ACTION, 0 }, { "\x1f" "Quit\tCtrl Q", MENU_ACTION, 0 } } };
static struct menu1 mbar = { 0, 14, 0, 0, HORIZONTAL | UN_CONSTRAINED | 1, {
    { 0, SUB_MENU, &mapp } } };
static const char *barnames[1];
static const char *longest[1];
static unsigned int *const lefts[1] = { &mapp.left };
static unsigned int *const rights[1] = { &mapp.right };
static unsigned int barx[1], barl[1];
static char about[40];

void __fastcall__ fj_menus(const char *app, void (*fabout)(void), void (*fname)(void), void (*fquit)(void))
{
    strcpy(about, "About ");
    strcat(about, app);
    strcat(about, "...");
    mapp.i[0].text = about;
    mapp.i[0].p = fabout;
    mapp.i[1].p = fname;
    mapp.i[2].p = fquit;
    mbar.i[0].text = app;
    barnames[0] = app;
    longest[0] = about;
    theme_menus();
    ui_menus(barnames, 1, (unsigned int **)lefts, (unsigned int **)rights, longest, &mbar.right, barx, barl);
    DoMenu((void *)&mbar, 0);
}
