// A small MFC work-alike on SDL2, just big enough for Decker.
//
// Model: every CWnd owns an SDL_Surface the size of its window. Top-level
// windows (the home screen, the matrix screen, dialogs) live on one virtual
// desktop that is drawn into a single SDL window and scaled to fit. Child
// windows are composited on top of their parent. Dialog layouts come from the
// game's own Decker.rc (see tools/rc2cpp.py).
#pragma once

#include "wintypes.h"
#define __AFXWIN_H__
#define _inline inline
#define __inline inline
#include <string>
#include <type_traits>
#include <vector>
#include <map>

struct SDL_Surface;

#define LR_COPYRETURNORG 0x0004
#define ASSERT(x) ((void)0)
#define VERIFY(x) ((void)(x))
#define ASSERT_VALID(x) ((void)0)
#define TRACE(...) ((void)0)
#define TRACE0(x) ((void)0)
#define TRACE1(x, a) ((void)0)
#define WM_MOUSELEAVE 0x02A3
#define DEBUG_NEW new
#define AFX_IDW_PANE_FIRST 0xE900
#define AFX_IDS_APP_TITLE 0xE000

// ======================================================================= CString
class CString {
public:
    CString() {}
    CString(const char *s) : m_s(s ? (IS_INTRESOURCE(s) ? LoadRes((UINT)(uintptr_t)s) : s) : "") {}
    CString(const char *s, int n) : m_s(s, n) {}
    CString(char c, int n = 1) : m_s(n, c) {}
    CString(const std::string &s) : m_s(s) {}
    CString(const CString &) = default;
    CString &operator=(const CString &) = default;
    CString &operator=(const char *s) { m_s = s ? s : ""; return *this; }
    CString &operator=(char c) { m_s.assign(1, c); return *this; }

    operator const char *() const { return m_s.c_str(); }
    const char *GetString() const { return m_s.c_str(); }
    int GetLength() const { return (int)m_s.size(); }
    BOOL IsEmpty() const { return m_s.empty(); }
    void Empty() { m_s.clear(); }
    char GetAt(int i) const { return m_s[i]; }
    void SetAt(int i, char c) { m_s[i] = c; }
    char operator[](int i) const { return m_s[i]; }

    CString &operator+=(const CString &o) { m_s += o.m_s; return *this; }
    CString &operator+=(const char *o) { m_s += o ? o : ""; return *this; }
    CString &operator+=(char c) { m_s += c; return *this; }
    friend CString operator+(const CString &a, const CString &b) { return CString(a.m_s + b.m_s); }
    friend CString operator+(const CString &a, const char *b) { return CString(a.m_s + (b ? b : "")); }
    friend CString operator+(const char *a, const CString &b) { return CString(std::string(a ? a : "") + b.m_s); }
    friend CString operator+(const CString &a, char b) { return CString(a.m_s + b); }
    friend bool operator==(const CString &a, const CString &b) { return a.m_s == b.m_s; }
    friend bool operator==(const CString &a, const char *b) { return a.m_s == (b ? b : ""); }
    friend bool operator==(const char *a, const CString &b) { return b == a; }
    friend bool operator!=(const CString &a, const CString &b) { return a.m_s != b.m_s; }
    friend bool operator!=(const CString &a, const char *b) { return !(a == b); }
    friend bool operator<(const CString &a, const CString &b) { return a.m_s < b.m_s; }

    int Compare(const char *s) const { return strcmp(m_s.c_str(), s); }
    int CompareNoCase(const char *s) const { return strcasecmp(m_s.c_str(), s); }
    void Format(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void FormatV(const char *fmt, va_list ap);
    CString Left(int n) const { return CString(m_s.substr(0, std::max(0, std::min(n, GetLength())))); }
    CString Right(int n) const { n = std::max(0, std::min(n, GetLength())); return CString(m_s.substr(m_s.size() - n)); }
    CString Mid(int i) const { return i >= GetLength() ? CString() : CString(m_s.substr(std::max(0, i))); }
    CString Mid(int i, int n) const { return i >= GetLength() ? CString() : CString(m_s.substr(std::max(0, i), std::max(0, n))); }
    int Find(char c, int start = 0) const { auto p = m_s.find(c, start); return p == std::string::npos ? -1 : (int)p; }
    int Find(const char *s, int start = 0) const { auto p = m_s.find(s, start); return p == std::string::npos ? -1 : (int)p; }
    int ReverseFind(char c) const { auto p = m_s.rfind(c); return p == std::string::npos ? -1 : (int)p; }
    void MakeUpper() { for (auto &c : m_s) c = (char)toupper((unsigned char)c); }
    void MakeLower() { for (auto &c : m_s) c = (char)tolower((unsigned char)c); }
    void TrimLeft() { size_t i = 0; while (i < m_s.size() && isspace((unsigned char)m_s[i])) i++; m_s.erase(0, i); }
    void TrimRight() { while (!m_s.empty() && isspace((unsigned char)m_s.back())) m_s.pop_back(); }
    int Replace(const char *from, const char *to);
    int Remove(char c);
    int Insert(int i, char c) { m_s.insert(m_s.begin() + std::min(i, GetLength()), c); return GetLength(); }
    int Delete(int i, int n = 1) { if (i < GetLength()) m_s.erase(i, n); return GetLength(); }
    BOOL LoadString(UINT id) { m_s = LoadRes(id); return !m_s.empty(); }
    char *GetBuffer(int n) { if ((int)m_s.size() < n) m_s.resize(n); m_buf = true; return &m_s[0]; }
    char *GetBufferSetLength(int n) { m_s.resize(n); return &m_s[0]; }
    void ReleaseBuffer(int n = -1) { if (n < 0) n = (int)strlen(m_s.c_str()); m_s.resize(n); m_buf = false; }

    const std::string &str() const { return m_s; }

private:
    static std::string LoadRes(UINT id);
    std::string m_s;
    bool m_buf = false;
};
typedef CString CStringA;

// ======================================================================= geometry
class CSize : public SIZE {
public:
    CSize() { cx = cy = 0; }
    CSize(int x, int y) { cx = x; cy = y; }
    CSize(SIZE s) { cx = s.cx; cy = s.cy; }
    bool operator==(SIZE s) const { return cx == s.cx && cy == s.cy; }
    bool operator!=(SIZE s) const { return !(*this == s); }
    CSize operator+(SIZE s) const { return CSize(cx + s.cx, cy + s.cy); }
    CSize operator-(SIZE s) const { return CSize(cx - s.cx, cy - s.cy); }
};

class CPoint : public POINT {
public:
    CPoint() { x = y = 0; }
    CPoint(int a, int b) { x = a; y = b; }
    CPoint(POINT p) { x = p.x; y = p.y; }
    CPoint(SIZE s) { x = s.cx; y = s.cy; }
    CPoint(LPARAM l) { x = (short)LOWORD(l); y = (short)HIWORD(l); }
    void Offset(int dx, int dy) { x += dx; y += dy; }
    void Offset(POINT p) { x += p.x; y += p.y; }
    bool operator==(POINT p) const { return x == p.x && y == p.y; }
    bool operator!=(POINT p) const { return !(*this == p); }
    CPoint operator+(POINT p) const { return CPoint(x + p.x, y + p.y); }
    CPoint operator-(POINT p) const { return CPoint(x - p.x, y - p.y); }
    CPoint operator+(SIZE s) const { return CPoint(x + s.cx, y + s.cy); }
    CPoint operator-(SIZE s) const { return CPoint(x - s.cx, y - s.cy); }
    CPoint operator-() const { return CPoint(-x, -y); }
    void operator+=(POINT p) { x += p.x; y += p.y; }
    void operator-=(POINT p) { x -= p.x; y -= p.y; }
    void operator+=(SIZE s) { x += s.cx; y += s.cy; }
};

class CRect : public RECT {
public:
    CRect() { left = top = right = bottom = 0; }
    CRect(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
    CRect(const RECT &r) { *(RECT *)this = r; }
    CRect(const RECT *r) { *(RECT *)this = *r; }
    CRect(POINT p, SIZE s) { left = p.x; top = p.y; right = p.x + s.cx; bottom = p.y + s.cy; }
    CRect(POINT a, POINT b) { left = a.x; top = a.y; right = b.x; bottom = b.y; }
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
    CSize Size() const { return CSize(Width(), Height()); }
    CPoint &TopLeft() { return *(CPoint *)this; }
    CPoint &BottomRight() { return *((CPoint *)this + 1); }
    const CPoint &TopLeft() const { return *(const CPoint *)this; }
    const CPoint &BottomRight() const { return *((const CPoint *)this + 1); }
    CPoint CenterPoint() const { return CPoint((left + right) / 2, (top + bottom) / 2); }
    void SetRect(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
    void SetRectEmpty() { left = top = right = bottom = 0; }
    void CopyRect(LPCRECT r) { *(RECT *)this = *r; }
    BOOL IsRectEmpty() const { return Width() <= 0 || Height() <= 0; }
    BOOL PtInRect(POINT p) const { return p.x >= left && p.x < right && p.y >= top && p.y < bottom; }
    void OffsetRect(int dx, int dy) { left += dx; right += dx; top += dy; bottom += dy; }
    void OffsetRect(POINT p) { OffsetRect(p.x, p.y); }
    void OffsetRect(SIZE s) { OffsetRect(s.cx, s.cy); }
    void InflateRect(int dx, int dy) { left -= dx; right += dx; top -= dy; bottom += dy; }
    void DeflateRect(int dx, int dy) { InflateRect(-dx, -dy); }
    void NormalizeRect() { if (left > right) std::swap(left, right); if (top > bottom) std::swap(top, bottom); }
    BOOL IntersectRect(LPCRECT a, LPCRECT b);
    BOOL UnionRect(LPCRECT a, LPCRECT b);
    operator LPRECT() { return this; }
    operator LPCRECT() const { return this; }
    bool operator==(const RECT &r) const { return left == r.left && top == r.top && right == r.right && bottom == r.bottom; }
};

BOOL CopyRect(LPRECT dst, const RECT *src);
BOOL SetRect(LPRECT r, int l, int t, int ri, int b);
BOOL OffsetRect(LPRECT r, int dx, int dy);
BOOL PtInRect(const RECT *r, POINT p);
BOOL IntersectRect(LPRECT d, const RECT *a, const RECT *b);

// ======================================================================= CObject
class CArchive;
struct CRuntimeClass {
    const char *m_lpszClassName;
};
class CObject {
public:
    virtual ~CObject() {}
    virtual void Serialize(CArchive &) {}
};
#define DECLARE_DYNAMIC(c)
#define DECLARE_DYNCREATE(c)
#define DECLARE_SERIAL(c)
#define IMPLEMENT_DYNAMIC(c, b)
#define IMPLEMENT_DYNCREATE(c, b)
#define IMPLEMENT_SERIAL(c, b, v)

// ======================================================================= collections
struct __POSITION {};
typedef __POSITION *POSITION;

class CObList : public CObject {
    struct Node : __POSITION {
        Node *prev, *next;
        CObject *data;
    };

public:
    CObList(int = 10) {}
    ~CObList() { RemoveAll(); }
    int GetCount() const { return m_count; }
    int GetSize() const { return m_count; }
    BOOL IsEmpty() const { return m_count == 0; }
    POSITION GetHeadPosition() const { return m_head; }
    POSITION GetTailPosition() const { return m_tail; }
    CObject *&GetHead() { return m_head->data; }
    CObject *GetHead() const { return m_head->data; }
    CObject *&GetTail() { return m_tail->data; }
    CObject *GetTail() const { return m_tail->data; }
    CObject *&GetNext(POSITION &p) { Node *n = (Node *)p; p = n->next; return n->data; }
    CObject *GetNext(POSITION &p) const { Node *n = (Node *)p; p = n->next; return n->data; }
    CObject *&GetPrev(POSITION &p) { Node *n = (Node *)p; p = n->prev; return n->data; }
    CObject *GetPrev(POSITION &p) const { Node *n = (Node *)p; p = n->prev; return n->data; }
    CObject *&GetAt(POSITION p) { return ((Node *)p)->data; }
    CObject *GetAt(POSITION p) const { return ((Node *)p)->data; }
    void SetAt(POSITION p, CObject *o) { ((Node *)p)->data = o; }
    POSITION AddHead(CObject *o);
    POSITION AddTail(CObject *o);
    void AddTail(CObList *o);
    void AddHead(CObList *o);
    CObject *RemoveHead();
    CObject *RemoveTail();
    void RemoveAt(POSITION p);
    void RemoveAll();
    POSITION InsertBefore(POSITION p, CObject *o);
    POSITION InsertAfter(POSITION p, CObject *o);
    POSITION Find(CObject *o, POSITION after = NULL) const;
    POSITION FindIndex(int i) const;

private:
    CObList(const CObList &) = delete;
    Node *m_head = nullptr, *m_tail = nullptr;
    int m_count = 0;
};

class CStringArray : public CObject {
public:
    int GetSize() const { return (int)m_v.size(); }
    int GetCount() const { return (int)m_v.size(); }
    int GetUpperBound() const { return (int)m_v.size() - 1; }
    void SetSize(int n, int = -1) { m_v.resize(n); }
    CString GetAt(int i) const { return m_v[i]; }
    CString &ElementAt(int i) { return m_v[i]; }
    void SetAt(int i, const char *s) { m_v[i] = s; }
    void SetAtGrow(int i, const char *s) { if (i >= (int)m_v.size()) m_v.resize(i + 1); m_v[i] = s; }
    int Add(const char *s) { m_v.push_back(s); return (int)m_v.size() - 1; }
    void RemoveAt(int i, int n = 1) { m_v.erase(m_v.begin() + i, m_v.begin() + i + n); }
    void RemoveAll() { m_v.clear(); }
    CString &operator[](int i) { return m_v[i]; }
    CString operator[](int i) const { return m_v[i]; }

private:
    std::vector<CString> m_v;
};

// ======================================================================= files
class CException : public CObject {
public:
    virtual ~CException() {}
    void Delete() { delete this; }
    virtual BOOL GetErrorMessage(LPTSTR s, UINT n, UINT * = NULL) { if (n) s[0] = 0; return FALSE; }
};
class CFileException : public CException {
public:
    enum { none, generic, fileNotFound, endOfFile = 14 };
    CFileException(int c = generic) : m_cause(c) {}
    int m_cause;
};
class CArchiveException : public CException {
public:
    enum { none, generic, readOnly, endOfFile, writeOnly, badIndex, badClass, badSchema };
    CArchiveException(int c = generic) : m_cause(c) {}
    int m_cause;
};

class CFile : public CObject {
public:
    enum OpenFlags {
        modeRead = 0x0000, modeWrite = 0x0001, modeReadWrite = 0x0002,
        shareCompat = 0, shareExclusive = 0x0010, shareDenyWrite = 0x0020,
        shareDenyRead = 0x0030, shareDenyNone = 0x0040, modeNoInherit = 0x0080,
        modeCreate = 0x1000, modeNoTruncate = 0x2000, typeText = 0x4000, typeBinary = 0x8000
    };
    enum SeekPosition { begin = 0, current = 1, end = 2 };
    CFile() {}
    CFile(LPCTSTR name, UINT flags) { if (!Open(name, flags)) throw new CFileException(CFileException::fileNotFound); }
    ~CFile() { Close(); }
    virtual BOOL Open(LPCTSTR name, UINT flags, CFileException *e = NULL);
    virtual void Close();
    virtual UINT Read(void *buf, UINT n);
    virtual void Write(const void *buf, UINT n);
    virtual LONG Seek(LONG off, UINT from);
    DWORD GetLength() const;
    DWORD GetPosition() const;
    CString GetFilePath() const { return m_path; }

private:
    FILE *m_f = nullptr;
    CString m_path;
};

class CArchive {
public:
    enum Mode { store = 0, load = 1 };
    CArchive(CFile *f, UINT mode, int = 4096, void * = NULL) : m_file(f), m_mode(mode) {}
    ~CArchive() { Close(); }
    void Close() { m_file = nullptr; }
    void Flush() {}
    BOOL IsLoading() const { return m_mode == load; }
    BOOL IsStoring() const { return m_mode == store; }
    CFile *GetFile() const { return m_file; }
    UINT Read(void *buf, UINT n);
    void Write(const void *buf, UINT n);

    CArchive &operator<<(BYTE v) { Write(&v, 1); return *this; }
    CArchive &operator<<(char v) { Write(&v, 1); return *this; }
    CArchive &operator<<(WORD v) { Write(&v, 2); return *this; }
    CArchive &operator<<(short v) { Write(&v, 2); return *this; }
    CArchive &operator<<(int v) { LONG l = v; Write(&l, 4); return *this; }
    CArchive &operator<<(DWORD v) { Write(&v, 4); return *this; }
    CArchive &operator<<(float v) { Write(&v, 4); return *this; }
    CArchive &operator<<(double v) { Write(&v, 8); return *this; }
    CArchive &operator<<(const CString &s);
    CArchive &operator<<(POINT p) { *this << (int)p.x << (int)p.y; return *this; }
    CArchive &operator<<(SIZE s) { *this << (int)s.cx << (int)s.cy; return *this; }

    CArchive &operator>>(BYTE &v) { Read(&v, 1); return *this; }
    CArchive &operator>>(char &v) { Read(&v, 1); return *this; }
    CArchive &operator>>(WORD &v) { Read(&v, 2); return *this; }
    CArchive &operator>>(short &v) { Read(&v, 2); return *this; }
    CArchive &operator>>(int &v) { LONG l; Read(&l, 4); v = l; return *this; }
    CArchive &operator>>(DWORD &v) { Read(&v, 4); return *this; }
    CArchive &operator>>(float &v) { Read(&v, 4); return *this; }
    CArchive &operator>>(double &v) { Read(&v, 8); return *this; }
    CArchive &operator>>(CString &s);
    CArchive &operator>>(POINT &p) { int a, b; *this >> a >> b; p.x = a; p.y = b; return *this; }
    CArchive &operator>>(SIZE &s) { int a, b; *this >> a >> b; s.cx = a; s.cy = b; return *this; }

private:
    CFile *m_file;
    UINT m_mode;
};

// ======================================================================= GDI
struct ShimBitmap {
    SDL_Surface *surf = nullptr; // 32-bit XRGB
    bool mono = false;           // created as a 1bpp bitmap
    int refs = 1;
};

class CGdiObject : public CObject {
public:
    virtual ~CGdiObject() {}
    void *m_hObject = nullptr;
    operator void *() const { return m_hObject; }
    void *GetSafeHandle() const { return this ? m_hObject : nullptr; }
    virtual BOOL DeleteObject();
    BOOL Attach(void *h) { m_hObject = h; return h != nullptr; }
    void *Detach() { void *h = m_hObject; m_hObject = nullptr; return h; }
};

class CBitmap : public CGdiObject {
public:
    CBitmap() {}
    ~CBitmap() { DeleteObject(); }
    operator HBITMAP() const { return (HBITMAP)m_hObject; }
    BOOL LoadBitmap(UINT id);
    BOOL LoadBitmap(LPCTSTR name);
    BOOL LoadOEMBitmap(UINT id);
    BOOL CreateBitmap(int w, int h, UINT planes, UINT bpp, const void *bits);
    BOOL CreateCompatibleBitmap(CDC *dc, int w, int h);
    int GetBitmap(BITMAP *bm);
    CSize GetBitmapDimension() const;
    static CBitmap *FromHandle(HBITMAP h);
    BOOL DeleteObject() override;
    bool m_temp = false;
};

class CPalette : public CGdiObject {
public:
    BOOL CreatePalette(LOGPALETTE *) { return TRUE; }
    static CPalette *FromHandle(HPALETTE) { static CPalette p; return &p; }
};

class CFont : public CGdiObject {
public:
    BOOL CreatePointFont(int pt10, LPCTSTR face, CDC * = NULL);
    operator HFONT() const { return (HFONT)m_hObject; }
};

class CBrush : public CGdiObject {
public:
    CBrush() {}
    CBrush(COLORREF c) { CreateSolidBrush(c); }
    BOOL CreateSolidBrush(COLORREF c) { m_color = c; m_hObject = this; return TRUE; }
    COLORREF m_color = 0;
};

class CPen : public CGdiObject {
public:
    CPen() {}
    CPen(int style, int w, COLORREF c) { CreatePen(style, w, c); }
    BOOL CreatePen(int, int, COLORREF c) { m_color = c; m_hObject = this; return TRUE; }
    COLORREF m_color = 0;
};

class CRgn : public CGdiObject {};

class CWnd;
class CDC : public CObject {
public:
    CDC() {}
    virtual ~CDC();
    HDC m_hDC = nullptr;
    HDC m_hAttribDC = nullptr;
    HDC GetSafeHdc() const { return m_hDC; }
    operator HDC() const { return m_hDC; }
    static CDC *FromHandle(HDC h) { return h; }

    BOOL CreateCompatibleDC(CDC *dc);
    BOOL DeleteDC();
    CBitmap *SelectObject(CBitmap *b);
    HGDIOBJ SelectObject(HBITMAP b);
    CFont *SelectObject(CFont *f);
    CPen *SelectObject(CPen *p);
    CBrush *SelectObject(CBrush *b);
    CGdiObject *SelectStockObject(int obj);
    CPalette *SelectPalette(CPalette *p, BOOL) { return p; }
    UINT RealizePalette() { return 0; }

    COLORREF SetTextColor(COLORREF c) { COLORREF o = m_text; m_text = c; return o; }
    COLORREF GetTextColor() const { return m_text; }
    COLORREF SetBkColor(COLORREF c) { COLORREF o = m_bk; m_bk = c; return o; }
    COLORREF GetBkColor() const { return m_bk; }
    int SetBkMode(int m) { int o = m_bkMode; m_bkMode = m; return o; }
    int SetMapMode(int) { return MM_TEXT; }
    CPoint SetViewportOrg(int x, int y) { CPoint o = m_org; m_org = CPoint(x, y); return o; }
    CPoint SetViewportOrg(POINT p) { return SetViewportOrg(p.x, p.y); }
    CPoint GetViewportOrg() const { return m_org; }
    CPoint OffsetViewportOrg(int dx, int dy) { CPoint o = m_org; m_org.Offset(dx, dy); return o; }
    int GetClipBox(LPRECT r) const;
    int IntersectClipRect(int l, int t, int r, int b);
    int IntersectClipRect(LPCRECT r) { return IntersectClipRect(r->left, r->top, r->right, r->bottom); }

    void FillSolidRect(int x, int y, int w, int h, COLORREF c);
    void FillSolidRect(LPCRECT r, COLORREF c) { FillSolidRect(r->left, r->top, r->right - r->left, r->bottom - r->top, c); }
    void FillRect(LPCRECT r, CBrush *b) { FillSolidRect(r, b ? b->m_color : 0); }
    void FrameRect(LPCRECT r, CBrush *b);
    void Draw3dRect(int x, int y, int w, int h, COLORREF tl, COLORREF br);
    void Draw3dRect(LPCRECT r, COLORREF tl, COLORREF br) { Draw3dRect(r->left, r->top, r->right - r->left, r->bottom - r->top, tl, br); }
    void DrawFocusRect(LPCRECT r);
    BOOL Rectangle(int l, int t, int r, int b);
    BOOL Rectangle(LPCRECT r) { return Rectangle(r->left, r->top, r->right, r->bottom); }
    CPoint MoveTo(int x, int y) { CPoint o = m_pen; m_pen = CPoint(x, y); return o; }
    CPoint MoveTo(POINT p) { return MoveTo(p.x, p.y); }
    BOOL LineTo(int x, int y);
    BOOL LineTo(POINT p) { return LineTo(p.x, p.y); }
    COLORREF SetPixel(int x, int y, COLORREF c);
    COLORREF SetPixel(POINT p, COLORREF c) { return SetPixel(p.x, p.y, c); }
    COLORREF GetPixel(int x, int y) const;
    COLORREF GetPixel(POINT p) const { return GetPixel(p.x, p.y); }

    BOOL BitBlt(int x, int y, int w, int h, CDC *src, int sx, int sy, DWORD rop);
    BOOL StretchBlt(int x, int y, int w, int h, CDC *src, int sx, int sy, int sw, int sh, DWORD rop);
    BOOL PatBlt(int x, int y, int w, int h, DWORD rop);
    BOOL DrawState(CPoint pt, CSize sz, HBITMAP bmp, UINT flags, HBRUSH = NULL);
    BOOL DrawState(CPoint pt, CSize sz, CBitmap *bmp, UINT flags, CBrush * = NULL);
    BOOL DrawState(CPoint pt, CSize sz, LPCTSTR text, UINT flags, BOOL prefix = TRUE, int n = 0, CBrush * = NULL);
    BOOL DrawIcon(int x, int y, HICON icon);
    BOOL DrawIcon(POINT p, HICON icon) { return DrawIcon(p.x, p.y, icon); }

    BOOL TextOut(int x, int y, const CString &s) { return TextOut(x, y, s, s.GetLength()); }
    BOOL TextOut(int x, int y, LPCTSTR s, int n);
    BOOL ExtTextOut(int x, int y, UINT opts, LPCRECT r, const CString &s, LPINT dx);
    BOOL ExtTextOut(int x, int y, UINT opts, LPCRECT r, LPCTSTR s, UINT n, LPINT dx);
    int DrawText(const CString &s, LPRECT r, UINT fmt) { return DrawText(s, s.GetLength(), r, fmt); }
    int DrawText(LPCTSTR s, int n, LPRECT r, UINT fmt);
    CSize GetTextExtent(const CString &s) const { return GetTextExtent(s, s.GetLength()); }
    CSize GetTextExtent(LPCTSTR s, int n) const;
    CSize GetOutputTextExtent(const CString &s) const { return GetTextExtent(s); }
    BOOL GetTextMetrics(LPTEXTMETRIC tm) const;

    // ---- shim internals
    SDL_Surface *Target() const;
    void InitForWindow(CWnd *w, bool clientOnly);
    CWnd *m_wnd = nullptr;
    HBITMAP m_bmp = nullptr;         // bitmap selected into a memory DC
    CBitmap *m_bmpObj = nullptr;     // CBitmap wrapper last selected
    ShimFont *m_font = nullptr;
    CFont *m_fontObj = nullptr;
    COLORREF m_text = 0;
    COLORREF m_bk = 0xFFFFFF;
    int m_bkMode = OPAQUE;
    COLORREF m_penColor = 0;
    COLORREF m_brushColor = 0xFFFFFF;
    bool m_nullBrush = false;
    CPoint m_org;                    // viewport origin (logical 0,0 in target pixels)
    CRect m_clip;                    // clip rectangle in target pixels
    CPoint m_pen;
    bool m_memory = false;
};
class CPaintDC : public CDC {
public:
    explicit CPaintDC(CWnd *w);
    ~CPaintDC();
};
class CClientDC : public CDC {
public:
    explicit CClientDC(CWnd *w);
    ~CClientDC();
};
class CWindowDC : public CDC {
public:
    explicit CWindowDC(CWnd *w);
    ~CWindowDC();
};

class CImageList : public CObject {
public:
    CImageList() {}
    ~CImageList();
    BOOL Create(UINT bitmapId, int cx, int grow, COLORREF mask);
    BOOL Create(LPCTSTR bitmapId, int cx, int grow, COLORREF mask) { return Create((UINT)(uintptr_t)bitmapId, cx, grow, mask); }
    BOOL Create(int cx, int cy, UINT flags, int initial, int grow);
    int Add(CBitmap *bmp, COLORREF mask);
    int Add(CBitmap *bmp, CBitmap *mask);
    int AddFlipped(int i, BOOL h, BOOL v); // shim extension: mirrored copy of image i
    int GetImageCount() const { return m_count; }
    BOOL Draw(CDC *dc, int i, POINT pt, UINT style);
    BOOL DrawIndirect(IMAGELISTDRAWPARAMS *p);
    BOOL DrawIndirect(CDC *dc, int i, POINT pt, SIZE sz, POINT origin, UINT style = ILD_NORMAL,
                      DWORD rop = SRCCOPY, COLORREF bk = CLR_DEFAULT, COLORREF fg = CLR_DEFAULT);
    COLORREF SetBkColor(COLORREF c) { COLORREF o = m_bkColor; m_bkColor = c; return o; }
    BOOL DeleteImageList();
    HIMAGELIST GetSafeHandle() const { return (HIMAGELIST)this; }
    operator HIMAGELIST() const { return (HIMAGELIST)this; }
    int Width() const { return m_cx; }
    int Height() const { return m_cy; }

private:
    void Append(SDL_Surface *s, COLORREF mask, bool useMask);
    SDL_Surface *m_surf = nullptr; // images side by side, ARGB with alpha = mask
    int m_cx = 0, m_cy = 0, m_count = 0;
    COLORREF m_bkColor = CLR_NONE;
};

// ======================================================================= menus
struct ShimMenu {
    struct Item { CString text; UINT id; bool grayed = false; };
    std::vector<Item> items;
};
class CMenu : public CObject {
public:
    CMenu() {}
    ~CMenu();
    BOOL LoadMenu(UINT id);
    BOOL CreatePopupMenu();
    BOOL AppendMenu(UINT flags, UINT_PTR id = 0, LPCTSTR text = NULL);
    CMenu *GetSubMenu(int pos);
    BOOL TrackPopupMenu(UINT flags, int x, int y, CWnd *wnd, LPCRECT = NULL);
    BOOL DestroyMenu();
    HMENU m_hMenu = nullptr;
    operator HMENU() const { return m_hMenu; }
};

// ======================================================================= message maps
class CCmdTarget;
typedef void (CCmdTarget::*AFX_PMSG)();
enum AfxSig {
    AfxSig_end = 0,
    AfxSig_vv,        // void ()
    AfxSig_is,        // int (LPCREATESTRUCT)
    AfxSig_bHELPINFO, // BOOL (HELPINFO*)
    AfxSig_vOWNER,    // void (int, LPDRAWITEMSTRUCT)
    AfxSig_vwl,       // void (UINT, LPARAM)
    AfxSig_vwp,       // void (UINT, CPoint)
    AfxSig_hv,        // HCURSOR ()
    AfxSig_vNMHDRpl,  // void (NMHDR*, LRESULT*)
    AfxSig_bNMHDRpl,  // BOOL (UINT, NMHDR*, LRESULT*)
    AfxSig_lwl,       // LRESULT (WPARAM, LPARAM)
    AfxSig_vwwW,      // void (UINT, UINT, CScrollBar*)  (scroll)
    AfxSig_vwww,      // void (UINT, UINT, UINT) (keys)
    AfxSig_vw,        // void (UINT)
};
struct AFX_MSGMAP_ENTRY {
    UINT nMessage;
    UINT nCode;
    UINT nID;
    UINT nLastID;
    int nSig;
    AFX_PMSG pfn;
};
struct AFX_MSGMAP {
    const AFX_MSGMAP *(*pfnGetBaseMap)();
    const AFX_MSGMAP_ENTRY *lpEntries;
};

#define DECLARE_MESSAGE_MAP()                          \
protected:                                             \
    static const AFX_MSGMAP *GetThisMessageMap();      \
    const AFX_MSGMAP *GetMessageMap() const override;

#define BEGIN_MESSAGE_MAP(theClass, baseClass)                                         \
    const AFX_MSGMAP *theClass::GetMessageMap() const { return GetThisMessageMap(); } \
    const AFX_MSGMAP *theClass::GetThisMessageMap() {                                  \
        typedef theClass ThisClass;                                                    \
        typedef baseClass TheBaseClass;                                                \
        static const AFX_MSGMAP_ENTRY _messageEntries[] = {

#define END_MESSAGE_MAP()                                                    \
    {0, 0, 0, 0, AfxSig_end, (AFX_PMSG)0}                                   \
    }                                                                        \
    ;                                                                        \
    static const AFX_MSGMAP messageMap = {&TheBaseClass::GetThisMessageMap, \
                                          &_messageEntries[0]};              \
    return &messageMap;                                                      \
    }

#define AFX_PFN(type, fn) ((AFX_PMSG)(static_cast<type>(&ThisClass::fn)))
#define ON_WM_PAINT() {WM_PAINT, 0, 0, 0, AfxSig_vv, AFX_PFN(void (CWnd::*)(), OnPaint)},
#define ON_WM_CREATE() {WM_CREATE, 0, 0, 0, AfxSig_is, AFX_PFN(int (CWnd::*)(LPCREATESTRUCT), OnCreate)},
#define ON_WM_DESTROY() {WM_DESTROY, 0, 0, 0, AfxSig_vv, AFX_PFN(void (CWnd::*)(), OnDestroy)},
#define ON_WM_CLOSE() {WM_CLOSE, 0, 0, 0, AfxSig_vv, AFX_PFN(void (CWnd::*)(), OnClose)},
#define ON_WM_HELPINFO() {WM_HELP, 0, 0, 0, AfxSig_bHELPINFO, AFX_PFN(BOOL (CWnd::*)(HELPINFO *), OnHelpInfo)},
#define ON_WM_DRAWITEM() {WM_DRAWITEM, 0, 0, 0, AfxSig_vOWNER, AFX_PFN(void (CWnd::*)(int, LPDRAWITEMSTRUCT), OnDrawItem)},
#define ON_WM_SYSCOMMAND() {WM_SYSCOMMAND, 0, 0, 0, AfxSig_vwl, AFX_PFN(void (CWnd::*)(UINT, LPARAM), OnSysCommand)},
#define ON_WM_LBUTTONDOWN() {WM_LBUTTONDOWN, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnLButtonDown)},
#define ON_WM_LBUTTONUP() {WM_LBUTTONUP, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnLButtonUp)},
#define ON_WM_LBUTTONDBLCLK() {WM_LBUTTONDBLCLK, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnLButtonDblClk)},
#define ON_WM_RBUTTONDOWN() {WM_RBUTTONDOWN, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnRButtonDown)},
#define ON_WM_RBUTTONUP() {WM_RBUTTONUP, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnRButtonUp)},
#define ON_WM_MOUSEMOVE() {WM_MOUSEMOVE, 0, 0, 0, AfxSig_vwp, AFX_PFN(void (CWnd::*)(UINT, CPoint), OnMouseMove)},
#define ON_WM_QUERYDRAGICON() {WM_QUERYDRAGICON, 0, 0, 0, AfxSig_hv, AFX_PFN(HCURSOR (CWnd::*)(), OnQueryDragIcon)},
#define ON_WM_TIMER() {WM_TIMER, 0, 0, 0, AfxSig_vw, AFX_PFN(void (CWnd::*)(UINT_PTR), OnTimer)},
#define ON_WM_KEYDOWN() {WM_KEYDOWN, 0, 0, 0, AfxSig_vwww, AFX_PFN(void (CWnd::*)(UINT, UINT, UINT), OnKeyDown)},
#define ON_COMMAND(id, fn) {WM_COMMAND, 0, (UINT)(id), (UINT)(id), AfxSig_vv, AFX_PFN(void (CCmdTarget::*)(), fn)},
#define ON_COMMAND_RANGE(a, b, fn) {WM_COMMAND, 0, (UINT)(a), (UINT)(b), AfxSig_vw, AFX_PFN(void (CCmdTarget::*)(UINT), fn)},
#define ON_CONTROL(code, id, fn) {WM_COMMAND, (UINT)(code), (UINT)(id), (UINT)(id), AfxSig_vv, AFX_PFN(void (CCmdTarget::*)(), fn)},
#define ON_BN_CLICKED(id, fn) ON_CONTROL(BN_CLICKED, id, fn)
#define ON_BN_DOUBLECLICKED(id, fn) ON_CONTROL(BN_DOUBLECLICKED, id, fn)
#define ON_CBN_SELCHANGE(id, fn) ON_CONTROL(CBN_SELCHANGE, id, fn)
#define ON_LBN_SELCHANGE(id, fn) ON_CONTROL(LBN_SELCHANGE, id, fn)
#define ON_LBN_DBLCLK(id, fn) ON_CONTROL(LBN_DBLCLK, id, fn)
#define ON_EN_KILLFOCUS(id, fn) ON_CONTROL(EN_KILLFOCUS, id, fn)
#define ON_EN_CHANGE(id, fn) ON_CONTROL(EN_CHANGE, id, fn)
#define ON_NOTIFY(code, id, fn) {WM_NOTIFY, (UINT)(code), (UINT)(id), (UINT)(id), AfxSig_vNMHDRpl, AFX_PFN(void (CCmdTarget::*)(NMHDR *, LRESULT *), fn)},
#define ON_NOTIFY_EX(code, id, fn) {WM_NOTIFY, (UINT)(code), (UINT)(id), (UINT)(id), AfxSig_bNMHDRpl, AFX_PFN(BOOL (CCmdTarget::*)(UINT, NMHDR *, LRESULT *), fn)},
#define ON_MESSAGE(msg, fn) ShimMsgEntry((UINT)(msg), &ThisClass::fn),

template <class T>
AFX_MSGMAP_ENTRY ShimMsgEntry(UINT msg, LRESULT (T::*fn)(WPARAM, LPARAM)) {
    return {msg, 0, 0, 0, AfxSig_lwl, (AFX_PMSG)fn};
}
template <class T>
AFX_MSGMAP_ENTRY ShimMsgEntry(UINT msg, void (T::*fn)()) {
    return {msg, 0, 0, 0, AfxSig_vv, (AFX_PMSG)fn};
}

class CCmdTarget : public CObject {
public:
    virtual ~CCmdTarget() {}
    static const AFX_MSGMAP *GetThisMessageMap();
    virtual const AFX_MSGMAP *GetMessageMap() const;
};

// ======================================================================= windows
class CDataExchange;
class CScrollBar;

class CWnd : public CCmdTarget {
public:
    CWnd();
    virtual ~CWnd();
    HWND m_hWnd = nullptr;
    operator HWND() const { return m_hWnd; }
    HWND GetSafeHwnd() const { return this ? m_hWnd : nullptr; }
    static CWnd *FromHandle(HWND h) { return h; }
    static CWnd *FromHandlePermanent(HWND h) { return h; }
    static CWnd *GetActiveWindow();
    static CWnd *GetFocus();
    static CWnd *GetDesktopWindow();

    virtual BOOL Create(LPCTSTR cls, LPCTSTR name, DWORD style, const RECT &r, CWnd *parent, UINT id, void * = NULL);
    virtual BOOL CreateEx(DWORD ex, LPCTSTR cls, LPCTSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU idOrMenu, LPVOID param = NULL);
    BOOL CreateEx(DWORD ex, LPCTSTR cls, LPCTSTR name, DWORD style, const RECT &r, CWnd *parent, UINT id, LPVOID param = NULL);
    virtual BOOL PreCreateWindow(CREATESTRUCT &cs);
    virtual BOOL DestroyWindow();
    virtual void PostNcDestroy() {}
    virtual BOOL PreTranslateMessage(MSG *msg);
    virtual LRESULT WindowProc(UINT msg, WPARAM wp, LPARAM lp);
    virtual BOOL OnWndMsg(UINT msg, WPARAM wp, LPARAM lp, LRESULT *result);
    virtual LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp);
    virtual BOOL OnCommand(WPARAM wp, LPARAM lp);
    virtual BOOL OnNotify(WPARAM wp, LPARAM lp, LRESULT *result);
    virtual void DoDataExchange(CDataExchange *) {}
    virtual BOOL OnToolHitTest_(CPoint) { return FALSE; }
    virtual void CopyStateFrom(CWnd *src);   // used by DDX_Control to "subclass"
    virtual const char *ShimClass() const { return "Wnd"; }

    LRESULT SendMessage(UINT msg, WPARAM wp = 0, LPARAM lp = 0);
    BOOL PostMessage(UINT msg, WPARAM wp = 0, LPARAM lp = 0);
    BOOL UpdateData(BOOL save = TRUE);

    // message handlers (default behaviour)
    afx_msg void OnPaint();
    afx_msg int OnCreate(LPCREATESTRUCT cs);
    afx_msg void OnDestroy();
    afx_msg void OnClose();
    afx_msg BOOL OnHelpInfo(HELPINFO *hi);
    afx_msg void OnDrawItem(int id, LPDRAWITEMSTRUCT dis);
    afx_msg void OnSysCommand(UINT id, LPARAM lp);
    afx_msg void OnLButtonDown(UINT flags, CPoint pt);
    afx_msg void OnLButtonUp(UINT flags, CPoint pt);
    afx_msg void OnLButtonDblClk(UINT flags, CPoint pt);
    afx_msg void OnRButtonDown(UINT flags, CPoint pt);
    afx_msg void OnRButtonUp(UINT flags, CPoint pt);
    afx_msg void OnMouseMove(UINT flags, CPoint pt);
    afx_msg HCURSOR OnQueryDragIcon();
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnKeyDown(UINT ch, UINT rep, UINT flags);

    // geometry
    void GetClientRect(LPRECT r) const;
    void GetWindowRect(LPRECT r) const;
    void ClientToScreen(LPPOINT p) const;
    void ClientToScreen(LPRECT r) const;
    void ScreenToClient(LPPOINT p) const;
    void ScreenToClient(LPRECT r) const;
    void MapWindowPoints(CWnd *to, LPPOINT p, UINT n) const;
    void MapWindowPoints(CWnd *to, LPRECT r) const;
    void MoveWindow(int x, int y, int w, int h, BOOL repaint = TRUE);
    void MoveWindow(LPCRECT r, BOOL repaint = TRUE) { MoveWindow(r->left, r->top, r->right - r->left, r->bottom - r->top, repaint); }
    BOOL SetWindowPos(const CWnd *after, int x, int y, int w, int h, UINT flags);
    void CenterWindow(CWnd *alt = NULL);

    // state
    BOOL ShowWindow(int cmd);
    BOOL IsWindowVisible() const;
    BOOL EnableWindow(BOOL enable = TRUE);
    BOOL IsWindowEnabled() const { return !(m_style & WS_DISABLED); }
    BOOL IsIconic() const { return FALSE; }
    BOOL IsZoomed() const { return FALSE; }
    void SetWindowText(LPCTSTR s);
    void GetWindowText(CString &s) const { s = m_text; }
    int GetWindowText(LPTSTR s, int n) const;
    int GetWindowTextLength() const { return m_text.GetLength(); }
    void SetFont(CFont *f, BOOL redraw = TRUE);
    CFont *GetFont() const;
    DWORD GetStyle() const { return m_style; }
    DWORD GetExStyle() const { return m_exStyle; }
    BOOL ModifyStyle(DWORD remove, DWORD add, UINT = 0) { m_style = (m_style & ~remove) | add; Invalidate(); return TRUE; }
    int GetDlgCtrlID() const { return m_id; }
    int SetDlgCtrlID(int id) { int o = m_id; m_id = id; return o; }
    CWnd *GetParent() const { return m_parent; }
    CWnd *GetOwner() const { return m_owner ? m_owner : m_parent; }
    CWnd *GetTopLevelParent() const;
    CWnd *GetDlgItem(int id) const;
    void SetDlgItemText(int id, LPCTSTR s);
    int GetDlgItemText(int id, CString &s) const;
    void SetDlgItemInt(int id, UINT v, BOOL sign = TRUE);
    UINT GetDlgItemInt(int id, BOOL *ok = NULL, BOOL sign = TRUE) const;
    void CheckDlgButton(int id, UINT check);
    UINT IsDlgButtonChecked(int id) const;
    void CheckRadioButton(int first, int last, int check);
    int GetCheckedRadioButton(int first, int last);
    CWnd *SetFocus();
    HICON SetIcon(HICON icon, BOOL big) { return icon; }
    CMenu *GetSystemMenu(BOOL) { return nullptr; }
    BOOL SetForegroundWindow();
    void BringWindowToTop();
    CWnd *SetActiveWindow();
    CWnd *SetCapture();
    BOOL EnableToolTips(BOOL enable = TRUE) { m_tooltips = enable != 0; return TRUE; }
    void WinHelp(DWORD data, UINT cmd = HELP_CONTEXT);

    // painting
    void Invalidate(BOOL erase = TRUE);
    void InvalidateRect(LPCRECT r, BOOL erase = TRUE);
    void ValidateRect(LPCRECT) {}
    void UpdateWindow();
    BOOL RedrawWindow(LPCRECT r = NULL, CRgn * = NULL, UINT flags = RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
    CDC *GetDC();
    CDC *GetWindowDC();
    int ReleaseDC(CDC *dc);

    // ---- shim internals
    CWnd *m_parent = nullptr;           // child windows: parent; popups: owner
    CWnd *m_owner = nullptr;
    std::vector<CWnd *> m_children;     // in z-order, bottom first
    CRect m_rect;                       // window rect, relative to parent client (desktop for top-levels)
    CRect m_nc;                         // non-client insets (left, top, right, bottom)
    DWORD m_style = 0, m_exStyle = 0;
    int m_id = 0;
    CString m_text;
    SDL_Surface *m_surf = nullptr;      // whole window, non-client included
    bool m_needPaint = false;
    bool m_tooltips = false;
    bool m_topLevel = false;
    bool m_destroying = false;
    ShimFont *m_font = nullptr;
    COLORREF m_bgColor = 0xC0C0C0;      // background used by WM_ERASEBKGND
    bool m_noErase = false;
    bool m_inDtor = false;              // being destroyed by ~CWnd: skip PostNcDestroy
    bool m_autoDelete = false;          // created by the shim (dialog template): delete on destroy
    bool m_noActivate = false;          // popups (drop-down lists, menus) never become active
    bool m_captureKeys = false; // while it has the capture, keys go straight to it (popup menus)
    CWnd *m_lastFocus = nullptr;        // top-levels: focus to restore on activation
    CDC *m_clientDC = nullptr;          // returned by GetDC()
    // scroll bars (shim drawn)
    struct ScrollInfo { int pos = 0, page = 0, max = 0; bool shown = false; } m_vs, m_hs;

    void ShimCreate(CWnd *parent, const CRect &r, DWORD style, DWORD ex, int id, LPCTSTR text);
    void ShimResize(int w, int h);
    void ShimUpdateNC();
    CRect ShimClientRect() const;            // client area in window-surface coordinates
    CPoint ShimScreenOrigin() const;         // window origin in desktop coordinates
    void ShimPaintNow();
    void ShimPaintTree();
    void ShimDrawNC();
    void ShimComposite(SDL_Surface *dst, int x, int y);
    CWnd *ShimChildAt(CPoint clientPt);
    virtual void ShimNcMouse(UINT msg, CPoint windowPt) {}
    void ShimSetScroll(int bar, int max, int page, int pos);
    bool ShimScrollHit(UINT msg, CPoint windowPt);

protected:
    friend class CDialog;
    friend struct ShimApp;
public:
    static const AFX_MSGMAP *GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override;
};

typedef CWnd CFrameWnd;

// ======================================================================= dialogs
class CDataExchange {
public:
    CDataExchange(CWnd *dlg, BOOL save) : m_pDlgWnd(dlg), m_bSaveAndValidate(save) {}
    CWnd *m_pDlgWnd;
    BOOL m_bSaveAndValidate;
    void Fail() { m_failed = true; }
    bool m_failed = false;
    HWND PrepareCtrl(int id) { return m_pDlgWnd->GetDlgItem(id); }
    HWND PrepareEditCtrl(int id) { return m_pDlgWnd->GetDlgItem(id); }
};
void DDX_Control(CDataExchange *dx, int id, CWnd &ctrl);
void DDX_Text(CDataExchange *dx, int id, CString &v);
void DDX_Text(CDataExchange *dx, int id, int &v);
void DDX_Text(CDataExchange *dx, int id, UINT &v);
void DDX_Text(CDataExchange *dx, int id, long &v);
void DDX_Text(CDataExchange *dx, int id, double &v);
void DDX_Check(CDataExchange *dx, int id, int &v);
void DDX_Radio(CDataExchange *dx, int id, int &v);
void DDX_CBIndex(CDataExchange *dx, int id, int &v);
void DDX_LBIndex(CDataExchange *dx, int id, int &v);
void DDV_MaxChars(CDataExchange *dx, CString const &v, int n);
void DDV_MinMaxInt(CDataExchange *dx, int v, int lo, int hi);

class CDialog : public CWnd {
public:
    CDialog() {}
    CDialog(UINT idTemplate, CWnd *parent = NULL) : m_idTemplate(idTemplate), m_pParentWnd(parent) {}
    CDialog(LPCTSTR tmpl, CWnd *parent = NULL) : m_idTemplate((UINT)(uintptr_t)tmpl), m_pParentWnd(parent) {}
    virtual INT_PTR DoModal();
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    virtual void OnCancel();
    void EndDialog(int result);
    BOOL Create(UINT idTemplate, CWnd *parent = NULL);
    void NextDlgCtrl();
    void PrevDlgCtrl();
    void GotoDlgCtrl(CWnd *w) { if (w) w->SetFocus(); }
    void SetDefID(UINT id) { m_defId = id; }
    DWORD GetDefID() const { return m_defId; }
    void MapDialogRect(LPRECT r) const;
    BOOL PreTranslateMessage(MSG *msg) override;
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    const char *ShimClass() const override { return "Dialog"; }

    UINT m_idTemplate = 0;
    UINT m_nIDHelp = 0;
    CWnd *m_pParentWnd = nullptr;
    LPCTSTR m_lpszTemplateName = nullptr;

    // ---- shim internals
    bool ShimCreateFromTemplate(CWnd *owner);
    bool m_modal = false;
    bool m_ended = false;
    int m_result = IDCANCEL;
    UINT m_defId = IDOK;
    // template-less dialogs (message box, file dialog)
    virtual bool ShimBuild(CWnd *owner) { return false; }

    static const AFX_MSGMAP *GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override;
};

class CFileDialog : public CDialog {
public:
    CFileDialog(BOOL open, LPCTSTR defExt = NULL, LPCTSTR fileName = NULL, DWORD flags = 0,
                LPCTSTR filter = NULL, CWnd *parent = NULL);
    INT_PTR DoModal() override;
    CString GetPathName() const { return m_path; }
    CString GetFileName() const;
    CString GetFileExt() const;
    struct { DWORD Flags; LPCTSTR lpstrInitialDir; LPCTSTR lpstrTitle; } m_ofn{};
    BOOL m_bOpenFileDialog;
    CString m_path, m_defExt, m_fileName;
};
#define OFN_HIDEREADONLY 0x0004
#define OFN_OVERWRITEPROMPT 0x0002
#define OFN_FILEMUSTEXIST 0x1000
#define OFN_PATHMUSTEXIST 0x0800

// ======================================================================= controls
class CButton : public CWnd {
public:
    BOOL Create(LPCTSTR text, DWORD style, const RECT &r, CWnd *parent, UINT id);
    using CWnd::Create;
    virtual void DrawItem(LPDRAWITEMSTRUCT dis) {}
    int GetCheck() const { return m_check; }
    void SetCheck(int c);
    UINT GetState() const { return (m_check ? BST_CHECKED : 0) | (m_pressed ? 0x0004 : 0); }
    void SetState(BOOL pressed) { m_pressed = pressed != 0; Invalidate(); }
    UINT GetButtonStyle() const { return m_style & BS_TYPEMASK; }
    void SetButtonStyle(UINT s, BOOL redraw = TRUE);
    HBITMAP SetBitmap(HBITMAP b) { HBITMAP o = m_hBmp; m_hBmp = b; Invalidate(); return o; }
    HBITMAP GetBitmap() const { return m_hBmp; }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "Button"; }

    int m_check = 0;
    bool m_pressed = false;
    bool m_hot = false;
    HBITMAP m_hBmp = nullptr;
    void ShimClick();
};

class CBitmapButton : public CButton {
public:
    BOOL LoadBitmaps(UINT up, UINT down = 0, UINT focus = 0, UINT disabled = 0);
    BOOL LoadBitmaps(LPCTSTR up, LPCTSTR down = NULL, LPCTSTR focus = NULL, LPCTSTR disabled = NULL);
    void SizeToContent();
    void DrawItem(LPDRAWITEMSTRUCT dis) override;
    CBitmap m_bitmap, m_bitmapSel, m_bitmapFocus, m_bitmapDisabled;
};

class CStatic : public CWnd {
public:
    BOOL Create(LPCTSTR text, DWORD style, const RECT &r, CWnd *parent, UINT id = 0xffff);
    using CWnd::Create;
    HBITMAP SetBitmap(HBITMAP b);
    HBITMAP GetBitmap() const { return m_bitmap; }
    HICON SetIcon(HICON i) { return SetBitmap(i); }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "Static"; }
    HBITMAP m_bitmap = nullptr;
};

class CEdit : public CWnd {
public:
    void SetSel(int a, int b, BOOL = FALSE) { m_selA = a; m_selB = b; Invalidate(); }
    void LimitText(int n) { m_limit = n; }
    void SetLimitText(int n) { m_limit = n; }
    void ReplaceSel(LPCTSTR s, BOOL = FALSE);
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "Edit"; }
    int m_caret = 0, m_selA = 0, m_selB = -1, m_limit = 0, m_scroll = 0;
};

class CComboBox : public CWnd {
public:
    int AddString(LPCTSTR s);
    int InsertString(int i, LPCTSTR s);
    int DeleteString(UINT i);
    void ResetContent();
    int GetCount() const { return (int)m_items.size(); }
    int GetCurSel() const { return m_sel; }
    int SetCurSel(int i);
    int GetLBText(int i, LPTSTR s) const;
    void GetLBText(int i, CString &s) const;
    int GetLBTextLen(int i) const { return m_items[i].text.GetLength(); }
    int FindStringExact(int start, LPCTSTR s) const;
    int SelectString(int start, LPCTSTR s);
    int SetItemData(int i, DWORD_PTR d) { m_items[i].data = d; return 0; }
    DWORD_PTR GetItemData(int i) const { return m_items[i].data; }
    void ShowDropDown(BOOL show = TRUE);
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "ComboBox"; }
    struct Item { CString text; DWORD_PTR data = 0; };
    std::vector<Item> m_items;
    int m_sel = -1;
    int m_dropHeight = 100;
    class ShimDropList *m_drop = nullptr;
};

class CListBox : public CWnd {
public:
    int AddString(LPCTSTR s);
    int InsertString(int i, LPCTSTR s);
    int DeleteString(UINT i);
    void ResetContent();
    int GetCount() const { return (int)m_items.size(); }
    int GetCurSel() const { return m_sel; }
    int SetCurSel(int i);
    int GetText(int i, LPTSTR s) const;
    void GetText(int i, CString &s) const;
    int GetTextLen(int i) const { return m_items[i].text.GetLength(); }
    int FindStringExact(int start, LPCTSTR s) const;
    int SelectString(int start, LPCTSTR s);
    int SetItemData(int i, DWORD_PTR d) { m_items[i].data = d; return 0; }
    DWORD_PTR GetItemData(int i) const { return m_items[i].data; }
    int GetTopIndex() const { return m_vs.pos; }
    int SetTopIndex(int i);
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "ListBox"; }
    struct Item { CString text; DWORD_PTR data = 0; };
    std::vector<Item> m_items;
    int m_sel = -1;
    void ShimEnsureVisible(int i);
    int ShimRowHeight() const;
};

class CListCtrl : public CWnd {
public:
    BOOL Create(DWORD style, const RECT &r, CWnd *parent, UINT id);
    using CWnd::Create;
    int InsertColumn(int col, LPCTSTR heading, int fmt = LVCFMT_LEFT, int width = -1, int sub = -1);
    int InsertColumn(int col, const LVCOLUMN *c);
    BOOL DeleteColumn(int col);
    int GetColumnWidth(int col) const { return m_cols[col].width; }
    BOOL SetColumnWidth(int col, int cx);
    CImageList *SetImageList(CImageList *il, int type);
    CImageList *GetImageList(int type) const { return type == LVSIL_SMALL ? m_imgSmall : m_imgNormal; }
    int InsertItem(int i, LPCTSTR text);
    int InsertItem(int i, LPCTSTR text, int image);
    int InsertItem(const LVITEM *item);
    int InsertItem(UINT mask, int i, LPCTSTR text, UINT state, UINT stateMask, int image, LPARAM lp);
    BOOL SetItem(const LVITEM *item);
    BOOL SetItem(int i, int sub, UINT mask, LPCTSTR text, int image, UINT state, UINT stateMask, LPARAM lp);
    BOOL GetItem(LVITEM *item) const;
    BOOL SetItemText(int i, int sub, LPCTSTR text);
    CString GetItemText(int i, int sub) const;
    int GetItemText(int i, int sub, LPTSTR s, int n) const;
    BOOL SetItemData(int i, DWORD_PTR d);
    DWORD_PTR GetItemData(int i) const;
    BOOL SetItemState(int i, UINT state, UINT mask);
    BOOL SetItemState(int i, LVITEM *item) { return SetItemState(i, item->state, item->stateMask); }
    UINT GetItemState(int i, UINT mask) const;
    int GetItemCount() const { return (int)m_rows.size(); }
    int GetNextItem(int start, int flags) const;
    UINT GetSelectedCount() const;
    POSITION GetFirstSelectedItemPosition() const;
    int GetNextSelectedItem(POSITION &p) const;
    BOOL DeleteItem(int i);
    BOOL DeleteAllItems();
    BOOL EnsureVisible(int i, BOOL partial);
    int FindItem(LVFINDINFO *fi, int start = -1) const;
    BOOL SortItems(PFNLVCOMPARE fn, DWORD_PTR data);
    DWORD SetExtendedStyle(DWORD s) { DWORD o = m_lvEx; m_lvEx = s; return o; }
    DWORD GetExtendedStyle() const { return m_lvEx; }
    int GetTopIndex() const { return m_vs.pos; }
    int GetCountPerPage() const;
    BOOL RedrawItems(int, int) { Invalidate(); return TRUE; }
    BOOL Update(int) { Invalidate(); return TRUE; }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "SysListView32"; }

    struct Col { CString text; int fmt = 0; int width = 60; };
    struct Row { std::vector<CString> text; int image = -1; UINT state = 0; LPARAM data = 0; };
    std::vector<Col> m_cols;
    std::vector<Row> m_rows;
    CImageList *m_imgSmall = nullptr, *m_imgNormal = nullptr;
    DWORD m_lvEx = 0;
    int m_hscroll = 0;
    void ShimSetSel(int i, bool notify);
    void ShimNotify(UINT code, int item, UINT oldState = 0, UINT newState = 0);
    int ShimRowHeight() const;
    int ShimHeaderHeight() const;
    void ShimUpdateScroll();
};

class CSpinButtonCtrl : public CWnd {
public:
    void SetRange(int lo, int hi) { m_lo = lo; m_hi = hi; }
    void SetRange32(int lo, int hi) { SetRange(lo, hi); }
    void GetRange(int &lo, int &hi) const { lo = m_lo; hi = m_hi; }
    int SetPos(int p) { int o = m_pos; m_pos = p; return o; }
    int GetPos() const { return m_pos; }
    CWnd *SetBuddy(CWnd *b) { CWnd *o = m_buddy; m_buddy = b; return o; }
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    void CopyStateFrom(CWnd *src) override;
    const char *ShimClass() const override { return "msctls_updown32"; }
    int m_lo = 100, m_hi = 0, m_pos = 0;
    int m_pressed = 0;
    CWnd *m_buddy = nullptr;
};

class CScrollBar : public CWnd {};

class CToolTipCtrl : public CWnd {
public:
    BOOL Create(CWnd *, DWORD = 0) { return TRUE; }
    BOOL AddTool(CWnd *, LPCTSTR = NULL, LPCRECT = NULL, UINT_PTR = 0) { return TRUE; }
    void RelayEvent(MSG *) {}
    void Activate(BOOL) {}
};

class CView : public CWnd {
public:
    virtual void OnDraw(CDC *dc) = 0;
    virtual void OnInitialUpdate() {}
    virtual void OnPrepareDC(CDC *dc, void * = NULL) {}
    void PostNcDestroy() override { delete this; }
    afx_msg void OnPaint();
    static const AFX_MSGMAP *GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override;
};

class CScrollView : public CView {
public:
    void SetScrollSizes(int mapMode, SIZE total, const SIZE &page = CSize(0, 0), const SIZE &line = CSize(0, 0));
    void ScrollToPosition(POINT pt);
    CPoint GetScrollPosition() const { return CPoint(m_hs.pos, m_vs.pos); }
    CPoint GetDeviceScrollPosition() const { return GetScrollPosition(); }
    CSize GetTotalSize() const { return m_total; }
    void GetScrollBarSizes(CSize &sz);
    void OnPrepareDC(CDC *dc, void * = NULL) override;
    LRESULT DefWindowProc(UINT msg, WPARAM wp, LPARAM lp) override;
    CSize m_total;
    CSize m_line = CSize(10, 10);
    void ShimLayoutScroll();
};

// ======================================================================= app
class CWinApp : public CCmdTarget {
public:
    CWinApp(LPCTSTR name = NULL);
    virtual ~CWinApp() {}
    virtual BOOL InitInstance() { return TRUE; }
    afx_msg void OnHelp();
    virtual int ExitInstance() { return 0; }
    virtual int Run();
    virtual BOOL PreTranslateMessage(MSG *) { return FALSE; }
    HICON LoadIcon(UINT id) const;
    HICON LoadIcon(LPCTSTR id) const { return LoadIcon((UINT)(uintptr_t)id); }
    HICON LoadStandardIcon(LPCTSTR) const { return nullptr; }
    HCURSOR LoadStandardCursor(LPCTSTR) const { return nullptr; }
    void Enable3dControls() {}
    void Enable3dControlsStatic() {}
    void SetRegistryKey(LPCTSTR) {}
    CWnd *m_pMainWnd = nullptr;
    LPCTSTR m_pszAppName = "Decker";
    LPCTSTR m_pszHelpFilePath = "";
    HINSTANCE m_hInstance = nullptr;
    static const AFX_MSGMAP *GetThisMessageMap();
    const AFX_MSGMAP *GetMessageMap() const override;
};

// ======================================================================= globals
CWinApp *AfxGetApp();
CWnd *AfxGetMainWnd();
HINSTANCE AfxGetInstanceHandle();
HINSTANCE AfxGetResourceHandle();
LPCTSTR AfxRegisterWndClass(UINT style, HCURSOR cursor = NULL, HBRUSH bg = NULL, HICON icon = NULL);
int AfxMessageBox(LPCTSTR text, UINT type = MB_OK, UINT help = 0);
int AfxMessageBox(UINT id, UINT type = MB_OK, UINT help = 0);
int MessageBox(HWND owner, LPCTSTR text, LPCTSTR caption, UINT type);
HWND GetActiveWindow();
HWND GetParent(HWND h);
BOOL IsWindowEnabled(HWND h);
BOOL IsIconic(HWND h);
BOOL ReleaseCapture();
int GetDlgCtrlID(HWND h);
HBITMAP LoadBitmap(HINSTANCE, LPCTSTR id);
template <class A, class B> inline std::common_type_t<A, B> min(A a, B b) { return a < b ? a : b; }
template <class A, class B> inline std::common_type_t<A, B> max(A a, B b) { return a < b ? b : a; }
BOOL GetCursorPos(LPPOINT p);
int GetSystemMetrics(int i);
DWORD GetTickCount();
void Sleep(DWORD ms);
SHORT GetKeyState(int vk);
SHORT GetAsyncKeyState(int vk);
void PostQuitMessage(int code);
BOOL MessageBeep(UINT type);
HCURSOR LoadCursor(HINSTANCE, LPCTSTR);
HCURSOR SetCursor(HCURSOR);
HICON LoadIcon(HINSTANCE, LPCTSTR);
HACCEL LoadAccelerators(HINSTANCE, LPCTSTR id);
int TranslateAccelerator(HWND w, HACCEL a, LPMSG m);
HANDLE LoadImage(HINSTANCE inst, LPCTSTR name, UINT type, int cx, int cy, UINT flags);
HANDLE CopyImage(HANDLE h, UINT type, int cx, int cy, UINT flags);
BOOL DeleteObject(HGDIOBJ h);
BOOL DeleteObject(void *h);
int GetObject(HGDIOBJ h, int n, void *out);
int GetDIBits(HDC dc, HBITMAP b, UINT start, UINT lines, void *bits, BITMAPINFO *bi, UINT usage);
HPALETTE CreatePalette(const LOGPALETTE *);
HBRUSH GetSysColorBrush(int);
COLORREF GetSysColor(int);
BOOL PlaySound(LPCTSTR sound, HMODULE mod, DWORD flags);
BOOL sndPlaySound(LPCTSTR sound, UINT flags);
MMRESULT waveOutSetVolume(HWAVEOUT dev, DWORD volume);
DWORD GetPrivateProfileString(LPCTSTR sect, LPCTSTR key, LPCTSTR def, LPTSTR out, DWORD n, LPCTSTR file);
UINT GetPrivateProfileInt(LPCTSTR sect, LPCTSTR key, int def, LPCTSTR file);
BOOL WritePrivateProfileString(LPCTSTR sect, LPCTSTR key, LPCTSTR val, LPCTSTR file);
LONG RegOpenKeyEx(HKEY, LPCTSTR, DWORD, DWORD, HKEY *);
LONG RegQueryValueEx(HKEY, LPCTSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
LONG RegCloseKey(HKEY);
BOOL WinHelp(HWND w, LPCTSTR file, UINT cmd, DWORD data);
int MulDiv(int a, int b, int c);

// shim services
namespace shim {
void Init(int argc, char **argv);
void Shutdown();
CString ResolvePath(const char *winPath);     // Windows path -> existing (case-insensitive) Unix path
CString DataDir();                            // read-only game data
CString UserDir();                            // $XDG_DATA_HOME/decker
CString SaveDir();
CString ConfigDir();
void PumpEvents(bool wait);
void RequestPresent();
void Present();
CString ToUtf8(const char *cp1252);
CString FromUtf8(const char *utf8);
}
