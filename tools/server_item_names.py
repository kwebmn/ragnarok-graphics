#!/usr/bin/env python3
"""server_item_names.py: src/core/server_item_names_data.inc - the server's items the client has no name for.

3.0.24-beta.137 (the owner 5.12 on the uAthena update: «надо делать» - items with no name in the client): uAthena's
item_db (item_db.txt + item_db2.txt) has 8023 items, the HD client's idnum2itemdisplaynametable.txt names 5129; 3757
of the server's were shown with no name («You got (1).»). The driver adds a line for each of these when the game reads
its name table (core/server_item_names, win/updates_hook). The Enchanter's stones (db/client_iteminfo.txt - what the
server sends BornRok as 0x7b00) also bring their descriptions. Run it again when the server's item_db changes:

3.0.24-beta.149 (the owner 5.12: «а можно еще описание предметов ... новых», «Сервер + фраза из клиента»): every
other one gets a description made from the server's item list (tools/server_item_descs.py), a weapon's or armor's
unidentified description and its slots (itemslotcounttable.txt); the client's names for the items a box holds.
3.0.24-beta.150: --phrases TSV - the builder's words about an item from a newer English client (the Steam one's
iteminfo; id TAB phrase, '#' lines notes) as the first line of the description made from the item list.

  python3 tools/server_item_names.py [--phrases TSV] /root/uAthena CLIENT_TABLE [OUT]
      /root/uAthena: its origin/main (git show) is read; CLIENT_TABLE: the client's
      data\\english\\idnum2itemdisplaynametable.txt (the HD client's, from its data.grf)
"""
import os
import re
import string
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import server_item_descs as descs  # noqa: E402


def show(repo, path):
    return subprocess.run(['git', '-C', repo, 'show', 'origin/main:' + path], capture_output=True, check=True).stdout


def c_pieces(raw, width=110):
    """bytes as C string literals, byte for byte (the game's code page), each `width` characters at most"""
    out, cur, hexed = [], '', False
    for b in raw:
        c = chr(b)
        if c in '"\\':
            tok = '\\' + c
        elif b == 10:
            tok = '\\n'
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


def c_row(item, texts, last):
    """'    {item, "a", "b", last},' - or, longer than a line (120), a field a line, a long one over several"""
    fields = [c_pieces(t) for t in texts] + [[str(last)]]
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


def db_lines(repo, *paths):
    for path in paths:
        for line in show(repo, path).decode('latin-1').split('\n'):
            line = line.rstrip('\r')
            if line and not line.startswith('//') and line.split(',')[0].strip().isdigit():
                yield line


# 3.0.24-beta.150: the source's own words garbled («I'll be contaminated substances emitted magical power.»)
GARBLED = {6755}


def phrases_of(path):
    """id -> phrase from the builder's server-descs.tsv; a phrase the game's split would break is an error"""
    out = {}
    for n, raw in enumerate(open(path, 'rb').read().split(b'\n'), 1):
        line = raw.rstrip(b'\r')
        if not line.strip() or line.startswith(b'#'):
            continue
        item, _, phrase = line.partition(b'\t')
        text = phrase.decode('cp1252').strip()
        if not item.strip().isdigit() or not text or '#' in text or '\t' in text or text.startswith('//') \
                or text.isdigit() or len(text) > 200:
            raise SystemExit('%s:%d: not a phrase the game can show: %r' % (path, n, raw))
        if int(item) not in GARBLED:
            out[int(item)] = text
    return out


def main(argv):
    phrases = {}
    if argv and argv[0] == '--phrases':
        phrases, argv = phrases_of(argv[1]), argv[2:]
    repo, table = argv[0], argv[1]
    out = argv[2] if len(argv) > 2 else 'src/core/server_item_names_data.inc'
    have, client = set(), {}
    for line in open(table, 'rb').read().split(b'\n'):
        m = re.match(rb'^(\d+)#([^#]*)#', line.strip())
        if m:
            have.add(int(m.group(1)))
            client[int(m.group(1))] = m.group(2).decode('latin-1').replace('_', ' ').strip()
    names, lines = {}, {}
    for line in db_lines(repo, 'db/item_db.txt', 'db/item_db2.txt'):  # item_db2 (the server's own) after: it wins
        parts = line.split(',')
        if len(parts) > 19:
            names[int(parts[0])] = (parts[2].strip().encode('latin-1'), b'')
            lines[int(parts[0])] = line
    for line in show(repo, 'db/client_iteminfo.txt').split(b'\n'):
        line = line.rstrip(b'\r')
        if not line or line.startswith(b'//'):
            continue
        parts = line.split(b'\t')
        if len(parts) >= 3 and parts[0].isdigit():
            names[int(parts[0])] = (parts[1].strip(), parts[2].replace(b'\\n', b'\n'))
    items = {i: client.get(i) or n.decode('latin-1').replace('_', ' ') for i, (n, _) in names.items()}
    skills = {}
    for line in db_lines(repo, 'db/skill_db.txt'):
        m = re.match(r'^(\d+),.*,\s*([A-Za-z0-9_]+),([^,]+)$', line)
        if m:
            skills[int(m.group(1))] = skills[m.group(2).upper()] = m.group(3).strip()
    mobs = {}
    for line in db_lines(repo, 'db/mob_db.txt', 'db/mob_db2.txt'):
        parts = line.split(',')
        if len(parts) > 3:
            mobs[int(parts[0])] = parts[3].strip()
    ctx = descs.Ctx(items, skills, mobs)
    rows, made, said = [], 0, 0
    for item in sorted(names):
        if item in have or item > 0xFFFF:
            continue
        name, desc = names[item]
        name = name.replace(b' ', b'_')
        if not name:
            continue
        line = lines.get(item)
        unknown, slots = (descs.unknown(line), descs.slots_of(line)) if line else ('', 0)
        if not desc and line:
            made_desc = descs.describe(line, ctx)
            if item in phrases:  # 3.0.24-beta.150: the newer client's words first
                made_desc, said = phrases[item] + ('\n' + made_desc if made_desc else ''), said + 1
            desc = made_desc.encode('cp1252')
            made += 1
        rows.append(c_row(item, (name, desc, unknown.encode('latin-1')), slots))
    head = ('// Generated by tools/server_item_names.py from uAthena origin/main (db/item_db.txt, db/item_db2.txt,\n'
            '// db/client_iteminfo.txt, skill_db, mob_db) - the items the HD client names none of, their descriptions\n'
            '// (tools/server_item_descs.py where the server sends none), the unidentified ones and the slots.\n'
            '// Do not edit; run the tool again.\n')
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write(head + '\n'.join(rows) + '\n')
    print('%s: %d items, %d descriptions made from the item list, %d with the newer client\'s words first (of %d)'
          % (out, len(rows), made, said, len(phrases)))


if __name__ == '__main__':
    main(sys.argv[1:])
