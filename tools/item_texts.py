#!/usr/bin/env python3
"""item_texts.py: the items' descriptions and slots as the server has them (core/item_texts) - five lists.

3.0.27-beta.65 (R-PSGMNH, a tester on Sleipnir: «не правильно в гри описание предмета» - the site and our BornRok
client right): the HD client's idnum2itemdesctable.txt (2007-2010) says of 1218 of the server's items what is not so
here - Sleipnir's weight 350 for 35, Max HP/SP +10% for +20%, a mace called a sword, a box of 10 for one of 3. The
team's English table (BornRok's, /root/uaroClient/addons/final) was read against the server's item scripts item by
item on 23.12.2026: its words for each item the client has none for or other ones.

  python3 tools/item_texts.py [--phrases TSV] TEAM CLIENT /root/uAthena [OUT]
      TEAM          the team's folder: .../addons/final/addons/english (idnum2itemdesctable.txt, UTF-8)
      CLIENT        the HD client's own data\\english tables, from its data.grf: idnum2itemdesctable.txt,
                    num2itemdesctable.txt, itemslotcounttable.txt, idnum2itemdisplaynametable.txt
                    (/root/uagfx-tools/hdgrf/english, made by hdgrf/get_files.py)
      /root/uAthena its origin/main (git show) is read: which items there are and their figures
      --phrases     the builder's words about a material from a newer English client (out-descs/server-descs.tsv: id
                    TAB phrase), where the team's table tells its kind and weight alone
      OUT           a folder, src/core

  item_texts_data.inc                {number, "words"}   the descriptions (idnum2itemdesctable.txt)
  item_texts_wrong_data.inc          {number, mark}      the client's own blocks to be put right by them
  unknown_item_texts_data.inc        {number, "words"}   the unidentified weapons' and armors' (num2itemdesctable.txt)
  unknown_item_texts_wrong_data.inc  {number, mark}
  item_slots_data.inc                {number, was, slots}  itemslotcounttable.txt: -1 the client has no line for it

A mark (mark() below, itemtexts::markOf in the driver) is a block's letters': the driver puts right the very words
known to be wrong - another table's (corrected since, another language's) stay. An item in neither table: words from
the server's item list (tools/server_item_descs.py), as 3.0.24-beta.149 made them for all.
"""
import os
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import server_item_descs as descs  # noqa: E402
from server_item_names import c_pieces, db_lines, server_items, server_told  # noqa: E402

COLOUR = re.compile(r'\^[0-9a-fA-F]{6}')


def blocks(raw):
    """[(number, its lines)] as the driver splits a descriptions' table (itemtexts::blocksOf): '#' or a line's end
    ends a token, one of digits alone is an item's number, the others after it its lines; a "//" line is a note"""
    out, start = [], 0
    for i, c in enumerate(raw):
        if c not in (10, 13, 35):
            continue
        note = raw.startswith(b'//', start)
        if c == 35 and note:
            continue
        token = raw[start:i]
        start = i + 1
        if not token or note:
            continue
        if token.isdigit():
            out.append((int(token), []))
        elif out:
            out[-1][1].append(token)
    return out


def mark(lines):
    """FNV-1a of a block's letters - no spaces: the same words cut into other lines are the same"""
    h = 0x811C9DC5
    for line in lines:
        for b in line:
            if b not in b' \t':
                h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def clean(line):
    return ' '.join(COLOUR.sub('', line).split())


def words(lines):
    """what a description says, however it is cut, coloured and pointed"""
    return re.sub(r'[^a-z0-9%+\-]', '', ' '.join(clean(x) for x in lines).lower())


FACTS = (('Weight', 6), ('Defense|Defense Rate|Def', 8), ('Attack|Attack Strength|ATK', 7),
         ('Weapon Level|Weapon LV|Weapon Lvl', 15), ('Required Level|Required LV|Required Lvl', 16))
THINGS = ('4', '5', '6', '10')  # the server's types whose text tells their own figures: weapons, armor, cards, arrows


def with_figures(lines, parts):
    """(the lines, a thing's weight, defense, attack and levels in them the server's; [(label, the text's, its)])"""
    out, other = list(lines), []
    for names, column in FACTS:
        for k, line in enumerate(out):
            m = re.search(r'(?:^|(?<=[\s0]))(?:' + names + r')\s*:\s*(?:\^[0-9a-fA-F]{6})?(\d+(?:\.\d+)?)', line, re.I)
            if not m:
                continue
            have = float(parts[column] or 0) / (10 if column == 6 else 1)
            if abs(float(m.group(1)) - have) > 0.051 and not (column == 16 and have <= 1):  # level 1: none needed
                other.append((names.split('|')[0], m.group(1), have))
                out[k] = line[:m.start(1)] + '%g' % have + line[m.end(1):]
            break
    return out, other


# labels left in French (574, 5807) and in Korean (5583's «위치», read as cp1252), and the table's own slips
LABELS = tuple((re.compile(r'(?<![A-Za-z])' + was + r'(?=\s*:)'), label) for was, label in (
    ('Poids', 'Weight'), ('Profession', 'Jobs'), ('\u00c0\u00a7\u00c4\u00a1', 'Location'),
    ('efense Rate', 'Defense Rate'), ('Item Clsss', 'Item Class'), ('Required Leve', 'Required Level'),
    ('Series', 'Item Class')))
WEAPON_CLASS = re.compile(r'Weapon (?:Item )?Class(?=\s*:)')


def labelled(lines, kind):
    """the lines with their labels right for the server's type `kind`: a headgear, a card is no weapon"""
    for was, label in LABELS:
        lines = [was.sub(label, x) for x in lines]
    return [WEAPON_CLASS.sub('Item Class', x) for x in lines] if kind in ('5', '6') else lines


GARBLED = {6755}  # the source's own words garbled («I'll be contaminated substances emitted magical power.»)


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


def pairs(path):
    """number -> value of a game table ("501#Red_Potion#" lines)"""
    return {int(m.group(1)): m.group(2).decode('latin-1')
            for m in re.finditer(rb'(?m)^(\d+)#([^#\n]*)#', open(path, 'rb').read())}


def ctx_of(repo, server, names):
    """what descs.describe needs: the items', skills' and monsters' names"""
    items = {i: (names.get(i) or p[2].strip()).replace('_', ' ').strip() for i, p in server.items()}
    skills, mobs = {}, {}
    for line in db_lines(repo, 'db/skill_db.txt'):
        m = re.match(r'^(\d+),.*,\s*([A-Za-z0-9_]+),([^,]+)$', line)
        if m:
            skills[int(m.group(1))] = skills[m.group(2).upper()] = m.group(3).strip()
    for line in db_lines(repo, 'db/mob_db.txt', 'db/mob_db2.txt'):
        parts = line.split(',')
        if len(parts) > 3:
            mobs[int(parts[0])] = parts[3].strip()
    return descs.Ctx(items, skills, mobs)


def write(folder, name, what, rows):
    with open(os.path.join(folder, name), 'w', encoding='ascii', newline='\n') as f:
        f.write('// Generated by tools/item_texts.py: %s.\n// Do not edit; run the tool again.\n' % what +
                '\n'.join(rows) + '\n')


def text_rows(texts):
    rows = []
    for item, lines in sorted(texts.items()):
        s = '\n'.join(x.replace('\u00a1\u00b0', '"').replace('\u00a1\u00b1', '"').strip() for x in lines)
        if not s.isascii() or '#' in s:
            raise SystemExit('%d: letters the game cannot show: %r' % (item, s))
        pieces = c_pieces(s.encode('ascii'))
        one = '    {%d, %s},' % (item, pieces[0])
        rows.append(one if len(pieces) == 1 and len(one) <= 120 else
                    '    {%d,\n     %s},' % (item, '\n     '.join(pieces)))
    return rows


def in_rows(cells, width):
    return ['    ' + ', '.join(cells[k:k + width]) + ',' for k in range(0, len(cells), width)]


def main(argv):
    phrases = {}
    if argv and argv[0] == '--phrases':
        phrases, argv = phrases_of(argv[1]), argv[2:]
    team_dir, client_dir, repo = argv[:3]
    out = argv[3] if len(argv) > 3 else 'src/core'

    def client(name):
        return os.path.join(client_dir, name)

    raw = open(os.path.join(team_dir, 'idnum2itemdesctable.txt'), 'rb').read()
    team = {item: [x.decode('utf-8') for x in lines] for item, lines in blocks(raw)}
    server = {i: p for i, p in server_items(repo).items() if i <= 0xFFFF}
    told = {i: text.split('\n') for i, (_, text) in server_told(repo).items()}  # its own words of an item first
    own = blocks(open(client('idnum2itemdesctable.txt'), 'rb').read())
    ctx = ctx_of(repo, server, pairs(client('idnum2itemdisplaynametable.txt')))

    right, righted = {}, 0
    for item in sorted(set(server) | set(told)):
        lines = told.get(item) or team.get(item) or descs.describe(','.join(server[item]), ctx).split('\n')
        if item in phrases and all(':' in clean(x) for x in lines):
            lines = [phrases[item]] + lines
        kind = server[item][3].strip() if item in server else ''
        right[item] = labelled(lines, kind)
        if kind in THINGS:  # a box tells the figures of what is in it
            right[item], other = with_figures(right[item], server[item])
            for label, was, have in other:
                print('%d: %s %s -> %g' % (item, label, was, have))
            righted += len(other)

    has = {item for item, _ in own}
    texts, wrong = {item: lines for item, lines in right.items() if item not in has and any(lines)}, set()
    missing = len(texts)
    for item, lines in own:
        if item in right and words(x.decode('cp1252', 'replace') for x in lines) != words(right[item]):
            texts[item] = right[item]
            wrong.add((item, mark(lines)))
    write(out, 'item_texts_data.inc', 'the descriptions the HD client has none for or other ones', text_rows(texts))
    marks = ['{%d, 0x%08xu}' % w for w in sorted(wrong)]
    write(out, 'item_texts_wrong_data.inc', 'the HD client\'s descriptions that are not so on the server',
          in_rows(marks, 5))
    print('%d descriptions: %d the client has none for, %d it has other words for (%d blocks); %d figures of the '
          'team\'s by the server\'s list' % (len(texts), missing, len({w[0] for w in wrong}), len(wrong), righted))

    unknown, wrong = {}, set()
    own = blocks(open(client('num2itemdesctable.txt'), 'rb').read())
    has = {item for item, _ in own}
    for item, parts in server.items():
        text = descs.unknown(','.join(parts)) if item not in has else ''
        if text:
            unknown[item] = text.split('\n')
    missing = len(unknown)
    for item, lines in own:
        kind = server[item][3].strip() if item in server else ''
        if kind in ('4', '5'):  # weapons and armor alone are ever unidentified
            text = [x.decode('cp1252') for x in lines]
            made, _ = with_figures(labelled(text, kind), server[item])
            if made != text:
                unknown[item] = made
                wrong.add((item, mark(lines)))
    write(out, 'unknown_item_texts_data.inc', 'the unidentified weapons\' and armors\' descriptions the HD client has '
          'none for,\n// or with other figures and labels', text_rows(unknown))
    write(out, 'unknown_item_texts_wrong_data.inc', 'the HD client\'s unidentified ones with other figures and labels',
          in_rows(['{%d, 0x%08xu}' % w for w in sorted(wrong)], 5))
    print('%d unidentified: %d the client has none for, %d with other figures or labels'
          % (len(unknown), missing, len(wrong)))

    was = pairs(client('itemslotcounttable.txt'))
    cells = []
    for item in sorted(server):
        slots = descs.slots_of(','.join(server[item]))
        if item in was and int(was[item]) != slots or item not in was and slots:
            cells.append('{%d, %d, %d}' % (item, int(was.get(item, -1)), slots))
    write(out, 'item_slots_data.inc', 'the slots\' counts the HD client has none for (-1) or other ones',
          in_rows(cells, 7))
    print('%d slots\' counts: %d the client has none for' % (len(cells), sum(', -1,' in c for c in cells)))


if __name__ == '__main__':
    main(sys.argv[1:])
