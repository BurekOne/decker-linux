// Non-GUI parts of the shim: strings, lists, files, archives, INI files, paths.
#include "mfc.h"
#include "rcdata.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>

// ======================================================================= CString
std::string CString::LoadRes(UINT id) {
    for (const RcString *s = g_rcStrings; s->text; s++)
        if ((UINT)s->id == id) return s->text;
    return "";
}

void CString::FormatV(const char *fmt, va_list ap) {
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(nullptr, 0, fmt, ap2);
    va_end(ap2);
    if (n < 0) { m_s.clear(); return; }
    std::string out(n + 1, '\0');
    vsnprintf(&out[0], n + 1, fmt, ap);
    out.resize(n);
    m_s.swap(out);
}

void CString::Format(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    FormatV(fmt, ap);
    va_end(ap);
}

int CString::Replace(const char *from, const char *to) {
    if (!from || !*from) return 0;
    std::string f(from), t(to ? to : "");
    int n = 0;
    size_t p = 0;
    while ((p = m_s.find(f, p)) != std::string::npos) {
        m_s.replace(p, f.size(), t);
        p += t.size();
        n++;
    }
    return n;
}

int CString::Remove(char c) {
    size_t before = m_s.size();
    m_s.erase(std::remove(m_s.begin(), m_s.end(), c), m_s.end());
    return (int)(before - m_s.size());
}

// ======================================================================= rects
BOOL CRect::IntersectRect(LPCRECT a, LPCRECT b) {
    left = std::max(a->left, b->left);
    top = std::max(a->top, b->top);
    right = std::min(a->right, b->right);
    bottom = std::min(a->bottom, b->bottom);
    if (right <= left || bottom <= top) { SetRectEmpty(); return FALSE; }
    return TRUE;
}
BOOL CRect::UnionRect(LPCRECT a, LPCRECT b) {
    left = std::min(a->left, b->left);
    top = std::min(a->top, b->top);
    right = std::max(a->right, b->right);
    bottom = std::max(a->bottom, b->bottom);
    return !IsRectEmpty();
}
BOOL CopyRect(LPRECT dst, const RECT *src) { *dst = *src; return TRUE; }
BOOL SetRect(LPRECT r, int l, int t, int ri, int b) { r->left = l; r->top = t; r->right = ri; r->bottom = b; return TRUE; }
BOOL OffsetRect(LPRECT r, int dx, int dy) { r->left += dx; r->right += dx; r->top += dy; r->bottom += dy; return TRUE; }
BOOL PtInRect(const RECT *r, POINT p) { return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
BOOL IntersectRect(LPRECT d, const RECT *a, const RECT *b) { CRect c; BOOL ok = c.IntersectRect(a, b); *d = c; return ok; }
int MulDiv(int a, int b, int c) { return c ? (int)(((int64_t)a * b + (c / 2)) / c) : -1; }

// ======================================================================= CObList
POSITION CObList::AddHead(CObject *o) {
    Node *n = new Node;
    n->data = o;
    n->prev = nullptr;
    n->next = m_head;
    if (m_head) m_head->prev = n; else m_tail = n;
    m_head = n;
    m_count++;
    return n;
}
POSITION CObList::AddTail(CObject *o) {
    Node *n = new Node;
    n->data = o;
    n->next = nullptr;
    n->prev = m_tail;
    if (m_tail) m_tail->next = n; else m_head = n;
    m_tail = n;
    m_count++;
    return n;
}
void CObList::AddTail(CObList *o) {
    for (POSITION p = o->GetHeadPosition(); p;) AddTail(o->GetNext(p));
}
void CObList::AddHead(CObList *o) {
    for (POSITION p = o->GetTailPosition(); p;) AddHead(o->GetPrev(p));
}
CObject *CObList::RemoveHead() {
    Node *n = m_head;
    CObject *o = n->data;
    RemoveAt(n);
    return o;
}
CObject *CObList::RemoveTail() {
    Node *n = m_tail;
    CObject *o = n->data;
    RemoveAt(n);
    return o;
}
void CObList::RemoveAt(POSITION p) {
    Node *n = (Node *)p;
    if (n->prev) n->prev->next = n->next; else m_head = n->next;
    if (n->next) n->next->prev = n->prev; else m_tail = n->prev;
    delete n;
    m_count--;
}
void CObList::RemoveAll() {
    while (m_head) RemoveAt(m_head);
}
POSITION CObList::InsertBefore(POSITION p, CObject *o) {
    if (!p) return AddHead(o);
    Node *at = (Node *)p;
    Node *n = new Node;
    n->data = o;
    n->next = at;
    n->prev = at->prev;
    if (at->prev) at->prev->next = n; else m_head = n;
    at->prev = n;
    m_count++;
    return n;
}
POSITION CObList::InsertAfter(POSITION p, CObject *o) {
    if (!p) return AddTail(o);
    Node *at = (Node *)p;
    Node *n = new Node;
    n->data = o;
    n->prev = at;
    n->next = at->next;
    if (at->next) at->next->prev = n; else m_tail = n;
    at->next = n;
    m_count++;
    return n;
}
POSITION CObList::Find(CObject *o, POSITION after) const {
    Node *n = after ? ((Node *)after)->next : m_head;
    for (; n; n = n->next)
        if (n->data == o) return n;
    return nullptr;
}
POSITION CObList::FindIndex(int i) const {
    if (i < 0 || i >= m_count) return nullptr;
    Node *n = m_head;
    while (i-- > 0) n = n->next;
    return n;
}

// ======================================================================= paths
namespace shim {

static CString g_dataDir;

static std::string Env(const char *name, const char *fallback) {
    const char *v = getenv(name);
    return (v && *v) ? v : fallback;
}

static bool IsDir(const std::string &p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static void MakeDirs(const std::string &p) {
    std::string cur;
    for (size_t i = 0; i < p.size(); i++) {
        cur += p[i];
        if ((p[i] == '/' && i > 0) || i + 1 == p.size()) mkdir(cur.c_str(), 0755);
    }
}

CString DataDir() {
    if (g_dataDir.IsEmpty()) {
        std::string d = Env("DECKER_DATADIR", "");
        if (d.empty()) {
            // Next to the binary (development tree), then ../share/decker beside the
            // installed binary, then the compiled-in install dir.
            char exe[4096];
            ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
            if (n > 0) {
                exe[n] = 0;
                std::string dir(exe);
                dir = dir.substr(0, dir.rfind('/'));
                for (const char *rel : {"/data", "/../data", "/../../data", "/../share/" SHIM_APP_ID})
                    if (IsDir(dir + rel + "/DefaultGraphics")) { d = dir + rel; break; }
            }
            if (d.empty()) d = SHIM_DATADIR;
        }
        g_dataDir = d.c_str();
    }
    return g_dataDir;
}

CString UserDir() {
    std::string d = Env("XDG_DATA_HOME", (Env("HOME", "/tmp") + "/.local/share").c_str()) + "/" SHIM_APP_ID;
    MakeDirs(d);
    return d.c_str();
}

CString SaveDir() {
    std::string d = std::string(UserDir()) + "/saves";
    MakeDirs(d);
    return d.c_str();
}

CString ConfigDir() {
    std::string d = Env("XDG_CONFIG_HOME", (Env("HOME", "/tmp") + "/.config").c_str()) + "/" SHIM_APP_ID;
    MakeDirs(d);
    return d.c_str();
}

// Turn a Windows-style path into an existing Unix path, matching each component
// case-insensitively. Relative paths are taken relative to the data directory.
// If nothing matches, the slash-converted path is returned.
CString ResolvePath(const char *winPath) {
    std::string p(winPath ? winPath : "");
    for (auto &c : p)
        if (c == '\\') c = '/';
    if (p.size() >= 2 && p[1] == ':') p = p.substr(2); // drive letter
    std::string base;
    if (!p.empty() && p[0] == '/') {
        base = "/";
    } else {
        base = std::string(DataDir()) + "/";
    }
    std::string out = base;
    size_t i = (p[0] == '/') ? 1 : 0;
    bool ok = true;
    while (i <= p.size()) {
        size_t j = p.find('/', i);
        if (j == std::string::npos) j = p.size();
        std::string comp = p.substr(i, j - i);
        i = j + 1;
        if (comp.empty() || comp == ".") continue;
        std::string tryPath = out + comp;
        struct stat st;
        if (ok && stat(tryPath.c_str(), &st) != 0) {
            std::string found;
            if (DIR *d = opendir(out.c_str())) {
                while (dirent *e = readdir(d))
                    if (strcasecmp(e->d_name, comp.c_str()) == 0) { found = e->d_name; break; }
                closedir(d);
            }
            if (!found.empty()) comp = found;
            else ok = false;
        }
        out += comp;
        if (j < p.size()) out += "/";
    }
    return out.c_str();
}

// ---- code page 1252 <-> UTF-8 for text on screen and file names
static const uint16_t kCp1252High[32] = {
    0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
    0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178};

CString ToUtf8(const char *s) {
    std::string out;
    for (; s && *s; s++) {
        unsigned c = (unsigned char)*s;
        if (c >= 0x80 && c < 0xA0) c = kCp1252High[c - 0x80];
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
        else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
    }
    return out.c_str();
}

CString FromUtf8(const char *s) {
    std::string out;
    const unsigned char *p = (const unsigned char *)s;
    while (p && *p) {
        unsigned c = *p++;
        if (c >= 0xC0) {
            int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            c &= (0x3F >> extra);
            while (extra-- && (*p & 0xC0) == 0x80) c = (c << 6) | (*p++ & 0x3F);
        }
        if (c < 0x80 || (c >= 0xA0 && c < 0x100)) { out += (char)c; continue; }
        int k = -1;
        for (int i = 0; i < 32; i++)
            if (kCp1252High[i] == c) { k = i; break; }
        out += k >= 0 ? (char)(0x80 + k) : '?';
    }
    return out.c_str();
}

} // namespace shim

// ======================================================================= CFile
BOOL CFile::Open(LPCTSTR name, UINT flags, CFileException *e) {
    Close();
    CString path = shim::ResolvePath(name);
    const char *mode;
    if (flags & modeCreate) mode = (flags & modeReadWrite) ? "w+b" : "wb";
    else if (flags & (modeWrite | modeReadWrite)) mode = "r+b";
    else mode = "rb";
    m_f = fopen(path, mode);
    if (!m_f) {
        if (e) e->m_cause = CFileException::fileNotFound;
        return FALSE;
    }
    m_path = path;
    return TRUE;
}
void CFile::Close() {
    if (m_f) fclose(m_f);
    m_f = nullptr;
}
UINT CFile::Read(void *buf, UINT n) { return m_f ? (UINT)fread(buf, 1, n, m_f) : 0; }
void CFile::Write(const void *buf, UINT n) {
    if (m_f && fwrite(buf, 1, n, m_f) != n) throw new CFileException(CFileException::generic);
}
LONG CFile::Seek(LONG off, UINT from) {
    if (!m_f) return -1;
    fseek(m_f, off, from == begin ? SEEK_SET : from == current ? SEEK_CUR : SEEK_END);
    return (LONG)ftell(m_f);
}
DWORD CFile::GetLength() const {
    if (!m_f) return 0;
    long cur = ftell(m_f);
    fseek(m_f, 0, SEEK_END);
    long len = ftell(m_f);
    fseek(m_f, cur, SEEK_SET);
    return (DWORD)len;
}
DWORD CFile::GetPosition() const { return m_f ? (DWORD)ftell(m_f) : 0; }

// ======================================================================= CArchive
// Same byte layout as MFC 6 on x86 (little endian, int/BOOL as 4 bytes), so
// save games are interchangeable with the Windows version.
UINT CArchive::Read(void *buf, UINT n) {
    if (!IsLoading()) throw new CArchiveException(CArchiveException::writeOnly);
    UINT got = m_file->Read(buf, n);
    if (got < n) throw new CArchiveException(CArchiveException::endOfFile);
    return got;
}
void CArchive::Write(const void *buf, UINT n) {
    if (IsLoading()) throw new CArchiveException(CArchiveException::readOnly);
    m_file->Write(buf, n);
}
CArchive &CArchive::operator<<(const CString &s) {
    DWORD n = s.GetLength();
    if (n < 255) {
        *this << (BYTE)n;
    } else if (n < 0xFFFE) {
        *this << (BYTE)0xFF << (WORD)n;
    } else {
        *this << (BYTE)0xFF << (WORD)0xFFFF << n;
    }
    Write(s.GetString(), n);
    return *this;
}
CArchive &CArchive::operator>>(CString &s) {
    BYTE b;
    *this >> b;
    DWORD n = b;
    if (b == 0xFF) {
        WORD w;
        *this >> w;
        n = w;
        if (w == 0xFFFE) throw new CArchiveException(CArchiveException::generic); // Unicode: never written by Decker
        if (w == 0xFFFF) *this >> n;
    }
    std::string buf(n, '\0');
    if (n) Read(&buf[0], n);
    s = buf.c_str();
    return *this;
}

// ======================================================================= INI files
namespace {
struct Ini {
    std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> sections;
};

std::string Trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool ReadIni(const char *path, Ini &ini) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[2048];
    std::vector<std::pair<std::string, std::string>> *sect = nullptr;
    while (fgets(line, sizeof line, f)) {
        std::string l = Trim(line);
        if (l.empty() || l[0] == ';') continue;
        if (l[0] == '[') {
            size_t e = l.find(']');
            ini.sections.push_back({l.substr(1, e == std::string::npos ? std::string::npos : e - 1), {}});
            sect = &ini.sections.back().second;
        } else if (sect) {
            size_t eq = l.find('=');
            if (eq == std::string::npos) continue;
            sect->push_back({Trim(l.substr(0, eq)), Trim(l.substr(eq + 1))});
        }
    }
    fclose(f);
    return true;
}

void WriteIni(const char *path, const Ini &ini) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (auto &s : ini.sections) {
        fprintf(f, "[%s]\n", s.first.c_str());
        for (auto &kv : s.second) fprintf(f, "%s=%s\n", kv.first.c_str(), kv.second.c_str());
        fprintf(f, "\n");
    }
    fclose(f);
}

// Settings the game writes go to the user's config dir; reads prefer that copy.
CString IniPath(LPCTSTR file, bool forWrite) {
    CString name(file ? file : "Decker.ini");
    for (int i = 0; i < name.GetLength(); i++)
        if (name[i] == '\\') name.SetAt(i, '/');
    int slash = name.ReverseFind('/');
    CString base = slash >= 0 ? name.Mid(slash + 1) : name;
    CString user = shim::ConfigDir() + "/" + base;
    if (forWrite) {
        if (access(user, F_OK) != 0) {
            // seed the user copy from the shipped one so other keys survive
            CString shipped = shim::ResolvePath(file);
            Ini ini;
            if (ReadIni(shipped, ini)) WriteIni(user, ini);
        }
        return user;
    }
    if (access(user, F_OK) == 0) return user;
    return shim::ResolvePath(file);
}
} // namespace

DWORD GetPrivateProfileString(LPCTSTR sect, LPCTSTR key, LPCTSTR def, LPTSTR out, DWORD n, LPCTSTR file) {
    Ini ini;
    ReadIni(IniPath(file, false), ini);
    std::string val = def ? def : "";
    for (auto &s : ini.sections)
        if (strcasecmp(s.first.c_str(), sect) == 0)
            for (auto &kv : s.second)
                if (strcasecmp(kv.first.c_str(), key) == 0) { val = kv.second; goto found; }
found:
    if (n == 0) return 0;
    strncpy(out, val.c_str(), n - 1);
    out[n - 1] = 0;
    return (DWORD)strlen(out);
}

UINT GetPrivateProfileInt(LPCTSTR sect, LPCTSTR key, int def, LPCTSTR file) {
    char buf[64];
    char d[32];
    snprintf(d, sizeof d, "%d", def);
    GetPrivateProfileString(sect, key, d, buf, sizeof buf, file);
    return (UINT)atoi(buf);
}

BOOL WritePrivateProfileString(LPCTSTR sect, LPCTSTR key, LPCTSTR val, LPCTSTR file) {
    CString path = IniPath(file, true);
    Ini ini;
    ReadIni(path, ini);
    auto *s = (decltype(ini.sections)::value_type *)nullptr;
    for (auto &x : ini.sections)
        if (strcasecmp(x.first.c_str(), sect) == 0) s = &x;
    if (!s) {
        ini.sections.push_back({sect, {}});
        s = &ini.sections.back();
    }
    bool done = false;
    for (auto it = s->second.begin(); it != s->second.end(); ++it)
        if (strcasecmp(it->first.c_str(), key) == 0) {
            if (val) it->second = val; else s->second.erase(it);
            done = true;
            break;
        }
    if (!done && val) s->second.push_back({key, val});
    WriteIni(path, ini);
    return TRUE;
}

// ======================================================================= registry: always empty
LONG RegOpenKeyEx(HKEY, LPCTSTR, DWORD, DWORD, HKEY *out) { if (out) *out = nullptr; return ERROR_FILE_NOT_FOUND; }
LONG RegQueryValueEx(HKEY, LPCTSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD) { return ERROR_FILE_NOT_FOUND; }
LONG RegCloseKey(HKEY) { return ERROR_SUCCESS; }
