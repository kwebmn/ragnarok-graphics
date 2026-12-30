#!/usr/bin/env python3
"""item_words.py: dist/item-texts.zip - the items' descriptions in Russian and Ukrainian (core/item_words).

3.0.28-beta.31 (the owner 29.12.2026: «делай»): the item's card and «Довідник» in the interface's language. The
words are the team's own tables (BornRok's), made from its English one that was read against the server's items
(item_texts.py).
An item whose figures are not the English table's stays out: its English words, the server's, are shown.
3.0.29-beta.15 (the owner 30.12.2026: «надо сделать»): the 321 left out were read one by one. A fact's figure (weight,
defense, attack, levels) is the server's now, as in the English words - 82 things told the defense of another server
(15014: 93 for 9); the level a thing needs is told where the tables forgot it; the words' own figures alone are
compared, and those that differ in the writing only («2nd class» and the classes' names) are in READ.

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


# a fact's label -> the column of the server's line; levels of 1 are none
FACTS = {'Вес': 6, 'Вага': 6, 'Защита': 8, 'Захист': 8, 'Сила атаки': 7, 'Уровень оружия': 15, 'Рівень зброї': 15,
         'Требуемый уровень': 16, 'Потрібний рівень': 16}
LEVEL = {'russian': 'Требуемый уровень', 'ukrainian': 'Потрібний рівень'}
WEIGHT = ('Вес', 'Вага')
# told again at the end of a line of words, before the facts themselves
AGAIN = re.compile(r'(?:^| *)(?:\^FFFFFF ?\^000000)? *(?:Класс оружия|Класс|Клас|Тип зброї|Тип|Вес|Вага|Слот головы|'
                   r'Слот голови|Позиция|Позиція) ?: ?\^777777[^^]*\^000000', re.I)
STRAY = re.compile(r'(?<!\^)000000(?=\^000000)')
ENGLISH_FACT = re.compile(r'(?i)\b(?:weight|def|defense|required (?:level|lv|lvl)|requirement|attack strength|atk|'
                          r'attack|weapon level)\s*:\s*\d[\d.]*')

# item -> [(the table's words, the right ones)], Russian and Ukrainian together
SLIPS = {
    656: [('увеличивает скорость атаки.', 'увеличивает скорость атаки.\nПрофессии: ^777777Все, кроме Acolyte, Priest, '
           'Bard, Dancer^000000'),
          ('збільшує швидкість атаки.', 'збільшує швидкість атаки.\nПрофесії: ^777777Усі, крім Acolyte, Priest, Bard, '
           'Dancer^000000')],
    2389: [('чешуи Nana', 'чешуи Naga'), ('луски Nana', 'луски Naga')],
    2433: [('Увеличивает MaxHP на Base Level, умноженный на 10.', 'Увеличивает MaxHP на 10 за каждый Base Level.'),
           ('Збільшує MaxHP на 10 разів по вашому Base Level.', 'Збільшує MaxHP на 10 за кожен Base Level.')],
    2754: [('властивості Нежить', 'раси Нежить')],
    4834: [('\nУрон атак +6%.', ''), ('\nck шкода +6%.', '')],
    7508: [('кольцо^FFFFFF ^000000,', 'кольцо,'), ('обручка,^FFFFFF ^000000 що', 'обручка, що')],
    9028: [('Rice Cake Cute Pet', 'Rice Cake')],
    13013: [('Свойство: ^777777Water', 'Свойство: ^777777Вода'),
            ('Властивість: ^777777Water', 'Властивість: ^777777Вода')],
    13112: [('Paradise Team., З', 'Paradise Team, з')],
}
SLIPS[14510] = SLIPS[656]

# read by hand on 30.12.2026: the English names the classes by numbers («2-1 or 2-2», «2nd Transcendent Class»), or
# writes «Lvl: 40», «Required Lv : 0» the facts already hold
READ = frozenset((2134, 2138, 2433, 2440, 2544, 2660, 2661, 2662, 2717, 5022, 5025, 5130, 5353, 5399, 15014))


def told(lines):
    return [m.group(1) if (m := LABEL.match(line)) else None for line in lines]


def right(item, lines, folder, parts):
    """the table's words with its slips put right and the facts' figures the server's (`parts`, its line)"""
    text = '\n'.join(lines)
    for was, now in SLIPS.get(item, ()):
        text = text.replace(was, now)
    lines = [STRAY.sub('', line) for line in text.split('\n')]
    labels = told(lines)
    first = next((k for k, label in enumerate(labels) if label in WEIGHT or label == 'Тип'), len(lines))
    out = []
    for k, line in enumerate(lines):
        if labels[k] is None and any(label in WEIGHT for label in labels[k + 1:]) and k < first:
            line = AGAIN.sub('', line).rstrip() if AGAIN.search(line) else line
            if not line and lines[k]:
                continue
        elif labels[k] in FACTS:
            column = FACTS[labels[k]]
            have = float(parts[column].split(':')[0] or 0) / (10 if column == 6 else 1)
            if column == 16 and have <= 1:  # none needed
                continue
            line = '%s: ^777777%g^000000' % (labels[k], have)
        out.append(line)
    needs = int(parts[16].split(':')[0] or 0) if parts[16].strip() else 0
    if needs > 1 and LEVEL[folder] not in told(out):
        after = [k for k, label in enumerate(told(out)) if label in WEIGHT]
        out.insert(after[-1] + 1 if after else len(out), '%s: ^777777%d^000000' % (LEVEL[folder], needs))
    return out


def own_figures(lines, english=False):
    """the figures of the words themselves, the facts' left out"""
    if english:
        return figures([ENGLISH_FACT.sub('', COLOUR.sub('', '\n'.join(lines)))])
    return figures([line for line, label in zip(lines, told(lines)) if label not in FACTS])


def main(argv):
    addons, repo = argv[:2]
    out = argv[2] if len(argv) > 2 else 'dist/item-texts.zip'
    english = table(os.path.join(addons, 'english'))
    server = server_items(repo)
    items = [i for i in sorted(server) if i <= 0xFFFF]
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, folder in (('ru.txt', 'russian'), ('uk.txt', 'ukrainian')):
            words = table(os.path.join(addons, folder))
            text, left = [], 0
            for i in items:
                lines = words.get(i)
                same = lines and i in english and figures(lines) == figures(english[i])
                if lines:
                    lines = right(i, lines, folder, server[i])
                if not lines or i not in english or not (same or i in READ or
                                                         own_figures(lines) == own_figures(english[i], True)):
                    left += 1
                    print('%s: %d left' % (name, i))
                    continue
                text.append('\x1e%d\n%s\n' % (i, '\n'.join(once(lines))))
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, ''.join(text).encode('utf-8'), compresslevel=9)
            print('%s: %d items, %d left in English' % (name, len(text), left))


if __name__ == '__main__':
    main(sys.argv[1:])
