// Resource tables generated from Decker.rc by tools/rc2cpp.py.
#pragma once
#include "mfc.h"

struct RcControl {
    const char *cls;
    const char *text;   // nullptr when the control's text is a resource id (res)
    int res;
    int id;
    int x, y, w, h;     // dialog units
    DWORD style, exstyle;
};
struct RcDialog {
    int id;
    int x, y, w, h;
    DWORD style, exstyle;
    const char *caption;
    int fontSize;
    const char *font;
    const RcControl *ctrls;
    int nctrls;
};
struct RcFile { int id; const char *file; };
struct RcAccel { int table; int key; int cmd; int flags; };
struct RcString { int id; const char *text; };
struct RcDlgInit { int dlg; int ctrl; const char *text; };
struct RcMenuItem { int menu; const char *text; int cmd; };

extern const RcDialog g_rcDialogs[];
extern const RcFile g_rcBitmaps[];
extern const RcFile g_rcIcons[];
extern const RcAccel g_rcAccels[];
extern const RcString g_rcStrings[];
extern const RcDlgInit g_rcDlgInit[];
extern const RcMenuItem g_rcMenuItems[];
