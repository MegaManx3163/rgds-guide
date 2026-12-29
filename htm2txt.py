# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
"""Turn a saved guide page into plain text laid out for the 640px screen.
usage: python -I htm2txt.py guide.txt page.htm [page2.htm ...]
Several sections are joined in the order of the table of contents."""
import os, re, shutil, struct, sys, textwrap
from html import unescape
from html.parser import HTMLParser
from urllib.parse import unquote

WIDTH = 4000                      # the viewer wraps to the text size
VOID = {'br', 'hr', 'img', 'input', 'meta', 'link', 'source', 'wbr', 'area', 'col'}
HEAD = {'h1', 'h2', 'h3', 'h4', 'h5'}

# page furniture: contents lists and wiki navigation
SKIP = {'ftoc', 'noprint', 'toc', 'navbox', 'mw-editsection', 'nav_box', 'header_nav', 'footer_nav'}

class Guide(HTMLParser):
    def __init__(self, page, out):
        super().__init__()
        self.page, self.target = page, out
        self.stack, self.out, self.text = [], [], ''
        self.start = self.skip = None
        self.depth, self.bullet = 0, False
        self.pictures = 0

    def picture(self, a):
        """Copy a picture the browser saved in <page>_files next to the output."""
        name = os.path.basename(unquote(a.get('src') or ''))
        if not name.lower().endswith(('.png', '.jpg', '.jpeg', '.gif')):
            return
        src = os.path.join(os.path.splitext(self.page)[0] + '_files', name)
        self.flush()
        self.blank()
        if not os.path.isfile(src):
            self.out += ['[picture not saved]', '']
            return
        with open(src, 'rb') as f:
            head = f.read(24)
        if head[:8] == b'\x89PNG\r\n\x1a\n':
            w, h = struct.unpack('>II', head[16:24])
        elif head[:3] == b'GIF':
            w, h = struct.unpack('<HH', head[6:10])
        else:
            w, h = int(a.get('width') or 256), int(a.get('height') or 224)
        folder = os.path.splitext(os.path.basename(self.target))[0] + '.img'
        dest = os.path.join(os.path.dirname(os.path.abspath(self.target)), folder)
        os.makedirs(dest, exist_ok=True)
        shutil.copyfile(src, os.path.join(dest, name))
        self.out += [f'@img {w} {h} {folder}/{name}', '']
        self.pictures += 1

    def flush(self, tag=''):
        text, self.text = self.text.strip(), ''
        if not text:
            return
        if tag in HEAD:
            self.blank()
            lines = textwrap.wrap(text.upper(), WIDTH)
            self.out += lines + ['-' * max(map(len, lines))]
        elif self.depth:
            pad = '  ' * (self.depth - 1)
            self.out += textwrap.wrap(text, WIDTH, initial_indent=pad + ('- ' if self.bullet else '  '),
                                      subsequent_indent=pad + '  ')
            self.bullet = False
        else:
            self.out += textwrap.wrap(text, WIDTH)
        self.blank() if not self.depth else None

    def blank(self):
        if self.out and self.out[-1]:
            self.out.append('')

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if self.start is None:
            if a.get('id') in ('faqwrap', 'faqtext'):     # formatted and plain-text guides
                self.start = len(self.stack)
        elif self.skip is None:
            # the in-page table of contents is only links, so leave it out
            classes = (a.get('class') or '').split()
            if tag in ('script', 'style') or SKIP.intersection(classes):
                self.skip = len(self.stack)
            elif tag == 'img':
                self.picture(a)
            elif tag in ('ul', 'ol'):
                self.flush(); self.depth += 1
            elif tag == 'li':
                self.flush(); self.bullet = True
            elif tag in HEAD or tag in ('p', 'div', 'tr', 'pre', 'table'):
                self.flush()
            elif tag == 'br':
                self.flush()
            elif tag in ('td', 'th') and self.text:
                self.text += ' | '
        if tag not in VOID:
            self.stack.append(tag)

    def handle_endtag(self, tag):
        if tag not in self.stack:
            return
        while self.stack.pop() != tag:
            pass
        if self.start is None:
            return
        if self.skip is not None:
            if len(self.stack) <= self.skip:
                self.skip = None
        elif tag in ('ul', 'ol'):
            self.flush(); self.depth -= 1
            if not self.depth:
                self.blank()
        elif tag in HEAD or tag in ('p', 'li', 'div', 'tr', 'table'):
            self.flush(tag)
        elif tag == 'pre':
            self.blank()
        if len(self.stack) <= self.start:
            self.flush(); self.start = None

    def handle_data(self, data):
        if self.start is None or self.skip is not None:
            return
        if 'pre' in self.stack:          # ASCII maps and tables: keep as they are
            self.out += data.expandtabs().split('\n')
        else:
            self.text = re.sub(r'\s+', ' ', self.text + data)

def convert(page, out):
    source = open(page, encoding='utf-8', errors='replace').read()
    g = Guide(page, out)
    g.feed(source)
    if not g.out:
        sys.exit('no guide text found in ' + page)
    contents = re.search(r'class="ftoc"[^>]*>(.*?)</div>', source, re.S)
    titles = [unescape(t) for t in re.findall(r'<a [^>]*>(.*?)</a>', contents.group(1))] if contents else []
    heading = re.search(r'<h2[^>]*>(.*?)</h2>', source[source.find('id="faqwrap"'):], re.S)
    title = unescape(re.sub(r'<[^>]+>', '', heading.group(1))).strip() if heading and contents else ''
    # appendix subsections are all headed "Appendix", so prefer the page's own title
    tab = re.search(r'<title>(.*?)</title>', source, re.S)
    named = unescape(tab.group(1)).strip() if tab else ''
    title = next((t for t in titles if named.startswith(t + ' - ')), title)
    place = titles.index(title) if title in titles else len(titles)
    return place, title or os.path.basename(page), '\n'.join(g.out).strip(), g.pictures

if __name__ == '__main__':
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out = sys.argv[1]
    shutil.rmtree(os.path.splitext(out)[0] + '.img', ignore_errors=True)
    natural = lambda p: [int(x) if x.isdigit() else x.lower() for x in re.split(r'(\d+)', os.path.splitext(p)[0])]
    pages = sorted(sys.argv[2:], key=natural)
    parts = sorted((convert(page, out) for page in pages), key=lambda part: part[0])
    for place, title, text, pictures in parts:
        print(f'{title}: {pictures} pictures')
    open(out, 'w', encoding='utf-8', newline='\n').write('\n\n'.join(f'@sec {part[1]}\n{part[2]}' if len(parts) > 1 else part[2] for part in parts) + '\n')
