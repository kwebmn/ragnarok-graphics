#!/usr/bin/env python3
"""server_item_looks.py: src/core/server_item_looks_data.inc - pictures for the server's items the client has none for.

3.0.24-beta.145 (the owner 5.12 «сделай по максимуму»): 1482 of uAthena's items have no picture in the HD client's
idnum2itemresnametable.txt - a red «no» sign in the bag and in «obtained» (a Scaraba Card, 5.12 on the desktop). Those
whose look the client has get its pictures when the game reads its picture tables (core/server_item_names,
win/updates_hook):
  - a card (the server's type 6): the cards' own picture, as each of the client's cards has (unidentified: «Card»);
  - an item of another's look - its Aegis name that one's with a variant's ending (_C _J _IL _S _Z _I _P _T: Claymore_C,
    War_Axe_IL) or its name that one's (F_Executioner_C «Executioner»), of the same item type: that one's pictures and
    its unidentified name, where the client has the pictures (item\\ .bmp, sprite\\아이템\\ .spr and .act).
The rest wait for their pictures from a newer client (/root/uaro-client-build/UPDATE-2026-12-05-tasks.md); a list of
those (TSV, UTF-8: id, picture, unidentified picture, unidentified name) comes in with --more.

  python3 tools/server_item_looks.py /root/uAthena TABLES FILES [--more TSV] [OUT]
      /root/uAthena: its origin/main (git show) is read; TABLES: a folder with the client's data\\english tables
      idnum2itemresnametable.txt, num2itemresnametable.txt, num2itemdisplaynametable.txt and
      idnum2itemdisplaynametable.txt (the HD client's, from its data.grf); FILES: the client's files, a lower-case
      path a line (hd_client_files.txt of the client build)
"""
import os
import re
import subprocess
import sys

CARD_PICTURE = '이름없는카드'
VARIANT = re.compile(r'^(.*)_(C|J|IL|S|Z|I|P|T)$')


def show(repo, path):
    return subprocess.run(['git', '-C', repo, 'show', 'origin/main:' + path], capture_output=True, check=True).stdout


def c_string(text):
    """text (CP949 in the game's tables) as a C string literal, byte for byte"""
    out = ''
    for b in text.encode('cp949'):
        c = chr(b)
        if c in '"\\':
            out += '\\' + c
        elif 32 <= b < 127:
            out += c
        else:
            out += '\\x%02x""' % b  # "" ends the escape: the next character is never read as a hex digit
    return '"' + out + '"'


def table(path):
    """number -> value of a game table ("501#Red_Potion#" lines; "//" notes skipped)"""
    out = {}
    for line in open(path, 'rb').read().decode('cp949', 'replace').replace('\r', '').split('\n'):
        if line.startswith('//'):
            continue
        parts = line.split('#')
        if len(parts) >= 2 and parts[0].strip().isdigit() and parts[1].strip():
            out[int(parts[0])] = parts[1].strip()
    return out


def server_items(repo):
    """number -> (Aegis name, name, type); item_db2 (the server's own) after: its line wins"""
    items = {}
    for path in ('db/item_db.txt', 'db/item_db2.txt'):
        for line in show(repo, path).decode('latin-1').split('\n'):
            line = line.rstrip('\r')
            if not line or line.startswith('//'):
                continue
            parts = line.split(',')
            if len(parts) > 3 and parts[0].strip().isdigit():
                items[int(parts[0])] = (parts[1].strip(), parts[2].strip(), parts[3].strip())
    return items


def main(argv):
    more = None
    if '--more' in argv:
        k = argv.index('--more')
        more = argv[k + 1]
        argv = argv[:k] + argv[k + 2:]
    repo, tables, files = argv[0], argv[1], argv[2]
    out = argv[3] if len(argv) > 3 else 'src/core/server_item_looks_data.inc'
    res = table(os.path.join(tables, 'idnum2itemresnametable.txt'))
    unres = table(os.path.join(tables, 'num2itemresnametable.txt'))
    unname = table(os.path.join(tables, 'num2itemdisplaynametable.txt'))
    names = table(os.path.join(tables, 'idnum2itemdisplaynametable.txt'))
    have = set(l.strip() for l in open(files, encoding='utf-8'))

    def pictured(picture):
        p = picture.lower()
        return all(f in have for f in ('data\\texture\\유저인터페이스\\item\\%s.bmp' % p,
                                       'data\\sprite\\아이템\\%s.spr' % p, 'data\\sprite\\아이템\\%s.act' % p))

    items = server_items(repo)
    by_aegis = {v[0].lower(): k for k, v in items.items()}
    by_name = {}
    for k in sorted(names):
        by_name.setdefault(names[k].replace('_', ' ').lower(), []).append(k)
    looks, how = {}, {'card': 0, 'variant': 0, 'name': 0, 'more': 0, 'none': 0}
    for item in sorted(items):
        if item in res or item > 0xFFFF:
            continue
        aegis, name, kind = items[item]
        if kind == '6':
            looks[item] = (CARD_PICTURE, CARD_PICTURE, 'Card')
            how['card'] += 1
            continue
        like = None
        m = VARIANT.match(aegis)
        if m:
            other = by_aegis.get(m.group(1).lower())
            if other and other != item and other in res and items[other][2] == kind and pictured(res[other]):
                like, why = other, 'variant'
        if like is None:
            for other in by_name.get(name.replace('_', ' ').lower(), []):
                if other != item and other in res and other in items and items[other][2] == kind \
                        and pictured(res[other]):
                    like, why = other, 'name'
                    break
        if like is None:
            how['none'] += 1
            continue
        u = unres.get(like, '')
        looks[item] = (res[like], u if u and pictured(u) else '', unname.get(like, ''))
        how[why] += 1
    if more:
        for line in open(more, encoding='utf-8'):
            row = line.rstrip('\r\n').split('\t')
            if line.startswith('#') or len(row) < 4 or not row[0].isdigit():
                continue
            item = int(row[0])
            if item in res or item in looks or item > 0xFFFF or not pictured(row[1]):
                continue
            looks[item] = (row[1], row[2] if row[2] and pictured(row[2]) else '', row[3].replace(' ', '_'))
            how['more'] += 1
            how['none'] -= 1
    for item, (a, b, c) in looks.items():
        for v in (a, b, c):
            assert '#' not in v and not v.startswith('//') and '\n' not in v, (item, v)
    rows = []
    for item, (a, b, c) in sorted(looks.items()):
        row = '    {%d, %s, %s, %s},' % (item, c_string(a), c_string(b), c_string(c))
        if len(row) > 120:  # the fields a line each (the repo's lines 120 at most)
            row = '    {%d,\n     %s,\n     %s,\n     %s},' % (item, c_string(a), c_string(b), c_string(c))
        rows.append(row)
    head = ('// Generated by tools/server_item_looks.py from uAthena origin/main (db/item_db.txt, db/item_db2.txt)\n'
            '// and the HD client\'s tables - the pictures for the server\'s items the client has none for.\n'
            '// Do not edit; run the tool again.\n')
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write(head + '\n'.join(rows) + '\n')
    print('%s: %d items - %d cards, %d by a variant\'s name, %d by the same name, %d from --more; %d still none'
          % (out, len(rows), how['card'], how['variant'], how['name'], how['more'], how['none']))


if __name__ == '__main__':
    main(sys.argv[1:])
