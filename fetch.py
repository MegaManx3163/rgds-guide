# SPDX-License-Identifier: GPL-2.0-or-later
# Written by Claude Sonnet 5.6 (Anthropic) with Claude Code, 2026.
"""Find and download a game guide from the wikis listed in sources.txt.

usage: python3 fetch.py search "ROM file name"
       python3 fetch.py get API_URL "Page title"

Talks to the viewer in tab-separated lines:
  R api title source   a search result
  P text               progress
  G path               the finished guide
  E text               what went wrong
"""
import json, os, re, signal, sys, tempfile, time
import urllib.error, urllib.parse, urllib.request
from html import unescape

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import htm2txt

GUIDES = '/storage/roms/guides'
SOURCES = os.path.join(GUIDES, 'sources.txt')
AGENT = 'rgds-guide/0.2 (personal guide viewer for handhelds)'
PAUSE = 0.5                      # seconds between requests, to go easy on the sites
MAX_PAGES, MAX_PICTURES, MAX_FILE = 80, 600, 8 * 1024 * 1024


def say(*parts):
    print('\t'.join(str(p).replace('\t', ' ').replace('\n', ' ') for p in parts), flush=True)


def read(url, pause=PAUSE):
    if not url.startswith('https://'):
        raise ValueError('only https addresses are used')
    time.sleep(pause)
    request = urllib.request.Request(url, headers={'User-Agent': AGENT})
    with urllib.request.urlopen(request, timeout=20) as answer:
        data = answer.read(MAX_FILE + 1)
    if len(data) > MAX_FILE:
        raise ValueError('file too large')
    return data


def api(url, **query):
    query['format'] = 'json'
    return json.loads(read(url + '?' + urllib.parse.urlencode(query)))


def sources():
    path = SOURCES if os.path.isfile(SOURCES) else os.path.join(HERE, 'sources.txt')
    with open(path, encoding='utf-8-sig') as f:
        for line in f:
            name, bar, url = line.strip().partition('|')
            if bar and not name.startswith('#') and url.strip().startswith('https://'):
                yield name.strip(), url.strip()


def game_name(rom):
    """'Legend of Zelda, The - A Link (USA).zip' -> 'The Legend of Zelda: A Link'"""
    name = os.path.splitext(os.path.basename(rom))[0]
    name = re.sub(r'\([^)]*\)|\[[^\]]*\]', '', name).replace('_', ':').strip()
    name = re.sub(r'^(.*?), (The|A|An)\b', r'\2 \1', name)
    return re.sub(r'\s+-\s+', ': ', name).strip()


def search(rom):
    name, total = game_name(rom), 0
    plain = lambda t: re.sub(r'[^a-z0-9]', '', t.lower())
    for source, url in sources():
        say('P', f'Searching {source} for {name}')
        try:
            titles = []
            # the full name first, then without the subtitle
            for wanted in dict.fromkeys([name, name.split(':')[0]]):
                found = api(url, action='query', list='search', srsearch=wanted, srlimit=20)
                for hit in found['query']['search']:
                    base = hit['title'].split('/')[0]
                    if base not in titles:
                        titles.append(base)
                if titles:
                    break
            titles.sort(key=lambda t: plain(t) != plain(name))
            if titles:
                answer = api(url, action='query', titles='|'.join(titles[:20]), redirects=1)['query']
                moved = {r['from']: r['to'] for r in answer.get('redirects', [])}
                titles = [moved.get(t, t).split('/')[0] for t in titles]
            kept = {}
            for title in titles:
                kept.setdefault(plain(title), title)
            for title in list(kept.values())[:6]:
                say('R', url, title, source)
                total += 1
        except (OSError, ValueError, KeyError) as error:
            say('P', f'{source}: {error}')
    if not total:
        say('E', f'Nothing found for "{name}"')


def page_html(url, title):
    answer = api(url, action='parse', page=title, prop='text', redirects=1, disableeditsection=1)
    return answer['parse']['text']['*']


def contents(url, title):
    """The guide's pages: in table-of-contents order where the wiki has one."""
    listed = api(url, action='query', list='allpages', apprefix=title + '/', aplimit=MAX_PAGES,
                 apfilterredir='nonredirects')
    subpages = [p['title'] for p in listed['query']['allpages']
                if not p['title'].endswith('/Table of Contents')]
    order = []
    for index in (title + '/Table of Contents', title):
        try:
            links = re.findall(r'<a [^>]*title="([^"]+)"', page_html(url, index))
        except KeyError:
            continue
        for link in map(unescape, links):
            if link in subpages and link not in order:
                order.append(link)
        if order:
            break
    return [title] + order + [p for p in subpages if p not in order]


def pictures(url, html, folder, seen):
    """Save a page's pictures and point the page at the saved files."""
    def swap(match):
        tag = match.group(0)
        attr = dict((k, unescape(v)) for k, v in re.findall(r'(\w+)="([^"]*)"', tag))
        src = attr.get('src', '')
        name = os.path.basename(urllib.parse.unquote(urllib.parse.urlparse(src).path))
        if int(attr.get('width') or 999) < 48:      # button icons inside a sentence
            return ' ' + os.path.splitext(attr.get('alt') or '')[0] + ' '
        if not name.lower().endswith(('.png', '.jpg', '.jpeg', '.gif')):
            return ''
        name = re.sub(r'[^A-Za-z0-9._-]', '_', name)[-120:]
        if name not in seen:
            if len(seen) >= MAX_PICTURES:
                return ''
            try:
                data = read(urllib.parse.urljoin(url, src), pause=0.1)
            except (OSError, ValueError):
                return ''
            with open(os.path.join(folder, name), 'wb') as f:
                f.write(data)
            seen.add(name)
        return f'<img src="{name}" width="{attr.get("width", "")}" height="{attr.get("height", "")}">'
    return re.sub(r'<img\b[^>]*>', swap, html)


def get(url, title):
    source = next((n for n, u in sources() if u == url), 'wiki')
    say('P', f'Reading the contents of {title}')
    rights = api(url, action='query', meta='siteinfo', siprop='rightsinfo')['query']['rightsinfo']
    pages = contents(url, title)
    safe = re.sub(r'[^A-Za-z0-9 .,\'()-]', '', f'{title} ({source})')[:120].strip()
    os.makedirs(GUIDES, exist_ok=True)
    out = os.path.join(GUIDES, safe + '.txt')
    credit = [f'{title}', f'From {source}: {url.rsplit("/", 1)[0]}',
              f'License: {rights.get("text") or "see the site"}', 'Laid out for a small screen.']
    text, seen = ['\n'.join(credit)], set()
    with tempfile.TemporaryDirectory() as tmp:
        files = os.path.join(tmp, 'page_files')
        os.mkdir(files)
        page = os.path.join(tmp, 'page.htm')
        for number, name in enumerate(pages, 1):
            say('P', f'Page {number} of {len(pages)}, {len(seen)} pictures')
            try:
                html = page_html(url, name)
            except (OSError, ValueError, KeyError):
                continue
            with open(page, 'w', encoding='utf-8') as f:
                f.write('<div id="faqwrap">' + pictures(url, html, files, seen) + '</div>')
            guide = htm2txt.Guide(page, out)
            guide.feed(open(page, encoding='utf-8').read())
            body = '\n'.join(guide.out).strip()
            if len(body) > 40:
                heading = 'Overview' if name == title else name.split('/', 1)[1]
                text.append(f'@sec {heading}\n{heading.upper()}\n{"-" * min(len(heading), 60)}\n\n{body}')
    if len(text) < 2:
        say('E', 'That page has no guide text')
        return
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n\n'.join(text) + '\n')
    say('G', out)


if __name__ == '__main__':
    # a cancelled download still tidies up its temporary files
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    try:
        if len(sys.argv) == 3 and sys.argv[1] == 'search':
            search(sys.argv[2])
        elif len(sys.argv) == 4 and sys.argv[1] == 'get':
            get(sys.argv[2], sys.argv[3])
        else:
            sys.exit(__doc__)
    except (OSError, ValueError, KeyError) as error:
        say('E', f'Download failed: {error}')
