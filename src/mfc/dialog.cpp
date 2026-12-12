// Dialogs: templates from Decker.rc, modal loop, DDX, message boxes, file dialog.
#include "mfc.h"
#include "rcdata.h"
#include "resource.h"
#include "shim_internal.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

// "MS Sans Serif" 8 pt dialog base units
static const int kBaseX = 6, kBaseY = 13;

CSize shim_DluToPixels(int x, int y) { return CSize(MulDiv(x, kBaseX, 4), MulDiv(y, kBaseY, 8)); }

const AFX_MSGMAP *CDialog::GetThisMessageMap() {
    typedef CDialog ThisClass;
    static const AFX_MSGMAP_ENTRY entries[] = {
        ON_COMMAND(IDOK, OnOK)
        ON_COMMAND(IDCANCEL, OnCancel)
        {0, 0, 0, 0, AfxSig_end, nullptr}};
    static const AFX_MSGMAP map = {&CWnd::GetThisMessageMap, entries};
    return &map;
}
const AFX_MSGMAP *CDialog::GetMessageMap() const { return GetThisMessageMap(); }

void CDialog::MapDialogRect(LPRECT r) const {
    CSize a = shim_DluToPixels(r->left, r->top), b = shim_DluToPixels(r->right, r->bottom);
    *r = CRect(a.cx, a.cy, b.cx, b.cy);
}

static CWnd *NewControl(const char *cls) {
    if (!strcasecmp(cls, "Button")) return new CButton;
    if (!strcasecmp(cls, "Static")) return new CStatic;
    if (!strcasecmp(cls, "Edit")) return new CEdit;
    if (!strcasecmp(cls, "ComboBox")) return new CComboBox;
    if (!strcasecmp(cls, "ListBox")) return new CListBox;
    if (!strcasecmp(cls, "SysListView32")) return new CListCtrl;
    if (!strcasecmp(cls, "msctls_updown32")) return new CSpinButtonCtrl;
    return new CWnd;
}

// Create one control of a dialog (template or code-built).
static CWnd *AddControl(CDialog *dlg, const char *cls, const char *text, int id, const CRect &r, DWORD style, DWORD ex) {
    CWnd *c = NewControl(cls);
    c->m_autoDelete = true;
    c->m_font = shim_GuiFont();
    // Win95 look: bordered edits and lists are sunken
    if (dynamic_cast<CEdit *>(c) || dynamic_cast<CListBox *>(c) || dynamic_cast<CListCtrl *>(c)) {
        if (style & WS_BORDER) {
            style &= ~WS_BORDER;
            ex |= WS_EX_CLIENTEDGE;
        }
    }
    if (CStatic *s = dynamic_cast<CStatic *>(c)) {
        if (style & SS_SUNKEN) ex |= WS_EX_STATICEDGE;
        (void)s;
    }
    c->ShimCreate(dlg, r, style | WS_CHILD, ex, id, text);
    if (CListBox *lb = dynamic_cast<CListBox *>(c)) lb->ShimEnsureVisible(-1);
    return c;
}

bool CDialog::ShimCreateFromTemplate(CWnd *owner) {
    UINT id = m_idTemplate ? m_idTemplate : (UINT)(uintptr_t)m_lpszTemplateName;
    const RcDialog *t = nullptr;
    for (const RcDialog *d = g_rcDialogs; d->caption; d++)
        if ((UINT)d->id == id) { t = d; break; }
    if (!t) {
        fprintf(stderr, "decker: dialog template %u not found\n", id);
        return false;
    }
    CSize client = shim_DluToPixels(t->w, t->h);
    m_font = shim_GuiFont();
    m_bgColor = CLR_FACE;
    m_noErase = false;
    DWORD style = (t->style | WS_POPUP) & ~WS_VISIBLE;
    ShimCreate(owner, CRect(0, 0, 10, 10), style, t->exstyle, 0, t->caption);
    // size the window around the client area
    int w = client.cx + m_nc.left + m_nc.right, h = client.cy + m_nc.top + m_nc.bottom;
    m_rect = CRect(0, 0, w, h);
    ShimResize(w, h);
    for (int i = 0; i < t->nctrls; i++) {
        const RcControl &rc = t->ctrls[i];
        CSize a = shim_DluToPixels(rc.x, rc.y), b = shim_DluToPixels(rc.x + rc.w, rc.y + rc.h);
        CWnd *c = AddControl(this, rc.cls, rc.text ? rc.text : "", rc.id, CRect(a.cx, a.cy, b.cx, b.cy), rc.style, rc.exstyle);
        if (CStatic *s = dynamic_cast<CStatic *>(c)) {
            if (!rc.text && rc.res) s->SetBitmap(::LoadBitmap(nullptr, MAKEINTRESOURCE(rc.res)));
        }
        if (CComboBox *cb = dynamic_cast<CComboBox *>(c)) {
            cb->m_dropHeight = b.cy - a.cy;
            // the closed combo box is one row high
            int rowH = shim_FontHeight(shim_GuiFont()) + 8;
            c->m_rect.bottom = c->m_rect.top + rowH;
            c->ShimResize(c->m_rect.Width(), rowH);
            for (const RcDlgInit *di = g_rcDlgInit; di->text; di++)
                if ((UINT)di->dlg == id && di->ctrl == rc.id) cb->AddString(di->text);
        }
        if (CButton *bt = dynamic_cast<CButton *>(c))
            if ((rc.style & BS_TYPEMASK) == BS_DEFPUSHBUTTON) m_defId = rc.id;
    }
    CenterWindow(owner);
    return true;
}

static CWnd *FirstTabStop(CWnd *dlg) {
    for (CWnd *c : dlg->m_children)
        if ((c->m_style & WS_TABSTOP) && c->IsWindowVisible() && c->IsWindowEnabled()) return c;
    return nullptr;
}

INT_PTR CDialog::DoModal() {
    CWnd *owner = m_pParentWnd ? m_pParentWnd->GetTopLevelParent() : ShimApp::Active();
    CWnd *oldFocus = ShimApp::Focus();
    bool ok = (m_idTemplate || m_lpszTemplateName) ? ShimCreateFromTemplate(owner) : ShimBuild(owner);
    if (!ok) return -1;
    m_modal = true;
    m_ended = false;
    m_result = IDCANCEL;
    ShimApp::BringToTop(this);
    if (OnInitDialog()) {
        if (CWnd *f = FirstTabStop(this)) f->SetFocus();
        else ShimApp::SetFocus(this);
    }
    if (!m_ended) {
        m_style |= WS_VISIBLE;
        m_needPaint = true;
        ShimApp::BringToTop(this);
        shim::RequestPresent();
        ShimApp::RunModal(this);
    }
    int result = m_result;
    DestroyWindow();
    m_modal = false;
    if (oldFocus && oldFocus->m_hWnd && !(oldFocus->GetTopLevelParent()->m_style & WS_DISABLED)) ShimApp::SetFocus(oldFocus);
    else if (CWnd *a = ShimApp::Active()) ShimApp::SetFocus(a->m_lastFocus ? a->m_lastFocus : a);
    return result;
}

BOOL CDialog::Create(UINT idTemplate, CWnd *parent) {
    m_idTemplate = idTemplate;
    if (!ShimCreateFromTemplate(parent ? parent->GetTopLevelParent() : ShimApp::Active())) return FALSE;
    OnInitDialog();
    ShowWindow(SW_SHOW);
    return TRUE;
}

BOOL CDialog::OnInitDialog() {
    UpdateData(FALSE);
    return TRUE;
}
void CDialog::OnOK() {
    if (!UpdateData(TRUE)) return;
    EndDialog(IDOK);
}
void CDialog::OnCancel() { EndDialog(IDCANCEL); }
void CDialog::EndDialog(int result) {
    m_result = result;
    m_ended = true;
    if (!m_modal) DestroyWindow();
}

LRESULT CDialog::DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CLOSE) {
        // the dialog manager turns closing into Cancel
        SendMessage(WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
        return 0;
    }
    return CWnd::DefWindowProc(msg, wp, lp);
}

// Tab order: children in creation order with WS_TABSTOP.
static void MoveFocus(CDialog *dlg, int dir) {
    std::vector<CWnd *> stops;
    for (CWnd *c : dlg->m_children)
        if ((c->m_style & WS_TABSTOP) && c->IsWindowVisible() && c->IsWindowEnabled()) stops.push_back(c);
    if (stops.empty()) return;
    CWnd *f = ShimApp::Focus();
    int i = (int)(std::find(stops.begin(), stops.end(), f) - stops.begin());
    if (i >= (int)stops.size()) i = dir > 0 ? -1 : 0;
    i = (i + dir + (int)stops.size()) % (int)stops.size();
    stops[i]->SetFocus();
    if (CEdit *e = dynamic_cast<CEdit *>(stops[i])) e->SetSel(0, -1);
}
void CDialog::NextDlgCtrl() { MoveFocus(this, 1); }
void CDialog::PrevDlgCtrl() { MoveFocus(this, -1); }

// Keyboard navigation inside dialogs (IsDialogMessage).
BOOL CDialog::PreTranslateMessage(MSG *m) {
    if (m->message != WM_KEYDOWN) return FALSE;
    CWnd *f = ShimApp::Focus();
    switch (m->wParam) {
    case VK_TAB:
        MoveFocus(this, GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
        return TRUE;
    case VK_ESCAPE:
        if (CComboBox *cb = dynamic_cast<CComboBox *>(f))
            if (cb->m_drop) return FALSE;
        SendMessage(WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
        return TRUE;
    case VK_RETURN: {
        if (CComboBox *cb = dynamic_cast<CComboBox *>(f))
            if (cb->m_drop) return FALSE;
        CButton *b = dynamic_cast<CButton *>(f);
        if (b && b->GetParent() == this) {
            UINT t = b->m_style & BS_TYPEMASK;
            if (t == BS_PUSHBUTTON || t == BS_DEFPUSHBUTTON || t == BS_OWNERDRAW) {
                b->ShimClick();
                return TRUE;
            }
        }
        CWnd *def = GetDlgItem(m_defId);
        if (def && (!def->IsWindowEnabled() || !def->IsWindowVisible())) return TRUE;
        SendMessage(WM_COMMAND, MAKEWPARAM(m_defId, BN_CLICKED), (LPARAM)def);
        return TRUE;
    }
    }
    return FALSE;
}

// ======================================================================= DDX
BOOL CWnd::UpdateData(BOOL save) {
    CDataExchange dx(this, save);
    DoDataExchange(&dx);
    return !dx.m_failed;
}

void DDX_Control(CDataExchange *dx, int id, CWnd &ctrl) {
    if (ctrl.m_hWnd) return;
    CWnd *tmp = dx->m_pDlgWnd->GetDlgItem(id);
    if (!tmp || tmp == &ctrl) return;
    ctrl.CopyStateFrom(tmp);
    ctrl.m_autoDelete = false;
    tmp->m_hWnd = nullptr;
    tmp->m_children.clear();
    tmp->m_parent = nullptr;
    if (tmp->m_autoDelete) delete tmp;
}

void DDX_Text(CDataExchange *dx, int id, CString &v) {
    CWnd *c = dx->m_pDlgWnd->GetDlgItem(id);
    if (!c) return;
    if (dx->m_bSaveAndValidate) v = c->m_text;
    else c->SetWindowText(v);
}

template <class T>
static void DdxNumber(CDataExchange *dx, int id, T &v, const char *fmt) {
    CWnd *c = dx->m_pDlgWnd->GetDlgItem(id);
    if (!c) return;
    if (dx->m_bSaveAndValidate) {
        CString s = c->m_text;
        s.TrimLeft();
        s.TrimRight();
        char *end = nullptr;
        double d = strtod(s, &end);
        if (s.IsEmpty() || (end && *end)) {
            AfxMessageBox("Please enter a number.", MB_ICONEXCLAMATION);
            c->SetFocus();
            dx->Fail();
            return;
        }
        v = (T)d;
    } else {
        CString s;
        s.Format(fmt, v);
        c->SetWindowText(s);
    }
}
void DDX_Text(CDataExchange *dx, int id, int &v) { DdxNumber(dx, id, v, "%d"); }
void DDX_Text(CDataExchange *dx, int id, UINT &v) { DdxNumber(dx, id, v, "%u"); }
void DDX_Text(CDataExchange *dx, int id, long &v) { DdxNumber(dx, id, v, "%ld"); }
void DDX_Text(CDataExchange *dx, int id, double &v) { DdxNumber(dx, id, v, "%g"); }

void DDX_Check(CDataExchange *dx, int id, int &v) {
    CButton *b = dynamic_cast<CButton *>(dx->m_pDlgWnd->GetDlgItem(id));
    if (!b) return;
    if (dx->m_bSaveAndValidate) v = b->GetCheck();
    else b->SetCheck(v);
}

void DDX_Radio(CDataExchange *dx, int id, int &v) {
    CWnd *dlg = dx->m_pDlgWnd;
    CWnd *first = dlg->GetDlgItem(id);
    if (!first) return;
    auto &kids = dlg->m_children;
    auto it = std::find(kids.begin(), kids.end(), first);
    if (dx->m_bSaveAndValidate) v = -1;
    int index = 0;
    for (; it != kids.end(); ++it) {
        CButton *b = dynamic_cast<CButton *>(*it);
        if (it != std::find(kids.begin(), kids.end(), first) && ((*it)->m_style & WS_GROUP)) break;
        if (!b) continue;
        UINT t = b->m_style & BS_TYPEMASK;
        if (t != BS_RADIOBUTTON && t != BS_AUTORADIOBUTTON) continue;
        if (dx->m_bSaveAndValidate) {
            if (b->GetCheck()) v = index;
        } else {
            b->SetCheck(index == v);
        }
        index++;
    }
}

void DDX_CBIndex(CDataExchange *dx, int id, int &v) {
    CComboBox *c = dynamic_cast<CComboBox *>(dx->m_pDlgWnd->GetDlgItem(id));
    if (!c) return;
    if (dx->m_bSaveAndValidate) v = c->GetCurSel();
    else c->SetCurSel(v);
}

void DDX_LBIndex(CDataExchange *dx, int id, int &v) {
    CListBox *c = dynamic_cast<CListBox *>(dx->m_pDlgWnd->GetDlgItem(id));
    if (!c) return;
    if (dx->m_bSaveAndValidate) v = c->GetCurSel();
    else c->SetCurSel(v);
}

void DDV_MaxChars(CDataExchange *dx, CString const &v, int n) {
    if (dx->m_bSaveAndValidate && v.GetLength() > n) {
        CString s;
        s.Format("Enter no more than %d characters.", n);
        AfxMessageBox(s, MB_ICONEXCLAMATION);
        dx->Fail();
    }
}
void DDV_MinMaxInt(CDataExchange *dx, int v, int lo, int hi) {
    if (dx->m_bSaveAndValidate && (v < lo || v > hi)) {
        CString s;
        s.Format("Enter an integer between %d and %d.", lo, hi);
        AfxMessageBox(s, MB_ICONEXCLAMATION);
        dx->Fail();
    }
}

// ======================================================================= code-built dialogs
namespace {
class ShimBuiltDialog : public CDialog {
public:
    CString m_caption;
    CSize m_client;
    bool StartBuild(CWnd *owner) {
        m_font = shim_GuiFont();
        m_bgColor = CLR_FACE;
        m_noErase = false;
        ShimCreate(owner, CRect(0, 0, 10, 10), WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME, 0, 0, m_caption);
        int w = m_client.cx + m_nc.left + m_nc.right, h = m_client.cy + m_nc.top + m_nc.bottom;
        m_rect = CRect(0, 0, w, h);
        ShimResize(w, h);
        return true;
    }
    CWnd *Add(const char *cls, const char *text, int id, const CRect &r, DWORD style, DWORD ex = 0) {
        return AddControl(this, cls, text, id, r, WS_VISIBLE | style, ex);
    }
};

// ---- message box
class ShimMsgBox : public ShimBuiltDialog {
public:
    CString m_textBody;
    UINT m_type = MB_OK;
    bool ShimBuild(CWnd *owner) override {
        ShimFont *f = shim_GuiFont();
        int maxW = 360;
        std::vector<CString> lines = shim_WrapText(f, m_textBody, maxW, true);
        int tw = 0;
        for (auto &l : lines) tw = std::max(tw, (int)shim_TextSize(f, l).cx);
        int lh = shim_FontHeight(f);
        int th = lh * (int)lines.size();
        struct B { const char *t; int id; };
        std::vector<B> btns;
        switch (m_type & 0xF) {
        case MB_OKCANCEL: btns = {{"OK", IDOK}, {"Cancel", IDCANCEL}}; break;
        case MB_YESNO: btns = {{"&Yes", IDYES}, {"&No", IDNO}}; break;
        case MB_YESNOCANCEL: btns = {{"&Yes", IDYES}, {"&No", IDNO}, {"Cancel", IDCANCEL}}; break;
        case MB_RETRYCANCEL: btns = {{"&Retry", IDRETRY}, {"Cancel", IDCANCEL}}; break;
        case MB_ABORTRETRYIGNORE: btns = {{"&Abort", IDABORT}, {"&Retry", IDRETRY}, {"&Ignore", IDIGNORE}}; break;
        default: btns = {{"OK", IDOK}}; break;
        }
        int bw = 75, bh = 23, gap = 6;
        int rowW = (int)btns.size() * bw + ((int)btns.size() - 1) * gap;
        int cw = std::max(tw + 24, rowW + 24);
        cw = std::max(cw, 160);
        m_client = CSize(cw, th + 24 + bh + 12);
        StartBuild(owner);
        Add("Static", m_textBody, IDC_STATIC, CRect(12, 12, 12 + tw + 4, 12 + th), SS_LEFT | SS_NOPREFIX);
        int x = (cw - rowW) / 2, y = th + 24;
        int defIndex = (m_type & MB_DEFBUTTON2) && btns.size() > 1 ? 1 : 0;
        for (size_t i = 0; i < btns.size(); i++) {
            Add("Button", btns[i].t, btns[i].id, CRect(x, y, x + bw, y + bh),
                ((int)i == defIndex ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON) | WS_TABSTOP);
            x += bw + gap;
        }
        m_defId = btns[defIndex].id;
        CenterWindow(owner);
        return true;
    }
    BOOL OnCommand(WPARAM wp, LPARAM) override {
        int id = LOWORD(wp);
        if (id == IDCANCEL && GetDlgItem(IDCANCEL) == nullptr) {
            // no Cancel button: Esc answers OK (or No)
            if (GetDlgItem(IDOK)) id = IDOK;
            else if (GetDlgItem(IDNO)) id = IDNO;
            else return TRUE;
        }
        if (GetDlgItem(id)) EndDialog(id);
        return TRUE;
    }
    BOOL OnInitDialog() override {
        if (CWnd *d = GetDlgItem(m_defId)) d->SetFocus();
        return FALSE;
    }
};
} // namespace

int shim_MessageBox(CWnd *owner, const char *text, const char *caption, UINT type) {
    ShimMsgBox box;
    box.m_caption = caption ? caption : "Decker";
    box.m_textBody = text ? text : "";
    box.m_type = type;
    box.m_pParentWnd = owner;
    return (int)box.DoModal();
}

int MessageBox(HWND owner, LPCTSTR text, LPCTSTR caption, UINT type) { return shim_MessageBox(owner, text, caption, type); }
int AfxMessageBox(LPCTSTR text, UINT type, UINT) { return shim_MessageBox(ShimApp::Active(), text, "Decker", type); }
int AfxMessageBox(UINT id, UINT type, UINT help) { CString s; s.LoadString(id); return AfxMessageBox(s, type, help); }

// ======================================================================= file dialog
// A simple save-game picker: lists the files in the saves folder.
namespace {
enum { IDC_FD_LIST = 1100, IDC_FD_NAME, IDC_FD_DIR };

class ShimFileDlg : public ShimBuiltDialog {
public:
    CFileDialog *m_owner = nullptr;
    std::vector<CString> m_files;

    bool ShimBuild(CWnd *owner) override {
        m_caption = m_owner->m_bOpenFileDialog ? "Load Game" : "Save Game";
        m_client = CSize(300, 250);
        StartBuild(owner);
        int lh = shim_FontHeight(shim_GuiFont());
        Add("Static", "Saved games:", IDC_STATIC, CRect(10, 10, 290, 10 + lh), SS_LEFT);
        Add("ListBox", "", IDC_FD_LIST, CRect(10, 12 + lh, 290, 160), LBS_NOTIFY | WS_TABSTOP | WS_VSCROLL, WS_EX_CLIENTEDGE);
        Add("Static", "File name:", IDC_STATIC, CRect(10, 170, 80, 170 + lh), SS_LEFT);
        Add("Edit", m_owner->m_fileName, IDC_FD_NAME, CRect(80, 166, 290, 188), ES_AUTOHSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE);
        CString dir = shim::ToUtf8(shim::SaveDir());
        Add("Static", dir, IDC_FD_DIR, CRect(10, 194, 290, 194 + lh), SS_LEFT | SS_NOPREFIX);
        Add("Button", m_owner->m_bOpenFileDialog ? "Load" : "Save", IDOK, CRect(130, 216, 205, 239), BS_DEFPUSHBUTTON | WS_TABSTOP);
        Add("Button", "Cancel", IDCANCEL, CRect(215, 216, 290, 239), BS_PUSHBUTTON | WS_TABSTOP);
        m_defId = IDOK;
        Fill();
        CenterWindow(owner);
        return true;
    }

    void Fill() {
        CListBox *lb = (CListBox *)GetDlgItem(IDC_FD_LIST);
        lb->ResetContent();
        m_files.clear();
        CString ext = CString(".") + m_owner->m_defExt;
        if (DIR *d = opendir(shim::SaveDir())) {
            while (dirent *e = readdir(d)) {
                CString n = e->d_name;
                if (n[0] == '.') continue;
                if (!m_owner->m_defExt.IsEmpty() && (n.GetLength() <= ext.GetLength() || n.Right(ext.GetLength()).CompareNoCase(ext) != 0)) continue;
                m_files.push_back(n);
            }
            closedir(d);
        }
        std::sort(m_files.begin(), m_files.end(), [](const CString &a, const CString &b) { return strcasecmp(a, b) < 0; });
        for (auto &f : m_files) lb->AddString(f);
    }

    BOOL OnInitDialog() override {
        CWnd *focus = m_owner->m_bOpenFileDialog && !m_files.empty() ? GetDlgItem(IDC_FD_LIST) : GetDlgItem(IDC_FD_NAME);
        if (m_owner->m_bOpenFileDialog && !m_files.empty()) ((CListBox *)GetDlgItem(IDC_FD_LIST))->SetCurSel(0), SyncName();
        focus->SetFocus();
        if (CEdit *e = dynamic_cast<CEdit *>(focus)) e->SetSel(0, -1);
        return FALSE;
    }

    void SyncName() {
        CListBox *lb = (CListBox *)GetDlgItem(IDC_FD_LIST);
        int i = lb->GetCurSel();
        if (i >= 0) GetDlgItem(IDC_FD_NAME)->SetWindowText(m_files[i]);
    }

    BOOL OnCommand(WPARAM wp, LPARAM) override {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id == IDC_FD_LIST && code == LBN_SELCHANGE) { SyncName(); return TRUE; }
        if (id == IDC_FD_LIST && code == LBN_DBLCLK) { SyncName(); id = IDOK; }
        if (id == IDCANCEL) { EndDialog(IDCANCEL); return TRUE; }
        if (id != IDOK) return TRUE;
        CString name = GetDlgItem(IDC_FD_NAME)->m_text;
        name.TrimLeft();
        name.TrimRight();
        if (name.IsEmpty()) return TRUE;
        if (name.Find('/') >= 0) {
            shim_MessageBox(this, "Please enter a name without '/'.", m_caption, MB_OK);
            return TRUE;
        }
        CString ext = CString(".") + m_owner->m_defExt;
        if (!m_owner->m_defExt.IsEmpty() && (name.GetLength() <= ext.GetLength() || name.Right(ext.GetLength()).CompareNoCase(ext) != 0))
            name += ext;
        CString path = shim::SaveDir() + "/" + name;
        // match an existing file case-insensitively
        for (auto &f : m_files)
            if (f.CompareNoCase(name) == 0) path = shim::SaveDir() + "/" + f;
        bool exists = access(path, F_OK) == 0;
        if (m_owner->m_bOpenFileDialog && !exists) {
            shim_MessageBox(this, "That file does not exist.", m_caption, MB_OK);
            return TRUE;
        }
        if (!m_owner->m_bOpenFileDialog && exists && (m_owner->m_ofn.Flags & OFN_OVERWRITEPROMPT)) {
            CString q;
            q.Format("%s already exists.\nDo you want to replace it?", (const char *)name);
            if (shim_MessageBox(this, q, m_caption, MB_YESNO) != IDYES) return TRUE;
        }
        m_owner->m_path = path;
        EndDialog(IDOK);
        return TRUE;
    }
};
} // namespace

CFileDialog::CFileDialog(BOOL open, LPCTSTR defExt, LPCTSTR fileName, DWORD flags, LPCTSTR, CWnd *parent)
    : m_bOpenFileDialog(open), m_defExt(defExt ? defExt : ""), m_fileName(fileName ? fileName : "") {
    m_ofn.Flags = flags;
    m_pParentWnd = parent;
    m_defExt.MakeLower();
}

INT_PTR CFileDialog::DoModal() {
    ShimFileDlg dlg;
    dlg.m_owner = this;
    dlg.m_pParentWnd = m_pParentWnd;
    return dlg.DoModal();
}
CString CFileDialog::GetFileName() const {
    int s = m_path.ReverseFind('/');
    return s >= 0 ? m_path.Mid(s + 1) : m_path;
}
CString CFileDialog::GetFileExt() const {
    CString n = GetFileName();
    int d = n.ReverseFind('.');
    return d >= 0 ? n.Mid(d + 1) : CString();
}
