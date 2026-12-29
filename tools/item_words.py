#!/usr/bin/env python3
"""item_words.py: dist/item-texts.zip - the items' descriptions in Russian and Ukrainian (core/item_words).

3.0.28-beta.31 (the owner 29.12.2026: «делай»): the item's card and «Довідник» in the interface's language. The
words are the team's own tables (BornRok's), made from its English one that was read against the server's items
(item_texts.py).
An item whose figures are not the English table's stays out: its English words, the server's, are shown.

  python3 tools/item_words.py ADDONS /root/uAthena [OUT]
      ADDONS  .../addons/final/addons with english, russian, ukrainian (idnum2itemdesctable.txt, UTF-8)

In the archive ru.txt and uk.txt, UTF-8: an item a record - 0x1E, its number, its lines, '\\n' between.
"""
import os
import re
import sys
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from item_texts import blocks  # noqa: E402
from server_item_names import server_items  # noqa: E402

COLOUR = re.compile(r'\^[0-9a-fA-F]{6}')
LABEL = re.compile(r'^(\w[\w ]*?) ?: ?\^777777([^^]*)\^000000$')


def table(folder):
    raw = open(os.path.join(folder, 'idnum2itemdesctable.txt'), 'rb').read()
    return {n: [t.decode('utf-8').rstrip() for t in lines] for n, lines in blocks(raw)}


def figures(lines):
    return {x.lstrip('0') or '0' for x in re.findall(r'\d+', COLOUR.sub('', '\n'.join(lines)))}


def once(lines):
    """A fact told twice («Вес : 3» of the old words, «Вес: 3» of the server's): the later one alone"""
    facts = [m.groups() if (m := LABEL.match(line)) else None for line in lines]
    return [line for k, line in enumerate(lines) if facts[k] is None or facts[k] not in facts[k + 1:]]


def main(argv):
    addons, repo = argv[:2]
    out = argv[2] if len(argv) > 2 else 'dist/item-texts.zip'
    english = table(os.path.join(addons, 'english'))
    items = [i for i in sorted(server_items(repo)) if i <= 0xFFFF]
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, folder in (('ru.txt', 'russian'), ('uk.txt', 'ukrainian')):
            words = table(os.path.join(addons, folder))
            text, left = [], 0
            for i in items:
                lines = words.get(i)
                if not lines or i not in english or figures(lines) != figures(english[i]):
                    left += 1
                    continue
                text.append('\x1e%d\n%s\n' % (i, '\n'.join(once(lines))))
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, ''.join(text).encode('utf-8'), compresslevel=9)
            print('%s: %d items, %d left in English' % (name, len(text), left))


if __name__ == '__main__':
    main(sys.argv[1:])
