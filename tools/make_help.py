#!/usr/bin/env python3
"""Build data/help/index.html from palparepa's help page (GPL-3.0).

usage: make_help.py <palparepa help.html> <output index.html>

palparepa's page is an HTML version of Shawn Overcash's original WinHelp
file plus the lists of fixes and changes. This adapts it to the Linux port:
new welcome/credits, the save item rewritten, and "#ctx-NNNN" links (the
game's WinHelp context ids from src/game/Decker.hm) mapped to pages.
"""
import sys

src, dst = sys.argv[1], sys.argv[2]
t = open(src, encoding='utf-8').read()


def sub(old, new):
    global t
    assert t.count(old) == 1, old[:60]
    t = t.replace(old, new)


SHAWN_SITE = 'https://web.archive.org/web/2004/http://www.caro.net/dsi/decker/index.htm'

sub('<title>WEB Decker - Help</title>', '<title>Decker - Help</title>')
sub('<link rel="shortcut icon" href="img/favicon.png" type="image/png">\n', '')
sub('<link rel="icon" href="img/favicon.png" type="image/png">\n', '')

i = t.index('<div id="welcome">')
j = t.index('<div id="fixes">')
t = t[:i] + f'''<div id="welcome">
	<h2>Welcome</h2>
	<p>Decker is a cyberpunk hacking RPG for Windows, created by <b>Shawn Overcash</b> in 2001
	and later released as free software under the GNU GPL.
	Original site: <a href="{SHAWN_SITE}">Decker home page</a> (archived) &middot;
	Source code: <a href="https://sourceforge.net/projects/decker/">sourceforge.net/projects/decker</a></p>
	<p>This is a native Linux port of Decker 1.12. It also includes the bug fixes and changes made by
	<b>palparepa</b> for their 2018 web remake of the game, and uses this help page and a few images
	from it. palparepa: <a href="https://github.com/palparepa">github.com/palparepa</a> &middot;
	Web Decker: <a href="https://palparepa.github.io/decker/">palparepa.github.io/decker</a></p>
	<p>Port source: <a href="https://github.com/BurekOne/decker-linux">github.com/BurekOne/decker-linux</a></p>
	<p>Check the <a href="#fixes">fixes</a> made to the original game.</p>
	<p>Check the <a href="#changes">changes</a> made to the original game.</p>
	<p>Check the <a href="#TOC">Table of Contents</a> for the help files of the original game.</p>
</div>

''' + t[j:]

sub('<p>Decker wasn\'t perfect (neither is this version, most likely), and had a couple bugs, which were fixed here:</p>',
    '<p>Decker wasn\'t perfect, and had a couple bugs. These were found and fixed by palparepa, and the same fixes are applied in this port:</p>')
sub('<p>Because a recreation isn\'t complete without extra stuff.</p>',
    '<p>palparepa\'s changes to the original game, all included in this port:</p>')
sub('<li>New Save System, with slots. Can also export/import to files, fully compatible with the original game.</li>',
    '<li>Saves: games are kept in ~/.local/share/decker-overcash/saves and stay compatible with the original game\'s .dsg files. (palparepa\'s remake has save slots instead.)</li>')

# Credits: name the port's contributors under the original ones
sub('<p>Sound Effects - Aaron Smith</p>',
    f'''<p>Sound Effects - Aaron Smith</p>
	<p>Bug fixes, changes, 3D map sprites and this HTML help - palparepa (<a href="https://github.com/palparepa">GitHub</a>, <a href="https://palparepa.github.io/decker/">Web Decker</a>)</p>
	<p>Linux port - <a href="https://github.com/BurekOne/decker-linux">decker-linux</a></p>''')

# WinHelp context ids -> pages
sub('''function change_page() {
	let urlParts = document.URL.split('#');
	let hash = urlParts[1];''', '''var contexts = {
	"ctx-1000": "start", "ctx-1001": "home", "ctx-1002": "character",
	"ctx-1003": "contract", "ctx-1004": "shop", "ctx-1005": "projects",
	"ctx-1006": "rest", "ctx-1007": "deck", "ctx-1008": "matrix",
	"ctx-1009": "actions"
};

function change_page() {
	let urlParts = document.URL.split('#');
	let hash = urlParts[1];
	if (contexts[hash] !== undefined) hash = contexts[hash];''')

open(dst, 'w', encoding='utf-8').write(t)
