// Standard controls drawn in the classic Windows 95 style.
#include "mfc.h"
#include "rcdata.h"
#include "shim_internal.h"

#include <SDL.h>

static void Fill(SDL_Surface *s, const CRect &r, COLORREF c) {
    SDL_Rect rc = {r.left, r.top, r.Width(), r.Height()};
    SDL_FillRect(s, &rc, shim_ToPixel(c));
}

static void Text(CWnd *w, const CRect &clip, int x, int y, const char *s, COLORREF c, ShimFont *f = nullptr) {
    SDL_Rect cr = {clip.left, clip.top, clip.Width(), clip.Height()};
    shim_DrawText(w->m_surf, cr, f ? f : (w->m_font ? w->m_font : shim_GuiFont()), x, y, s, (int)strlen(s), c);
}

// Grey text with a white shadow, as Windows draws disabled labels.
static void EtchedText(CWnd *w, const CRect &clip, int x, int y, const char *s) {
    Text(w, clip, x + 1, y + 1, s, CLR_HILIGHT);
    Text(w, clip, x, y, s, CLR_GRAYTEXT);
}

static void FocusRect(CWnd *w, CRect r) {
    CDC dc;
    dc.InitForWindow(w, false);
    dc.DrawFocusRect(&r);
}

static COLORREF ParentBg(CWnd *w) {
    return w->m_parent ? w->m_parent->m_bgColor : CLR_FACE;
}

static void NotifyParent(CWnd *w, UINT code) {
    if (w->m_parent) w->m_parent->SendMessage(WM_COMMAND, MAKEWPARAM(w->m_id, code), (LPARAM)w);
}

static int RowHeight(CWnd *w) { return shim_FontHeight(w->m_font ? w->m_font : shim_GuiFont()) + 2; }

// ======================================================================= CButton
BOOL CButton::Create(LPCTSTR text, DWORD style, const RECT &r, CWnd *parent, UINT id) {
    m_font = shim_GuiFont();
    ShimCreate(parent, CRect(r), style | WS_CHILD, 0, id, text);
    m_noErase = true;
    return TRUE;
}

void CButton::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CButton *b = dynamic_cast<CButton *>(src)) {
        m_check = b->m_check;
        m_hBmp = b->m_hBmp;
    }
}

void CButton::SetCheck(int c) {
    if (m_check != c) {
        m_check = c;
        Invalidate();
    }
}

void CButton::SetButtonStyle(UINT s, BOOL) {
    m_style = (m_style & ~BS_TYPEMASK) | (s & BS_TYPEMASK);
    Invalidate();
}

static bool IsDefault(CButton *b) {
    if ((b->m_style & BS_TYPEMASK) == BS_DEFPUSHBUTTON) return true;
    return false;
}

void CButton::ShimClick() {
    UINT type = m_style & BS_TYPEMASK;
    if (type == BS_AUTOCHECKBOX) SetCheck(!m_check);
    else if (type == BS_AUTO3STATE) SetCheck((m_check + 1) % 3);
    else if (type == BS_AUTORADIOBUTTON && m_parent) {
        // uncheck the other radio buttons of this group
        auto &kids = m_parent->m_children;
        int me = (int)(std::find(kids.begin(), kids.end(), this) - kids.begin());
        int start = me;
        while (start > 0 && !(kids[start]->m_style & WS_GROUP)) start--;
        for (int i = start; i < (int)kids.size(); i++) {
            if (i > start && (kids[i]->m_style & WS_GROUP)) break;
            CButton *b = dynamic_cast<CButton *>(kids[i]);
            if (b && (b->m_style & BS_TYPEMASK) == BS_AUTORADIOBUTTON) b->SetCheck(b == this);
        }
    }
    NotifyParent(this, BN_CLICKED); // may destroy this
}

LRESULT CButton::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    UINT type = m_style & BS_TYPEMASK;
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        int w = m_rect.Width(), h = m_rect.Height();
        bool enabled = IsWindowEnabled();
        bool focused = ShimApp::Focus() == this;
        bool down = m_pressed && m_hot;
        ShimFont *f = m_font ? m_font : shim_GuiFont();
        CString label = shim_StripPrefix(m_text);
        CSize ts = shim_TextSize(f, label);
        CRect all(0, 0, w, h);
        if (type == BS_OWNERDRAW) {
            DRAWITEMSTRUCT dis = {};
            dis.CtlType = ODT_BUTTON;
            dis.CtlID = m_id;
            dis.itemAction = ODA_DRAWENTIRE;
            dis.itemState = (down ? ODS_SELECTED : 0) | (focused ? ODS_FOCUS : 0) | (enabled ? 0 : ODS_DISABLED);
            dis.hwndItem = this;
            CClientDC dc(this);
            dis.hDC = &dc;
            dis.rcItem = CRect(0, 0, w, h);
            if (m_parent) m_parent->SendMessage(WM_DRAWITEM, m_id, (LPARAM)&dis);
            return 0;
        }
        if (type == BS_GROUPBOX) {
            Fill(m_surf, all, ParentBg(this));
            int ty = ts.cy / 2;
            CRect fr(0, ty, w, h);
            shim_DrawSunken(m_surf, CRect(fr.left, fr.top, fr.right, fr.bottom), false);
            // etched: grey line + white line
            Fill(m_surf, CRect(1, ty + 1, w - 2, ty + 2), CLR_HILIGHT);
            Fill(m_surf, CRect(1, ty + 1, 2, h - 2), CLR_HILIGHT);
            Fill(m_surf, CRect(0, h - 2, w - 1, h - 1), CLR_SHADOW);
            Fill(m_surf, CRect(w - 2, ty, w - 1, h - 1), CLR_SHADOW);
            if (!label.IsEmpty()) {
                Fill(m_surf, CRect(6, 0, 10 + ts.cx, ts.cy), ParentBg(this));
                if (enabled) Text(this, all, 8, 0, label, RGB(0, 0, 0));
                else EtchedText(this, all, 8, 0, label);
            }
            return 0;
        }
        if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_3STATE || type == BS_AUTO3STATE ||
            type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON) {
            Fill(m_surf, all, ParentBg(this));
            bool radio = type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
            int bx = 0, by = (h - 13) / 2;
            CRect box(bx, by, bx + 13, by + 13);
            COLORREF inside = (enabled && !down) ? RGB(255, 255, 255) : CLR_FACE;
            if (radio) {
                static const char *ring[13] = {
                    "....SSSS.....", "..SSDDDDSS...", ".SDD....DDH..", ".SD......LH..", "SD........LH.",
                    "SD........LH.", "SD........LH.", "SD........LH.", ".SD......LH..", ".SLL....LLH..",
                    "..HHLLLLHH...", "....HHHH.....", "............."};
                for (int y = 0; y < 13; y++)
                    for (int x = 0; x < 13; x++) {
                        char c = ring[y][x];
                        COLORREF col;
                        if (c == 'S') col = CLR_SHADOW;
                        else if (c == 'D') col = CLR_DKSHADOW;
                        else if (c == 'H') col = CLR_HILIGHT;
                        else if (c == 'L') col = RGB(223, 223, 223);
                        else continue;
                        Fill(m_surf, CRect(bx + x, by + y, bx + x + 1, by + y + 1), col);
                    }
                for (int y = 2; y < 10; y++) {
                    int x0 = (y == 2 || y == 9) ? 4 : (y == 3 || y == 8) ? 3 : 2;
                    int x1 = 12 - x0 - 1;
                    Fill(m_surf, CRect(bx + x0, by + y, bx + x1 + 1, by + y + 1), inside);
                }
                if (m_check) {
                    COLORREF dot = enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT;
                    Fill(m_surf, CRect(bx + 5, by + 4, bx + 7, by + 8), dot);
                    Fill(m_surf, CRect(bx + 4, by + 5, bx + 8, by + 7), dot);
                }
            } else {
                Fill(m_surf, box, inside);
                shim_DrawSunken(m_surf, box, true);
                if (m_check) {
                    COLORREF k = enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT;
                    static const int ys[7] = {5, 6, 7, 6, 5, 4, 3};
                    for (int i = 0; i < 7; i++) Fill(m_surf, CRect(bx + 3 + i, by + ys[i], bx + 4 + i, by + ys[i] + 3), k);
                }
            }
            int tx = 17, ty = (h - ts.cy) / 2;
            if (enabled) Text(this, all, tx, ty, label, RGB(0, 0, 0));
            else EtchedText(this, all, tx, ty, label);
            if (focused && !label.IsEmpty()) FocusRect(this, CRect(tx - 1, ty, tx + ts.cx + 1, ty + ts.cy));
            return 0;
        }
        // push buttons
        bool def = IsDefault(this) || (focused && type == BS_PUSHBUTTON);
        CRect r = all;
        if (def) {
            Fill(m_surf, r, RGB(0, 0, 0));
            r.DeflateRect(1, 1);
        }
        shim_Draw3dFrame(m_surf, r, down);
        int off = down ? 1 : 0;
        if (m_hBmp && m_hBmp->surf && (m_style & BS_BITMAP)) {
            SDL_Rect d = {(w - m_hBmp->surf->w) / 2 + off, (h - m_hBmp->surf->h) / 2 + off, m_hBmp->surf->w, m_hBmp->surf->h};
            SDL_BlitSurface(m_hBmp->surf, nullptr, m_surf, &d);
        } else {
            int tx = (w - ts.cx) / 2 + off, ty = (h - ts.cy) / 2 + off;
            CRect clip = r;
            clip.DeflateRect(2, 2);
            if (enabled) Text(this, clip, tx, ty, label, RGB(0, 0, 0));
            else EtchedText(this, clip, tx, ty, label);
        }
        if (focused) {
            CRect fr = r;
            fr.DeflateRect(3, 3);
            FocusRect(this, fr);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (type == BS_GROUPBOX) return 0;
        m_pressed = true;
        m_hot = true;
        ShimApp::SetCapture(this);
        if (type != BS_OWNERDRAW || (m_style & WS_TABSTOP)) SetFocus();
        Invalidate();
        return 0;
    case WM_MOUSEMOVE:
        if (ShimApp::Capture() == this) {
            CRect c(0, 0, ShimClientRect().Width(), ShimClientRect().Height());
            bool hot = c.PtInRect(CPoint((short)LOWORD(lp), (short)HIWORD(lp)));
            if (hot != m_hot) {
                m_hot = hot;
                Invalidate();
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (ShimApp::Capture() == this) {
            ShimApp::SetCapture(nullptr);
            bool click = m_pressed && m_hot;
            m_pressed = false;
            Invalidate();
            if (click) ShimClick(); // last: the handler may destroy this button
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_SPACE) {
            m_pressed = m_hot = true;
            Invalidate();
            return 0;
        }
        break;
    case WM_KEYUP:
        if (wp == VK_SPACE && m_pressed) {
            m_pressed = false;
            Invalidate();
            ShimClick();
            return 0;
        }
        break;
    case WM_KILLFOCUS:
        if (m_pressed && ShimApp::Capture() != this) {
            m_pressed = false;
            Invalidate();
        }
        return 0;
    case BM_GETCHECK: return m_check;
    case BM_SETCHECK: SetCheck((int)wp); return 0;
    case BM_CLICK: ShimClick(); return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ---- CBitmapButton
BOOL CBitmapButton::LoadBitmaps(UINT up, UINT down, UINT focus, UINT disabled) {
    m_bitmap.LoadBitmap(up);
    if (down) m_bitmapSel.LoadBitmap(down);
    if (focus) m_bitmapFocus.LoadBitmap(focus);
    if (disabled) m_bitmapDisabled.LoadBitmap(disabled);
    return m_bitmap.m_hObject != nullptr;
}
BOOL CBitmapButton::LoadBitmaps(LPCTSTR up, LPCTSTR down, LPCTSTR focus, LPCTSTR disabled) {
    return LoadBitmaps((UINT)(uintptr_t)up, (UINT)(uintptr_t)down, (UINT)(uintptr_t)focus, (UINT)(uintptr_t)disabled);
}
void CBitmapButton::SizeToContent() {
    CSize s = m_bitmap.GetBitmapDimension();
    if (s.cx) MoveWindow(m_rect.left, m_rect.top, s.cx, s.cy);
}
void CBitmapButton::DrawItem(LPDRAWITEMSTRUCT dis) {
    CBitmap *b = &m_bitmap;
    if ((dis->itemState & ODS_SELECTED) && m_bitmapSel.m_hObject) b = &m_bitmapSel;
    else if ((dis->itemState & ODS_FOCUS) && m_bitmapFocus.m_hObject) b = &m_bitmapFocus;
    else if ((dis->itemState & ODS_DISABLED) && m_bitmapDisabled.m_hObject) b = &m_bitmapDisabled;
    CDC *dc = CDC::FromHandle(dis->hDC);
    CDC mem;
    mem.CreateCompatibleDC(dc);
    mem.SelectObject(b);
    CRect r(dis->rcItem);
    dc->BitBlt(r.left, r.top, r.Width(), r.Height(), &mem, 0, 0, SRCCOPY);
}

// ======================================================================= CStatic
BOOL CStatic::Create(LPCTSTR text, DWORD style, const RECT &r, CWnd *parent, UINT id) {
    m_font = shim_GuiFont();
    ShimCreate(parent, CRect(r), style | WS_CHILD, 0, id, text);
    return TRUE;
}

HBITMAP CStatic::SetBitmap(HBITMAP b) {
    HBITMAP o = m_bitmap;
    m_bitmap = b;
    if (b && b->surf && (m_style & SS_TYPEMASK) == SS_BITMAP) MoveWindow(m_rect.left, m_rect.top, b->surf->w + m_nc.left + m_nc.right, b->surf->h + m_nc.top + m_nc.bottom);
    Invalidate();
    return o;
}

void CStatic::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CStatic *s = dynamic_cast<CStatic *>(src)) m_bitmap = s->m_bitmap;
}

LRESULT CStatic::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        CPaintDC pdc(this);
        CRect c = ShimClientRect();
        UINT type = m_style & SS_TYPEMASK;
        if (type == SS_BLACKRECT) {
            Fill(m_surf, c, RGB(0, 0, 0));
            return 0;
        }
        Fill(m_surf, c, ParentBg(this));
        if (type == SS_BITMAP || type == SS_ICON) {
            if (m_bitmap && m_bitmap->surf) {
                SDL_Rect d = {c.left, c.top, m_bitmap->surf->w, m_bitmap->surf->h};
                SDL_BlitSurface(m_bitmap->surf, nullptr, m_surf, &d);
            }
            return 0;
        }
        CString t = (m_style & SS_NOPREFIX) ? m_text : shim_StripPrefix(m_text);
        ShimFont *f = m_font ? m_font : shim_GuiFont();
        std::vector<CString> lines = shim_WrapText(f, t, c.Width(), type == SS_LEFT || type == SS_CENTER || type == SS_RIGHT);
        int y = c.top, lh = shim_FontHeight(f);
        // Our font is a little wider than MS Sans Serif: a label laid out for one
        // line that now wraps past the bottom is drawn on one line, clipped.
        if ((int)lines.size() * lh > c.Height() + 2 && c.Height() < 2 * lh && t.Find('\n') < 0) lines = {t};
        for (auto &l : lines) {
            int w = shim_TextSize(f, l).cx;
            int x = c.left;
            if (type == SS_CENTER) x = c.left + (c.Width() - w) / 2;
            else if (type == SS_RIGHT) x = c.right - w;
            if (IsWindowEnabled()) Text(this, c, x, y, l, RGB(0, 0, 0), f);
            else EtchedText(this, c, x, y, l);
            y += lh;
        }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_LBUTTONDBLCLK) {
        if ((m_style & SS_NOTIFY) && msg == WM_LBUTTONUP) NotifyParent(this, 0 /* STN_CLICKED */);
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= CEdit
void CEdit::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    m_caret = m_text.GetLength();
}

void CEdit::ReplaceSel(LPCTSTR s, BOOL) {
    int a = m_selA, b = m_selB < 0 ? m_text.GetLength() : m_selB;
    if (a > b) std::swap(a, b);
    if (a == b) a = b = m_caret;
    m_text = m_text.Left(a) + s + m_text.Mid(b);
    m_caret = a + (int)strlen(s);
    m_selA = m_selB = m_caret;
    Invalidate();
}

LRESULT CEdit::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    auto hasSel = [&]() { int b = m_selB < 0 ? m_text.GetLength() : m_selB; return m_selA != b; };
    auto delSel = [&]() {
        int a = m_selA, b = m_selB < 0 ? m_text.GetLength() : m_selB;
        if (a > b) std::swap(a, b);
        m_text = m_text.Left(a) + m_text.Mid(b);
        m_caret = a;
        m_selA = m_selB = a;
    };
    auto changed = [&]() {
        Invalidate();
        NotifyParent(this, EN_CHANGE);
    };
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        CRect c = ShimClientRect();
        bool enabled = IsWindowEnabled() && !(m_style & ES_READONLY);
        Fill(m_surf, c, enabled ? RGB(255, 255, 255) : CLR_FACE);
        ShimFont *f = m_font ? m_font : shim_GuiFont();
        int ty = c.top + (c.Height() - shim_FontHeight(f)) / 2;
        // keep the caret visible
        int caretX = shim_TextSize(f, m_text, m_caret).cx;
        if (caretX - m_scroll > c.Width() - 4) m_scroll = caretX - (c.Width() - 4);
        if (caretX - m_scroll < 0) m_scroll = caretX;
        int x0 = c.left + 2 - m_scroll;
        bool focused = ShimApp::Focus() == this;
        int a = m_selA, b = m_selB < 0 ? m_text.GetLength() : m_selB;
        if (a > b) std::swap(a, b);
        CRect clip(c.left + 1, c.top, c.right - 1, c.bottom);
        if (focused && a != b) {
            int sx = x0 + shim_TextSize(f, m_text, a).cx, ex = x0 + shim_TextSize(f, m_text, b).cx;
            Text(this, clip, x0, ty, m_text, RGB(0, 0, 0), f);
            CRect sel(std::max(sx, (int)clip.left), ty, std::min(ex, (int)clip.right), ty + shim_FontHeight(f));
            Fill(m_surf, sel, CLR_SELBK);
            Text(this, sel, x0, ty, m_text, CLR_SELTEXT, f);
        } else {
            Text(this, clip, x0, ty, m_text, enabled || IsWindowEnabled() ? RGB(0, 0, 0) : CLR_GRAYTEXT, f);
        }
        if (focused && (SDL_GetTicks() / 530) % 2 == 0) Fill(m_surf, CRect(x0 + caretX, ty, x0 + caretX + 1, ty + shim_FontHeight(f)), RGB(0, 0, 0));
        return 0;
    }
    case WM_SETFOCUS:
        m_selA = 0;
        m_selB = -1;
        m_caret = m_text.GetLength();
        NotifyParent(this, EN_SETFOCUS);
        return 0;
    case WM_KILLFOCUS:
        m_selA = m_selB = m_caret;
        Invalidate();
        NotifyParent(this, EN_KILLFOCUS);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        SetFocus();
        ShimFont *f = m_font ? m_font : shim_GuiFont();
        int x = (short)LOWORD(lp) + m_scroll - 2;
        int pos = m_text.GetLength();
        for (int i = 0; i <= m_text.GetLength(); i++)
            if (shim_TextSize(f, m_text, i).cx >= x) { pos = i; break; }
        m_caret = pos;
        if (msg == WM_LBUTTONDBLCLK) { m_selA = 0; m_selB = -1; }
        else m_selA = m_selB = pos;
        Invalidate();
        return 0;
    }
    case WM_CHAR: {
        if (m_style & ES_READONLY) return 0;
        unsigned char ch = (unsigned char)wp;
        if (ch < 32) return 0;
        if (hasSel()) delSel();
        if (m_limit && m_text.GetLength() >= m_limit) return 0;
        if (m_style & ES_UPPERCASE) ch = (unsigned char)toupper(ch);
        if ((m_style & ES_NUMBER) && !isdigit(ch)) return 0;
        m_text = m_text.Left(m_caret) + CString((char)ch) + m_text.Mid(m_caret);
        m_caret++;
        m_selA = m_selB = m_caret;
        changed();
        return 0;
    }
    case WM_KEYDOWN: {
        bool shift = GetKeyState(VK_SHIFT) < 0;
        switch (wp) {
        case VK_BACK:
            if (m_style & ES_READONLY) return 0;
            if (hasSel()) delSel();
            else if (m_caret > 0) { m_text = m_text.Left(m_caret - 1) + m_text.Mid(m_caret); m_caret--; m_selA = m_selB = m_caret; }
            changed();
            return 0;
        case VK_DELETE:
            if (m_style & ES_READONLY) return 0;
            if (hasSel()) delSel();
            else if (m_caret < m_text.GetLength()) m_text = m_text.Left(m_caret) + m_text.Mid(m_caret + 1);
            changed();
            return 0;
        case VK_LEFT: case VK_RIGHT: case VK_HOME: case VK_END: {
            int n = wp == VK_LEFT ? std::max(0, m_caret - 1) : wp == VK_RIGHT ? std::min(m_text.GetLength(), m_caret + 1)
                  : wp == VK_HOME ? 0 : m_text.GetLength();
            if (shift) {
                if (!hasSel()) m_selA = m_caret;
                m_selB = n;
            } else {
                m_selA = m_selB = n;
            }
            m_caret = n;
            Invalidate();
            return 0;
        }
        case 'A':
            if (GetKeyState(VK_CONTROL) < 0) { m_selA = 0; m_selB = -1; m_caret = m_text.GetLength(); Invalidate(); }
            return 0;
        case 'V':
            if (GetKeyState(VK_CONTROL) < 0 && !(m_style & ES_READONLY) && SDL_HasClipboardText()) {
                char *t = SDL_GetClipboardText();
                CString s = shim::FromUtf8(t);
                SDL_free(t);
                s.Remove('\n');
                s.Remove('\r');
                if (m_limit) s = s.Left(std::max(0, m_limit - m_text.GetLength()));
                ReplaceSel(s);
                changed();
            }
            return 0;
        }
        return CWnd::DefWindowProc(msg, wp, lp);
    }
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= drop-down list (combo box popup)
class ShimDropList : public CWnd {
public:
    CComboBox *m_combo = nullptr;
    int m_hot = -1, m_top = 0, m_rows = 0;
    bool m_done = false;

    int RowH() const { return RowHeight(m_combo); }
    int ItemAt(CPoint p) const {
        CRect c = ShimClientRect();
        if (p.x < 0 || p.x >= c.Width() || p.y < 0 || p.y >= c.Height()) return -1;
        int i = m_top + p.y / RowH();
        return i < m_combo->GetCount() ? i : -1;
    }
    void Pick(int i) {
        m_done = true;
        CComboBox *cb = m_combo;
        int old = cb->m_sel;
        cb->m_drop = nullptr;
        ShimApp::SetCapture(nullptr);
        DestroyWindow();
        if (i >= 0 && i != old) {
            cb->SetCurSel(i);
            NotifyParent(cb, CBN_SELCHANGE);
        }
    }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override {
        CPoint p((short)LOWORD(lp), (short)HIWORD(lp));
        switch (msg) {
        case WM_PAINT: {
            CPaintDC pdc(this);
            CRect c = ShimClientRect();
            Fill(m_surf, c, RGB(255, 255, 255));
            int rh = RowH();
            for (int i = m_top; i < m_combo->GetCount() && (i - m_top) * rh < c.Height(); i++) {
                CRect r(c.left, c.top + (i - m_top) * rh, c.right, c.top + (i - m_top + 1) * rh);
                bool sel = i == m_hot;
                if (sel) Fill(m_surf, r, CLR_SELBK);
                Text(this, r, r.left + 2, r.top + 1, m_combo->m_items[i].text, sel ? CLR_SELTEXT : RGB(0, 0, 0));
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            int i = ItemAt(p);
            if (i >= 0 && i != m_hot) { m_hot = i; Invalidate(); }
            return 0;
        }
        case WM_LBUTTONUP: {
            int i = ItemAt(p);
            if (i >= 0) Pick(i);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            if (ItemAt(p) < 0 && !ShimClientRect().PtInRect(CPoint(p.x + m_nc.left, p.y + m_nc.top))) Pick(-1);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int d = (short)HIWORD(wp) > 0 ? -1 : 1;
            m_top = std::max(0, std::min(m_top + d, m_combo->GetCount() - m_rows));
            m_vs.pos = m_top;
            Invalidate();
            return 0;
        }
        case WM_VSCROLL: {
            int code = LOWORD(wp);
            int n = m_top;
            if (code == SB_LINEUP) n--;
            else if (code == SB_LINEDOWN) n++;
            else if (code == SB_PAGEUP) n -= m_rows;
            else if (code == SB_PAGEDOWN) n += m_rows;
            else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(wp);
            m_top = std::max(0, std::min(n, m_combo->GetCount() - m_rows));
            m_vs.pos = m_top;
            Invalidate();
            return 0;
        }
        }
        return CWnd::DefWindowProc(msg, wp, lp);
    }
};

// ======================================================================= CComboBox
void CComboBox::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CComboBox *c = dynamic_cast<CComboBox *>(src)) {
        m_items = c->m_items;
        m_sel = c->m_sel;
        m_dropHeight = c->m_dropHeight;
    }
}
int CComboBox::AddString(LPCTSTR s) {
    Item it;
    it.text = s;
    if (m_style & CBS_SORT) {
        auto pos = std::find_if(m_items.begin(), m_items.end(), [&](const Item &x) { return strcasecmp(x.text, s) > 0; });
        int i = (int)(pos - m_items.begin());
        m_items.insert(pos, it);
        return i;
    }
    m_items.push_back(it);
    Invalidate();
    return (int)m_items.size() - 1;
}
int CComboBox::InsertString(int i, LPCTSTR s) {
    Item it;
    it.text = s;
    if (i < 0 || i > (int)m_items.size()) i = (int)m_items.size();
    m_items.insert(m_items.begin() + i, it);
    return i;
}
int CComboBox::DeleteString(UINT i) {
    if (i >= m_items.size()) return CB_ERR;
    m_items.erase(m_items.begin() + i);
    if (m_sel >= (int)m_items.size()) m_sel = -1;
    Invalidate();
    return (int)m_items.size();
}
void CComboBox::ResetContent() { m_items.clear(); m_sel = -1; Invalidate(); }
int CComboBox::SetCurSel(int i) {
    m_sel = (i >= 0 && i < (int)m_items.size()) ? i : -1;
    if (m_sel >= 0) m_text = m_items[m_sel].text;
    else m_text = "";
    Invalidate();
    return m_sel < 0 ? CB_ERR : m_sel;
}
int CComboBox::GetLBText(int i, LPTSTR s) const {
    if (i < 0 || i >= (int)m_items.size()) return CB_ERR;
    strcpy(s, m_items[i].text);
    return m_items[i].text.GetLength();
}
void CComboBox::GetLBText(int i, CString &s) const { s = (i >= 0 && i < (int)m_items.size()) ? m_items[i].text : CString(); }
int CComboBox::FindStringExact(int start, LPCTSTR s) const {
    for (int i = start + 1; i < (int)m_items.size(); i++)
        if (strcasecmp(m_items[i].text, s) == 0) return i;
    for (int i = 0; i <= start && i < (int)m_items.size(); i++)
        if (strcasecmp(m_items[i].text, s) == 0) return i;
    return CB_ERR;
}
int CComboBox::SelectString(int start, LPCTSTR s) {
    for (int i = start + 1; i < (int)m_items.size(); i++)
        if (strncasecmp(m_items[i].text, s, strlen(s)) == 0) return SetCurSel(i);
    return CB_ERR;
}

void CComboBox::ShowDropDown(BOOL show) {
    if (!show) {
        if (m_drop) m_drop->Pick(-1);
        return;
    }
    if (m_drop || m_items.empty()) return;
    ShimDropList *d = new ShimDropList;
    d->m_combo = this;
    d->m_autoDelete = true;
    d->m_noActivate = true;
    d->m_font = m_font;
    int rh = RowHeight(this);
    int maxRows = std::max(1, (m_dropHeight - m_rect.Height()) / rh);
    int rows = std::min((int)m_items.size(), maxRows);
    d->m_rows = rows;
    CRect wr;
    GetWindowRect(&wr);
    int h = rows * rh + 2;
    int y = wr.bottom;
    if (y + h > ShimApp::DesktopSize().cy) y = wr.top - h;
    d->ShimCreate(nullptr, CRect(wr.left, y, wr.right, y + h), WS_POPUP | WS_BORDER | WS_VISIBLE, 0, 0, "");
    d->m_owner = GetTopLevelParent();
    d->m_hot = m_sel;
    d->m_top = std::max(0, std::min(m_sel, (int)m_items.size() - rows));
    d->ShimSetScroll(SB_VERT, (int)m_items.size(), rows, d->m_top);
    d->m_needPaint = true;
    m_drop = d;
    ShimApp::SetCapture(d);
    shim::RequestPresent();
}

LRESULT CComboBox::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        int w = m_rect.Width(), h = m_rect.Height();
        bool enabled = IsWindowEnabled();
        bool focused = ShimApp::Focus() == this;
        CRect all(0, 0, w, h);
        Fill(m_surf, all, enabled ? RGB(255, 255, 255) : CLR_FACE);
        shim_DrawSunken(m_surf, all, true);
        CRect btn(w - 2 - 16, 2, w - 2, h - 2);
        shim_Draw3dFrame(m_surf, btn, m_drop != nullptr);
        int cx = btn.left + btn.Width() / 2 + (m_drop ? 1 : 0), cy = btn.top + btn.Height() / 2 - 1 + (m_drop ? 1 : 0);
        for (int i = 0; i < 4; i++) Fill(m_surf, CRect(cx - 3 + i, cy + i, cx + 4 - i, cy + i + 1), enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT);
        CRect tr(3, 3, btn.left - 1, h - 3);
        CString t = m_sel >= 0 ? m_items[m_sel].text : CString();
        int ty = (h - shim_FontHeight(m_font ? m_font : shim_GuiFont())) / 2;
        if (focused) {
            Fill(m_surf, tr, CLR_SELBK);
            Text(this, tr, tr.left + 1, ty, t, CLR_SELTEXT);
            FocusRect(this, tr);
        } else {
            Text(this, tr, tr.left + 1, ty, t, enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetFocus();
        if (m_drop) ShowDropDown(FALSE);
        else ShowDropDown(TRUE);
        Invalidate();
        return 0;
    case WM_KEYDOWN: {
        if (m_drop) {
            if (wp == VK_RETURN) { m_drop->Pick(m_drop->m_hot); return 0; }
            if (wp == VK_ESCAPE) { m_drop->Pick(-1); return 0; }
            if (wp == VK_UP || wp == VK_DOWN) {
                int n = std::max(0, std::min(m_drop->m_hot + (wp == VK_UP ? -1 : 1), GetCount() - 1));
                m_drop->m_hot = n;
                if (n < m_drop->m_top) m_drop->m_top = n;
                if (n >= m_drop->m_top + m_drop->m_rows) m_drop->m_top = n - m_drop->m_rows + 1;
                m_drop->m_vs.pos = m_drop->m_top;
                m_drop->Invalidate();
                return 0;
            }
            return 0;
        }
        int n = m_sel;
        if (wp == VK_UP || wp == VK_LEFT) n = std::max(0, m_sel - 1);
        else if (wp == VK_DOWN || wp == VK_RIGHT) n = std::min(GetCount() - 1, m_sel + 1);
        else if (wp == VK_HOME) n = 0;
        else if (wp == VK_END) n = GetCount() - 1;
        else if (wp == VK_F4) { ShowDropDown(TRUE); return 0; }
        else return CWnd::DefWindowProc(msg, wp, lp);
        if (n != m_sel && n >= 0) {
            SetCurSel(n);
            NotifyParent(this, CBN_SELCHANGE);
        }
        return 0;
    }
    case WM_KILLFOCUS:
        if (m_drop && ShimApp::Focus() != this) ShowDropDown(FALSE);
        Invalidate();
        return 0;
    case WM_DESTROY:
        if (m_drop) ShowDropDown(FALSE);
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= CListBox
void CListBox::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CListBox *c = dynamic_cast<CListBox *>(src)) {
        m_items = c->m_items;
        m_sel = c->m_sel;
        m_vs = c->m_vs;
    }
}
int CListBox::ShimRowHeight() const { return RowHeight((CWnd *)this); }
void CListBox::ShimEnsureVisible(int i) {
    CRect c = ShimClientRect();
    int rows = std::max(1, c.Height() / ShimRowHeight());
    int top = m_vs.pos;
    if (i >= 0) {
        if (i < top) top = i;
        if (i >= top + rows) top = i - rows + 1;
    }
    ShimSetScroll(SB_VERT, (int)m_items.size(), rows, top);
    rows = std::max(1, ShimClientRect().Height() / ShimRowHeight());
    Invalidate();
}
int CListBox::AddString(LPCTSTR s) {
    Item it;
    it.text = s;
    int i;
    if (m_style & LBS_SORT) {
        auto pos = std::find_if(m_items.begin(), m_items.end(), [&](const Item &x) { return strcasecmp(x.text, s) > 0; });
        i = (int)(pos - m_items.begin());
        m_items.insert(pos, it);
    } else {
        m_items.push_back(it);
        i = (int)m_items.size() - 1;
    }
    ShimEnsureVisible(-1);
    return i;
}
int CListBox::InsertString(int i, LPCTSTR s) {
    Item it;
    it.text = s;
    if (i < 0 || i > (int)m_items.size()) i = (int)m_items.size();
    m_items.insert(m_items.begin() + i, it);
    ShimEnsureVisible(-1);
    return i;
}
int CListBox::DeleteString(UINT i) {
    if (i >= m_items.size()) return LB_ERR;
    m_items.erase(m_items.begin() + i);
    if (m_sel >= (int)m_items.size()) m_sel = -1;
    ShimEnsureVisible(-1);
    return (int)m_items.size();
}
void CListBox::ResetContent() { m_items.clear(); m_sel = -1; m_vs.pos = 0; ShimEnsureVisible(-1); }
int CListBox::SetCurSel(int i) {
    m_sel = (i >= 0 && i < (int)m_items.size()) ? i : -1;
    if (m_sel >= 0) ShimEnsureVisible(m_sel);
    Invalidate();
    return m_sel < 0 ? LB_ERR : m_sel;
}
int CListBox::GetText(int i, LPTSTR s) const {
    if (i < 0 || i >= (int)m_items.size()) return LB_ERR;
    strcpy(s, m_items[i].text);
    return m_items[i].text.GetLength();
}
void CListBox::GetText(int i, CString &s) const { s = (i >= 0 && i < (int)m_items.size()) ? m_items[i].text : CString(); }
int CListBox::FindStringExact(int start, LPCTSTR s) const {
    for (int i = start + 1; i < (int)m_items.size(); i++)
        if (strcasecmp(m_items[i].text, s) == 0) return i;
    return LB_ERR;
}
int CListBox::SelectString(int start, LPCTSTR s) {
    for (int i = start + 1; i < (int)m_items.size(); i++)
        if (strncasecmp(m_items[i].text, s, strlen(s)) == 0) return SetCurSel(i);
    return LB_ERR;
}
int CListBox::SetTopIndex(int i) { ShimSetScroll(SB_VERT, (int)m_items.size(), m_vs.page, i); Invalidate(); return 0; }

LRESULT CListBox::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    int rh = ShimRowHeight();
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        CRect c = ShimClientRect();
        bool enabled = IsWindowEnabled();
        Fill(m_surf, c, enabled ? RGB(255, 255, 255) : CLR_FACE);
        bool focused = ShimApp::Focus() == this;
        for (int i = m_vs.pos; i < (int)m_items.size(); i++) {
            int y = c.top + (i - m_vs.pos) * rh;
            if (y >= c.bottom) break;
            CRect r(c.left, y, c.right, y + rh);
            CRect clip;
            clip.IntersectRect(&r, &c);
            bool sel = i == m_sel;
            if (sel) Fill(m_surf, clip, CLR_SELBK);
            Text(this, clip, r.left + 2, r.top + 1, m_items[i].text, sel ? CLR_SELTEXT : enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT);
            if (sel && focused) FocusRect(this, clip);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        SetFocus();
        int y = (short)HIWORD(lp);
        int i = m_vs.pos + y / rh;
        if (i >= 0 && i < (int)m_items.size()) {
            if (i != m_sel) {
                SetCurSel(i);
                if (m_style & LBS_NOTIFY) NotifyParent(this, LBN_SELCHANGE);
            }
            if (msg == WM_LBUTTONDBLCLK && (m_style & LBS_NOTIFY)) NotifyParent(this, LBN_DBLCLK);
        }
        return 0;
    }
    case WM_KEYDOWN: {
        int n = m_sel;
        int page = std::max(1, m_vs.page);
        if (wp == VK_UP) n = std::max(0, m_sel - 1);
        else if (wp == VK_DOWN) n = std::min((int)m_items.size() - 1, m_sel + 1);
        else if (wp == VK_HOME) n = 0;
        else if (wp == VK_END) n = (int)m_items.size() - 1;
        else if (wp == VK_PRIOR) n = std::max(0, m_sel - page);
        else if (wp == VK_NEXT) n = std::min((int)m_items.size() - 1, m_sel + page);
        else return CWnd::DefWindowProc(msg, wp, lp);
        if (n != m_sel && n >= 0) {
            SetCurSel(n);
            if (m_style & LBS_NOTIFY) NotifyParent(this, LBN_SELCHANGE);
        }
        return 0;
    }
    case WM_VSCROLL: {
        int code = LOWORD(wp), n = m_vs.pos;
        if (code == SB_LINEUP) n--;
        else if (code == SB_LINEDOWN) n++;
        else if (code == SB_PAGEUP) n -= m_vs.page;
        else if (code == SB_PAGEDOWN) n += m_vs.page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(wp);
        ShimSetScroll(SB_VERT, (int)m_items.size(), m_vs.page, n);
        Invalidate();
        return 0;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        Invalidate();
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= CListCtrl (report view)
BOOL CListCtrl::Create(DWORD style, const RECT &r, CWnd *parent, UINT id) {
    m_font = shim_GuiFont();
    DWORD ex = 0;
    if (style & WS_BORDER) {
        style &= ~WS_BORDER;
        ex |= WS_EX_CLIENTEDGE;
    }
    ShimCreate(parent, CRect(r), style | WS_CHILD, ex, id, "");
    return TRUE;
}

void CListCtrl::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CListCtrl *c = dynamic_cast<CListCtrl *>(src)) {
        m_cols = c->m_cols;
        m_rows = c->m_rows;
        m_imgSmall = c->m_imgSmall;
        m_imgNormal = c->m_imgNormal;
    }
}

int CListCtrl::ShimRowHeight() const {
    int h = RowHeight((CWnd *)this);
    if (m_imgSmall) h = std::max(h, m_imgSmall->Height() + 1);
    return h;
}
int CListCtrl::ShimHeaderHeight() const { return shim_FontHeight(m_font ? m_font : shim_GuiFont()) + 6; }
int CListCtrl::GetCountPerPage() const {
    CRect c = ShimClientRect();
    return std::max(1, (c.Height() - ShimHeaderHeight()) / ShimRowHeight());
}

void CListCtrl::ShimUpdateScroll() {
    for (int pass = 0; pass < 2; pass++) {
        CRect c = ShimClientRect();
        int rows = std::max(1, (c.Height() - ShimHeaderHeight()) / ShimRowHeight());
        ShimSetScroll(SB_VERT, (int)m_rows.size(), rows, m_vs.pos);
        int total = 0;
        for (auto &col : m_cols) total += col.width;
        ShimSetScroll(SB_HORZ, total, c.Width(), m_hs.pos);
    }
    Invalidate();
}

int CListCtrl::InsertColumn(int col, LPCTSTR heading, int fmt, int width, int) {
    Col c;
    c.text = heading ? heading : "";
    c.fmt = fmt;
    c.width = width >= 0 ? width : shim_TextSize(shim_GuiFont(), c.text).cx + 12;
    if (col < 0 || col > (int)m_cols.size()) col = (int)m_cols.size();
    m_cols.insert(m_cols.begin() + col, c);
    for (auto &r : m_rows)
        if ((int)r.text.size() > col) r.text.insert(r.text.begin() + col, CString());
    ShimUpdateScroll();
    return col;
}
int CListCtrl::InsertColumn(int col, const LVCOLUMN *c) {
    return InsertColumn(col, (c->mask & LVCF_TEXT) ? c->pszText : "", (c->mask & LVCF_FMT) ? c->fmt : LVCFMT_LEFT,
                        (c->mask & LVCF_WIDTH) ? c->cx : -1);
}
BOOL CListCtrl::DeleteColumn(int col) {
    if (col < 0 || col >= (int)m_cols.size()) return FALSE;
    m_cols.erase(m_cols.begin() + col);
    ShimUpdateScroll();
    return TRUE;
}
BOOL CListCtrl::SetColumnWidth(int col, int cx) {
    if (col < 0 || col >= (int)m_cols.size()) return FALSE;
    m_cols[col].width = cx;
    ShimUpdateScroll();
    return TRUE;
}
CImageList *CListCtrl::SetImageList(CImageList *il, int type) {
    CImageList *o = type == LVSIL_SMALL ? m_imgSmall : m_imgNormal;
    if (type == LVSIL_SMALL) m_imgSmall = il;
    else m_imgNormal = il;
    ShimUpdateScroll();
    return o;
}

int CListCtrl::InsertItem(UINT mask, int i, LPCTSTR text, UINT state, UINT stateMask, int image, LPARAM lp) {
    Row r;
    r.text.resize(std::max<size_t>(1, m_cols.size()));
    if (mask & LVIF_TEXT) r.text[0] = text ? text : "";
    if (mask & LVIF_IMAGE) r.image = image;
    if (mask & LVIF_STATE) r.state = state & stateMask;
    if (mask & LVIF_PARAM) r.data = lp;
    if (i < 0 || i > (int)m_rows.size()) i = (int)m_rows.size();
    if (m_style & LVS_SORTASCENDING) {
        i = 0;
        while (i < (int)m_rows.size() && strcasecmp(m_rows[i].text[0], r.text[0]) <= 0) i++;
    }
    m_rows.insert(m_rows.begin() + i, r);
    ShimUpdateScroll();
    return i;
}
int CListCtrl::InsertItem(int i, LPCTSTR text) { return InsertItem(LVIF_TEXT, i, text, 0, 0, 0, 0); }
int CListCtrl::InsertItem(int i, LPCTSTR text, int image) { return InsertItem(LVIF_TEXT | LVIF_IMAGE, i, text, 0, 0, image, 0); }
int CListCtrl::InsertItem(const LVITEM *it) {
    return InsertItem(it->mask, it->iItem, it->pszText, it->state, it->stateMask, it->iImage, it->lParam);
}

BOOL CListCtrl::SetItem(int i, int sub, UINT mask, LPCTSTR text, int image, UINT state, UINT stateMask, LPARAM lp) {
    if (i < 0 || i >= (int)m_rows.size()) return FALSE;
    Row &r = m_rows[i];
    if (mask & LVIF_TEXT) {
        if (sub >= (int)r.text.size()) r.text.resize(sub + 1);
        r.text[sub] = text ? text : "";
    }
    if ((mask & LVIF_IMAGE) && sub == 0) r.image = image;
    if (mask & LVIF_PARAM) r.data = lp;
    if (mask & LVIF_STATE) SetItemState(i, state, stateMask);
    Invalidate();
    return TRUE;
}
BOOL CListCtrl::SetItem(const LVITEM *it) {
    return SetItem(it->iItem, it->iSubItem, it->mask, it->pszText, it->iImage, it->state, it->stateMask, it->lParam);
}
BOOL CListCtrl::GetItem(LVITEM *it) const {
    if (it->iItem < 0 || it->iItem >= (int)m_rows.size()) return FALSE;
    const Row &r = m_rows[it->iItem];
    if ((it->mask & LVIF_TEXT) && it->pszText && it->cchTextMax > 0) {
        CString t = it->iSubItem < (int)r.text.size() ? r.text[it->iSubItem] : CString();
        strncpy(it->pszText, t, it->cchTextMax - 1);
        it->pszText[it->cchTextMax - 1] = 0;
    }
    if (it->mask & LVIF_IMAGE) it->iImage = r.image;
    if (it->mask & LVIF_PARAM) it->lParam = r.data;
    if (it->mask & LVIF_STATE) it->state = r.state & it->stateMask;
    return TRUE;
}
BOOL CListCtrl::SetItemText(int i, int sub, LPCTSTR text) { return SetItem(i, sub, LVIF_TEXT, text, 0, 0, 0, 0); }
CString CListCtrl::GetItemText(int i, int sub) const {
    if (i < 0 || i >= (int)m_rows.size() || sub >= (int)m_rows[i].text.size()) return CString();
    return m_rows[i].text[sub];
}
int CListCtrl::GetItemText(int i, int sub, LPTSTR s, int n) const {
    CString t = GetItemText(i, sub);
    if (n <= 0) return 0;
    strncpy(s, t, n - 1);
    s[n - 1] = 0;
    return (int)strlen(s);
}
BOOL CListCtrl::SetItemData(int i, DWORD_PTR d) {
    if (i < 0 || i >= (int)m_rows.size()) return FALSE;
    m_rows[i].data = (LPARAM)d;
    return TRUE;
}
DWORD_PTR CListCtrl::GetItemData(int i) const {
    if (i < 0 || i >= (int)m_rows.size()) return 0;
    return (DWORD_PTR)m_rows[i].data;
}

void CListCtrl::ShimNotify(UINT code, int item, UINT oldState, UINT newState) {
    if (!m_parent) return;
    NMLISTVIEW nm = {};
    nm.hdr.hwndFrom = this;
    nm.hdr.idFrom = m_id;
    nm.hdr.code = code;
    nm.iItem = item;
    nm.uOldState = oldState;
    nm.uNewState = newState;
    nm.uChanged = LVIF_STATE;
    if (item >= 0 && item < (int)m_rows.size()) nm.lParam = m_rows[item].data;
    m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&nm);
}

BOOL CListCtrl::SetItemState(int i, UINT state, UINT mask) {
    if (i == -1) {
        for (int k = 0; k < (int)m_rows.size(); k++) SetItemState(k, state, mask);
        return TRUE;
    }
    if (i < 0 || i >= (int)m_rows.size()) return FALSE;
    UINT old = m_rows[i].state;
    UINT nw = (old & ~mask) | (state & mask);
    if (nw == old) return TRUE;
    if ((nw & LVIS_SELECTED) && (m_style & LVS_SINGLESEL)) {
        for (int k = 0; k < (int)m_rows.size(); k++)
            if (k != i && (m_rows[k].state & LVIS_SELECTED)) SetItemState(k, 0, LVIS_SELECTED);
    }
    if (nw & LVIS_FOCUSED)
        for (int k = 0; k < (int)m_rows.size(); k++)
            if (k != i) m_rows[k].state &= ~LVIS_FOCUSED;
    m_rows[i].state = nw;
    Invalidate();
    ShimNotify(LVN_ITEMCHANGED, i, old, nw);
    return TRUE;
}
UINT CListCtrl::GetItemState(int i, UINT mask) const {
    if (i < 0 || i >= (int)m_rows.size()) return 0;
    return m_rows[i].state & mask;
}
int CListCtrl::GetNextItem(int start, int flags) const {
    for (int i = start + 1; i < (int)m_rows.size(); i++) {
        if (flags == LVNI_ALL) return i;
        if ((flags & LVNI_SELECTED) && (m_rows[i].state & LVIS_SELECTED)) return i;
        if ((flags & LVNI_FOCUSED) && (m_rows[i].state & LVIS_FOCUSED)) return i;
    }
    return -1;
}
UINT CListCtrl::GetSelectedCount() const {
    UINT n = 0;
    for (auto &r : m_rows)
        if (r.state & LVIS_SELECTED) n++;
    return n;
}
POSITION CListCtrl::GetFirstSelectedItemPosition() const {
    int i = GetNextItem(-1, LVNI_SELECTED);
    return i < 0 ? nullptr : (POSITION)(uintptr_t)(i + 1);
}
int CListCtrl::GetNextSelectedItem(POSITION &p) const {
    int i = (int)(uintptr_t)p - 1;
    int n = GetNextItem(i, LVNI_SELECTED);
    p = n < 0 ? nullptr : (POSITION)(uintptr_t)(n + 1);
    return i;
}
BOOL CListCtrl::DeleteItem(int i) {
    if (i < 0 || i >= (int)m_rows.size()) return FALSE;
    m_rows.erase(m_rows.begin() + i);
    ShimUpdateScroll();
    return TRUE;
}
BOOL CListCtrl::DeleteAllItems() {
    m_rows.clear();
    m_vs.pos = 0;
    ShimUpdateScroll();
    return TRUE;
}
BOOL CListCtrl::EnsureVisible(int i, BOOL) {
    int rows = GetCountPerPage();
    int top = m_vs.pos;
    if (i < top) top = i;
    if (i >= top + rows) top = i - rows + 1;
    ShimSetScroll(SB_VERT, (int)m_rows.size(), rows, top);
    Invalidate();
    return TRUE;
}
int CListCtrl::FindItem(LVFINDINFO *fi, int start) const {
    for (int i = start + 1; i < (int)m_rows.size(); i++) {
        if ((fi->flags & LVFI_PARAM) && m_rows[i].data == fi->lParam) return i;
        if ((fi->flags & LVFI_STRING) && strcasecmp(m_rows[i].text[0], fi->psz) == 0) return i;
    }
    return -1;
}
BOOL CListCtrl::SortItems(PFNLVCOMPARE fn, DWORD_PTR data) {
    std::stable_sort(m_rows.begin(), m_rows.end(), [&](const Row &a, const Row &b) { return fn(a.data, b.data, (LPARAM)data) < 0; });
    Invalidate();
    return TRUE;
}

void CListCtrl::ShimSetSel(int i, bool notify) {
    if (i < 0 || i >= (int)m_rows.size()) return;
    SetItemState(i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    EnsureVisible(i, FALSE);
    (void)notify;
}

LRESULT CListCtrl::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    int rh = ShimRowHeight(), hh = ShimHeaderHeight();
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        CRect c = ShimClientRect();
        bool enabled = IsWindowEnabled();
        Fill(m_surf, c, RGB(255, 255, 255));
        bool focused = ShimApp::Focus() == this;
        bool showSel = focused || (m_style & LVS_SHOWSELALWAYS);
        int x0 = c.left - m_hs.pos;
        // header
        int x = x0;
        for (auto &col : m_cols) {
            CRect hr(x, c.top, x + col.width, c.top + hh);
            CRect clip;
            if (clip.IntersectRect(&hr, &c)) {
                SDL_Rect old;
                SDL_GetClipRect(m_surf, &old);
                SDL_Rect sc = {clip.left, clip.top, clip.Width(), clip.Height()};
                SDL_SetClipRect(m_surf, &sc);
                shim_Draw3dFrame(m_surf, hr, false);
                SDL_SetClipRect(m_surf, &old);
                CRect tclip(hr.left + 2, hr.top, hr.right - 2, hr.bottom);
                CRect t2;
                t2.IntersectRect(&tclip, &c);
                Text(this, t2, hr.left + 6, hr.top + 3, col.text, RGB(0, 0, 0));
            }
            x += col.width;
        }
        if (x < c.right) shim_Draw3dFrame(m_surf, CRect(x, c.top, c.right + 2, c.top + hh), false);
        // rows
        CRect body(c.left, c.top + hh, c.right, c.bottom);
        for (int i = m_vs.pos; i < (int)m_rows.size(); i++) {
            int y = body.top + (i - m_vs.pos) * rh;
            if (y >= body.bottom) break;
            const Row &r = m_rows[i];
            bool sel = (r.state & LVIS_SELECTED) && showSel;
            COLORREF bk = sel ? (focused ? CLR_SELBK : CLR_FACE) : RGB(255, 255, 255);
            COLORREF fg = sel && focused ? CLR_SELTEXT : enabled ? RGB(0, 0, 0) : CLR_GRAYTEXT;
            int cx = x0;
            for (size_t k = 0; k < m_cols.size(); k++) {
                CRect cell(cx, y, cx + m_cols[k].width, y + rh);
                CRect clip;
                cx += m_cols[k].width;
                if (!clip.IntersectRect(&cell, &body)) continue;
                int tx = cell.left + 6;
                if (k == 0 && m_imgSmall) {
                    if (r.image >= 0) {
                        CDC dc;
                        dc.InitForWindow(this, false);
                        dc.m_clip = clip;
                        m_imgSmall->Draw(&dc, r.image, CPoint(cell.left + 2, cell.top + (rh - m_imgSmall->Height()) / 2), ILD_TRANSPARENT);
                    }
                    tx = cell.left + 4 + m_imgSmall->Width();
                }
                if (sel) {
                    CRect s(k == 0 ? tx - 2 : cell.left, cell.top, cell.right, cell.bottom);
                    CRect sc;
                    if (sc.IntersectRect(&s, &body)) Fill(m_surf, sc, bk);
                }
                CString t = k < r.text.size() ? r.text[k] : CString();
                int tw = shim_TextSize(m_font ? m_font : shim_GuiFont(), t).cx;
                if (m_cols[k].fmt & LVCFMT_RIGHT) tx = cell.right - 6 - tw;
                else if (m_cols[k].fmt & LVCFMT_CENTER) tx = cell.left + (cell.Width() - tw) / 2;
                CRect tclip(cell.left + 2, cell.top, cell.right - 2, cell.bottom);
                CRect t2;
                if (t2.IntersectRect(&tclip, &body)) Text(this, t2, tx, cell.top + (rh - shim_FontHeight(m_font)) / 2, t, fg);
            }
            if (focused && (r.state & LVIS_FOCUSED)) {
                int lx = x0 + (m_imgSmall ? 2 + m_imgSmall->Width() : 0);
                CRect fr(lx, y, std::max(cx, (int)c.left + 4), y + rh);
                CRect f2;
                if (f2.IntersectRect(&fr, &body)) FocusRect(this, f2);
            }
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: {
        SetFocus();
        CPoint p((short)LOWORD(lp), (short)HIWORD(lp));
        if (p.y < hh) {
            if (msg == WM_LBUTTONDOWN && !(m_style & LVS_NOSORTHEADER)) {
                int x = -m_hs.pos;
                for (size_t k = 0; k < m_cols.size(); k++) {
                    if (p.x >= x && p.x < x + m_cols[k].width) {
                        NMLISTVIEW nm = {};
                        nm.hdr.hwndFrom = this;
                        nm.hdr.idFrom = m_id;
                        nm.hdr.code = LVN_COLUMNCLICK;
                        nm.iItem = -1;
                        nm.iSubItem = (int)k;
                        if (m_parent) m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&nm);
                        break;
                    }
                    x += m_cols[k].width;
                }
            }
            return 0;
        }
        int i = m_vs.pos + (p.y - hh) / rh;
        if (i < 0 || i >= (int)m_rows.size()) {
            if (msg != WM_RBUTTONDOWN)
                for (int k = 0; k < (int)m_rows.size(); k++)
                    if (m_rows[k].state & LVIS_SELECTED) SetItemState(k, 0, LVIS_SELECTED);
            i = -1;
        } else {
            ShimSetSel(i, true);
        }
        UINT code = msg == WM_LBUTTONDBLCLK ? NM_DBLCLK : msg == WM_RBUTTONDOWN ? NM_RCLICK : NM_CLICK;
        if (m_parent && m_hWnd) {
            NMITEMACTIVATE nm = {};
            nm.hdr.hwndFrom = this;
            nm.hdr.idFrom = m_id;
            nm.hdr.code = code;
            nm.iItem = i;
            nm.ptAction = p;
            m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&nm);
        }
        return 0;
    }
    case WM_KEYDOWN: {
        if (m_parent) {
            struct { NMHDR hdr; WORD wVKey; UINT flags; } kd = {{this, (UINT_PTR)m_id, LVN_KEYDOWN}, (WORD)wp, 0};
            m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&kd);
            if (!m_hWnd) return 0;
        }
        int cur = GetNextItem(-1, LVNI_FOCUSED);
        if (cur < 0) cur = GetNextItem(-1, LVNI_SELECTED);
        int n = cur, page = GetCountPerPage();
        int last = (int)m_rows.size() - 1;
        if (wp == VK_UP) n = std::max(0, cur - 1);
        else if (wp == VK_DOWN) n = std::min(last, cur + 1);
        else if (wp == VK_HOME) n = 0;
        else if (wp == VK_END) n = last;
        else if (wp == VK_PRIOR) n = std::max(0, cur - page);
        else if (wp == VK_NEXT) n = std::min(last, cur + page);
        else if (wp == VK_RETURN) {
            NMITEMACTIVATE nm = {};
            nm.hdr.hwndFrom = this;
            nm.hdr.idFrom = m_id;
            nm.hdr.code = NM_RETURN;
            nm.iItem = cur;
            if (m_parent) m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&nm);
            return 0;
        } else return CWnd::DefWindowProc(msg, wp, lp);
        if (n >= 0 && n != cur) ShimSetSel(n, true);
        else if (cur < 0 && last >= 0) ShimSetSel(0, true);
        return 0;
    }
    case WM_VSCROLL: {
        int code = LOWORD(wp), n = m_vs.pos;
        if (code == SB_LINEUP) n--;
        else if (code == SB_LINEDOWN) n++;
        else if (code == SB_PAGEUP) n -= m_vs.page;
        else if (code == SB_PAGEDOWN) n += m_vs.page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(wp);
        ShimSetScroll(SB_VERT, (int)m_rows.size(), m_vs.page, n);
        Invalidate();
        return 0;
    }
    case WM_HSCROLL: {
        int code = LOWORD(wp), n = m_hs.pos;
        if (code == SB_LINELEFT) n -= 16;
        else if (code == SB_LINERIGHT) n += 16;
        else if (code == SB_PAGEUP) n -= m_hs.page;
        else if (code == SB_PAGEDOWN) n += m_hs.page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(wp);
        ShimSetScroll(SB_HORZ, m_hs.max, m_hs.page, n);
        Invalidate();
        return 0;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        Invalidate();
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= CSpinButtonCtrl
void CSpinButtonCtrl::CopyStateFrom(CWnd *src) {
    CWnd::CopyStateFrom(src);
    if (CSpinButtonCtrl *s = dynamic_cast<CSpinButtonCtrl *>(src)) {
        m_lo = s->m_lo;
        m_hi = s->m_hi;
        m_pos = s->m_pos;
    }
}

LRESULT CSpinButtonCtrl::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    bool horz = (m_style & UDS_HORZ) != 0;
    int w = m_rect.Width(), h = m_rect.Height();
    switch (msg) {
    case WM_PAINT: {
        CPaintDC pdc(this);
        CRect a = horz ? CRect(0, 0, w / 2, h) : CRect(0, 0, w, h / 2);
        CRect b = horz ? CRect(w / 2, 0, w, h) : CRect(0, h / 2, w, h);
        shim_Draw3dFrame(m_surf, a, m_pressed == -1);
        shim_Draw3dFrame(m_surf, b, m_pressed == 1);
        COLORREF k = IsWindowEnabled() ? RGB(0, 0, 0) : CLR_GRAYTEXT;
        for (int pass = 0; pass < 2; pass++) {
            CRect r = pass ? b : a;
            int cx = r.left + r.Width() / 2, cy = r.top + r.Height() / 2;
            for (int i = 0; i < 3; i++) {
                if (horz) {
                    int x = pass ? cx - 1 + i : cx + 1 - i;
                    Fill(m_surf, CRect(x, cy - (2 - i), x + 1, cy + (2 - i) + 1), k);
                } else {
                    int y = pass ? cy - 1 + i : cy + 1 - i;
                    Fill(m_surf, CRect(cx - (2 - i), y, cx + (2 - i) + 1, y + 1), k);
                }
            }
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        CPoint p((short)LOWORD(lp), (short)HIWORD(lp));
        bool second = horz ? p.x >= w / 2 : p.y >= h / 2;
        // horizontal: right is +1; vertical: up is +1
        int delta = horz ? (second ? 1 : -1) : (second ? -1 : 1);
        m_pressed = second ? 1 : -1;
        Invalidate();
        NMUPDOWN nm = {};
        nm.hdr.hwndFrom = this;
        nm.hdr.idFrom = m_id;
        nm.hdr.code = UDN_DELTAPOS;
        nm.iPos = m_pos;
        nm.iDelta = delta;
        LRESULT r = m_parent ? m_parent->SendMessage(WM_NOTIFY, m_id, (LPARAM)&nm) : 0;
        if (!m_hWnd) return 0;
        if (!r) {
            int lo = std::min(m_lo, m_hi), hi = std::max(m_lo, m_hi);
            int n = m_pos + nm.iDelta;
            if (n > hi) n = (m_style & UDS_WRAP) ? lo : hi;
            if (n < lo) n = (m_style & UDS_WRAP) ? hi : lo;
            m_pos = n;
            if (m_parent) m_parent->SendMessage(horz ? WM_HSCROLL : WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, m_pos), (LPARAM)this);
        }
        ShimApp::SetCapture(this);
        return 0;
    }
    case WM_LBUTTONUP:
        if (ShimApp::Capture() == this) ShimApp::SetCapture(nullptr);
        m_pressed = 0;
        Invalidate();
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// ======================================================================= CView / CScrollView
const AFX_MSGMAP *CView::GetThisMessageMap() {
    typedef CView ThisClass;
    static const AFX_MSGMAP_ENTRY entries[] = {
        ON_WM_PAINT()
        {0, 0, 0, 0, AfxSig_end, nullptr}};
    static const AFX_MSGMAP map = {&CWnd::GetThisMessageMap, entries};
    return &map;
}
const AFX_MSGMAP *CView::GetMessageMap() const { return GetThisMessageMap(); }

void CView::OnPaint() {
    CPaintDC dc(this);
    OnPrepareDC(&dc);
    OnDraw(&dc);
}

void CScrollView::ShimLayoutScroll() {
    for (int pass = 0; pass < 2; pass++) {
        CRect c = ShimClientRect();
        ShimSetScroll(SB_HORZ, m_total.cx, c.Width(), m_hs.pos);
        ShimSetScroll(SB_VERT, m_total.cy, c.Height(), m_vs.pos);
    }
    Invalidate();
}

void CScrollView::SetScrollSizes(int, SIZE total, const SIZE &page, const SIZE &line) {
    m_total = total;
    m_line = CSize(line.cx ? line.cx : std::max(1, (int)total.cx / 100), line.cy ? line.cy : std::max(1, (int)total.cy / 100));
    if (!line.cx) m_line.cx = std::max<LONG>(m_line.cx, 10);
    if (!line.cy) m_line.cy = std::max<LONG>(m_line.cy, 10);
    (void)page;
    ShimLayoutScroll();
}

void CScrollView::ScrollToPosition(POINT pt) {
    CRect c = ShimClientRect();
    ShimSetScroll(SB_HORZ, m_total.cx, c.Width(), pt.x);
    ShimSetScroll(SB_VERT, m_total.cy, c.Height(), pt.y);
    Invalidate();
}

void CScrollView::GetScrollBarSizes(CSize &sz) { sz = CSize(GetSystemMetrics(SM_CXVSCROLL), GetSystemMetrics(SM_CYHSCROLL)); }

void CScrollView::OnPrepareDC(CDC *dc, void *) {
    dc->m_org.Offset(-m_hs.pos, -m_vs.pos);
}

LRESULT CScrollView::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_VSCROLL || msg == WM_HSCROLL) {
        bool v = msg == WM_VSCROLL;
        ScrollInfo &si = v ? m_vs : m_hs;
        int code = LOWORD(wp), n = si.pos, line = v ? m_line.cy : m_line.cx;
        if (code == SB_LINEUP) n -= line;
        else if (code == SB_LINEDOWN) n += line;
        else if (code == SB_PAGEUP) n -= si.page;
        else if (code == SB_PAGEDOWN) n += si.page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) n = HIWORD(wp);
        ShimSetScroll(v ? SB_VERT : SB_HORZ, si.max, si.page, n);
        Invalidate();
        return 0;
    }
    return CView::DefWindowProc(msg, wp, lp);
}

// ======================================================================= menus
CMenu::~CMenu() { DestroyMenu(); }
BOOL CMenu::LoadMenu(UINT id) {
    DestroyMenu();
    m_hMenu = new ShimMenu;
    for (const RcMenuItem *m = g_rcMenuItems; m->text; m++)
        if ((UINT)m->menu == id) m_hMenu->items.push_back({m->text, (UINT)m->cmd});
    return TRUE;
}
BOOL CMenu::CreatePopupMenu() { DestroyMenu(); m_hMenu = new ShimMenu; return TRUE; }
BOOL CMenu::AppendMenu(UINT flags, UINT_PTR id, LPCTSTR text) {
    if (!m_hMenu) m_hMenu = new ShimMenu;
    m_hMenu->items.push_back({(flags & MF_SEPARATOR) ? "" : (text ? text : ""), (UINT)id, (flags & MF_GRAYED) != 0});
    return TRUE;
}
CMenu *CMenu::GetSubMenu(int) { return this; } // the game's only menu has one popup
BOOL CMenu::DestroyMenu() {
    delete m_hMenu;
    m_hMenu = nullptr;
    return TRUE;
}

namespace {
class ShimMenuWnd : public CWnd {
public:
    ShimMenu *m_menu = nullptr;
    int m_hot = -1;
    int m_result = 0;
    bool m_done = false;
    int RowH() const { return shim_FontHeight(shim_GuiFont()) + 6; }
    bool Usable(int i) const { return i >= 0 && i < (int)m_menu->items.size() && !m_menu->items[i].grayed; }
    void Step(int d) {
        int n = (int)m_menu->items.size();
        for (int k = 1; k <= n; k++) {
            int i = ((m_hot < 0 ? (d > 0 ? -1 : 0) : m_hot) + d * k + n * 2) % n;
            if (Usable(i)) { m_hot = i; Invalidate(); return; }
        }
    }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override {
        CPoint p((short)LOWORD(lp), (short)HIWORD(lp));
        int idx = (p.x >= 0 && p.x < ShimClientRect().Width() && p.y >= 0) ? p.y / RowH() : -1;
        if (idx >= (int)m_menu->items.size()) idx = -1;
        switch (msg) {
        case WM_PAINT: {
            CPaintDC pdc(this);
            CRect c = ShimClientRect();
            Fill(m_surf, c, CLR_FACE);
            for (size_t i = 0; i < m_menu->items.size(); i++) {
                CRect r(c.left, c.top + (int)i * RowH(), c.right, c.top + ((int)i + 1) * RowH());
                bool hot = (int)i == m_hot && Usable((int)i);
                if (hot) Fill(m_surf, r, CLR_SELBK);
                Text(this, r, r.left + 16, r.top + 3, shim_StripPrefix(m_menu->items[i].text),
                     hot ? CLR_SELTEXT : m_menu->items[i].grayed ? CLR_GRAYTEXT : RGB(0, 0, 0));
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if (idx != m_hot) { m_hot = idx; Invalidate(); }
            return 0;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
            if (Usable(idx)) { m_result = m_menu->items[idx].id; m_done = true; }
            return 0;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            if (idx < 0) m_done = true;
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) m_done = true;
            else if (wp == VK_UP) Step(-1);
            else if (wp == VK_DOWN) Step(1);
            else if (wp == VK_RETURN && Usable(m_hot)) { m_result = m_menu->items[m_hot].id; m_done = true; }
            else if (wp >= '1' && wp <= '9' && Usable((int)(wp - '1'))) { m_result = m_menu->items[wp - '1'].id; m_done = true; }
            return 0;
        }
        return CWnd::DefWindowProc(msg, wp, lp);
    }
};
} // namespace

BOOL CMenu::TrackPopupMenu(UINT flags, int x, int y, CWnd *wnd, LPCRECT) {
    if (!m_hMenu || m_hMenu->items.empty()) return FALSE;
    ShimMenuWnd *m = new ShimMenuWnd;
    m->m_menu = m_hMenu;
    m->m_noActivate = true;
    int w = 40;
    for (auto &it : m_hMenu->items) w = std::max(w, (int)shim_TextSize(shim_GuiFont(), it.text).cx + 40);
    int h = (int)m_hMenu->items.size() * m->RowH() + 6;
    CSize d = ShimApp::DesktopSize();
    if (x + w > d.cx) x = d.cx - w;
    if (y + h > d.cy) y = d.cy - h;
    m->ShimCreate(nullptr, CRect(x, y, x + w, y + h), WS_POPUP | WS_DLGFRAME | WS_VISIBLE, 0, 0, "");
    m->m_owner = wnd;
    CWnd *oldCap = ShimApp::Capture();
    m->m_captureKeys = true; // arrows, Enter, Esc and 1-9
    ShimApp::SetCapture(m);
    shim::RequestPresent();
    while (!m->m_done && ShimApp::RunOnce(true)) {}
    int result = m->m_result;
    if (ShimApp::Capture() == m) ShimApp::SetCapture(oldCap);
    m->DestroyWindow();
    delete m;
    if (result && wnd && wnd->m_hWnd) {
        if (flags & TPM_RETURNCMD) return result;
        wnd->SendMessage(WM_COMMAND, MAKEWPARAM(result, 0), 0);
    }
    return result != 0;
}
