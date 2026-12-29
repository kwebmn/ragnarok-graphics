#!/usr/bin/env python3
"""buff_durations.py UATHENA OUT_CPP: the buff timers' table (3.0.4-beta.6) from the server's own data.

Which skill gives which status icon (src/map/status.c set_sc and StatusIconChangeTable, the icons' numbers in
src/map/status.h), how long by level (db/skill_cast_db.txt duration1, else duration2), and the items that give an icon
(db/item_db*.txt `sc_start SC_x,ms`, the longest time). Writes the C++ table core/buff_table.cpp reads. 3.0.7-beta.6:
with their names - a skill's from skill_db (its last column, "Blessing"), an item's of the longest time ("Concentration
Potion") - for the notification of a buff ending.

Usage: python3 -I tools/buff_durations.py /root/uAthena src/core/buff_table_data.cpp [the folder of item_db*.txt]
"""
import re
import sys
from pathlib import Path

MOST_MS = 24 * 3600 * 1000  # a day: longer ones are not buffs to count down


def icons(status_h):
    out = {}
    for name, value in re.findall(r"^\s*(SI_\w+)\s*=\s*(-?\d+)", status_h, re.M):
        out[name] = int(value)
    return out


def links(status_c):
    """(skill name, SC, SI) of set_sc and SC -> SI of the table's own lines, comments left out"""
    text = re.sub(r"//[^\n]*", "", status_c)
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    by_skill = re.findall(r"set_sc\(\s*(\w+)\s*,\s*(SC_\w+)\s*,\s*(SI_\w+)", text)
    sc_si = {}
    for _, sc, icon in by_skill:  # 3.0.29-beta.1: the first icon stays, as set_sc does (a mercenary's SI_BLANK after)
        if sc_si.get(sc, "SI_BLANK") == "SI_BLANK":
            sc_si[sc] = icon
    for sc, si in re.findall(r"StatusIconChangeTable\[\s*(SC_\w+)\s*\]\s*=\s*(SI_\w+)", text):
        sc_si.setdefault(sc, si)
    return by_skill, sc_si


def skill_ids(skill_db):
    """skill name -> (id, its words: "Blessing")"""
    out = {}
    for line in skill_db.splitlines():
        if not line or line.startswith("//"):
            continue
        f = [x.strip() for x in line.split(",")]
        if len(f) > 3 and f[0].isdigit():
            out[f[-2]] = (int(f[0]), f[-1])
    return out


def durations(cast_db):
    out = {}
    for line in cast_db.splitlines():
        line = line.split("//")[0].strip()
        if not line:
            continue
        f = [x.strip() for x in line.split(",")]
        if len(f) < 6 or not f[0].isdigit():
            continue
        def levels(x):
            try:
                return [int(v) for v in x.split(":")]
            except ValueError:
                return []
        one, two = levels(f[4]), levels(f[5])
        out[int(f[0])] = one if any(v > 0 for v in one) else two
    return out


def item_times(item_dbs):
    """SC -> (the longest time an item gives it, that item's name; the first of equals)"""
    out = {}
    for text in item_dbs:
        for line in text.splitlines():
            if line.startswith("//"):
                continue
            f = line.split(",")
            name = f[2].strip() if len(f) > 2 else ""
            for sc, ms in re.findall(r"(?<![\w_])sc_start\d?\s+(SC_\w+)\s*,\s*(\d+)", line):
                if int(ms) > out.get(sc.upper(), (0, ""))[0]:  # the server's constants know no case: SC_STRFood
                    out[sc.upper()] = (int(ms), name)
    return out


# 3.0.29-beta.1 (R-DT7NNB: Halohalo eaten shows nothing): what the items' statuses do, in the letters of the status
# window; "?" the value. Ailments and costumes are left out - they are seen on the character
FOOD_WORDS = {
    "SC_STRFOOD": "STR ?", "SC_AGIFOOD": "AGI ?", "SC_VITFOOD": "VIT ?", "SC_INTFOOD": "INT ?", "SC_DEXFOOD": "DEX ?",
    "SC_LUKFOOD": "LUK ?", "SC_FOOD_STR_CASH": "STR ?", "SC_FOOD_AGI_CASH": "AGI ?", "SC_FOOD_VIT_CASH": "VIT ?",
    "SC_FOOD_INT_CASH": "INT ?", "SC_FOOD_DEX_CASH": "DEX ?", "SC_FOOD_LUK_CASH": "LUK ?", "SC_HITFOOD": "HIT ?",
    "SC_FLEEFOOD": "FLEE ?", "SC_BATKFOOD": "ATK ?", "SC_WATKFOOD": "ATK ?", "SC_MATKFOOD": "MATK ?",
    "SC_INCALLSTATUS": "STR AGI VIT INT DEX LUK ?", "SC_INCSTR": "STR ?", "SC_INCAGI": "AGI ?", "SC_INCVIT": "VIT ?",
    "SC_INCINT": "INT ?", "SC_INCDEX": "DEX ?", "SC_INCLUK": "LUK ?", "SC_INCHIT": "HIT ?", "SC_INCFLEE": "FLEE ?",
    "SC_INCCRI": "CRIT ?", "SC_ATKPOTION": "ATK ?", "SC_MATKPOTION": "MATK ?", "SC_INCMHPRATE": "HP ?%",
    "SC_INCMSPRATE": "SP ?%", "SC_INCATKRATE": "ATK ?%", "SC_INCMATKRATE": "MATK ?%", "SC_INCHITRATE": "HIT ?%",
}
NOT_SHOWN = {"SC_STUN", "SC_FREEZE", "SC_BLIND", "SC_POISON", "SC_DPOISON", "SC_CURSE", "SC_SILENCE", "SC_CONFUSION",
             "SC_SLOWDOWN", "SC_WEDDING", "SC_XMAS", "SC_SUMMER", "SC_ORCISH", "SC_SLEEP", "SC_STONE", "SC_BLEEDING"}
LEAST_MS = 30000  # shorter ones are over before they are looked for


def between(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]


def item_effects(item_dbs, status_h, status_c, skill_c, sc_si, si):
    """Each status an item always gives: (item, SC number, icon or -1, ms, value, flags, name, words). Flags: 1 a new
    one always takes the old one's place (sc_start_overlap), 2 Dispell leaves it, 4 death leaves it"""
    enum = re.sub(r"//[^\n]*|/\*.*?\*/", "", status_h, flags=re.S)
    enum = next(e for e in re.findall(r"enum\s*\w*\s*\{(.*?)\}", enum, re.S) if "SC_INCALLSTATUS" in e)
    number, at = {}, -1
    for part in enum.split(","):
        m = re.match(r"\s*(SC_\w+)\s*(?:=\s*(\w+))?", part)
        if m:
            at = at + 1 if m.group(2) is None else int(m.group(2)) if m.group(2).isdigit() else number[m.group(2)]
            number[m.group(1)] = at
    cases = lambda text: set(re.findall(r"case\s+(SC_\w+)\s*:", text))
    code = re.sub(r"//[^\n]*", "", status_c)
    overlap = between(code, "static int sc_start_overlap(struct sc_start *st)\n{", "case SC_GOSPEL:")
    always = cases(overlap[overlap.index("case SC_COMBO:"):])
    dead = cases(between(code[code.index("int status_change_clear("):], "switch (i)", "continue;"))
    spell = cases(between(skill_c[skill_c.index("case SA_DISPELL:\n"):], "switch (i)", "continue;"))
    out = {}
    for text in item_dbs:
        for line in text.splitlines():
            f = line.split(",")
            if line.startswith("//") or len(f) < 20 or not f[0].isdigit() or "{" not in line:
                continue
            script = line[line.index("{") + 1:line.index("}") if "}" in line else None]
            rows = []
            for sc, ms, value in re.findall(r"(?<![\w_])sc_start4?\s+(SC_\w+)\s*,\s*(\d+)\s*,\s*(-?\w+)", script):
                sc = sc.upper()
                if sc in NOT_SHOWN or sc not in number or not LEAST_MS <= int(ms) <= MOST_MS:
                    continue
                if re.search(r"\bif\b|\brand\b|\?", script):
                    continue  # not always given
                worth = int(value) if re.fullmatch(r"-?\d+", value) else 0
                words = FOOD_WORDS.get(sc, "").replace("?", "%+d" % worth)
                flags = (sc in always) | (sc in spell) << 1 | (sc in dead) << 2
                rows.append((int(f[0]), number[sc], si.get(sc_si.get(sc), -1), int(ms), worth, flags,
                             f[2].strip(), words))
            if rows:
                out[int(f[0])] = rows  # item_db2's over item_db's
    return [r for item in sorted(out) for r in out[item]]


def kept_on(status_c):
    """3.0.18-beta.150: the statuses the server keeps on by itself - status_change_timer re-arms them: every 10
    minutes till cancelled (`1000*600+tick`: Play Dead, Running, Lex Aeterna ...) or each SP drain while the SP lasts
    (`val2+tick` / `val4+tick`: Maximize Power, Cloaking, Chase Walk, Relax) - their skill_cast_db times are no end"""
    text = re.sub(r"//[^\n]*", "", status_c)
    i = text.index("int status_change_timer(")
    body = text[i:text.index("\n}\n", i)]
    out, labels, open_case = set(), [], False
    token = re.compile(r"case\s+(SC_\w+)\s*:|add_timer\s*\((.*?),\s*status_change_timer|\bbreak\s*;|\breturn\b", re.S)
    for m in token.finditer(body):
        if m.group(1):
            labels = labels + [m.group(1)] if open_case else [m.group(1)]
            open_case = True
        elif m.group(2) is not None:
            if re.search(r"1000\s*\*\s*600\s*\+\s*tick|val[24]\s*\+\s*tick", m.group(2)):
                out.update(labels)
            open_case = False
        else:
            open_case = False
    return out


def literal(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    root, out_path = Path(sys.argv[1]), Path(sys.argv[2])
    read = lambda p: (root / p).read_text(encoding="latin-1")
    si = icons(read("src/map/status.h"))
    by_skill, sc_si = links(read("src/map/status.c"))
    ids = skill_ids(read("db/skill_db.txt"))
    times = durations(read("db/skill_cast_db.txt"))
    dbs = Path(sys.argv[3]) if len(sys.argv) > 3 else root / "db"  # the live server's lists, when at hand
    item_dbs = [(dbs / p).read_text(encoding="latin-1") for p in ("item_db.txt", "item_db2.txt") if (dbs / p).exists()]
    effects = item_effects(item_dbs, read("src/map/status.h"), read("src/map/status.c"), read("src/map/skill.c"),
                           sc_si, si)
    items = item_times([read(p) for p in ("db/item_db.txt", "db/item_db2.txt") if (root / p).exists()])
    kept = kept_on(read("src/map/status.c"))
    skills = []
    for skill, sc, icon in by_skill:
        if icon not in si or si[icon] < 0 or skill not in ids:
            continue
        sid, words = ids[skill]
        if sc in kept:  # 3.0.18-beta.150: no end - kept for its name, its time none
            skills.append((si[icon], sid, [0] * 10, skill, words))
            continue
        ms = [v for v in times.get(sid, []) if v > 0]
        if not ms or max(ms) > MOST_MS:
            continue
        ms = (ms + [ms[-1]] * 10)[:10]
        skills.append((si[icon], sid, ms, skill, words))
    things = {}
    for sc, (ms, name) in items.items():
        icon = sc_si.get(sc)
        if icon in si and si[icon] >= 0 and 0 < ms <= MOST_MS and ms > things.get(si[icon], (0, ""))[0]:
            things[si[icon]] = (ms, name)
    for icon in things:  # one icon of many foods (STR +1 for 20 min, +10 for 30): their stat, no time made up
        foods = [e for e in effects if e[2] == icon and e[7]]
        if len({e[6] for e in foods}) > 1:
            times = {e[3] for e in foods}
            things[icon] = (times.pop() if len(times) == 1 else 0, foods[0][7].split()[0] + " food")
    lines = ["// Generated by tools/buff_durations.py from the server's data (uAthena: status.c/.h, skill_db, "
             "skill_cast_db,", "// item_db) - not edited by hand.", '#include "core/buff_table.hpp"', "",
             "namespace uagfx::buffs {", "", "const SkillBuff kSkillBuffs[] = {"]
    for icon, skill, ms, name, words in sorted(skills):
        lines.append("    // " + name)
        head = "    {%d, %d, {%s}," % (icon, skill, ", ".join(str(v) for v in ms))
        tail = " %s}," % literal(words)
        lines += [head + tail] if len(head + tail) <= 120 else [head, "    " + tail]  # the lines' 120
    lines += ["};", "const size_t kSkillBuffCount = sizeof kSkillBuffs / sizeof kSkillBuffs[0];", "",
              "const ItemBuff kItemBuffs[] = {"]
    for icon, (ms, name) in sorted(things.items()):
        lines.append("    {%d, %d, %s}," % (icon, ms, literal(name)))
    lines += ["};", "const size_t kItemBuffCount = sizeof kItemBuffs / sizeof kItemBuffs[0];", "",
              "const ItemEffect kItemEffects[] = {"]
    for item, sc, icon, ms, worth, flags, name, words in effects:
        head = "    {%d, %d, %d, %d, %d, %d," % (item, sc, icon, ms, worth, flags)
        tail = " %s, %s}," % (literal(name), literal(words))
        lines += [head + tail] if len(head + tail) <= 120 else [head, "    " + tail]
    lines += ["};", "const size_t kItemEffectCount = sizeof kItemEffects / sizeof kItemEffects[0];", "",
              "}  // namespace uagfx::buffs", ""]
    out_path.write_text("\n".join(lines), encoding="utf-8")
    print("skills %d, items %d, effects %d -> %s" % (len(skills), len(things), len(effects), out_path))


if __name__ == "__main__":
    main()
