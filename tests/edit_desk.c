/* gate edit (DECISIONS V909): a test desktop (SHELL.cvt) that starts
   Veranda Edit's test build as the shell opens a document (after
   tests/composer_desk.c): the application's folder current
   (/VERANDA/APPS), the document's folder in curDirName (/DOCUMENTS),
   GetFile with ST_LD_DATA and the document's name (TOOBIG.TXT, larger than
   Edit's text room). Once: the second time (after Veranda Edit quits back
   to the desktop; DESK.DONE in the top folder) it stops the emulator
   (dump.bin).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>

static char app[] = "Veranda Edit";
static char doc[] = "TOOBIG.TXT";

int main(void)
{
    unsigned char h;
    LogText("EDESK");
    h = FOpen(VR_ROOTPATH "DESK.DONE", 'r');
    if (h >= 2 && h <= 4) {
        FClose(h);
        LogText("EDESK DONE");
        *(volatile unsigned char *)0x9FB4 = 1;
        asm("jmp $FFFF");
    }
    h = FOpen(VR_ROOTPATH "DESK.DONE", 'w');
    if (h >= 2 && h <= 4)
        FClose(h);
    longNames = LONG_NAMES;
    ChDir("/VERANDA/APPS");
    strcpy((char *)curDirName, "/DOCUMENTS");
    LogText("EDESK OPEN TOOBIG.TXT");
    GetFile(app, ST_LD_DATA, 0, doc, 0);
    LogText("EDESK NOT STARTED");
    *(volatile unsigned char *)0x9FB4 = 1;
    asm("jmp $FFFF");
    return 0;
}
