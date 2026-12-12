#!/usr/bin/env python3
"""Convert the game's Decker.rc into C++ tables for the MFC shim.

Usage: rc2cpp.py src/game/Decker.rc src/mfc/rcdata.cpp

Only the subset of the resource-script language that Decker.rc uses is
understood: DIALOG/DIALOGEX templates, BITMAP, ICON, ACCELERATORS, a popup
MENU, STRINGTABLE and DLGINIT (initial combo-box strings).
"""
import re
import sys

# Statement keywords inside a dialog, with (class, default style, default exstyle).
STMT = {
    'LTEXT':         ('Static', 'SS_LEFT | WS_GROUP'),
    'RTEXT':         ('Static', 'SS_RIGHT | WS_GROUP'),
    'CTEXT':         ('Static', 'SS_CENTER | WS_GROUP'),
    'PUSHBUTTON':    ('Button', 'BS_PUSHBUTTON | WS_TABSTOP'),
    'DEFPUSHBUTTON': ('Button', 'BS_DEFPUSHBUTTON | WS_TABSTOP'),
    'GROUPBOX':      ('Button', 'BS_GROUPBOX'),
    'EDITTEXT':      ('Edit', 'ES_LEFT | WS_BORDER | WS_TABSTOP'),
    'COMBOBOX':      ('ComboBox', 'WS_TABSTOP'),
    'LISTBOX':       ('ListBox', 'LBS_NOTIFY | WS_BORDER | WS_VSCROLL'),
    'CONTROL':       (None, ''),
}
NO_TEXT = {'EDITTEXT', 'COMBOBOX', 'LISTBOX'}


def split_args(s):
    """Split on commas outside double-quoted strings."""
    out, cur, q, i = [], '', False, 0
    while i < len(s):
        c = s[i]
        if q:
            cur += c
            if c == '"':
                if i + 1 < len(s) and s[i + 1] == '"':
                    cur += '"'
                    i += 1
                else:
                    q = False
        elif c == '"':
            q = True
            cur += c
        elif c == ',':
            out.append(cur.strip())
            cur = ''
        else:
            cur += c
        i += 1
    if cur.strip():
        out.append(cur.strip())
    return out


def rc_str(tok):
    """rc string literal -> C++ string literal (rc doubles quotes)."""
    assert tok.startswith('"') and tok.endswith('"'), tok
    body = tok[1:-1].replace('""', '\\"')
    return '"' + body + '"'


def style_expr(default, given):
    """Combine default style with an rc style list such as 'A | NOT B | C'."""
    plus, minus = [], []
    if given:
        toks = [t.strip() for t in given.split('|')]
        for t in toks:
            if not t:
                continue
            if t.startswith('NOT '):
                minus.append(t[4:].strip())
            else:
                plus.append(t)
    parts = [p for p in [default] if p] + plus
    expr = '(' + (' | '.join(parts) if parts else '0') + ')'
    if minus:
        expr = '(%s & ~(%s))' % (expr, ' | '.join(minus))
    return expr


def logical_lines(lines):
    """Join continuation lines: a line ending in ',' or '|' continues."""
    out, cur = [], ''
    for ln in lines:
        s = ln.rstrip()
        if cur:
            cur += ' ' + s.strip()
        else:
            cur = s
        if cur.endswith(',') or cur.endswith('|'):
            continue
        out.append(cur)
        cur = ''
    if cur:
        out.append(cur)
    return out


def parse(path):
    raw = open(path, encoding='cp1252').read().replace('\r', '')
    lines = raw.split('\n')
    dialogs, bitmaps, icons, accels, strings, dlginit, menus = [], [], [], [], [], [], []
    i = 0
    n = len(lines)
    while i < n:
        ln = lines[i]
        m = re.match(r'^(\w+)\s+(DIALOG|DIALOGEX)\s+(?:DISCARDABLE\s+)?(\d+),\s*(\d+),\s*(\d+),\s*(\d+)', ln)
        if m:
            d = {'id': m.group(1), 'ex': m.group(2) == 'DIALOGEX',
                 'rect': tuple(int(m.group(k)) for k in range(3, 7)),
                 'style': '', 'exstyle': '', 'caption': '""', 'font': (8, '"MS Sans Serif"'),
                 'ctrls': []}
            i += 1
            head = []
            while lines[i].strip() != 'BEGIN':
                head.append(lines[i])
                i += 1
            for h in logical_lines(head):
                h = h.strip()
                if h.startswith('STYLE '):
                    d['style'] = h[6:]
                elif h.startswith('EXSTYLE '):
                    d['exstyle'] = h[8:]
                elif h.startswith('CAPTION '):
                    d['caption'] = rc_str(h[8:].strip())
                elif h.startswith('FONT '):
                    a = split_args(h[5:])
                    d['font'] = (int(a[0]), rc_str(a[1]))
            i += 1
            body = []
            while lines[i].strip() != 'END':
                body.append(lines[i])
                i += 1
            for st in logical_lines(body):
                st = st.strip()
                if not st:
                    continue
                kw, rest = st.split(None, 1)
                if kw not in STMT:
                    raise SystemExit('unknown dialog statement: ' + st)
                a = split_args(rest)
                cls, dstyle = STMT[kw]
                if kw == 'CONTROL':
                    text, cid, cls, style = a[0], a[1], a[2].strip('"'), a[3]
                    x, y, w, h = a[4:8]
                    exs = a[8] if len(a) > 8 else ''
                    dstyle = 'WS_CHILD | WS_VISIBLE'
                else:
                    if kw in NO_TEXT:
                        text, a = '""', a
                        cid = a[0]
                        x, y, w, h = a[1:5]
                        style = a[5] if len(a) > 5 else ''
                        exs = a[6] if len(a) > 6 else ''
                    else:
                        text, cid = a[0], a[1]
                        x, y, w, h = a[2:6]
                        style = a[6] if len(a) > 6 else ''
                        exs = a[7] if len(a) > 7 else ''
                    dstyle = 'WS_CHILD | WS_VISIBLE | ' + dstyle
                if text.startswith('"'):
                    ctext, cres = rc_str(text), '0'
                else:  # numeric resource id, e.g. a bitmap for SS_BITMAP
                    ctext, cres = 'nullptr', text
                d['ctrls'].append({
                    'cls': cls, 'text': ctext, 'res': cres, 'id': cid,
                    'rect': (x, y, w, h), 'style': style_expr(dstyle, style),
                    'exstyle': style_expr('', exs)})
            dialogs.append(d)
            i += 1
            continue
        m = re.match(r'^(\w+)\s+BITMAP\s+(?:DISCARDABLE\s+)?"([^"]+)"', ln)
        if m:
            bitmaps.append((m.group(1), m.group(2).replace('\\\\', '/').split('/')[-1].lower()))
            i += 1
            continue
        m = re.match(r'^(\w+)\s+ICON\s+(?:DISCARDABLE\s+)?"([^"]+)"', ln)
        if m:
            icons.append((m.group(1), m.group(2).replace('\\\\', '/').split('/')[-1].lower()))
            i += 1
            continue
        m = re.match(r'^(\w+)\s+ACCELERATORS', ln)
        if m:
            aid = m.group(1)
            i += 2  # skip BEGIN
            while lines[i].strip() != 'END':
                a = split_args(lines[i].strip())
                key = a[0]
                key = "'%s'" % key.strip('"') if key.startswith('"') else key
                flags = [f for f in a[2:] if f in ('CONTROL', 'SHIFT', 'ALT')]
                fl = ' | '.join('FACC_' + f for f in flags) or '0'
                accels.append((aid, key, a[1], fl))
                i += 1
            i += 1
            continue
        if ln.startswith('STRINGTABLE'):
            i += 2
            while lines[i].strip() != 'END':
                m2 = re.match(r'^\s+(\w+)\s+(".*")\s*$', lines[i])
                if m2:
                    strings.append((m2.group(1), rc_str(m2.group(2))))
                i += 1
            i += 1
            continue
        m = re.match(r'^(\w+)\s+DLGINIT', ln)
        if m:
            did = m.group(1)
            i += 2
            cur = None
            while lines[i].strip() != 'END':
                s = lines[i].strip()
                hm = re.match(r'^(\w+),\s*0x403,\s*(\d+),\s*0', s)
                if hm:
                    cur = {'ctrl': hm.group(1), 'len': int(hm.group(2)), 'data': b''}
                    dlginit.append((did, cur))
                elif s != '0' and cur is not None:
                    for tok in split_args(s):
                        if tok.startswith('0x'):
                            v = int(tok, 16)
                            cur['data'] += bytes([v & 0xff, v >> 8])
                        elif tok.startswith('"'):
                            cur['data'] += tok[1:-1].encode().decode('unicode_escape').encode('latin-1')
                i += 1
            i += 1
            continue
        m = re.match(r'^(\w+)\s+MENU', ln)
        if m:
            mid = m.group(1)
            i += 1
            while lines[i].strip() != 'END' or lines[i].startswith('    '):
                m2 = re.match(r'^\s+MENUITEM\s+(".*?"),\s*(\w+)', lines[i])
                if m2:
                    menus.append((mid, rc_str(m2.group(1)), m2.group(2)))
                i += 1
            i += 1
            continue
        i += 1
    return dialogs, bitmaps, icons, accels, strings, dlginit, menus


def emit(out, dialogs, bitmaps, icons, accels, strings, dlginit, menus):
    w = out.write
    w('// Generated by tools/rc2cpp.py from src/game/Decker.rc. Do not edit.\n')
    w('#include "mfc.h"\n#include "resource.h"\n#include "rcdata.h"\n\n')
    for d in dialogs:
        w('static const RcControl ctl_%s[] = {\n' % d['id'])
        for c in d['ctrls']:
            w('    {"%s", %s, %s, %s, %s, %s, %s, %s, %s, %s},\n' % (
                c['cls'], c['text'], c['res'], c['id'], *c['rect'], c['style'], c['exstyle']))
        w('};\n')
    w('\nconst RcDialog g_rcDialogs[] = {\n')
    for d in dialogs:
        st = style_expr('', d['style'])
        ex = style_expr('', d['exstyle'])
        w('    {%s, %d, %d, %d, %d, %s, %s, %s, %d, %s, ctl_%s, %d},\n' % (
            d['id'], *d['rect'], st, ex, d['caption'], d['font'][0], d['font'][1],
            d['id'], len(d['ctrls'])))
    w('    {0, 0, 0, 0, 0, 0, 0, nullptr, 0, nullptr, nullptr, 0}\n};\n\n')
    w('const RcFile g_rcBitmaps[] = {\n')
    for bid, f in bitmaps:
        w('    {%s, "%s"},\n' % (bid, f))
    w('    {0, nullptr}\n};\n\n')
    w('const RcFile g_rcIcons[] = {\n')
    for iid, f in icons:
        w('    {%s, "%s"},\n' % (iid, f))
    w('    {0, nullptr}\n};\n\n')
    w('const RcAccel g_rcAccels[] = {\n')
    for aid, key, cmd, fl in accels:
        w('    {%s, %s, %s, %s},\n' % (aid, key, cmd, fl))
    w('    {0, 0, 0, 0}\n};\n\n')
    w('const RcString g_rcStrings[] = {\n')
    for sid, s in strings:
        w('    {%s, %s},\n' % (sid, s))
    w('    {0, nullptr}\n};\n\n')
    w('const RcDlgInit g_rcDlgInit[] = {\n')
    for did, c in dlginit:
        s = c['data'].split(b'\0')[0].decode('cp1252')
        w('    {%s, %s, "%s"},\n' % (did, c['ctrl'], s.replace('"', '\\"')))
    w('    {0, 0, nullptr}\n};\n\n')
    w('const RcMenuItem g_rcMenuItems[] = {\n')
    for mid, text, cmd in menus:
        w('    {%s, %s, %s},\n' % (mid, text, cmd))
    w('    {0, nullptr, 0}\n};\n')


def main():
    res = parse(sys.argv[1])
    with open(sys.argv[2], 'w', encoding='cp1252') as f:
        emit(f, *res)


if __name__ == '__main__':
    main()
