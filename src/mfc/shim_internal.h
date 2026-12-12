// Shared internals of the MFC shim (not used by game code).
#pragma once
#include "mfc.h"
#include <SDL.h>
#include <vector>

// colours of the classic Windows look
#define CLR_FACE RGB(192, 192, 192)
#define CLR_SHADOW RGB(128, 128, 128)
#define CLR_HILIGHT RGB(255, 255, 255)
#define CLR_DKSHADOW RGB(0, 0, 0)
#define CLR_SELBK RGB(0, 0, 128)
#define CLR_SELTEXT RGB(255, 255, 255)
#define CLR_GRAYTEXT RGB(128, 128, 128)

// gdi.cpp
Uint32 shim_ToPixel(COLORREF c);
SDL_Surface *shim_NewSurface(int w, int h);
void shim_InitFonts();
ShimFont *shim_GuiFont();
ShimFont *shim_BoldGuiFont();
ShimFont *shim_SysFont();
int shim_FontHeight(ShimFont *f);
CSize shim_TextSize(ShimFont *f, const char *s, int n = -1);
void shim_DrawText(SDL_Surface *dst, const SDL_Rect &clip, ShimFont *f, int x, int y, const char *s, int n, COLORREF color);
CString shim_StripPrefix(const char *s);
std::vector<CString> shim_WrapText(ShimFont *f, const char *text, int width, bool wrap);
void shim_Draw3dFrame(SDL_Surface *s, const CRect &r, bool pressed);
void shim_DrawSunken(SDL_Surface *s, const CRect &r, bool deep);

// wnd.cpp: the window manager
struct ShimApp {
    static std::vector<CWnd *> &TopLevels();   // z-order, bottom first
    static void AddTopLevel(CWnd *w);
    static void RemoveTopLevel(CWnd *w);
    static void BringToTop(CWnd *w);
    static CWnd *Active();                     // topmost visible enabled top-level
    static void Paint();                       // send WM_PAINT to invalid windows
    static bool RunOnce(bool wait);            // one iteration of the message loop; false on quit
    static int RunModal(CDialog *dlg);
    static CSize DesktopSize();
    static void SetFocus(CWnd *w);
    static CWnd *Focus();
    static void SetCapture(CWnd *w);
    static CWnd *Capture();
    static void ForgetWindow(CWnd *w);         // window destroyed: drop focus/capture/hover
    static bool quit;
    static int quitCode;
};

// sound.cpp
void shim_InitSound();
void shim_ShutdownSound();

// help.cpp
void shim_OpenHelp(DWORD context);

// dialog.cpp
int shim_MessageBox(CWnd *owner, const char *text, const char *caption, UINT type);
CSize shim_DluToPixels(int x, int y);
