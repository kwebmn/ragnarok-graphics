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
3.0.24-beta.147 (the owner's «да» 5.12 to the builder's server-items.grf, «Оновлення клієнта»): --update LIST names the
update GRF's files (a lower-case path a line) - the --more pictures may be there; each look tells which of its
pictures the HD client has itself (known: 1 the picture, 2 the unidentified one) - the driver names the others only
where the game finds their files. --cards TSV (id, illustration): the server's cards' right-click pictures
(Num2CardIllustNameTable.txt) whose cardbmp is in the client or the update - src/core/server_card_illusts_data.inc.

  python3 tools/server_item_looks.py /root/uAthena TABLES FILES [--more TSV] [--update LIST] [--cards TSV] [OUT]
      /root/uAthena: its origin/main (git show) is read; TABLES: a folder with the client's data\\english tables
      idnum2itemresnametable.txt, num2itemresnametable.txt, num2itemdisplaynametable.txt and
      idnum2itemdisplaynametable.txt (the HD client's, from its data.grf); FILES: the client's files, a lower-case
      path a line (hd_client_files.txt of the client build)
"""
import os
import re
import string
import subprocess
import sys

CARD_PICTURE = '이름없는카드'
VARIANT = re.compile(r'^(.*)_(C|J|IL|S|Z|I|P|T)$')


def show(repo, path):
    return subprocess.run(['git', '-C', repo, 'show', 'origin/main:' + path], capture_output=True, check=True).stdout


def c_pieces(text, width=110):
    """text (CP949 in the game's tables) as C string literals, byte for byte - one, or several the compiler joins, each
    `width` characters at most (3.0.24-beta.147: the update's long Korean names)"""
    out, cur, hexed = [], '', False
    for b in text.encode('cp949'):
        c = chr(b)
        if c in '"\\':
            tok = '\\' + c
        elif 32 <= b < 127:
            tok = c
        else:
            tok = '\\x%02x' % b
        sep = '""' if hexed and tok == c and c in string.hexdigits else ''  # a hex digit never read into the escape
        if cur and len(cur) + len(sep) + len(tok) + 2 > width:
            out.append('"' + cur + '"')
            cur, sep = '', ''
        cur += sep + tok
        hexed = tok.startswith('\\x')
    return out + ['"' + cur + '"']


def c_row(item, texts, last=None):
    """'    {item, "a", "b", last},' - or, longer than a line (120), a field a line, a long one over several"""
    fields = [c_pieces(t) for t in texts] + ([[str(last)]] if last is not None else [])
    if all(len(f) == 1 for f in fields):
        one = '    {%s},' % ', '.join([str(item)] + [f[0] for f in fields])
        if len(one) <= 120:
            return one
    lines = ['    {%d,' % item]
    for k, pieces in enumerate(fields):
        for j, piece in enumerate(pieces):
            end = '' if j + 1 < len(pieces) else (',' if k + 1 < len(fields) else '},')
            lines.append('     ' + piece + end)
    return '\n'.join(lines)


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


def option(argv, name):
    if name not in argv:
        return None, argv
    k = argv.index(name)
    return argv[k + 1], argv[:k] + argv[k + 2:]


def valid(v):
    return '#' not in v and not v.startswith('//') and '\n' not in v and '\r' not in v


def main(argv):
    more, argv = option(argv, '--more')
    update, argv = option(argv, '--update')
    cards, argv = option(argv, '--cards')
    repo, tables, files = argv[0], argv[1], argv[2]
    out = argv[3] if len(argv) > 3 else 'src/core/server_item_looks_data.inc'
    res = table(os.path.join(tables, 'idnum2itemresnametable.txt'))
    unres = table(os.path.join(tables, 'num2itemresnametable.txt'))
    unname = table(os.path.join(tables, 'num2itemdisplaynametable.txt'))
    names = table(os.path.join(tables, 'idnum2itemdisplaynametable.txt'))
    have = set(l.strip() for l in open(files, encoding='utf-8'))
    extra = set(l.strip() for l in open(update, encoding='utf-8')) if update else set()
    both = have | extra if extra else have

    def pictured(picture, where=None):
        p = picture.lower()
        where = have if where is None else where
        return all(f in where for f in ('data\\texture\\유저인터페이스\\item\\%s.bmp' % p,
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
            pic, unpic, name = row[1].strip(), row[2].strip(), row[3].strip().replace(' ', '_')
            if item in res or item in looks or item > 0xFFFF or not pictured(pic, both) or not valid(pic):
                continue
            unpic = unpic if unpic and valid(unpic) and pictured(unpic, both) else ''
            looks[item] = (pic, unpic, name if valid(name) else '')
            how['more'] += 1
            how['none'] -= 1
    for item, (a, b, c) in looks.items():
        for v in (a, b, c):
            assert '#' not in v and not v.startswith('//') and '\n' not in v, (item, v)
    rows = []
    for item, (a, b, c) in sorted(looks.items()):
        known = (1 if pictured(a) else 0) | (2 if b and pictured(b) else 0)  # 3.0.24-beta.147
        rows.append(c_row(item, (a, b, c), known))
    head = ('// Generated by tools/server_item_looks.py from uAthena origin/main (db/item_db.txt, db/item_db2.txt)\n'
            '// and the HD client\'s tables - the pictures for the server\'s items the client has none for.\n'
            '// Do not edit; run the tool again.\n')
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write(head + '\n'.join(rows) + '\n')
    print('%s: %d items - %d cards, %d by a variant\'s name, %d by the same name, %d from --more; %d still none'
          % (out, len(rows), how['card'], how['variant'], how['name'], how['more'], how['none']))
    if cards:  # 3.0.24-beta.147: the server's cards' illustrations
        lines = []
        for line in open(cards, encoding='utf-8'):
            row = line.rstrip('\r\n').split('\t')
            if line.startswith('#') or len(row) < 2 or not row[0].isdigit():
                continue
            card, name = int(row[0]), row[1].strip()
            bmp = 'data\\texture\\유저인터페이스\\cardbmp\\%s.bmp' % name.lower()
            if card > 0xFFFF or not name or not valid(name) or bmp not in both:
                continue
            lines.append(c_row(card, (name,)))
        target = os.path.join(os.path.dirname(out), 'server_card_illusts_data.inc')
        with open(target, 'w', encoding='ascii', newline='\n') as f:
            f.write('// Generated by tools/server_item_looks.py --cards from the client build\'s '
                    'server-cards.tsv - the\n// server\'s cards\' illustrations (right click) whose cardbmp the '
                    'client or the update has.\n// Do not edit; run the tool again.\n' + '\n'.join(lines) + '\n')
        print('%s: %d cards\' illustrations' % (target, len(lines)))


if __name__ == '__main__':
    main(sys.argv[1:])
