// GDI on SDL surfaces: bitmaps, device contexts, text, image lists.
#include "mfc.h"
#include "rcdata.h"
#include "shim_internal.h"

#include <SDL.h>
#include <SDL_ttf.h>
#include <fontconfig/fontconfig.h>

// ======================================================================= colours
static inline Uint32 ToPixel(COLORREF c) {
    return 0xFF000000u | ((Uint32)GetRValue(c) << 16) | ((Uint32)GetGValue(c) << 8) | GetBValue(c);
}
static inline COLORREF FromPixel(Uint32 p) {
    return RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
}
Uint32 shim_ToPixel(COLORREF c) { return ToPixel(c); }

SDL_Surface *shim_NewSurface(int w, int h) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, std::max(1, w), std::max(1, h), 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
    SDL_FillRect(s, nullptr, 0xFF000000u);
    return s;
}

// ======================================================================= fonts
struct ShimFont {
    TTF_Font *ttf = nullptr;
    int height = 13, ascent = 11, descent = 2, avgWidth = 5, maxWidth = 10;
    bool bold = false;
};

// File of an installed font whose family is `family` (any font when family is null).
static std::string FindFontFile(const char *pattern, const char *family) {
    std::string out;
    FcPattern *pat = FcNameParse((const FcChar8 *)pattern);
    FcConfigSubstitute(nullptr, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);
    FcResult res;
    FcPattern *match = FcFontMatch(nullptr, pat, &res);
    if (match) {
        FcChar8 *file = nullptr, *fam = nullptr;
        bool ok = !family || (FcPatternGetString(match, FC_FAMILY, 0, &fam) == FcResultMatch && strcasecmp((const char *)fam, family) == 0);
        if (ok && FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch) out = (const char *)file;
        FcPatternDestroy(match);
    }
    FcPatternDestroy(pat);
    return out;
}

static ShimFont *OpenFont(bool bold, int px) {
    ShimFont *f = new ShimFont;
    f->bold = bold;
    const char *families[] = {"Microsoft Sans Serif", "MS Sans Serif", "Liberation Sans", "Arimo", "Arial", "DejaVu Sans", "sans-serif"};
    for (const char *fam : families) {
        char pat[128];
        snprintf(pat, sizeof pat, "%s:style=%s", fam, bold ? "Bold" : "Regular");
        std::string file = FindFontFile(pat, strcmp(fam, "sans-serif") ? fam : nullptr);
        if (file.empty()) continue;
        f->ttf = TTF_OpenFont(file.c_str(), px);
        if (f->ttf) break;
    }
    if (!f->ttf) {
        fprintf(stderr, "decker: no usable font found (install ttf-liberation)\n");
        exit(1);
    }
    TTF_SetFontHinting(f->ttf, TTF_HINTING_NORMAL);
    f->height = TTF_FontHeight(f->ttf);
    f->ascent = TTF_FontAscent(f->ttf);
    f->descent = -TTF_FontDescent(f->ttf);
    int w = 0, h = 0;
    TTF_SizeUTF8(f->ttf, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ", &w, &h);
    f->avgWidth = std::max(1, (w + 26) / 52);
    TTF_SizeUTF8(f->ttf, "W", &w, &h);
    f->maxWidth = w;
    return f;
}

static ShimFont *g_guiFont, *g_sysFont, *g_boldGuiFont;
ShimFont *shim_GuiFont() { return g_guiFont; }
ShimFont *shim_SysFont() { return g_sysFont; }
ShimFont *shim_BoldGuiFont() { return g_boldGuiFont; }
int shim_FontHeight(ShimFont *f) { return f->height; }

void shim_InitFonts() {
    if (TTF_Init() != 0) {
        fprintf(stderr, "decker: TTF_Init: %s\n", TTF_GetError());
        exit(1);
    }
    FcInit();
    g_guiFont = OpenFont(false, 11);    // "MS Sans Serif", 8 pt
    g_boldGuiFont = OpenFont(true, 11); // captions
    g_sysFont = OpenFont(true, 12);     // the "System" font of a fresh DC
}

CSize shim_TextSize(ShimFont *f, const char *s, int n) {
    if (n < 0) n = (int)strlen(s);
    if (n == 0) return CSize(0, f->height);
    CString u = shim::ToUtf8(CString(s, n));
    int w = 0, h = 0;
    TTF_SizeUTF8(f->ttf, u, &w, &h);
    return CSize(w, f->height);
}

// Draw text with its top-left at (x, y) on dst, clipped to clip.
void shim_DrawText(SDL_Surface *dst, const SDL_Rect &clip, ShimFont *f, int x, int y, const char *s, int n, COLORREF color) {
    if (n < 0) n = (int)strlen(s);
    if (n <= 0) return;
    CString u = shim::ToUtf8(CString(s, n));
    SDL_Color c = {GetRValue(color), GetGValue(color), GetBValue(color), 255};
    SDL_Surface *t = TTF_RenderUTF8_Blended(f->ttf, u, c);
    if (!t) return;
    SDL_SetSurfaceBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_Rect old;
    SDL_GetClipRect(dst, &old);
    SDL_SetClipRect(dst, &clip);
    SDL_Rect d = {x, y, t->w, t->h};
    SDL_BlitSurface(t, nullptr, dst, &d);
    SDL_SetClipRect(dst, &old);
    SDL_FreeSurface(t);
}

// ======================================================================= bitmaps
static SDL_Surface *LoadBmpFile(const char *path) {
    SDL_Surface *raw = SDL_LoadBMP(path);
    if (!raw) return nullptr;
    SDL_Surface *s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(raw);
    if (s) {
        SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
        // force opaque
        SDL_LockSurface(s);
        for (int y = 0; y < s->h; y++) {
            Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
            for (int x = 0; x < s->w; x++) row[x] |= 0xFF000000u;
        }
        SDL_UnlockSurface(s);
    }
    return s;
}

static HBITMAP NewBitmap(SDL_Surface *s) {
    if (!s) return nullptr;
    ShimBitmap *b = new ShimBitmap;
    b->surf = s;
    return b;
}

static HBITMAP LoadResBitmap(UINT id) {
    for (const RcFile *f = g_rcBitmaps; f->file; f++)
        if ((UINT)f->id == id) return NewBitmap(LoadBmpFile(shim::ResolvePath(CString("res/") + f->file)));
    return nullptr;
}

// Classic scroll-arrow bitmaps for LoadOEMBitmap (16x16).
static HBITMAP MakeOemArrow(UINT id) {
    bool up = (id == 32753 || id == 32743 || id == 32737);
    bool down = (id == 32743 || id == 32742);
    bool inactive = (id == 32737 || id == 32736);
    SDL_Surface *s = shim_NewSurface(16, 16);
    shim_Draw3dFrame(s, CRect(0, 0, 16, 16), down);
    COLORREF col = inactive ? RGB(128, 128, 128) : RGB(0, 0, 0);
    int ox = down ? 1 : 0;
    for (int r = 0; r < 4; r++) {
        int y = up ? 6 + r : 9 - r;
        SDL_Rect rc = {ox + 7 - r, y + ox, 1 + 2 * r, 1};
        SDL_FillRect(s, &rc, ToPixel(col));
    }
    return NewBitmap(s);
}

HANDLE LoadImage(HINSTANCE, LPCTSTR name, UINT type, int, int, UINT flags) {
    if (type != IMAGE_BITMAP) return nullptr;
    if (IS_INTRESOURCE(name)) return LoadResBitmap((UINT)(uintptr_t)name);
    if (flags & LR_LOADFROMFILE) return NewBitmap(LoadBmpFile(shim::ResolvePath(name)));
    return nullptr;
}

HBITMAP LoadBitmap(HINSTANCE, LPCTSTR id) {
    if (IS_INTRESOURCE(id)) {
        UINT n = (UINT)(uintptr_t)id;
        if (n >= 32000) return MakeOemArrow(n);
        return LoadResBitmap(n);
    }
    return nullptr;
}

HANDLE CopyImage(HANDLE h, UINT type, int cx, int cy, UINT flags) {
    HBITMAP b = (HBITMAP)h;
    if (!b || !b->surf) return nullptr;
    SDL_Surface *s = SDL_ConvertSurfaceFormat(b->surf, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
    if (flags & LR_COPYDELETEORG) DeleteObject((HGDIOBJ)b);
    return NewBitmap(s);
}

BOOL DeleteObject(HGDIOBJ h) {
    if (!h) return FALSE;
    if (--h->refs <= 0) {
        if (h->surf) SDL_FreeSurface(h->surf);
        delete h;
    }
    return TRUE;
}
BOOL DeleteObject(void *h) { return DeleteObject((HGDIOBJ)h); }

int GetObject(HGDIOBJ h, int n, void *out) {
    if (!h || !h->surf || n < (int)sizeof(BITMAP)) return 0;
    BITMAP *bm = (BITMAP *)out;
    memset(bm, 0, sizeof *bm);
    bm->bmWidth = h->surf->w;
    bm->bmHeight = h->surf->h;
    bm->bmWidthBytes = h->surf->pitch;
    bm->bmPlanes = 1;
    bm->bmBitsPixel = h->mono ? 1 : 32;
    return sizeof(BITMAP);
}

int GetDIBits(HDC, HBITMAP b, UINT, UINT lines, void *bits, BITMAPINFO *bi, UINT) {
    if (!b || !b->surf) return 0;
    bi->bmiHeader.biWidth = b->surf->w;
    bi->bmiHeader.biHeight = b->surf->h;
    bi->bmiHeader.biPlanes = 1;
    bi->bmiHeader.biBitCount = 32;
    if (bits && lines) {
        // bottom-up 32-bit rows
        for (UINT y = 0; y < lines && (int)y < b->surf->h; y++)
            memcpy((Uint8 *)bits + y * b->surf->w * 4, (Uint8 *)b->surf->pixels + (b->surf->h - 1 - y) * b->surf->pitch, b->surf->w * 4);
    }
    return b->surf->h;
}

HPALETTE CreatePalette(const LOGPALETTE *) { static int dummy; return &dummy; }
HBRUSH GetSysColorBrush(int) { return nullptr; }
COLORREF GetSysColor(int i) { return i == COLOR_WINDOW ? RGB(255, 255, 255) : RGB(192, 192, 192); }

// ---- CGdiObject / CBitmap
BOOL CGdiObject::DeleteObject() { m_hObject = nullptr; return TRUE; }

static std::map<HBITMAP, CBitmap *> g_tempBitmaps;
CBitmap *CBitmap::FromHandle(HBITMAP h) {
    if (!h) return nullptr;
    auto it = g_tempBitmaps.find(h);
    if (it != g_tempBitmaps.end()) return it->second;
    CBitmap *b = new CBitmap;
    b->m_hObject = h;
    b->m_temp = true;
    g_tempBitmaps[h] = b;
    return b;
}
BOOL CBitmap::DeleteObject() {
    if (m_hObject && !m_temp) {
        g_tempBitmaps.erase((HBITMAP)m_hObject);
        ::DeleteObject((HGDIOBJ)m_hObject);
    }
    m_hObject = nullptr;
    return TRUE;
}
BOOL CBitmap::LoadBitmap(UINT id) {
    DeleteObject();
    m_hObject = ::LoadBitmap(nullptr, MAKEINTRESOURCE(id));
    return m_hObject != nullptr;
}
BOOL CBitmap::LoadBitmap(LPCTSTR name) { return IS_INTRESOURCE(name) ? LoadBitmap((UINT)(uintptr_t)name) : FALSE; }
BOOL CBitmap::LoadOEMBitmap(UINT id) {
    DeleteObject();
    m_hObject = MakeOemArrow(id);
    return TRUE;
}
BOOL CBitmap::CreateBitmap(int w, int h, UINT, UINT bpp, const void *) {
    DeleteObject();
    HBITMAP b = NewBitmap(shim_NewSurface(w, h));
    b->mono = (bpp == 1);
    m_hObject = b;
    return TRUE;
}
BOOL CBitmap::CreateCompatibleBitmap(CDC *, int w, int h) { return CreateBitmap(w, h, 1, 32, nullptr); }
int CBitmap::GetBitmap(BITMAP *bm) { return GetObject((HGDIOBJ)m_hObject, sizeof(BITMAP), bm); }
CSize CBitmap::GetBitmapDimension() const {
    HBITMAP b = (HBITMAP)m_hObject;
    return b && b->surf ? CSize(b->surf->w, b->surf->h) : CSize();
}

BOOL CFont::CreatePointFont(int, LPCTSTR, CDC *) { m_hObject = shim_GuiFont(); return TRUE; }

// ======================================================================= CDC
CDC::~CDC() {}

SDL_Surface *CDC::Target() const {
    if (m_memory) return m_bmp ? m_bmp->surf : nullptr;
    return m_wnd ? m_wnd->m_surf : nullptr;
}

void CDC::InitForWindow(CWnd *w, bool clientOnly) {
    m_hDC = this;
    m_wnd = w;
    m_memory = false;
    m_font = w->m_font ? w->m_font : shim_SysFont();
    m_text = RGB(0, 0, 0);
    m_bk = RGB(255, 255, 255);
    if (clientOnly) {
        CRect c = w->ShimClientRect();
        m_org = c.TopLeft();
        m_clip = c;
    } else {
        m_org = CPoint(0, 0);
        m_clip = CRect(0, 0, w->m_rect.Width(), w->m_rect.Height());
    }
}

BOOL CDC::CreateCompatibleDC(CDC *) {
    m_hDC = this;
    m_memory = true;
    m_wnd = nullptr;
    m_bmp = nullptr;
    m_font = shim_SysFont();
    m_org = CPoint(0, 0);
    m_clip = CRect(0, 0, 0, 0);
    return TRUE;
}
BOOL CDC::DeleteDC() { m_bmp = nullptr; m_hDC = nullptr; return TRUE; }

static CBitmap g_stockBitmap; // what a fresh memory DC "has selected"

CBitmap *CDC::SelectObject(CBitmap *b) {
    CBitmap *old = m_bmpObj ? m_bmpObj : &g_stockBitmap;
    m_bmpObj = b;
    m_bmp = b ? (HBITMAP)b->m_hObject : nullptr;
    if (m_bmp && m_bmp->surf) m_clip = CRect(0, 0, m_bmp->surf->w, m_bmp->surf->h);
    return old;
}
HGDIOBJ CDC::SelectObject(HBITMAP b) {
    HBITMAP old = m_bmp;
    m_bmp = b;
    m_bmpObj = nullptr;
    if (b && b->surf) m_clip = CRect(0, 0, b->surf->w, b->surf->h);
    return old;
}
CFont *CDC::SelectObject(CFont *f) {
    CFont *old = m_fontObj;
    m_fontObj = f;
    if (f && f->m_hObject) m_font = (ShimFont *)f->m_hObject;
    return old;
}
CPen *CDC::SelectObject(CPen *p) {
    static CPen dummy;
    if (p) m_penColor = p->m_color;
    return &dummy;
}
CBrush *CDC::SelectObject(CBrush *b) {
    static CBrush dummy;
    if (b) { m_brushColor = b->m_color; m_nullBrush = false; }
    return &dummy;
}
CGdiObject *CDC::SelectStockObject(int obj) {
    static CGdiObject dummy;
    switch (obj) {
    case WHITE_PEN: m_penColor = RGB(255, 255, 255); break;
    case BLACK_PEN: m_penColor = RGB(0, 0, 0); break;
    case WHITE_BRUSH: m_brushColor = RGB(255, 255, 255); m_nullBrush = false; break;
    case BLACK_BRUSH: m_brushColor = RGB(0, 0, 0); m_nullBrush = false; break;
    case NULL_BRUSH: m_nullBrush = true; break;
    case SYSTEM_FONT: m_font = shim_SysFont(); break;
    case DEFAULT_GUI_FONT:
    case ANSI_VAR_FONT: m_font = shim_GuiFont(); break;
    }
    return &dummy;
}

int CDC::GetClipBox(LPRECT r) const {
    *r = m_clip;
    OffsetRect(r, -m_org.x, -m_org.y);
    return 2; // SIMPLEREGION
}
int CDC::IntersectClipRect(int l, int t, int r, int b) {
    CRect c(l + m_org.x, t + m_org.y, r + m_org.x, b + m_org.y);
    m_clip.IntersectRect(&m_clip, &c);
    return 2;
}

// Clip a logical rectangle against the DC; returns it in target pixels.
static bool ClipRect(const CDC *dc, int x, int y, int w, int h, SDL_Rect &out) {
    CRect r(x + dc->m_org.x, y + dc->m_org.y, x + dc->m_org.x + w, y + dc->m_org.y + h);
    CRect c;
    if (!c.IntersectRect(&r, &dc->m_clip)) return false;
    out = {c.left, c.top, c.Width(), c.Height()};
    return true;
}

static void Touch(const CDC *dc) {
    if (!dc->m_memory) shim::RequestPresent();
}

void CDC::FillSolidRect(int x, int y, int w, int h, COLORREF c) {
    m_bk = c; // MFC: FillSolidRect sets the background colour
    SDL_Surface *t = Target();
    SDL_Rect r;
    if (!t || !ClipRect(this, x, y, w, h, r)) return;
    SDL_FillRect(t, &r, ToPixel(c));
    Touch(this);
}

void CDC::FrameRect(LPCRECT r, CBrush *b) {
    COLORREF c = b ? b->m_color : 0;
    COLORREF saved = m_bk;
    FillSolidRect(r->left, r->top, r->right - r->left, 1, c);
    FillSolidRect(r->left, r->bottom - 1, r->right - r->left, 1, c);
    FillSolidRect(r->left, r->top, 1, r->bottom - r->top, c);
    FillSolidRect(r->right - 1, r->top, 1, r->bottom - r->top, c);
    m_bk = saved;
}

void CDC::Draw3dRect(int x, int y, int w, int h, COLORREF tl, COLORREF br) {
    COLORREF saved = m_bk;
    FillSolidRect(x, y, w - 1, 1, tl);
    FillSolidRect(x, y, 1, h - 1, tl);
    FillSolidRect(x + w, y, -1, h, br);
    FillSolidRect(x + w - 1, y, 1, h, br);
    FillSolidRect(x, y + h - 1, w, 1, br);
    m_bk = saved;
}

void CDC::DrawFocusRect(LPCRECT r) {
    SDL_Surface *t = Target();
    if (!t) return;
    SDL_LockSurface(t);
    auto inv = [&](int px, int py) {
        px += m_org.x;
        py += m_org.y;
        if (!m_clip.PtInRect(CPoint(px, py))) return;
        Uint32 *p = (Uint32 *)((Uint8 *)t->pixels + py * t->pitch) + px;
        *p ^= 0x00FFFFFFu;
    };
    for (int x = r->left; x < r->right; x += 2) { inv(x, r->top); inv(x, r->bottom - 1); }
    for (int y = r->top + 1; y < r->bottom - 1; y += 2) { inv(r->left, y); inv(r->right - 1, y); }
    SDL_UnlockSurface(t);
    Touch(this);
}

BOOL CDC::Rectangle(int l, int t, int r, int b) {
    COLORREF saved = m_bk;
    if (!m_nullBrush) FillSolidRect(l, t, r - l, b - t, m_brushColor);
    CBrush pen(m_penColor);
    CRect rc(l, t, r, b);
    FrameRect(&rc, &pen);
    m_bk = saved;
    return TRUE;
}

BOOL CDC::LineTo(int x2, int y2) {
    SDL_Surface *t = Target();
    int x = m_pen.x, y = m_pen.y;
    m_pen = CPoint(x2, y2);
    if (!t) return FALSE;
    int dx = abs(x2 - x), sx = x < x2 ? 1 : -1;
    int dy = -abs(y2 - y), sy = y < y2 ? 1 : -1;
    int err = dx + dy;
    Uint32 pix = ToPixel(m_penColor);
    SDL_LockSurface(t);
    while (x != x2 || y != y2) { // end point excluded, as in GDI
        int px = x + m_org.x, py = y + m_org.y;
        if (m_clip.PtInRect(CPoint(px, py))) ((Uint32 *)((Uint8 *)t->pixels + py * t->pitch))[px] = pix;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
    SDL_UnlockSurface(t);
    Touch(this);
    return TRUE;
}

COLORREF CDC::SetPixel(int x, int y, COLORREF c) {
    SDL_Surface *t = Target();
    int px = x + m_org.x, py = y + m_org.y;
    if (!t || !m_clip.PtInRect(CPoint(px, py))) return (COLORREF)-1;
    ((Uint32 *)((Uint8 *)t->pixels + py * t->pitch))[px] = ToPixel(c);
    Touch(this);
    return c;
}

COLORREF CDC::GetPixel(int x, int y) const {
    SDL_Surface *t = Target();
    int px = x + m_org.x, py = y + m_org.y;
    if (!t || px < 0 || py < 0 || px >= t->w || py >= t->h) return CLR_NONE;
    return FromPixel(((Uint32 *)((Uint8 *)t->pixels + py * t->pitch))[px]);
}

BOOL CDC::BitBlt(int x, int y, int w, int h, CDC *src, int sx, int sy, DWORD rop) {
    SDL_Surface *t = Target();
    if (!t) return FALSE;
    if (rop == BLACKNESS || rop == WHITENESS || rop == PATCOPY || rop == DSTINVERT) return PatBlt(x, y, w, h, rop);
    SDL_Surface *s = src ? src->Target() : nullptr;
    if (!s) return FALSE;
    // destination and source rectangles in pixels, clipped together
    int dx0 = x + m_org.x, dy0 = y + m_org.y;
    int sx0 = sx + src->m_org.x, sy0 = sy + src->m_org.y;
    CRect d(dx0, dy0, dx0 + w, dy0 + h);
    CRect clip;
    if (!clip.IntersectRect(&d, &m_clip)) return TRUE;
    // limit by source bounds
    CRect sb(0, 0, s->w, s->h);
    CRect sr(clip.left - dx0 + sx0, clip.top - dy0 + sy0, clip.right - dx0 + sx0, clip.bottom - dy0 + sy0);
    CRect sc;
    if (!sc.IntersectRect(&sr, &sb)) return TRUE;
    clip.OffsetRect(sc.left - sr.left, sc.top - sr.top);
    clip.right = clip.left + sc.Width();
    clip.bottom = clip.top + sc.Height();
    bool srcMono = src->m_memory && src->m_bmp && src->m_bmp->mono;
    bool dstMono = m_memory && m_bmp && m_bmp->mono;
    if (rop == SRCCOPY && !srcMono && !dstMono) {
        SDL_Rect a = {sc.left, sc.top, sc.Width(), sc.Height()};
        SDL_Rect b = {clip.left, clip.top, clip.Width(), clip.Height()};
        SDL_BlitSurface(s, &a, t, &b);
        Touch(this);
        return TRUE;
    }
    Uint32 bkPix = ToPixel(src->m_bk) & 0xFFFFFF, txtPix = ToPixel(m_text), bkDst = ToPixel(m_bk);
    SDL_LockSurface(t);
    if (s != t) SDL_LockSurface(s);
    for (int j = 0; j < clip.Height(); j++) {
        Uint32 *dp = (Uint32 *)((Uint8 *)t->pixels + (clip.top + j) * t->pitch) + clip.left;
        Uint32 *sp = (Uint32 *)((Uint8 *)s->pixels + (sc.top + j) * s->pitch) + sc.left;
        for (int i = 0; i < clip.Width(); i++) {
            Uint32 sv = sp[i] & 0xFFFFFF;
            if (dstMono && !srcMono) sv = (sv == bkPix) ? 0xFFFFFF : 0x000000;
            else if (srcMono && !dstMono) sv = (sv ? bkDst : txtPix) & 0xFFFFFF;
            Uint32 dv = dp[i] & 0xFFFFFF, r;
            switch (rop) {
            case SRCCOPY: r = sv; break;
            case SRCAND: r = sv & dv; break;
            case SRCPAINT: r = sv | dv; break;
            case SRCINVERT: r = sv ^ dv; break;
            case SRCERASE: r = sv & ~dv; break;
            case NOTSRCCOPY: r = ~sv; break;
            case NOTSRCERASE: r = ~(sv | dv); break;
            case MERGEPAINT: r = ~sv | dv; break;
            default: r = sv; break;
            }
            dp[i] = 0xFF000000u | (r & 0xFFFFFF);
        }
    }
    if (s != t) SDL_UnlockSurface(s);
    SDL_UnlockSurface(t);
    Touch(this);
    return TRUE;
}

BOOL CDC::StretchBlt(int x, int y, int w, int h, CDC *src, int sx, int sy, int sw, int sh, DWORD rop) {
    if (w == sw && h == sh) return BitBlt(x, y, w, h, src, sx, sy, rop);
    SDL_Surface *t = Target(), *s = src ? src->Target() : nullptr;
    if (!t || !s) return FALSE;
    SDL_Rect a = {sx + src->m_org.x, sy + src->m_org.y, sw, sh};
    SDL_Rect b = {x + m_org.x, y + m_org.y, w, h};
    SDL_Rect old;
    SDL_GetClipRect(t, &old);
    SDL_Rect c = {m_clip.left, m_clip.top, m_clip.Width(), m_clip.Height()};
    SDL_SetClipRect(t, &c);
    SDL_BlitScaled(s, &a, t, &b);
    SDL_SetClipRect(t, &old);
    Touch(this);
    return TRUE;
}

BOOL CDC::PatBlt(int x, int y, int w, int h, DWORD rop) {
    SDL_Surface *t = Target();
    SDL_Rect r;
    if (!t || !ClipRect(this, x, y, w, h, r)) return FALSE;
    if (rop == BLACKNESS) SDL_FillRect(t, &r, 0xFF000000u);
    else if (rop == WHITENESS) SDL_FillRect(t, &r, 0xFFFFFFFFu);
    else if (rop == PATCOPY) SDL_FillRect(t, &r, ToPixel(m_brushColor));
    else if (rop == DSTINVERT || rop == PATINVERT) {
        SDL_LockSurface(t);
        for (int j = 0; j < r.h; j++) {
            Uint32 *p = (Uint32 *)((Uint8 *)t->pixels + (r.y + j) * t->pitch) + r.x;
            for (int i = 0; i < r.w; i++) p[i] ^= (rop == DSTINVERT ? 0x00FFFFFFu : ToPixel(m_brushColor) & 0xFFFFFF);
        }
        SDL_UnlockSurface(t);
    }
    Touch(this);
    return TRUE;
}

static void BlitBitmap(CDC *dc, int x, int y, int w, int h, HBITMAP bmp, bool disabled) {
    if (!bmp || !bmp->surf) return;
    if (w <= 0 || w > bmp->surf->w) w = bmp->surf->w;
    if (h <= 0 || h > bmp->surf->h) h = bmp->surf->h;
    CDC mem;
    mem.CreateCompatibleDC(dc);
    mem.SelectObject(bmp);
    dc->BitBlt(x, y, w, h, &mem, 0, 0, SRCCOPY);
    if (disabled) {
        SDL_Surface *t = dc->Target();
        SDL_Rect r;
        if (t && ClipRect(dc, x, y, w, h, r)) {
            SDL_LockSurface(t);
            for (int j = 0; j < r.h; j++) {
                Uint32 *p = (Uint32 *)((Uint8 *)t->pixels + (r.y + j) * t->pitch) + r.x;
                for (int i = 0; i < r.w; i++) {
                    Uint32 v = p[i];
                    int g = (((v >> 16) & 255) + ((v >> 8) & 255) + (v & 255)) / 3;
                    g = 128 + g / 4;
                    p[i] = 0xFF000000u | (g << 16) | (g << 8) | g;
                }
            }
            SDL_UnlockSurface(t);
        }
    }
}

BOOL CDC::DrawState(CPoint pt, CSize sz, HBITMAP bmp, UINT flags, HBRUSH) {
    BlitBitmap(this, pt.x, pt.y, sz.cx, sz.cy, bmp, (flags & DSS_DISABLED) != 0);
    return TRUE;
}
BOOL CDC::DrawState(CPoint pt, CSize sz, CBitmap *bmp, UINT flags, CBrush *) {
    return DrawState(pt, sz, bmp ? (HBITMAP)bmp->m_hObject : nullptr, flags);
}
BOOL CDC::DrawState(CPoint pt, CSize sz, LPCTSTR text, UINT flags, BOOL, int n, CBrush *) {
    COLORREF old = m_text;
    if (flags & DSS_DISABLED) m_text = RGB(128, 128, 128);
    int oldMode = SetBkMode(TRANSPARENT);
    TextOut(pt.x, pt.y, text, n > 0 ? n : (int)strlen(text));
    SetBkMode(oldMode);
    m_text = old;
    return TRUE;
}
BOOL CDC::DrawIcon(int x, int y, HICON icon) {
    BlitBitmap(this, x, y, 0, 0, icon, false);
    return TRUE;
}

// ---- text
BOOL CDC::TextOut(int x, int y, LPCTSTR s, int n) {
    SDL_Surface *t = Target();
    if (!t || !s) return FALSE;
    CSize sz = shim_TextSize(m_font, s, n);
    if (m_bkMode == OPAQUE) {
        SDL_Rect r;
        if (ClipRect(this, x, y, sz.cx, sz.cy, r)) SDL_FillRect(t, &r, ToPixel(m_bk));
    }
    SDL_Rect clip = {m_clip.left, m_clip.top, m_clip.Width(), m_clip.Height()};
    shim_DrawText(t, clip, m_font, x + m_org.x, y + m_org.y, s, n, m_text);
    Touch(this);
    return TRUE;
}

BOOL CDC::ExtTextOut(int x, int y, UINT opts, LPCRECT r, const CString &s, LPINT dx) {
    return ExtTextOut(x, y, opts, r, s, s.GetLength(), dx);
}
BOOL CDC::ExtTextOut(int x, int y, UINT opts, LPCRECT r, LPCTSTR s, UINT n, LPINT) {
    CRect saved = m_clip;
    if (r && (opts & ETO_OPAQUE)) {
        COLORREF bk = m_bk;
        FillSolidRect(r, bk);
    }
    if (r && (opts & ETO_CLIPPED)) IntersectClipRect(r);
    int mode = SetBkMode(TRANSPARENT);
    TextOut(x, y, s, n);
    SetBkMode(mode);
    m_clip = saved;
    return TRUE;
}

CSize CDC::GetTextExtent(LPCTSTR s, int n) const { return shim_TextSize(m_font, s, n); }

BOOL CDC::GetTextMetrics(LPTEXTMETRIC tm) const {
    memset(tm, 0, sizeof *tm);
    tm->tmHeight = m_font->height;
    tm->tmAscent = m_font->ascent;
    tm->tmDescent = m_font->descent;
    tm->tmAveCharWidth = m_font->avgWidth;
    tm->tmMaxCharWidth = m_font->maxWidth;
    tm->tmWeight = m_font->bold ? 700 : 400;
    return TRUE;
}

// Remove '&' mnemonics ("&&" -> "&").
CString shim_StripPrefix(const char *s) {
    std::string o;
    for (; *s; s++) {
        if (*s == '&') {
            if (s[1] == '&') { o += '&'; s++; }
            continue;
        }
        o += *s;
    }
    return o.c_str();
}

// Break text into lines that fit width (DT_WORDBREAK semantics).
std::vector<CString> shim_WrapText(ShimFont *f, const char *text, int width, bool wrap) {
    std::vector<CString> lines;
    std::string s(text);
    size_t start = 0;
    while (start <= s.size()) {
        size_t nl = s.find('\n', start);
        std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        if (!para.empty() && para.back() == '\r') para.pop_back();
        if (!wrap) {
            lines.push_back(para.c_str());
        } else {
            std::string cur;
            size_t i = 0;
            if (para.empty()) lines.push_back("");
            while (i < para.size()) {
                size_t j = para.find(' ', i);
                std::string word = para.substr(i, j == std::string::npos ? std::string::npos : j - i);
                std::string test = cur.empty() ? word : cur + " " + word;
                if (!cur.empty() && shim_TextSize(f, test.c_str(), (int)test.size()).cx > width) {
                    lines.push_back(cur.c_str());
                    cur = word;
                } else {
                    cur = test;
                }
                if (j == std::string::npos) break;
                i = j + 1;
            }
            if (!cur.empty()) lines.push_back(cur.c_str());
        }
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

int CDC::DrawText(LPCTSTR s, int n, LPRECT r, UINT fmt) {
    CString text = n < 0 ? CString(s) : CString(s, n);
    if (!(fmt & DT_NOPREFIX)) text = shim_StripPrefix(text);
    int width = r->right - r->left;
    std::vector<CString> lines = shim_WrapText(m_font, text, width, (fmt & DT_WORDBREAK) && !(fmt & DT_SINGLELINE));
    int lh = m_font->height;
    int total = lh * (int)lines.size();
    if (fmt & DT_CALCRECT) {
        int maxw = 0;
        for (auto &l : lines) maxw = std::max(maxw, (int)shim_TextSize(m_font, l, l.GetLength()).cx);
        if (!(fmt & DT_WORDBREAK)) r->right = r->left + maxw;
        r->bottom = r->top + total;
        return total;
    }
    int y = r->top;
    if (fmt & DT_SINGLELINE) {
        if (fmt & DT_VCENTER) y = r->top + (r->bottom - r->top - lh) / 2;
        else if (fmt & DT_BOTTOM) y = r->bottom - lh;
    }
    CRect saved = m_clip;
    IntersectClipRect(r);
    for (auto &l : lines) {
        int w = shim_TextSize(m_font, l, l.GetLength()).cx;
        int x = r->left;
        if (fmt & DT_CENTER) x = r->left + (width - w) / 2;
        else if (fmt & DT_RIGHT) x = r->right - w;
        TextOut(x, y, l, l.GetLength());
        y += lh;
    }
    m_clip = saved;
    return total;
}

// ======================================================================= window DCs
CPaintDC::CPaintDC(CWnd *w) {
    InitForWindow(w, true);
    if (w->m_needPaint) {
        w->m_needPaint = false;
        if (!w->m_noErase) FillSolidRect(0, 0, w->ShimClientRect().Width(), w->ShimClientRect().Height(), w->m_bgColor);
        m_bk = RGB(255, 255, 255);
    }
}
CPaintDC::~CPaintDC() { shim::RequestPresent(); }
CClientDC::CClientDC(CWnd *w) { InitForWindow(w, true); }
CClientDC::~CClientDC() { shim::RequestPresent(); }
CWindowDC::CWindowDC(CWnd *w) { InitForWindow(w, false); }
CWindowDC::~CWindowDC() { shim::RequestPresent(); }

// ======================================================================= CImageList
CImageList::~CImageList() { DeleteImageList(); }

BOOL CImageList::DeleteImageList() {
    if (m_surf) SDL_FreeSurface(m_surf);
    m_surf = nullptr;
    m_count = 0;
    return TRUE;
}

// Append every image of s (side by side, m_cx wide); pixels equal to mask become transparent.
void CImageList::Append(SDL_Surface *s, COLORREF mask, bool useMask) {
    int n = s->w / m_cx;
    if (n <= 0) return;
    SDL_Surface *ns = SDL_CreateRGBSurfaceWithFormat(0, (m_count + n) * m_cx, m_cy, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_SetSurfaceBlendMode(ns, SDL_BLENDMODE_NONE);
    SDL_FillRect(ns, nullptr, 0);
    if (m_surf) SDL_BlitSurface(m_surf, nullptr, ns, nullptr);
    SDL_Rect src = {0, 0, n * m_cx, std::min(m_cy, s->h)};
    SDL_Rect dst = {m_count * m_cx, 0, src.w, src.h};
    SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
    SDL_BlitSurface(s, &src, ns, &dst);
    Uint32 m = ToPixel(mask) & 0xFFFFFF;
    SDL_LockSurface(ns);
    for (int y = 0; y < ns->h; y++) {
        Uint32 *p = (Uint32 *)((Uint8 *)ns->pixels + y * ns->pitch);
        for (int x = dst.x; x < dst.x + dst.w; x++) {
            Uint32 v = p[x] & 0xFFFFFF;
            p[x] = (useMask && v == m) ? v : (0xFF000000u | v);
        }
    }
    SDL_UnlockSurface(ns);
    if (m_surf) SDL_FreeSurface(m_surf);
    m_surf = ns;
    SDL_SetSurfaceBlendMode(m_surf, SDL_BLENDMODE_BLEND);
    m_count += n;
}

BOOL CImageList::Create(UINT bitmapId, int cx, int, COLORREF mask) {
    DeleteImageList();
    HBITMAP b = ::LoadBitmap(nullptr, MAKEINTRESOURCE(bitmapId));
    if (!b) return FALSE;
    m_cx = cx;
    m_cy = b->surf->h;
    Append(b->surf, mask, mask != CLR_NONE);
    DeleteObject((HGDIOBJ)b);
    return TRUE;
}

BOOL CImageList::Create(int cx, int cy, UINT, int, int) {
    DeleteImageList();
    m_cx = cx;
    m_cy = cy;
    return TRUE;
}

int CImageList::Add(CBitmap *bmp, COLORREF mask) {
    HBITMAP b = bmp ? (HBITMAP)bmp->m_hObject : nullptr;
    if (!b || !b->surf) return -1;
    int first = m_count;
    Append(b->surf, mask, true);
    return first;
}

int CImageList::AddFlipped(int i, BOOL h, BOOL v) {
    if (!m_surf || i < 0 || i >= m_count) return -1;
    SDL_Surface *ns = SDL_CreateRGBSurfaceWithFormat(0, (m_count + 1) * m_cx, m_cy, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_SetSurfaceBlendMode(ns, SDL_BLENDMODE_NONE);
    SDL_SetSurfaceBlendMode(m_surf, SDL_BLENDMODE_NONE);
    SDL_BlitSurface(m_surf, nullptr, ns, nullptr);
    SDL_LockSurface(ns);
    for (int y = 0; y < m_cy; y++) {
        int sy = v ? m_cy - 1 - y : y;
        Uint32 *src = (Uint32 *)((Uint8 *)ns->pixels + sy * ns->pitch) + i * m_cx;
        Uint32 *dst = (Uint32 *)((Uint8 *)ns->pixels + y * ns->pitch) + m_count * m_cx;
        for (int x = 0; x < m_cx; x++) dst[x] = src[h ? m_cx - 1 - x : x];
    }
    SDL_UnlockSurface(ns);
    SDL_FreeSurface(m_surf);
    m_surf = ns;
    SDL_SetSurfaceBlendMode(m_surf, SDL_BLENDMODE_BLEND);
    return m_count++;
}

int CImageList::Add(CBitmap *bmp, CBitmap *) { return Add(bmp, CLR_NONE); }

BOOL CImageList::Draw(CDC *dc, int i, POINT pt, UINT style) {
    return DrawIndirect(dc, i, pt, CSize(m_cx, m_cy), CPoint(0, 0), style);
}

BOOL CImageList::DrawIndirect(IMAGELISTDRAWPARAMS *p) {
    CImageList *il = (CImageList *)p->himl;
    return il->DrawIndirect(p->hdcDst, p->i, CPoint(p->x, p->y), CSize(p->cx, p->cy), CPoint(p->xBitmap, p->yBitmap),
                            p->fStyle, p->dwRop, p->rgbBk, p->rgbFg);
}

BOOL CImageList::DrawIndirect(CDC *dc, int i, POINT pt, SIZE sz, POINT origin, UINT style, DWORD, COLORREF, COLORREF) {
    if (!m_surf || i < 0 || i >= m_count || !dc) return FALSE;
    SDL_Surface *t = dc->Target();
    if (!t) return FALSE;
    int w = sz.cx ? sz.cx : m_cx, h = sz.cy ? sz.cy : m_cy;
    w = std::min(w, m_cx - (int)origin.x);
    h = std::min(h, m_cy - (int)origin.y);
    SDL_Rect src = {i * m_cx + (int)origin.x, (int)origin.y, w, h};
    SDL_Rect dst = {pt.x + dc->m_org.x, pt.y + dc->m_org.y, w, h};
    SDL_Rect old;
    SDL_GetClipRect(t, &old);
    SDL_Rect c = {dc->m_clip.left, dc->m_clip.top, dc->m_clip.Width(), dc->m_clip.Height()};
    SDL_SetClipRect(t, &c);
    bool opaque = (style & ILD_ROP) || (m_bkColor != CLR_NONE && !(style & ILD_TRANSPARENT));
    if (opaque && m_bkColor != CLR_NONE && !(style & ILD_ROP)) SDL_FillRect(t, &dst, ToPixel(m_bkColor));
    SDL_SetSurfaceBlendMode(m_surf, (style & ILD_ROP) ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_BlitSurface(m_surf, &src, t, &dst);
    SDL_SetSurfaceBlendMode(m_surf, SDL_BLENDMODE_BLEND);
    if (style & ILD_ROP) {
        // the copy carried the mask's zero alpha along; make the result opaque again
        SDL_LockSurface(t);
        SDL_Rect r;
        if (SDL_IntersectRect(&dst, &c, &r))
            for (int y = r.y; y < r.y + r.h; y++) {
                Uint32 *p = (Uint32 *)((Uint8 *)t->pixels + y * t->pitch);
                for (int x = r.x; x < r.x + r.w; x++) p[x] |= 0xFF000000u;
            }
        SDL_UnlockSurface(t);
    }
    if (style & ILD_SELECTED) {
        SDL_Rect r;
        if (SDL_IntersectRect(&dst, &c, &r)) {
            SDL_LockSurface(t);
            for (int y = r.y; y < r.y + r.h; y++) {
                Uint32 *p = (Uint32 *)((Uint8 *)t->pixels + y * t->pitch);
                for (int x = r.x; x < r.x + r.w; x++) {
                    Uint32 v = p[x];
                    p[x] = 0xFF000000u | ((((v >> 16) & 255) / 2) << 16) | ((((v >> 8) & 255) / 2) << 8) | ((v & 255) / 2 + 64);
                }
            }
            SDL_UnlockSurface(t);
        }
    }
    SDL_SetClipRect(t, &old);
    Touch(dc);
    return TRUE;
}

// ======================================================================= classic 3D frames
static void Px(SDL_Surface *s, int x, int y, int w, int h, Uint32 c) {
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(s, &r, c);
}

void shim_Draw3dFrame(SDL_Surface *s, const CRect &r, bool pressed) {
    Uint32 face = ToPixel(RGB(192, 192, 192)), hi = ToPixel(RGB(255, 255, 255)), lt = ToPixel(RGB(223, 223, 223)),
           sh = ToPixel(RGB(128, 128, 128)), dk = ToPixel(RGB(0, 0, 0));
    int x = r.left, y = r.top, w = r.Width(), h = r.Height();
    Px(s, x, y, w, h, face);
    if (pressed) {
        Px(s, x, y, w, 1, dk); Px(s, x, y, 1, h, dk);
        Px(s, x + 1, y + 1, w - 2, 1, sh); Px(s, x + 1, y + 1, 1, h - 2, sh);
        Px(s, x, y + h - 1, w, 1, hi); Px(s, x + w - 1, y, 1, h, hi);
        Px(s, x + 1, y + h - 2, w - 2, 1, lt); Px(s, x + w - 2, y + 1, 1, h - 2, lt);
    } else {
        Px(s, x, y, w - 1, 1, lt); Px(s, x, y, 1, h - 1, lt);
        Px(s, x + 1, y + 1, w - 3, 1, hi); Px(s, x + 1, y + 1, 1, h - 3, hi);
        Px(s, x, y + h - 1, w, 1, dk); Px(s, x + w - 1, y, 1, h, dk);
        Px(s, x + 1, y + h - 2, w - 2, 1, sh); Px(s, x + w - 2, y + 1, 1, h - 2, sh);
    }
}

void shim_DrawSunken(SDL_Surface *s, const CRect &r, bool deep) {
    Uint32 hi = ToPixel(RGB(255, 255, 255)), lt = ToPixel(RGB(223, 223, 223)),
           sh = ToPixel(RGB(128, 128, 128)), dk = ToPixel(RGB(0, 0, 0));
    int x = r.left, y = r.top, w = r.Width(), h = r.Height();
    Px(s, x, y, w - 1, 1, sh); Px(s, x, y, 1, h - 1, sh);
    Px(s, x, y + h - 1, w, 1, hi); Px(s, x + w - 1, y, 1, h, hi);
    if (deep) {
        Px(s, x + 1, y + 1, w - 3, 1, dk); Px(s, x + 1, y + 1, 1, h - 3, dk);
        Px(s, x + 1, y + h - 2, w - 2, 1, lt); Px(s, x + w - 2, y + 1, 1, h - 2, lt);
    }
}
