#include <cmath>
// Windows, message dispatch, the virtual desktop and the event loop.
#include "mfc.h"
#include "rcdata.h"
#include "shim_internal.h"

#include <SDL.h>
#include <deque>

// ======================================================================= state
namespace {
SDL_Window *g_window;
SDL_Renderer *g_renderer;
SDL_Texture *g_texture;
SDL_Surface *g_desktop;
int g_deskW = 800, g_deskH = 600;
bool g_presentPending = true;
Uint32 g_lastPresent;

std::vector<CWnd *> g_top;
CWnd *g_focus, *g_capture, *g_hover;
std::deque<MSG> g_posted;
CWinApp *g_app;

// title-bar drag
CWnd *g_dragWnd;
CPoint g_dragOffset;
bool g_closePressed;

// tooltips
CWnd *g_tipFor;        // child the tip belongs to
Uint32 g_tipHoverStart;
CPoint g_tipMouse;
CString g_tipText;
bool g_tipShown;

constexpr int kFrame = 3;
constexpr int kCaption = 19;    // SM_CYCAPTION, including the line under the title
constexpr int kScroll = 16;
const COLORREF kDesktopColor = RGB(0, 64, 64);
} // namespace

bool ShimApp::quit;
int ShimApp::quitCode;

// ======================================================================= message maps
const AFX_MSGMAP *CCmdTarget::GetThisMessageMap() {
    static const AFX_MSGMAP_ENTRY entries[] = {{0, 0, 0, 0, AfxSig_end, nullptr}};
    static const AFX_MSGMAP map = {nullptr, entries};
    return &map;
}
const AFX_MSGMAP *CCmdTarget::GetMessageMap() const { return GetThisMessageMap(); }

const AFX_MSGMAP *CWnd::GetThisMessageMap() {
    static const AFX_MSGMAP_ENTRY entries[] = {{0, 0, 0, 0, AfxSig_end, nullptr}};
    static const AFX_MSGMAP map = {&CCmdTarget::GetThisMessageMap, entries};
    return &map;
}
const AFX_MSGMAP *CWnd::GetMessageMap() const { return GetThisMessageMap(); }

const AFX_MSGMAP *CWinApp::GetThisMessageMap() {
    static const AFX_MSGMAP_ENTRY entries[] = {{0, 0, 0, 0, AfxSig_end, nullptr}};
    static const AFX_MSGMAP map = {&CCmdTarget::GetThisMessageMap, entries};
    return &map;
}
const AFX_MSGMAP *CWinApp::GetMessageMap() const { return GetThisMessageMap(); }

static const AFX_MSGMAP_ENTRY *FindEntry(const AFX_MSGMAP *map, UINT msg, UINT code, UINT id, bool isNotify) {
    for (; map; map = map->pfnGetBaseMap ? map->pfnGetBaseMap() : nullptr) {
        for (const AFX_MSGMAP_ENTRY *e = map->lpEntries; e->nSig != AfxSig_end; e++) {
            if (e->nMessage != msg) continue;
            if (msg == WM_COMMAND || msg == WM_NOTIFY) {
                if (e->nCode != code) continue;
                bool any = isNotify && e->nID == 0 && e->nLastID == 0 && e->nSig == AfxSig_bNMHDRpl;
                if (!any && (id < e->nID || id > e->nLastID)) continue;
            }
            return e;
        }
    }
    return nullptr;
}

union MsgFn {
    AFX_PMSG pfn;
    void (CCmdTarget::*vv)();
    void (CCmdTarget::*vw)(UINT);
    int (CCmdTarget::*is)(LPCREATESTRUCT);
    BOOL (CCmdTarget::*bHELPINFO)(HELPINFO *);
    void (CCmdTarget::*vOWNER)(int, LPDRAWITEMSTRUCT);
    void (CCmdTarget::*vwl)(UINT, LPARAM);
    void (CCmdTarget::*vwp)(UINT, CPoint);
    HCURSOR (CCmdTarget::*hv)();
    void (CCmdTarget::*vNMHDRpl)(NMHDR *, LRESULT *);
    BOOL (CCmdTarget::*bNMHDRpl)(UINT, NMHDR *, LRESULT *);
    LRESULT (CCmdTarget::*lwl)(WPARAM, LPARAM);
    void (CCmdTarget::*vwww)(UINT, UINT, UINT);
};

BOOL CWnd::OnWndMsg(UINT msg, WPARAM wp, LPARAM lp, LRESULT *result) {
    *result = 0;
    if (msg == WM_COMMAND) return OnCommand(wp, lp);
    if (msg == WM_NOTIFY) return OnNotify(wp, lp, result);
    const AFX_MSGMAP_ENTRY *e = FindEntry(GetMessageMap(), msg, 0, 0, false);
    if (!e) return FALSE;
    MsgFn f;
    f.pfn = e->pfn;
    CCmdTarget *t = this;
    switch (e->nSig) {
    case AfxSig_vv: (t->*f.vv)(); break;
    case AfxSig_vw: (t->*f.vw)((UINT)wp); break;
    case AfxSig_is: *result = (t->*f.is)((LPCREATESTRUCT)lp); break;
    case AfxSig_bHELPINFO: *result = (t->*f.bHELPINFO)((HELPINFO *)lp); break;
    case AfxSig_vOWNER: (t->*f.vOWNER)((int)wp, (LPDRAWITEMSTRUCT)lp); *result = TRUE; break;
    case AfxSig_vwl: (t->*f.vwl)((UINT)wp, lp); break;
    case AfxSig_vwp: (t->*f.vwp)((UINT)wp, CPoint((short)LOWORD(lp), (short)HIWORD(lp))); break;
    case AfxSig_hv: *result = (LRESULT)(t->*f.hv)(); break;
    case AfxSig_lwl: *result = (t->*f.lwl)(wp, lp); break;
    case AfxSig_vwww: (t->*f.vwww)((UINT)wp, LOWORD(lp), HIWORD(lp)); break;
    default: return FALSE;
    }
    return TRUE;
}

BOOL CWnd::OnCommand(WPARAM wp, LPARAM lp) {
    UINT id = LOWORD(wp), code = HIWORD(wp);
    if (!lp && code == 1) code = 0; // like MFC: accelerators (code 1) are plain commands

    const AFX_MSGMAP_ENTRY *e = FindEntry(GetMessageMap(), WM_COMMAND, code, id, false);
    if (!e) return FALSE;
    MsgFn f;
    f.pfn = e->pfn;
    CCmdTarget *t = this;
    if (e->nSig == AfxSig_vw) (t->*f.vw)(id);
    else (t->*f.vv)();
    return TRUE;
}

BOOL CWnd::OnNotify(WPARAM, LPARAM lp, LRESULT *result) {
    NMHDR *h = (NMHDR *)lp;
    const AFX_MSGMAP_ENTRY *e = FindEntry(GetMessageMap(), WM_NOTIFY, h->code, (UINT)h->idFrom, true);
    if (!e) return FALSE;
    MsgFn f;
    f.pfn = e->pfn;
    CCmdTarget *t = this;
    if (e->nSig == AfxSig_bNMHDRpl) return (t->*f.bNMHDRpl)((UINT)h->idFrom, h, result);
    (t->*f.vNMHDRpl)(h, result);
    return TRUE;
}

LRESULT CWnd::WindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (!OnWndMsg(msg, wp, lp, &r)) r = DefWindowProc(msg, wp, lp);
    return r;
}

LRESULT CWnd::SendMessage(UINT msg, WPARAM wp, LPARAM lp) {
    if (!m_hWnd) return 0;
    return WindowProc(msg, wp, lp);
}

BOOL CWnd::PostMessage(UINT msg, WPARAM wp, LPARAM lp) {
    MSG m = {};
    m.hwnd = this;
    m.message = msg;
    m.wParam = wp;
    m.lParam = lp;
    g_posted.push_back(m);
    return TRUE;
}

// Default processing of messages nobody handled.
LRESULT CWnd::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: OnPaint(); return 0;
    case WM_CLOSE: OnClose(); return 0;
    case WM_SYSCOMMAND: OnSysCommand((UINT)wp, lp); return 0;
    case WM_DRAWITEM: OnDrawItem((int)wp, (LPDRAWITEMSTRUCT)lp); return TRUE;
    case WM_HELP: return OnHelpInfo((HELPINFO *)lp);
    case WM_MOUSEWHEEL:
        if (m_vs.shown) {
            int delta = (short)HIWORD(wp);
            for (int i = 0; i < 3; i++) SendMessage(WM_VSCROLL, delta > 0 ? SB_LINEUP : SB_LINEDOWN, 0);
            return 0;
        }
        if (m_parent && !m_topLevel) return m_parent->SendMessage(msg, wp, lp);
        return 0;
    case WM_KEYDOWN:
        if (!m_topLevel && m_parent) return m_parent->SendMessage(msg, wp, lp);
        return 0;
    }
    return 0;
}

// ---- default handlers (what CWnd::OnXxx do when a game handler calls the base)
void CWnd::OnPaint() { CPaintDC dc(this); }
int CWnd::OnCreate(LPCREATESTRUCT) { return 0; }
void CWnd::OnDestroy() {}
void CWnd::OnClose() { DestroyWindow(); }
BOOL CWnd::OnHelpInfo(HELPINFO *hi) {
    if (!m_topLevel && m_parent) return (BOOL)m_parent->SendMessage(WM_HELP, 0, (LPARAM)hi);
    return FALSE;
}
void CWnd::OnDrawItem(int, LPDRAWITEMSTRUCT dis) {
    // reflect owner-draw to the control, as MFC does
    if (CButton *b = dynamic_cast<CButton *>(dis->hwndItem)) b->DrawItem(dis);
}
void CWnd::OnSysCommand(UINT id, LPARAM) {
    if ((id & 0xFFF0) == SC_CLOSE) SendMessage(WM_CLOSE);
}
void CWnd::OnLButtonDown(UINT, CPoint) {}
void CWnd::OnLButtonUp(UINT, CPoint) {}
void CWnd::OnLButtonDblClk(UINT, CPoint) {}
void CWnd::OnRButtonDown(UINT, CPoint) {}
void CWnd::OnRButtonUp(UINT, CPoint) {}
void CWnd::OnMouseMove(UINT, CPoint) {}
HCURSOR CWnd::OnQueryDragIcon() { return nullptr; }
void CWnd::OnTimer(UINT_PTR) {}
void CWnd::OnKeyDown(UINT, UINT, UINT) {}

BOOL CWnd::PreTranslateMessage(MSG *) { return FALSE; }
BOOL CWnd::PreCreateWindow(CREATESTRUCT &) { return TRUE; }

// ======================================================================= lifetime
CWnd::CWnd() {}

CWnd::~CWnd() {
    if (m_hWnd) {
        m_inDtor = true;
        DestroyWindow();
    }
    ShimApp::ForgetWindow(this);
}

static DWORD ParseClassBrush(LPCTSTR cls, bool &noErase) {
    // AfxRegisterWndClass encodes the background colour in the class name
    noErase = true;
    if (!cls || IS_INTRESOURCE(cls)) return RGB(255, 255, 255);
    unsigned c;
    if (sscanf(cls, "Afx:bg=%u", &c) == 1) {
        noErase = false;
        return c == COLOR_WINDOW + 1 ? RGB(255, 255, 255) : CLR_FACE;
    }
    return RGB(255, 255, 255);
}

void CWnd::ShimCreate(CWnd *parent, const CRect &r, DWORD style, DWORD ex, int id, LPCTSTR text) {
    m_hWnd = this;
    m_style = style;
    m_exStyle = ex;
    m_id = id;
    m_text = text ? text : "";
    m_rect = r;
    if (m_rect.Width() < 0) m_rect.right = m_rect.left;
    if (m_rect.Height() < 0) m_rect.bottom = m_rect.top;
    if (style & WS_CHILD) {
        m_parent = parent;
        m_topLevel = false;
        if (parent) parent->m_children.push_back(this);
        if (!m_font) m_font = parent && parent->m_font ? parent->m_font : shim_GuiFont();
    } else {
        m_parent = nullptr;
        m_owner = parent;
        m_topLevel = true;
        ShimApp::AddTopLevel(this);
    }
    ShimUpdateNC();
    m_surf = shim_NewSurface(m_rect.Width(), m_rect.Height());
    m_needPaint = true;
}

BOOL CWnd::CreateEx(DWORD ex, LPCTSTR cls, LPCTSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU idOrMenu, LPVOID param) {
    CREATESTRUCT cs = {};
    cs.dwExStyle = ex;
    cs.lpszClass = cls;
    cs.lpszName = name;
    cs.style = style;
    cs.x = x;
    cs.y = y;
    cs.cx = w;
    cs.cy = h;
    cs.hwndParent = parent;
    cs.hMenu = idOrMenu;
    cs.lpCreateParams = param;
    if (!PreCreateWindow(cs)) return FALSE;
    bool noErase;
    m_bgColor = ParseClassBrush(cs.lpszClass, noErase);
    m_noErase = noErase;
    int id = (cs.style & WS_CHILD) ? (int)(uintptr_t)cs.hMenu : 0;
    // top-level windows without WS_POPUP are overlapped: they always get a caption
    DWORD st = cs.style;
    if (!(st & WS_CHILD) && !(st & WS_POPUP)) st |= WS_CAPTION;
    ShimCreate(parent, CRect(cs.x, cs.y, cs.x + cs.cx, cs.y + cs.cy), st, cs.dwExStyle, id, cs.lpszName);
    if (SendMessage(WM_CREATE, 0, (LPARAM)&cs) == -1) {
        DestroyWindow();
        return FALSE;
    }
    if (m_style & WS_VISIBLE) {
        m_style &= ~WS_VISIBLE;
        ShowWindow(SW_SHOW);
    }
    return TRUE;
}

BOOL CWnd::CreateEx(DWORD ex, LPCTSTR cls, LPCTSTR name, DWORD style, const RECT &r, CWnd *parent, UINT id, LPVOID param) {
    return CreateEx(ex, cls, name, style, r.left, r.top, r.right - r.left, r.bottom - r.top, parent, (HMENU)(uintptr_t)id, param);
}

BOOL CWnd::Create(LPCTSTR cls, LPCTSTR name, DWORD style, const RECT &r, CWnd *parent, UINT id, void *) {
    return CreateEx(0, cls, name, style | WS_CHILD, r, parent, id);
}

BOOL CWnd::DestroyWindow() {
    if (!m_hWnd || m_destroying) return FALSE;
    m_destroying = true;
    bool wasVisible = IsWindowVisible();
    SendMessage(WM_DESTROY);
    std::vector<CWnd *> kids = m_children;
    for (CWnd *c : kids) c->DestroyWindow();
    m_children.clear();
    if (m_topLevel) ShimApp::RemoveTopLevel(this);
    else if (m_parent) {
        auto &v = m_parent->m_children;
        v.erase(std::remove(v.begin(), v.end(), this), v.end());
        if (wasVisible) m_parent->Invalidate();
    }
    ShimApp::ForgetWindow(this);
    if (m_surf) SDL_FreeSurface(m_surf);
    m_surf = nullptr;
    m_hWnd = nullptr;
    m_destroying = false;
    shim::RequestPresent();
    if (g_app && g_app->m_pMainWnd == this) {
        g_app->m_pMainWnd = nullptr;
        PostQuitMessage(0);
    }
    if (!m_inDtor) {
        bool autoDel = m_autoDelete;
        PostNcDestroy(); // may delete this
        if (autoDel) delete this;
    }
    return TRUE;
}

// DDX_Control: the template created a generic control; the dialog's member
// object takes its place (MFC would subclass the HWND).
void CWnd::CopyStateFrom(CWnd *src) {
    m_hWnd = this;
    m_parent = src->m_parent;
    m_owner = src->m_owner;
    m_rect = src->m_rect;
    m_nc = src->m_nc;
    m_style = src->m_style;
    m_exStyle = src->m_exStyle;
    m_id = src->m_id;
    m_text = src->m_text;
    m_surf = src->m_surf;
    src->m_surf = nullptr;
    m_font = src->m_font;
    m_bgColor = src->m_bgColor;
    m_noErase = src->m_noErase;
    m_needPaint = true;
    m_topLevel = src->m_topLevel;
    m_children = src->m_children;
    for (CWnd *c : m_children) c->m_parent = this;
    src->m_children.clear();
    if (m_parent) std::replace(m_parent->m_children.begin(), m_parent->m_children.end(), src, this);
    if (g_focus == src) g_focus = this;
    if (g_capture == src) g_capture = this;
    if (g_hover == src) g_hover = this;
}

// ======================================================================= geometry
void CWnd::ShimUpdateNC() {
    CRect nc(0, 0, 0, 0);
    if (m_topLevel) {
        if (m_style & (WS_CAPTION | WS_DLGFRAME | WS_THICKFRAME) || (m_exStyle & WS_EX_DLGMODALFRAME)) nc = CRect(kFrame, kFrame, kFrame, kFrame);
        else if (m_style & WS_BORDER) nc = CRect(1, 1, 1, 1);
        if ((m_style & WS_CAPTION) == WS_CAPTION) nc.top += kCaption;
    } else {
        if (m_exStyle & WS_EX_CLIENTEDGE) nc = CRect(2, 2, 2, 2);
        else if (m_style & WS_BORDER) nc = CRect(1, 1, 1, 1);
        else if (m_exStyle & WS_EX_STATICEDGE) nc = CRect(1, 1, 1, 1);
    }
    if (m_vs.shown) nc.right += kScroll;
    if (m_hs.shown) nc.bottom += kScroll;
    m_nc = nc;
}

CRect CWnd::ShimClientRect() const {
    return CRect(m_nc.left, m_nc.top, std::max((int)m_nc.left, (int)(m_rect.Width() - m_nc.right)),
                 std::max((int)m_nc.top, (int)(m_rect.Height() - m_nc.bottom)));
}

CPoint CWnd::ShimScreenOrigin() const {
    if (m_topLevel || !m_parent) return m_rect.TopLeft();
    CPoint p = m_parent->ShimScreenOrigin();
    p.Offset(m_parent->m_nc.left + m_rect.left, m_parent->m_nc.top + m_rect.top);
    return p;
}

void CWnd::GetClientRect(LPRECT r) const {
    CRect c = ShimClientRect();
    *r = CRect(0, 0, c.Width(), c.Height());
}

void CWnd::GetWindowRect(LPRECT r) const {
    CPoint o = ShimScreenOrigin();
    *r = CRect(o.x, o.y, o.x + m_rect.Width(), o.y + m_rect.Height());
}

void CWnd::ClientToScreen(LPPOINT p) const {
    CPoint o = ShimScreenOrigin();
    p->x += o.x + m_nc.left;
    p->y += o.y + m_nc.top;
}
void CWnd::ClientToScreen(LPRECT r) const {
    ClientToScreen((LPPOINT)r);
    ClientToScreen(((LPPOINT)r) + 1);
}
void CWnd::ScreenToClient(LPPOINT p) const {
    CPoint o = ShimScreenOrigin();
    p->x -= o.x + m_nc.left;
    p->y -= o.y + m_nc.top;
}
void CWnd::ScreenToClient(LPRECT r) const {
    ScreenToClient((LPPOINT)r);
    ScreenToClient(((LPPOINT)r) + 1);
}
void CWnd::MapWindowPoints(CWnd *to, LPPOINT p, UINT n) const {
    for (UINT i = 0; i < n; i++) {
        ClientToScreen(&p[i]);
        if (to) to->ScreenToClient(&p[i]);
    }
}
void CWnd::MapWindowPoints(CWnd *to, LPRECT r) const { MapWindowPoints(to, (LPPOINT)r, 2); }

void CWnd::ShimResize(int w, int h) {
    if (m_surf && m_surf->w == w && m_surf->h == h) return;
    if (m_surf) SDL_FreeSurface(m_surf);
    m_surf = shim_NewSurface(w, h);
    m_needPaint = true;
    if (m_hWnd) SendMessage(WM_SIZE, 0, MAKELPARAM(ShimClientRect().Width(), ShimClientRect().Height()));
}

void CWnd::MoveWindow(int x, int y, int w, int h, BOOL) {
    m_rect = CRect(x, y, x + w, y + h);
    ShimUpdateNC();
    ShimResize(std::max(1, w), std::max(1, h));
    Invalidate();
    if (!m_topLevel && m_parent) m_parent->Invalidate();
    shim::RequestPresent();
}

BOOL CWnd::SetWindowPos(const CWnd *, int x, int y, int w, int h, UINT flags) {
    if (flags & SWP_NOMOVE) { x = m_rect.left; y = m_rect.top; }
    if (flags & SWP_NOSIZE) { w = m_rect.Width(); h = m_rect.Height(); }
    MoveWindow(x, y, w, h);
    if (flags & SWP_SHOWWINDOW) ShowWindow(SW_SHOW);
    if (flags & SWP_HIDEWINDOW) ShowWindow(SW_HIDE);
    return TRUE;
}

void CWnd::CenterWindow(CWnd *alt) {
    CWnd *over = alt ? alt : m_owner;
    if (over && !over->IsWindowVisible()) over = nullptr;
    CRect area = over ? CRect() : CRect(0, 0, g_deskW, g_deskH);
    if (over) over->GetWindowRect(&area);
    int w = m_rect.Width(), h = m_rect.Height();
    int x = area.left + (area.Width() - w) / 2, y = area.top + (area.Height() - h) / 2;
    if (m_topLevel) {
        x = std::max(0, std::min(x, g_deskW - w));
        y = std::max(0, std::min(y, g_deskH - h));
    }
    m_rect = CRect(x, y, x + w, y + h);
    shim::RequestPresent();
}

CWnd *CWnd::GetTopLevelParent() const {
    const CWnd *w = this;
    while (w && !w->m_topLevel && w->m_parent) w = w->m_parent;
    return (CWnd *)w;
}

// ======================================================================= state
BOOL CWnd::ShowWindow(int cmd) {
    bool was = (m_style & WS_VISIBLE) != 0;
    bool show = cmd != SW_HIDE;
    if (show) m_style |= WS_VISIBLE; else m_style &= ~WS_VISIBLE;
    if (show != was) {
        m_needPaint = true;
        if (m_topLevel) {
            if (show && cmd != SW_SHOWNA) ShimApp::BringToTop(this);
            if (!show && g_focus && g_focus->GetTopLevelParent() == this) ShimApp::SetFocus(nullptr);
        } else if (m_parent) {
            m_parent->Invalidate();
        }
        shim::RequestPresent();
    }
    return was;
}

BOOL CWnd::IsWindowVisible() const {
    for (const CWnd *w = this; w; w = w->m_topLevel ? nullptr : w->m_parent)
        if (!(w->m_style & WS_VISIBLE)) return FALSE;
    return m_hWnd != nullptr;
}

BOOL CWnd::EnableWindow(BOOL enable) {
    bool wasDisabled = (m_style & WS_DISABLED) != 0;
    if (enable) m_style &= ~WS_DISABLED; else m_style |= WS_DISABLED;
    if (wasDisabled == (bool)enable) Invalidate();
    if (!enable && g_focus == this) {
        // Windows moves the focus away from a disabled control
        CWnd *top = GetTopLevelParent();
        ShimApp::SetFocus(top != this ? top : nullptr);
    }
    return wasDisabled;
}

void CWnd::SetWindowText(LPCTSTR s) {
    m_text = s ? s : "";
    Invalidate();
    if (m_topLevel) shim::RequestPresent();
}

int CWnd::GetWindowText(LPTSTR s, int n) const {
    if (n <= 0) return 0;
    strncpy(s, m_text, n - 1);
    s[n - 1] = 0;
    return (int)strlen(s);
}

void CWnd::SetFont(CFont *f, BOOL) {
    if (f && f->m_hObject) m_font = (ShimFont *)f->m_hObject;
    Invalidate();
}
CFont *CWnd::GetFont() const {
    static CFont f;
    f.m_hObject = m_font ? m_font : shim_GuiFont();
    return &f;
}

CWnd *CWnd::GetDlgItem(int id) const {
    for (CWnd *c : m_children)
        if (c->m_id == id) return c;
    return nullptr;
}
void CWnd::SetDlgItemText(int id, LPCTSTR s) {
    if (CWnd *c = GetDlgItem(id)) c->SetWindowText(s);
}
int CWnd::GetDlgItemText(int id, CString &s) const {
    CWnd *c = GetDlgItem(id);
    s = c ? c->m_text : CString();
    return s.GetLength();
}
void CWnd::SetDlgItemInt(int id, UINT v, BOOL sign) {
    CString s;
    s.Format(sign ? "%d" : "%u", v);
    SetDlgItemText(id, s);
}
UINT CWnd::GetDlgItemInt(int id, BOOL *ok, BOOL) const {
    CString s;
    GetDlgItemText(id, s);
    if (ok) *ok = !s.IsEmpty();
    return (UINT)atoi(s);
}
void CWnd::CheckDlgButton(int id, UINT check) {
    if (CButton *b = dynamic_cast<CButton *>(GetDlgItem(id))) b->SetCheck(check);
}
UINT CWnd::IsDlgButtonChecked(int id) const {
    CButton *b = dynamic_cast<CButton *>(GetDlgItem(id));
    return b ? b->GetCheck() : 0;
}
void CWnd::CheckRadioButton(int first, int last, int check) {
    for (int id = first; id <= last; id++) CheckDlgButton(id, id == check);
}
int CWnd::GetCheckedRadioButton(int first, int last) {
    for (int id = first; id <= last; id++)
        if (IsDlgButtonChecked(id)) return id;
    return 0;
}

CWnd *CWnd::SetFocus() {
    CWnd *old = g_focus;
    ShimApp::SetFocus(this);
    return old;
}
CWnd *CWnd::GetFocus() { return g_focus; }
CWnd *CWnd::GetActiveWindow() { return ShimApp::Active(); }
CWnd *CWnd::GetDesktopWindow() { return nullptr; }
BOOL CWnd::SetForegroundWindow() { BringWindowToTop(); return TRUE; }
void CWnd::BringWindowToTop() { if (m_topLevel) ShimApp::BringToTop(this); }
CWnd *CWnd::SetActiveWindow() { CWnd *o = ShimApp::Active(); BringWindowToTop(); return o; }
CWnd *CWnd::SetCapture() { CWnd *o = g_capture; g_capture = this; return o; }
void CWnd::WinHelp(DWORD data, UINT) { shim_OpenHelp(data); }

// ======================================================================= painting
void CWnd::Invalidate(BOOL) {
    if (!m_hWnd) return;
    m_needPaint = true;
    shim::RequestPresent();
}
void CWnd::InvalidateRect(LPCRECT, BOOL erase) { Invalidate(erase); }

void CWnd::ShimPaintNow() {
    if (!m_hWnd || !m_surf) return;
    ShimDrawNC();
    bool need = m_needPaint;
    m_needPaint = true; // CPaintDC erases and validates
    SendMessage(WM_PAINT);
    if (m_hWnd) m_needPaint = false;
    (void)need;
    shim::RequestPresent();
}

void CWnd::ShimPaintTree() {
    if (!m_hWnd || !(m_style & WS_VISIBLE)) return;
    if (m_needPaint) ShimPaintNow();
    std::vector<CWnd *> kids = m_children;
    for (CWnd *c : kids) c->ShimPaintTree();
}

void CWnd::UpdateWindow() { ShimPaintTree(); }

BOOL CWnd::RedrawWindow(LPCRECT, CRgn *, UINT flags) {
    if (!m_hWnd) return FALSE;
    if (flags & RDW_INVALIDATE) {
        m_needPaint = true;
        if (flags & RDW_ALLCHILDREN) {
            std::vector<CWnd *> st(m_children.begin(), m_children.end());
            while (!st.empty()) {
                CWnd *c = st.back();
                st.pop_back();
                c->m_needPaint = true;
                st.insert(st.end(), c->m_children.begin(), c->m_children.end());
            }
        }
    }
    if (flags & RDW_UPDATENOW) {
        if (m_needPaint && IsWindowVisible()) ShimPaintNow();
        if (flags & RDW_ALLCHILDREN)
            for (CWnd *c : std::vector<CWnd *>(m_children)) c->ShimPaintTree();
    }
    shim::RequestPresent();
    return TRUE;
}

CDC *CWnd::GetDC() {
    if (!m_clientDC) m_clientDC = new CClientDC(this);
    else m_clientDC->InitForWindow(this, true);
    return m_clientDC;
}
CDC *CWnd::GetWindowDC() {
    CDC *dc = new CDC;
    dc->InitForWindow(this, false);
    return dc;
}
int CWnd::ReleaseDC(CDC *dc) {
    if (dc && dc != m_clientDC) delete dc;
    shim::RequestPresent();
    return 1;
}

// ---- non-client drawing: frame, caption, borders, scroll bars
static void DrawArrow(SDL_Surface *s, const CRect &r, int dir, bool enabled) {
    // dir: 0 up, 1 down, 2 left, 3 right
    Uint32 col = shim_ToPixel(enabled ? RGB(0, 0, 0) : CLR_SHADOW);
    int cx = r.left + r.Width() / 2, cy = r.top + r.Height() / 2;
    for (int i = 0; i < 4; i++) {
        SDL_Rect rc;
        if (dir < 2) rc = {cx - i, dir == 0 ? cy - 2 + i : cy + 1 - i, 2 * i + 1, 1};
        else rc = {dir == 2 ? cx - 2 + i : cx + 1 - i, cy - i, 1, 2 * i + 1};
        SDL_FillRect(s, &rc, col);
    }
}

static void DrawScrollBar(SDL_Surface *s, const CRect &r, bool vert, const CWnd::ScrollInfo &si, bool enabled) {
    SDL_Rect all = {r.left, r.top, r.Width(), r.Height()};
    // dithered track
    SDL_FillRect(s, &all, shim_ToPixel(RGB(224, 224, 224)));
    int len = vert ? r.Height() : r.Width();
    CRect a = vert ? CRect(r.left, r.top, r.right, r.top + kScroll) : CRect(r.left, r.top, r.left + kScroll, r.bottom);
    CRect b = vert ? CRect(r.left, r.bottom - kScroll, r.right, r.bottom) : CRect(r.right - kScroll, r.top, r.right, r.bottom);
    shim_Draw3dFrame(s, a, false);
    shim_Draw3dFrame(s, b, false);
    bool can = enabled && si.max > si.page && si.page > 0;
    DrawArrow(s, a, vert ? 0 : 2, can);
    DrawArrow(s, b, vert ? 1 : 3, can);
    int track = len - 2 * kScroll;
    if (can && track > 8) {
        int range = si.max - si.page;
        int th = std::max(8, track * si.page / std::max(1, si.max));
        int tp = range > 0 ? (track - th) * si.pos / range : 0;
        CRect t = vert ? CRect(r.left, r.top + kScroll + tp, r.right, r.top + kScroll + tp + th)
                       : CRect(r.left + kScroll + tp, r.top, r.left + kScroll + tp + th, r.bottom);
        shim_Draw3dFrame(s, t, false);
    }
}

void CWnd::ShimDrawNC() {
    if (!m_surf) return;
    SDL_Surface *s = m_surf;
    int w = m_rect.Width(), h = m_rect.Height();
    if (m_topLevel) {
        if (m_nc.left >= kFrame) {
            shim_Draw3dFrame(s, CRect(0, 0, w, h), false);
        } else if (m_nc.left == 1) {
            SDL_Rect r = {0, 0, w, h};
            SDL_FillRect(s, &r, 0xFF000000u);
        }
        if ((m_style & WS_CAPTION) == WS_CAPTION) {
            bool active = (ShimApp::Active() == this);
            COLORREF c1 = active ? RGB(0, 0, 128) : RGB(128, 128, 128);
            COLORREF c2 = active ? RGB(16, 132, 208) : RGB(192, 192, 192);
            int cw = w - 2 * kFrame;
            for (int x = 0; x < cw; x++) {
                int r = GetRValue(c1) + (GetRValue(c2) - GetRValue(c1)) * x / std::max(1, cw - 1);
                int g = GetGValue(c1) + (GetGValue(c2) - GetGValue(c1)) * x / std::max(1, cw - 1);
                int b = GetBValue(c1) + (GetBValue(c2) - GetBValue(c1)) * x / std::max(1, cw - 1);
                SDL_Rect rc = {kFrame + x, kFrame, 1, kCaption - 1};
                SDL_FillRect(s, &rc, shim_ToPixel(RGB(r, g, b)));
            }
            SDL_Rect clip = {kFrame + 2, kFrame, cw - 22, kCaption - 1};
            int th = shim_FontHeight(shim_BoldGuiFont());
            shim_DrawText(s, clip, shim_BoldGuiFont(), kFrame + 4, kFrame + (kCaption - 1 - th) / 2, m_text, m_text.GetLength(),
                          active ? RGB(255, 255, 255) : RGB(212, 208, 200));
            if (m_style & WS_SYSMENU) {
                CRect cb(w - kFrame - 18, kFrame + 2, w - kFrame - 2, kFrame + 16);
                shim_Draw3dFrame(s, cb, g_closePressed && g_dragWnd == nullptr && ShimApp::Capture() == this);
                // the "x"
                Uint32 k = 0xFF000000u;
                for (int i = 0; i < 7; i++) {
                    SDL_Rect a = {cb.left + 4 + i, cb.top + 3 + i, 2, 1}, b = {cb.left + 10 - i, cb.top + 3 + i, 2, 1};
                    SDL_FillRect(s, &a, k);
                    SDL_FillRect(s, &b, k);
                }
            }
        }
    } else {
        if (m_exStyle & WS_EX_CLIENTEDGE) shim_DrawSunken(s, CRect(0, 0, w, h), true);
        else if (m_style & WS_BORDER) {
            CBrush black(RGB(0, 0, 0));
            CDC dc;
            dc.InitForWindow(this, false);
            CRect r(0, 0, w, h);
            dc.FrameRect(&r, &black);
        } else if (m_exStyle & WS_EX_STATICEDGE) {
            shim_DrawSunken(s, CRect(0, 0, w, h), false);
        }
    }
    CRect c = ShimClientRect();
    if (m_vs.shown) DrawScrollBar(s, CRect(c.right, c.top, c.right + kScroll, c.bottom), true, m_vs, IsWindowEnabled());
    if (m_hs.shown) DrawScrollBar(s, CRect(c.left, c.bottom, c.right, c.bottom + kScroll), false, m_hs, IsWindowEnabled());
    if (m_vs.shown && m_hs.shown) {
        SDL_Rect r = {c.right, c.bottom, kScroll, kScroll};
        SDL_FillRect(s, &r, shim_ToPixel(CLR_FACE));
    }
}

void CWnd::ShimSetScroll(int bar, int max, int page, int pos) {
    ScrollInfo &si = bar == SB_VERT ? m_vs : m_hs;
    bool show = max > page && page > 0;
    int range = std::max(0, max - page);
    pos = std::max(0, std::min(pos, range));
    bool layout = si.shown != show;
    si.max = max;
    si.page = page;
    si.pos = show ? pos : 0;
    si.shown = show;
    if (layout) ShimUpdateNC();
    m_needPaint = true;
}

// Scroll bar mouse handling in window coordinates; returns true when consumed.
bool CWnd::ShimScrollHit(UINT msg, CPoint p) {
    static CWnd *dragging;
    static int dragBar, dragStartPos, dragStartMouse;
    CRect c = ShimClientRect();
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP) {
        if (dragging != this) return false;
        ScrollInfo &si = dragBar == SB_VERT ? m_vs : m_hs;
        int len = (dragBar == SB_VERT ? c.Height() : c.Width()) - 2 * kScroll;
        int th = std::max(8, len * si.page / std::max(1, si.max));
        int mouse = dragBar == SB_VERT ? p.y : p.x;
        int range = si.max - si.page;
        int newPos = dragStartPos + (len - th > 0 ? (mouse - dragStartMouse) * range / (len - th) : 0);
        SendMessage(dragBar == SB_VERT ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(SB_THUMBTRACK, std::max(0, std::min(newPos, range))), 0);
        if (msg == WM_LBUTTONUP) {
            dragging = nullptr;
            if (g_capture == this) g_capture = nullptr;
        }
        return true;
    }
    if (msg != WM_LBUTTONDOWN && msg != WM_LBUTTONDBLCLK) return false;
    for (int bar = 0; bar < 2; bar++) {
        ScrollInfo &si = bar == SB_VERT ? m_vs : m_hs;
        if (!si.shown) continue;
        CRect r = bar == SB_VERT ? CRect(c.right, c.top, c.right + kScroll, c.bottom) : CRect(c.left, c.bottom, c.right, c.bottom + kScroll);
        if (!r.PtInRect(p)) continue;
        UINT sm = bar == SB_VERT ? WM_VSCROLL : WM_HSCROLL;
        int mouse = bar == SB_VERT ? p.y - r.top : p.x - r.left;
        int len = bar == SB_VERT ? r.Height() : r.Width();
        int track = len - 2 * kScroll;
        int th = std::max(8, track * si.page / std::max(1, si.max));
        int range = std::max(1, si.max - si.page);
        int tp = kScroll + (track - th) * si.pos / range;
        if (mouse < kScroll) SendMessage(sm, SB_LINEUP, 0);
        else if (mouse >= len - kScroll) SendMessage(sm, SB_LINEDOWN, 0);
        else if (mouse < tp) SendMessage(sm, SB_PAGEUP, 0);
        else if (mouse >= tp + th) SendMessage(sm, SB_PAGEDOWN, 0);
        else {
            dragging = this;
            dragBar = bar;
            dragStartPos = si.pos;
            dragStartMouse = bar == SB_VERT ? p.y : p.x;
            g_capture = this;
        }
        return true;
    }
    return false;
}

// ---- compositing
void CWnd::ShimComposite(SDL_Surface *dst, int x, int y) {
    if (!m_surf || !(m_style & WS_VISIBLE)) return;
    SDL_Rect old;
    SDL_GetClipRect(dst, &old);
    SDL_Rect d = {x, y, m_surf->w, m_surf->h};
    SDL_BlitSurface(m_surf, nullptr, dst, &d);
    if (!m_children.empty()) {
        CRect c = ShimClientRect();
        SDL_Rect cr = {x + c.left, y + c.top, c.Width(), c.Height()}, clip;
        if (SDL_IntersectRect(&cr, &old, &clip)) {
            // group boxes are drawn under their siblings (they are transparent on Windows)
            for (int pass = 0; pass < 2; pass++)
                for (CWnd *ch : m_children) {
                    CButton *b = dynamic_cast<CButton *>(ch);
                    bool group = b && (b->m_style & BS_TYPEMASK) == BS_GROUPBOX;
                    if (group != (pass == 0)) continue;
                    SDL_SetClipRect(dst, &clip);
                    ch->ShimComposite(dst, x + c.left + ch->m_rect.left, y + c.top + ch->m_rect.top);
                }
        }
    }
    SDL_SetClipRect(dst, &old);
}

CWnd *CWnd::ShimChildAt(CPoint p) {
    for (auto it = m_children.rbegin(); it != m_children.rend(); ++it) {
        CWnd *c = *it;
        if (!(c->m_style & WS_VISIBLE)) continue;
        if (c->m_rect.PtInRect(p)) {
            // group boxes are transparent to the mouse
            if (dynamic_cast<CButton *>(c) && (c->m_style & BS_TYPEMASK) == BS_GROUPBOX) continue;
            CRect cc = c->ShimClientRect();
            CPoint q(p.x - c->m_rect.left - cc.left, p.y - c->m_rect.top - cc.top);
            if (cc.PtInRect(CPoint(p.x - c->m_rect.left, p.y - c->m_rect.top)))
                if (CWnd *deeper = c->ShimChildAt(q)) return deeper;
            return c;
        }
    }
    return nullptr;
}

// ======================================================================= window manager
std::vector<CWnd *> &ShimApp::TopLevels() { return g_top; }
void ShimApp::AddTopLevel(CWnd *w) { g_top.push_back(w); }
void ShimApp::RemoveTopLevel(CWnd *w) {
    g_top.erase(std::remove(g_top.begin(), g_top.end(), w), g_top.end());
    for (CWnd *t : g_top) t->m_needPaint = true; // caption colours change
}
void ShimApp::BringToTop(CWnd *w) {
    auto it = std::find(g_top.begin(), g_top.end(), w);
    if (it == g_top.end()) return;
    g_top.erase(it);
    // owned popups stay above their owner: insert below the first window owned by w
    g_top.push_back(w);
    for (CWnd *t : g_top) t->m_needPaint = true;
    shim::RequestPresent();
}
CWnd *ShimApp::Active() {
    for (auto it = g_top.rbegin(); it != g_top.rend(); ++it)
        if (((*it)->m_style & WS_VISIBLE) && !((*it)->m_style & WS_DISABLED) && !(*it)->m_noActivate) return *it;
    return nullptr;
}
CWnd *ShimApp::Focus() { return g_focus; }
void ShimApp::SetFocus(CWnd *w) {
    if (w == g_focus) return;
    CWnd *old = g_focus;
    g_focus = w;
    if (old && old->m_hWnd) {
        old->SendMessage(WM_KILLFOCUS, (WPARAM)w);
        old->Invalidate();
    }
    if (w && w->m_hWnd) {
        if (CWnd *top = w->GetTopLevelParent()) top->m_lastFocus = w;
        w->SendMessage(WM_SETFOCUS, (WPARAM)old);
        w->Invalidate();
    }
}
void ShimApp::SetCapture(CWnd *w) { g_capture = w; }
CWnd *ShimApp::Capture() { return g_capture; }
void ShimApp::ForgetWindow(CWnd *w) {
    if (g_focus == w) g_focus = nullptr;
    if (g_capture == w) g_capture = nullptr;
    if (g_hover == w) g_hover = nullptr;
    if (g_tipFor == w) { g_tipFor = nullptr; g_tipShown = false; }
    if (g_dragWnd == w) g_dragWnd = nullptr;
    for (CWnd *t : g_top)
        if (t->m_lastFocus == w) t->m_lastFocus = nullptr;
    g_posted.erase(std::remove_if(g_posted.begin(), g_posted.end(), [w](const MSG &m) { return m.hwnd == w; }), g_posted.end());
}
CSize ShimApp::DesktopSize() { return CSize(g_deskW, g_deskH); }

void ShimApp::Paint() {
    std::vector<CWnd *> tops = g_top;
    for (CWnd *t : tops)
        if (std::find(g_top.begin(), g_top.end(), t) != g_top.end()) t->ShimPaintTree();
}

// ======================================================================= presenting
void shim::RequestPresent() { g_presentPending = true; }

static void DrawTooltip() {
    if (!g_tipShown || g_tipText.IsEmpty()) return;
    ShimFont *f = shim_GuiFont();
    CSize sz = shim_TextSize(f, g_tipText, g_tipText.GetLength());
    int x = g_tipMouse.x, y = g_tipMouse.y + 20;
    int w = sz.cx + 6, h = sz.cy + 2;
    if (x + w > g_deskW) x = g_deskW - w;
    if (y + h > g_deskH) y = g_tipMouse.y - h - 4;
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(g_desktop, &r, 0xFF000000u);
    SDL_Rect in = {x + 1, y + 1, w - 2, h - 2};
    SDL_FillRect(g_desktop, &in, shim_ToPixel(RGB(255, 255, 225)));
    shim_DrawText(g_desktop, r, f, x + 3, y + 1, g_tipText, g_tipText.GetLength(), RGB(0, 0, 0));
}

// The game draws an 800x600 desktop. Scaled by a whole number it is copied with
// nearest-neighbour and stays pixel-sharp. Scaled by a fraction (a maximised
// window, say 1.17x), nearest-neighbour doubles some pixel columns and not
// others, which smears the text; so it is first enlarged by the next whole
// number with nearest-neighbour, then shrunk to fit with smoothing. Every pixel
// then comes out the same width, with at most a one-pixel soft edge.
static SDL_Texture *g_bigTexture;
static int g_bigFactor;

static SDL_Texture *PresentTexture() {
    int ow = 0, oh = 0;
    if (getenv("DECKER_NEAREST") || SDL_GetRendererOutputSize(g_renderer, &ow, &oh) != 0) return g_texture;
    double scale = std::min((double)ow / g_deskW, (double)oh / g_deskH);
    int k = (int)std::ceil(scale - 1e-6);
    if (scale <= 1.0 || std::fabs(scale - k) < 1e-6) return g_texture; // whole number: already sharp
    if (k != g_bigFactor) {
        if (g_bigTexture) SDL_DestroyTexture(g_bigTexture);
        g_bigTexture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, g_deskW * k, g_deskH * k);
        g_bigFactor = g_bigTexture ? k : 0;
        if (!g_bigTexture) return g_texture;
        SDL_SetTextureScaleMode(g_bigTexture, SDL_ScaleModeLinear);
    }
    SDL_SetTextureScaleMode(g_texture, SDL_ScaleModeNearest);
    if (SDL_SetRenderTarget(g_renderer, g_bigTexture) != 0) return g_texture;
    SDL_RenderCopy(g_renderer, g_texture, nullptr, nullptr);
    SDL_SetRenderTarget(g_renderer, nullptr);
    return g_bigTexture;
}

void shim::Present() {
    if (!g_desktop) return;
    ShimApp::Paint();
    SDL_SetClipRect(g_desktop, nullptr);
    SDL_FillRect(g_desktop, nullptr, shim_ToPixel(kDesktopColor));
    for (CWnd *t : g_top) {
        SDL_SetClipRect(g_desktop, nullptr);
        t->ShimComposite(g_desktop, t->m_rect.left, t->m_rect.top);
    }
    SDL_SetClipRect(g_desktop, nullptr);
    DrawTooltip();
    SDL_UpdateTexture(g_texture, nullptr, g_desktop->pixels, g_desktop->pitch);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, PresentTexture(), nullptr, nullptr);
    SDL_RenderPresent(g_renderer);
    g_presentPending = false;
    g_lastPresent = SDL_GetTicks();
}

// ======================================================================= input
static int ToVk(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return 'A' + (k - SDLK_a);
    if (k >= SDLK_0 && k <= SDLK_9) return '0' + (k - SDLK_0);
    if (k >= SDLK_F1 && k <= SDLK_F12) return VK_F1 + (k - SDLK_F1);
    switch (k) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return VK_RETURN;
    case SDLK_ESCAPE: return VK_ESCAPE;
    case SDLK_TAB: return VK_TAB;
    case SDLK_BACKSPACE: return VK_BACK;
    case SDLK_SPACE: return VK_SPACE;
    case SDLK_UP: case SDLK_KP_8: return VK_UP;
    case SDLK_DOWN: case SDLK_KP_2: return VK_DOWN;
    case SDLK_LEFT: case SDLK_KP_4: return VK_LEFT;
    case SDLK_RIGHT: case SDLK_KP_6: return VK_RIGHT;
    case SDLK_HOME: return VK_HOME;
    case SDLK_END: return VK_END;
    case SDLK_PAGEUP: return VK_PRIOR;
    case SDLK_PAGEDOWN: return VK_NEXT;
    case SDLK_DELETE: return VK_DELETE;
    case SDLK_INSERT: return VK_INSERT;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return VK_SHIFT;
    case SDLK_LCTRL: case SDLK_RCTRL: return VK_CONTROL;
    case SDLK_LALT: case SDLK_RALT: return VK_MENU;
    }
    return 0;
}

SHORT GetKeyState(int vk) {
    const Uint8 *ks = SDL_GetKeyboardState(nullptr);
    SDL_Keymod mod = SDL_GetModState();
    bool down = false;
    switch (vk) {
    case VK_SHIFT: down = mod & KMOD_SHIFT; break;
    case VK_CONTROL: down = mod & KMOD_CTRL; break;
    case VK_MENU: down = mod & KMOD_ALT; break;
    case VK_LBUTTON: down = SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK; break;
    case VK_RBUTTON: down = SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_RMASK; break;
    default:
        if (vk >= 'A' && vk <= 'Z') down = ks[SDL_GetScancodeFromKey(SDLK_a + (vk - 'A'))];
        else if (vk >= '0' && vk <= '9') down = ks[SDL_GetScancodeFromKey(SDLK_0 + (vk - '0'))];
        break;
    }
    return down ? (SHORT)0x8000 : 0;
}
SHORT GetAsyncKeyState(int vk) { return GetKeyState(vk); }

static UINT MouseFlags() {
    UINT f = 0;
    Uint32 b = SDL_GetMouseState(nullptr, nullptr);
    if (b & SDL_BUTTON_LMASK) f |= MK_LBUTTON;
    if (b & SDL_BUTTON_RMASK) f |= MK_RBUTTON;
    if (SDL_GetModState() & KMOD_SHIFT) f |= MK_SHIFT;
    if (SDL_GetModState() & KMOD_CTRL) f |= MK_CONTROL;
    return f;
}

static CWnd *TopLevelAt(CPoint p) {
    for (auto it = g_top.rbegin(); it != g_top.rend(); ++it)
        if (((*it)->m_style & WS_VISIBLE) && (*it)->m_rect.PtInRect(p)) return *it;
    return nullptr;
}

// Window under a desktop point and the point in that window's coordinates.
static CWnd *WindowAt(CPoint p, CPoint &winPt) {
    CWnd *top = TopLevelAt(p);
    if (!top) return nullptr;
    CWnd *w = top;
    CRect c = top->ShimClientRect();
    CPoint local(p.x - top->m_rect.left, p.y - top->m_rect.top);
    if (c.PtInRect(local)) {
        if (CWnd *child = top->ShimChildAt(CPoint(local.x - c.left, local.y - c.top))) w = child;
    }
    CPoint o = w->ShimScreenOrigin();
    winPt = CPoint(p.x - o.x, p.y - o.y);
    return w;
}

static bool IsBlocked(CWnd *w) {
    CWnd *top = w ? w->GetTopLevelParent() : nullptr;
    return !top || (top->m_style & WS_DISABLED);
}

static void HideTip() {
    if (g_tipShown) shim::RequestPresent();
    g_tipShown = false;
    g_tipFor = nullptr;
}

static void SendMouse(CWnd *w, UINT msg, CPoint winPt) {
    CRect c = w->ShimClientRect();
    if (!c.PtInRect(winPt) && g_capture != w) {
        // non-client: scroll bars, captions
        if (w->ShimScrollHit(msg, winPt)) return;
        w->ShimNcMouse(msg, winPt);
        return;
    }
    if (g_capture == w && w->ShimScrollHit(msg, winPt)) return;
    CPoint cp(winPt.x - c.left, winPt.y - c.top);
    w->SendMessage(msg, MouseFlags(), MAKELPARAM(cp.x, cp.y));
}

static void ActivateFor(CWnd *w) {
    CWnd *top = w->GetTopLevelParent();
    if (top && top != ShimApp::Active() && !(top->m_style & WS_DISABLED)) {
        ShimApp::BringToTop(top);
        if (top->m_lastFocus && top->m_lastFocus->m_hWnd) ShimApp::SetFocus(top->m_lastFocus);
        else ShimApp::SetFocus(top);
    }
}

static void HandleMouseButton(const SDL_MouseButtonEvent &e, bool down) {
    CPoint p(e.x, e.y);
    HideTip();
    if (!down && g_dragWnd) {
        g_dragWnd = nullptr;
        return;
    }
    if (!down && g_closePressed) {
        CWnd *w = g_capture;
        g_closePressed = false;
        g_capture = nullptr;
        if (w && w->m_hWnd) {
            w->m_needPaint = true;
            CRect cb(w->m_rect.right - kFrame - 18, w->m_rect.top + kFrame + 2, w->m_rect.right - kFrame - 2, w->m_rect.top + kFrame + 16);
            if (cb.PtInRect(p)) w->SendMessage(WM_SYSCOMMAND, SC_CLOSE, 0);
        }
        return;
    }
    UINT msg;
    if (e.button == SDL_BUTTON_LEFT) msg = down ? (e.clicks >= 2 ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN) : WM_LBUTTONUP;
    else if (e.button == SDL_BUTTON_RIGHT) msg = down ? (e.clicks >= 2 ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN) : WM_RBUTTONUP;
    else return;
    if (g_capture) {
        CPoint o = g_capture->ShimScreenOrigin();
        SendMouse(g_capture, msg, CPoint(p.x - o.x, p.y - o.y));
        return;
    }
    CPoint wp;
    CWnd *w = WindowAt(p, wp);
    if (!w) return;
    if (IsBlocked(w)) {
        if (down) {
            // clicking a window behind a modal dialog brings the dialog forward
            if (CWnd *a = ShimApp::Active()) ShimApp::BringToTop(a);
        }
        return;
    }
    if (down) ActivateFor(w);
    // title bar
    if (w->m_topLevel && down && e.button == SDL_BUTTON_LEFT && (w->m_style & WS_CAPTION) == WS_CAPTION) {
        CPoint local = wp;
        if (local.y >= kFrame && local.y < kFrame + kCaption - 1 && local.x >= kFrame && local.x < w->m_rect.Width() - kFrame) {
            CRect cb(w->m_rect.Width() - kFrame - 18, kFrame + 2, w->m_rect.Width() - kFrame - 2, kFrame + 16);
            if ((w->m_style & WS_SYSMENU) && cb.PtInRect(local)) {
                g_closePressed = true;
                g_capture = w;
                w->m_needPaint = true;
                shim::RequestPresent();
            } else {
                g_dragWnd = w;
                g_dragOffset = CPoint(p.x - w->m_rect.left, p.y - w->m_rect.top);
            }
            return;
        }
    }
    if (!w->IsWindowEnabled()) return;
    SendMouse(w, msg, wp);
}

static void HandleMouseMove(const SDL_MouseMotionEvent &e) {
    CPoint p(e.x, e.y);
    if (g_dragWnd) {
        int w = g_dragWnd->m_rect.Width(), h = g_dragWnd->m_rect.Height();
        int x = std::max(-w + 40, std::min((int)(p.x - g_dragOffset.x), g_deskW - 40));
        int y = std::max(0, std::min((int)(p.y - g_dragOffset.y), g_deskH - 20));
        g_dragWnd->m_rect = CRect(x, y, x + w, y + h);
        shim::RequestPresent();
        return;
    }
    if (g_capture) {
        CPoint o = g_capture->ShimScreenOrigin();
        SendMouse(g_capture, WM_MOUSEMOVE, CPoint(p.x - o.x, p.y - o.y));
        return;
    }
    CPoint wp;
    CWnd *w = WindowAt(p, wp);
    if (w != g_hover) {
        CWnd *old = g_hover;
        g_hover = w;
        if (old && old->m_hWnd) old->SendMessage(WM_MOUSELEAVE, 0, 0);
    }
    if (g_tipShown && (w != g_tipFor || abs(p.x - g_tipMouse.x) > 2 || abs(p.y - g_tipMouse.y) > 2)) HideTip();
    if (!g_tipShown) {
        g_tipFor = w;
        g_tipMouse = p;
        g_tipHoverStart = SDL_GetTicks();
    }
    if (w && !IsBlocked(w) && w->IsWindowEnabled()) SendMouse(w, WM_MOUSEMOVE, wp);
}

static void CheckTooltip() {
    if (g_tipShown || !g_tipFor || !g_tipFor->m_hWnd || SDL_GetTicks() - g_tipHoverStart < 600) return;
    if (SDL_GetMouseState(nullptr, nullptr)) return;
    CWnd *child = g_tipFor;
    CWnd *owner = child->m_topLevel ? nullptr : child->m_parent;
    // the window that enabled tooltips is the child's parent (or an ancestor)
    while (owner && !owner->m_tooltips) owner = owner->m_topLevel ? nullptr : owner->m_parent;
    if (!owner || IsBlocked(owner)) { g_tipFor = nullptr; return; }
    TOOLTIPTEXT tt = {};
    tt.hdr.hwndFrom = owner;
    tt.hdr.idFrom = (UINT_PTR)child;
    tt.hdr.code = TTN_NEEDTEXT;
    tt.uFlags = TTF_IDISHWND;
    LRESULT r = 0;
    if (owner->OnNotify(0, (LPARAM)&tt, &r)) {
        if (tt.lpszText && IS_INTRESOURCE(tt.lpszText)) g_tipText.LoadString((UINT)(uintptr_t)tt.lpszText);
        else if (tt.lpszText) g_tipText = tt.lpszText;
        else g_tipText = tt.szText;
        g_tipShown = !g_tipText.IsEmpty();
        shim::RequestPresent();
    }
    if (!g_tipShown) g_tipFor = nullptr;
}

// Keyboard message: let PreTranslateMessage see it (focus up to the top-level), then dispatch.
static void DispatchKey(UINT msg, WPARAM vk) {
    HideTip();
    CWnd *cap = ShimApp::Capture();
    if (cap && cap->m_hWnd && cap->m_captureKeys) {
        cap->SendMessage(msg, vk, 0);
        return;
    }
    CWnd *active = ShimApp::Active();
    if (!active) return;
    CWnd *target = (g_focus && g_focus->m_hWnd && g_focus->GetTopLevelParent() == active) ? g_focus : active;
    MSG m = {};
    m.hwnd = target;
    m.message = msg;
    m.wParam = vk;
    if (msg == WM_KEYDOWN && g_app && g_app->PreTranslateMessage(&m)) return;
    for (CWnd *w = target; w; w = w->m_topLevel ? nullptr : w->m_parent) {
        if (!w->m_hWnd) return;
        if (w->PreTranslateMessage(&m)) return;
    }
    if (!target->m_hWnd) return;
    if (msg == WM_KEYDOWN && vk == VK_F1) {
        HELPINFO hi = {};
        hi.cbSize = sizeof hi;
        hi.iContextType = HELPINFO_WINDOW;
        hi.iCtrlId = target->m_id;
        hi.hItemHandle = target;
        target->SendMessage(WM_HELP, 0, (LPARAM)&hi);
        return;
    }
    target->SendMessage(msg, vk, 0);
}

static void HandleEvent(const SDL_Event &e) {
    switch (e.type) {
    case SDL_QUIT:
        ShimApp::quit = true;
        ShimApp::quitCode = 0;
        break;
    case SDL_WINDOWEVENT:
        shim::RequestPresent();
        break;
    case SDL_MOUSEBUTTONDOWN: HandleMouseButton(e.button, true); break;
    case SDL_MOUSEBUTTONUP: HandleMouseButton(e.button, false); break;
    case SDL_MOUSEMOTION: HandleMouseMove(e.motion); break;
    case SDL_MOUSEWHEEL: {
        int mx, my;
        SDL_GetMouseState(&mx, &my);
        float lx, ly;
        SDL_RenderWindowToLogical(g_renderer, mx, my, &lx, &ly);
        CPoint wp;
        CWnd *w = WindowAt(CPoint((int)lx, (int)ly), wp);
        if (w && !IsBlocked(w)) w->SendMessage(WM_MOUSEWHEEL, MAKEWPARAM(0, e.wheel.y * 120), 0);
        break;
    }
    case SDL_KEYDOWN: {
        int vk = ToVk(e.key.keysym.sym);
        if (vk) DispatchKey(WM_KEYDOWN, vk);
        break;
    }
    case SDL_KEYUP: {
        int vk = ToVk(e.key.keysym.sym);
        if (vk) DispatchKey(WM_KEYUP, vk);
        break;
    }
    case SDL_TEXTINPUT: {
        if (SDL_GetModState() & (KMOD_CTRL | KMOD_ALT)) break;
        CString s = shim::FromUtf8(e.text.text);
        for (int i = 0; i < s.GetLength(); i++) {
            CWnd *f = g_focus;
            if (f && f->m_hWnd && !IsBlocked(f)) f->SendMessage(WM_CHAR, (unsigned char)s[i], 0);
        }
        break;
    }
    }
}

// Development aid: DECKER_SCRIPT="wait 500; click 400 280; key RETURN; text abc; shot /path.bmp; quit"
// feeds synthetic input so screens can be tested without a person at the keyboard.
static void RunScript() {
    static std::vector<std::string> steps;
    static size_t next;
    static Uint32 resumeAt;
    static bool loaded;
    if (!loaded) {
        loaded = true;
        const char *s = getenv("DECKER_SCRIPT");
        if (!s) return;
        std::string all = s, cur;
        for (char c : all) {
            if (c == ';') { steps.push_back(cur); cur.clear(); }
            else cur += c;
        }
        if (!cur.empty()) steps.push_back(cur);
        resumeAt = SDL_GetTicks() + 300;
    }
    while (next < steps.size() && SDL_GetTicks() >= resumeAt) {
        char cmd[32] = "", arg[512] = "";
        int a = 0, b = 0;
        sscanf(steps[next].c_str(), " %31s %511[^\n]", cmd, arg);
        next++;
        SDL_Event e = {};
        if (!strcmp(cmd, "wait")) { resumeAt = SDL_GetTicks() + atoi(arg); return; }
        if (!strcmp(cmd, "click") || !strcmp(cmd, "rclick") || !strcmp(cmd, "dclick")) {
            sscanf(arg, "%d %d", &a, &b);
            e.type = SDL_MOUSEMOTION; e.motion.x = a; e.motion.y = b; SDL_PushEvent(&e);
            Uint8 btn = cmd[0] == 'r' ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
            int n = cmd[0] == 'd' ? 2 : 1;
            for (int i = 1; i <= n; i++) {
                e = {}; e.type = SDL_MOUSEBUTTONDOWN; e.button.button = btn; e.button.x = a; e.button.y = b; e.button.clicks = i; SDL_PushEvent(&e);
                e.type = SDL_MOUSEBUTTONUP; SDL_PushEvent(&e);
            }
            resumeAt = SDL_GetTicks() + 150;
            return;
        }
        if (!strcmp(cmd, "key")) {
            e.type = SDL_KEYDOWN; e.key.keysym.sym = SDL_GetKeyFromName(arg); SDL_PushEvent(&e);
            e.type = SDL_KEYUP; SDL_PushEvent(&e);
            resumeAt = SDL_GetTicks() + 150;
            return;
        }
        if (!strcmp(cmd, "text")) {
            e.type = SDL_TEXTINPUT; SDL_strlcpy(e.text.text, arg, sizeof e.text.text); HandleEvent(e);
            return;
        }
        if (!strcmp(cmd, "shot")) { shim::Present(); SDL_SaveBMP(g_desktop, arg); continue; }
        if (!strcmp(cmd, "quit")) { e.type = SDL_QUIT; SDL_PushEvent(&e); return; }
    }
}

bool ShimApp::RunOnce(bool wait) {
    if (quit) return false;
    RunScript();
    if (!g_posted.empty()) {
        MSG m = g_posted.front();
        g_posted.pop_front();
        if (m.message == WM_QUIT) {
            quit = true;
            quitCode = (int)m.wParam;
            return false;
        }
        if (m.hwnd && m.hwnd->m_hWnd) m.hwnd->SendMessage(m.message, m.wParam, m.lParam);
        return true;
    }
    Paint();
    if (g_presentPending) shim::Present();
    SDL_Event e;
    bool got = wait ? SDL_WaitEventTimeout(&e, 30) : SDL_PollEvent(&e);
    if (got) {
        HandleEvent(e);
        while (!quit && SDL_PollEvent(&e)) HandleEvent(e);
    }
    CheckTooltip();
    return !quit;
}

int ShimApp::RunModal(CDialog *dlg) {
    // disable every other top-level window while the dialog runs
    std::vector<CWnd *> disabled;
    for (CWnd *t : g_top)
        if (t != dlg && !(t->m_style & WS_DISABLED) && t->m_owner != dlg) {
            t->m_style |= WS_DISABLED;
            t->m_needPaint = true;
            disabled.push_back(t);
        }
    while (!dlg->m_ended && RunOnce(true)) {}
    for (CWnd *t : disabled)
        if (std::find(g_top.begin(), g_top.end(), t) != g_top.end()) {
            t->m_style &= ~WS_DISABLED;
            t->m_needPaint = true;
        }
    if (quit) dlg->m_result = IDCANCEL;
    return dlg->m_result;
}

void shim::PumpEvents(bool wait) { ShimApp::RunOnce(wait); }

// ======================================================================= app
CWinApp::CWinApp(LPCTSTR name) {
    g_app = this;
    if (name) m_pszAppName = name;
}

int CWinApp::Run() {
    while (ShimApp::RunOnce(true)) {}
    return ExitInstance();
}

CWinApp *AfxGetApp() { return g_app; }
CWnd *AfxGetMainWnd() { return g_app ? g_app->m_pMainWnd : nullptr; }
HINSTANCE AfxGetInstanceHandle() { return nullptr; }
HINSTANCE AfxGetResourceHandle() { return nullptr; }
LPCTSTR AfxRegisterWndClass(UINT, HCURSOR, HBRUSH bg, HICON) {
    static std::vector<std::string> names;
    char buf[64];
    if (bg) snprintf(buf, sizeof buf, "Afx:bg=%u", (unsigned)(uintptr_t)bg);
    else snprintf(buf, sizeof buf, "Afx:nobg");
    for (auto &n : names)
        if (n == buf) return n.c_str();
    names.push_back(buf);
    return names.back().c_str();
}
HICON CWinApp::LoadIcon(UINT) const { return nullptr; }

HWND GetActiveWindow() { return ShimApp::Active(); }
HWND GetParent(HWND h) { return h ? h->GetParent() : nullptr; }
BOOL IsWindowEnabled(HWND h) { return h && h->IsWindowEnabled(); }
BOOL IsIconic(HWND) { return FALSE; }
BOOL ReleaseCapture() {
    ShimApp::SetCapture(nullptr);
    return TRUE;
}
int GetDlgCtrlID(HWND h) { return h ? h->GetDlgCtrlID() : 0; }
BOOL GetCursorPos(LPPOINT p) {
    int x, y;
    SDL_GetMouseState(&x, &y);
    float lx = x, ly = y;
    if (g_renderer) SDL_RenderWindowToLogical(g_renderer, x, y, &lx, &ly);
    p->x = (LONG)lx;
    p->y = (LONG)ly;
    return TRUE;
}
int GetSystemMetrics(int i) {
    switch (i) {
    case SM_CXSCREEN: return g_deskW;
    case SM_CYSCREEN: return g_deskH;
    case SM_CXVSCROLL: case SM_CYHSCROLL: return kScroll;
    case SM_CYCAPTION: return kCaption;
    case SM_CXBORDER: case SM_CYBORDER: return 1;
    case SM_CXDLGFRAME: case SM_CYDLGFRAME: return kFrame;
    case SM_CXICON: case SM_CYICON: return 32;
    case SM_CXSMICON: case SM_CYSMICON: return 16;
    }
    return 0;
}
DWORD GetTickCount() { return SDL_GetTicks(); }

void Sleep(DWORD ms) {
    // Show what was drawn, then wait without handling input (as on Windows).
    ShimApp::Paint();
    shim::Present();
    Uint32 end = SDL_GetTicks() + ms;
    while (!ShimApp::quit) {
        Sint32 left = (Sint32)(end - SDL_GetTicks());
        if (left <= 0) break;
        SDL_PumpEvents();
        if (SDL_HasEvent(SDL_QUIT)) {
            ShimApp::quit = true;
            break;
        }
        SDL_Delay(std::min<Sint32>(left, 10));
    }
}

void PostQuitMessage(int code) {
    MSG m = {};
    m.message = WM_QUIT;
    m.wParam = code;
    g_posted.push_back(m);
}
BOOL MessageBeep(UINT) { return TRUE; }
HCURSOR LoadCursor(HINSTANCE, LPCTSTR) { return nullptr; }
HCURSOR SetCursor(HCURSOR c) { return c; }
HICON LoadIcon(HINSTANCE, LPCTSTR) { return nullptr; }

struct ShimAccel { int table; };
HACCEL LoadAccelerators(HINSTANCE, LPCTSTR id) {
    ShimAccel *a = new ShimAccel;
    a->table = (int)(uintptr_t)id;
    return a;
}
int TranslateAccelerator(HWND w, HACCEL a, LPMSG m) {
    if (!a || !w || m->message != WM_KEYDOWN) return 0;
    int flags = 0;
    if (GetKeyState(VK_CONTROL) < 0) flags |= FACC_CONTROL;
    if (GetKeyState(VK_SHIFT) < 0) flags |= FACC_SHIFT;
    if (GetKeyState(VK_MENU) < 0) flags |= FACC_ALT;
    for (const RcAccel *e = g_rcAccels; e->table; e++) {
        if (e->table != a->table || e->key != (int)m->wParam || e->flags != flags) continue;
        w->SendMessage(WM_COMMAND, MAKEWPARAM(e->cmd, 1), 0);
        return 1;
    }
    return 0;
}

// ======================================================================= startup
void shim::Init(int, char **) {
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "decker: SDL_Init: %s\n", SDL_GetError());
        exit(1);
    }
    if (const char *d = getenv("DECKER_DESKTOP")) sscanf(d, "%dx%d", &g_deskW, &g_deskH);
    shim_InitFonts();
    shim_InitSound();
    // pick an integer scale that fits the screen
    SDL_DisplayMode dm;
    int scale = 1;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(0, &usable) == 0) {
        while ((scale + 1) * g_deskW <= usable.w && (scale + 1) * g_deskH <= usable.h - 40) scale++;
    } else if (SDL_GetDesktopDisplayMode(0, &dm) == 0) {
        while ((scale + 1) * g_deskW <= dm.w && (scale + 1) * g_deskH <= dm.h - 80) scale++;
    }
    if (const char *s = getenv("DECKER_SCALE")) scale = std::max(1, atoi(s));
    g_window = SDL_CreateWindow("Decker", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, g_deskW * scale, g_deskH * scale,
                                SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!g_window) {
        fprintf(stderr, "decker: SDL_CreateWindow: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_SetWindowMinimumSize(g_window, g_deskW, g_deskH);
    if (SDL_Surface *icon = SDL_LoadBMP(shim::ResolvePath("DefaultGraphics/MATRIX_Char0.bmp"))) {
        SDL_SetWindowIcon(g_window, icon);
        SDL_FreeSurface(icon);
    }
    g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED);
    if (!g_renderer) g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(g_renderer, g_deskW, g_deskH);
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, g_deskW, g_deskH);
    g_desktop = shim_NewSurface(g_deskW, g_deskH);
    SDL_StartTextInput();
    srand((unsigned)time(nullptr));
}

void shim::Shutdown() {
    shim_ShutdownSound();
    SDL_Quit();
}

int main(int argc, char **argv) {
    shim::Init(argc, argv);
    CWinApp *app = AfxGetApp();
    int code = 0;
    if (!app) return 1;
    if (!app->InitInstance()) {
        code = app->ExitInstance();
    } else {
        code = app->Run();
    }
    shim::Shutdown();
    return code;
}
