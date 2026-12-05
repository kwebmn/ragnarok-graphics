#!/usr/bin/env python3
"""server_item_descs.py: a description for a server's item from the server's own item list.

3.0.24-beta.149 (the owner 5.12: «а можно еще описание предметов ... новых», then «Сервер + фраза из клиента»): 3072
of the server's items the HD client has a name for (3.0.24-beta.137) and no description get one made from uAthena's
item_db - as the client's own (old iRO) descriptions read, and as our item card reads them (core/item_desc: «Label:
^777777value^000000» facts): its class, attack or defense, weight, property, levels, slots and jobs, and above them
what its script does, in the client's words («STR +2», «Increase damage on Undead monsters by 20%.»). A script's part
with no words here - «Has a special effect.»; never another server's text. A phrase about the item from a newer client
(the builder's, the materials) - a later step. tools/server_item_names.py calls describe() and unknown().
"""
import re

# the client's own words (its idnum2itemdesctable.txt, data\english\ of the HD client)
WEAPONS = {1: 'Dagger', 2: 'One-handed Sword', 3: 'Two-handed Sword', 4: 'One-handed Spear', 5: 'Two-handed Spear',
           6: 'One-handed Axe', 7: 'Two-handed Axe', 8: 'Mace', 9: 'Two-handed Mace', 10: 'Staff', 11: 'Bow',
           12: 'Knuckle', 13: 'Musical Instrument', 14: 'Whip', 15: 'Book', 16: 'Katar', 17: 'Revolver', 18: 'Rifle',
           19: 'Gatling Gun', 20: 'Shotgun', 21: 'Grenade Launcher', 22: 'Huuma Shuriken', 23: 'Two-handed Staff'}
AMMO = {1: 'Arrow', 2: 'Throwing Dagger', 3: 'Bullet', 4: 'Shell', 5: 'Grenade', 6: 'Shuriken', 7: 'Kunai',
        8: 'Cannonball', 9: 'Throwing Weapon'}
ELEMENTS = ['Neutral', 'Water', 'Earth', 'Fire', 'Wind', 'Poison', 'Holy', 'Shadow', 'Ghost', 'Undead']
RACES = ['Formless', 'Undead', 'Brute', 'Plant', 'Insect', 'Fish', 'Demon', 'Demihuman', 'Angel', 'Dragon', 'Boss',
         'Normal']
SIZES = ['Small', 'Medium', 'Large']
EFFECTS = ['Stone Curse', 'Freeze', 'Stun', 'Sleep', 'Poison', 'Curse', 'Silence', 'Confusion', 'Blind', 'Bleeding',
           'Deadly Poison']
CONSTANTS = {}  # the server's names of them (db/const.txt), lower case
for _i, _n in enumerate(['neutral', 'water', 'earth', 'fire', 'wind', 'poison', 'holy', 'dark', 'ghost', 'undead']):
    CONSTANTS['ele_' + _n] = _i
for _i, _n in enumerate(['formless', 'undead', 'brute', 'plant', 'insect', 'fish', 'demon', 'demihuman', 'angel',
                         'dragon', 'boss', 'nonboss']):
    CONSTANTS['rc_' + _n] = _i
for _i, _n in enumerate(['stone', 'freeze', 'stun', 'sleep', 'poison', 'curse', 'silence', 'confusion', 'blind',
                         'bleeding', 'dpoison']):
    CONSTANTS['eff_' + _n] = _i
CONSTANTS['eff_stan'] = 2
for _i, _n in enumerate(['small', 'medium', 'large']):
    CONSTANTS['size_' + _n] = _i
# the statuses sc_end takes away
CURES = {'sc_poison': 'Poison', 'sc_silence': 'Silence', 'sc_blind': 'Blind', 'sc_confusion': 'Confusion',
         'sc_curse': 'Curse', 'sc_hallucination': 'Hallucination', 'sc_stone': 'Stone Curse', 'sc_freeze': 'Freeze',
         'sc_stun': 'Stun', 'sc_sleep': 'Sleep', 'sc_bleeding': 'Bleeding', 'sc_dpoison': 'Deadly Poison'}
# eAthena's jobs by their bit (item_db's Job), in the families the client names together
JOBS = {0: 'Novice', 1: 'Swordman', 2: 'Mage', 3: 'Archer', 4: 'Acolyte', 5: 'Merchant', 6: 'Thief', 7: 'Knight',
        8: 'Priest', 9: 'Wizard', 10: 'Blacksmith', 11: 'Hunter', 12: 'Assassin', 14: 'Crusader', 15: 'Monk',
        16: 'Sage', 17: 'Rogue', 18: 'Alchemist', 19: 'Bard', 21: 'Taekwon', 22: 'Star Gladiator', 23: 'Soul Linker',
        24: 'Gunslinger', 25: 'Ninja'}
FAMILIES = [(1, 7, 14), (2, 9, 16), (3, 11, 19), (4, 8, 15), (5, 10, 18), (6, 12, 17), (21, 22, 23)]
SPECIAL = 'Has a special effect.'


def fact(label, value):
    return '%s: ^777777%s^000000' % (label, value)


def tenths(v):
    """item_db's weight (tenths) as the client writes it: 7, 1.5"""
    return str(v // 10) if v % 10 == 0 else '%d.%d' % (v // 10, v % 10)


def hundredths(v, div):
    """a rate of 1/div per cent (bAddEff: 1/100, bAutoSpell: 1/10) as words: 5, 0.5, 2.25"""
    whole, rest = divmod(abs(v), div)
    text = str(whole) if not rest else ('%d.%0*d' % (whole, len(str(div)) - 1, rest)).rstrip('0')
    return ('-' if v < 0 else '') + text


def span(ms):
    """a duration (milliseconds) in words: 30 minutes, 1 hour, 90 seconds"""
    s = ms // 1000
    for size, word in ((86400, 'day'), (3600, 'hour'), (60, 'minute'), (1, 'second')):
        if s >= size and s % size == 0:
            n = s // size
            return '%d %s%s' % (n, word, '' if n == 1 else 's')
    return '%d seconds' % s


def signed(v):
    return '+%d' % v if v >= 0 else '-%d' % -v


def num(text):
    text = text.strip()
    if re.fullmatch(r'-?\d+', text):
        return int(text)
    return CONSTANTS.get(text.lower())


def args_of(text):
    """a command's arguments: split at commas outside brackets and quotes"""
    out, depth, cur, quote = [], 0, '', False
    for c in text:
        if c == '"':
            quote = not quote
        if not quote and c in '([':
            depth += 1
        if not quote and c in ')]':
            depth -= 1
        if c == ',' and depth == 0 and not quote:
            out.append(cur.strip())
            cur = ''
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def statements(script):
    """a script's statements (';' outside braces and quotes); None for a block or a condition"""
    script = re.sub(r'/\*.*?\*/', ' ', script, flags=re.S)
    script = re.sub(r'//[^\n]*', ' ', script)
    out, depth, cur, quote = [], 0, '', False
    for c in script:
        if c == '"':
            quote = not quote
        if not quote and c == '{':
            depth += 1
        if not quote and c == '}':
            depth -= 1
        if c == ';' and depth == 0 and not quote:
            if cur.strip():
                out.append(cur.strip())
            cur = ''
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def split_line(line):
    """an item_db.txt line: its 19 fields and its three scripts (the use, the equip, the unequip)"""
    head, k = [], 0
    for _ in range(19):
        j = line.index(',', k)
        head.append(line[k:j].strip())
        k = j + 1
    scripts, depth, start, quote = [], 0, None, False
    for j in range(k, len(line)):
        c = line[j]
        if c == '"':
            quote = not quote
        if quote:
            continue
        if c == '{':
            if depth == 0:
                start = j + 1
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                scripts.append(line[start:j].strip())
    return head, scripts + [''] * (3 - len(scripts))


def jobs_of(mask, upper, gender):
    if mask & 0x3EFDFFF == 0x3EFDFFF:  # every job eAthena knows (bits 13 and 20 unused)
        words = 'All'
    elif mask & 0x3EFDFFE == 0x3EFDFFE:
        words = 'All except Novice'
    else:
        full, single = [], []
        if mask & 1:
            single.append('Novice')
        for fam in FAMILIES:
            have = [b for b in fam if mask >> b & 1]
            if len(have) == len(fam):
                full.append(JOBS[fam[0]])
            else:
                single += [JOBS[b] for b in have]
        for b in (24, 25):
            if mask >> b & 1:
                single.append(JOBS[b])
        if gender == 0:
            single = ['Dancer' if j == 'Bard' else j for j in single]
        elif gender == 2:
            single = ['Bard and Dancer' if j == 'Bard' else j for j in single]
        if full and single in ([], ['Novice']):  # «Swordman, Merchant and Thief Classes», as the client
            parts, tail = single + full, ' Classes'
        else:
            parts, tail = [f + ' Classes' for f in full] + single, ''
        if not parts:
            return ''
        words = listed(parts) + tail
    if upper == 2:
        words = 'Transcendent ' + words
    elif upper == 4:
        words = 'Baby ' + words
    return words


class Ctx:
    """the names a description quotes: items (the client's names first), skills, monsters"""

    def __init__(self, items=None, skills=None, mobs=None):
        self.items, self.skills, self.mobs = items or {}, skills or {}, mobs or {}

    def item(self, ref):
        n = num(ref)
        return self.items.get(n) if n is not None else None

    def skill(self, ref):
        ref = ref.strip().strip('"')
        n = num(ref)
        return self.skills.get(n if n is not None else ref.upper())

    def mob(self, ref):
        n = num(ref)
        return self.mobs.get(n) if n is not None else None


STATS = {'bstr': 'STR', 'bagi': 'AGI', 'bvit': 'VIT', 'bint': 'INT', 'bdex': 'DEX', 'bluk': 'LUK',
         'ballstats': 'All Stats', 'bagivit': 'AGI and VIT', 'bagidexstr': 'AGI, DEX and STR', 'batk': 'ATK',
         'batk2': 'ATK', 'bbaseatk': 'ATK', 'bmatk': 'MATK', 'bmatk1': 'MATK', 'bmatk2': 'MATK', 'bdef': 'DEF',
         'bdef2': 'DEF', 'bmdef': 'MDEF', 'bmdef2': 'MDEF', 'bhit': 'HIT', 'bflee': 'FLEE',
         'bflee2': 'Perfect Dodge', 'bcritical': 'CRIT', 'baspd': 'ASPD', 'bmaxhp': 'Max HP', 'bmaxsp': 'Max SP'}
RATES = {'batkrate': 'ATK', 'bmatkrate': 'MATK', 'bdefrate': 'DEF', 'bdef2rate': 'DEF', 'bmdefrate': 'MDEF',
         'bhitrate': 'HIT', 'bfleerate': 'FLEE', 'bcriticalrate': 'CRIT', 'baspdrate': 'ASPD',
         'bmaxhprate': 'Max HP', 'bmaxsprate': 'Max SP', 'bhprecovrate': 'HP Recovery',
         'bsprecovrate': 'SP Recovery'}
MORE_LESS = {'bcritatkrate': ('Increase critical damage by %s%%.', 'Reduce critical damage by %s%%.'),
             'blongatkrate': ('Increase damage of long ranged attacks by %s%%.',
                              'Reduce damage of long ranged attacks by %s%%.'),
             'bcastrate': ('Increase cast time by %s%%.', 'Reduce cast time by %s%%.'),
             'bdelayrate': ('Increase after-cast delay by %s%%.', 'Reduce after-cast delay by %s%%.'),
             'busesprate': ('Increase SP consumption of skills by %s%%.', 'Reduce SP consumption of skills by %s%%.'),
             'bspeedrate': ('Increase movement speed by %s%%.', 'Reduce movement speed by %s%%.'),
             'bhealpower': ('Increase the effect of healing skills by %s%%.',
                            'Reduce the effect of healing skills by %s%%.')}
FLAGS = {'bunbreakableweapon': 'The weapon cannot be broken.', 'bunbreakablearmor': 'The armor cannot be broken.',
         'bunbreakablehelm': 'The headgear cannot be broken.', 'bunbreakableshield': 'The shield cannot be broken.',
         'bnoknockback': 'Prevents knock back.', 'bnocastcancel': 'Casting cannot be interrupted.',
         'bnogemstone': 'Skills need no Gemstones.', 'bintravision': 'Reveals hidden enemies.',
         'bnosizefix': 'No size penalty on damage.'}


def bonus1(name, a, ctx):
    """bonus bX,n - its line, or None"""
    k = name.lower()
    v = num(a[0]) if a else None
    if k in FLAGS:
        return FLAGS[k]
    if v is None:
        return None
    if k in STATS:
        return '%s %s' % (STATS[k], signed(v))
    if k in RATES:
        return '%s %s%%' % (RATES[k], signed(v))
    if k in MORE_LESS:
        more, less = MORE_LESS[k]
        return (more if v >= 0 else less) % abs(v)
    words = {
        'bsplashrange': 'Attacks also hit enemies within %d cells of the target.' % v,
        'bshortweapondamagereturn': 'Reflect %d%% of melee damage back to the attacker.' % v,
        'bmagicdamagereturn': 'Reflect %d%% of magic damage back to the caster.' % v,
        'bignoremdefrate': "Ignore %d%% of the enemy's MDEF." % v,
        'bspdrainvalue': 'Gain %d SP with each attack.' % v,
        'bhpdrainvalue': 'Gain %d HP with each attack.' % v,
        'bhpgainvalue': 'Gain %d HP each time a monster is killed by a melee attack.' % v,
        'bspgainvalue': 'Gain %d SP each time a monster is killed by a melee attack.' % v,
        'bmagichpgainvalue': 'Gain %d HP each time a monster is killed by magic.' % v,
        'bmagicspgainvalue': 'Gain %d SP each time a monster is killed by magic.' % v,
        'bbreakarmorrate': "Enable a %s%% chance of breaking the enemy's armor with each attack." % hundredths(v, 100),
        'bbreakweaponrate': "Enable a %s%% chance of breaking the enemy's weapon with each attack." % hundredths(v, 100),
        'batkrange': 'Increase attack range by %d.' % v,
        'bperfecthitrate': 'Enable a %d%% chance of an attack that never misses.' % v,
        'bnoregen': {1: 'Disables natural HP recovery.', 2: 'Disables natural SP recovery.'}.get(v),
        'bdefele': "Change the armor's property to %s." % (ELEMENTS[v] if 0 <= v < 10 else '?'),
        'bignoredefrace': 'Ignore the DEF of %s monsters.' % (RACES[v] if 0 <= v < 12 else '?'),
    }
    line = words.get(k)
    return None if line is None or '?' in line else line


def bonus2(name, a, ctx):
    k = name.lower()
    if len(a) < 2:
        return None
    x, v = num(a[0]), num(a[1])
    race = RACES[x] if x is not None and 0 <= x < 12 else None
    ele = ELEMENTS[x] if x is not None and 0 <= x < 10 else None
    eff = EFFECTS[x] if x is not None and 0 <= x < 11 else None
    size = SIZES[x] if x is not None and 0 <= x < 3 else None
    if v is None and k not in ('bskillatk', 'bskillheal', 'bcastrate', 'baddskillblow'):
        return None
    more = v is not None and v >= 0
    av = abs(v) if v is not None else 0
    target = {'baddrace': race, 'bsubrace': race, 'bmagicaddrace': race, 'baddele': ele, 'bmagicaddele': ele,
              'bsubele': ele, 'baddsize': size}
    if target.get(k):  # merged with the same kind and value: «on Small, Medium and Large size monsters»
        return ('merge', k, v, target[k])
    if k == 'bexpaddrace' and race:
        return '%s experience gained from %s monsters by %d%%.' % ('Increase' if more else 'Reduce', race, av)
    if k == 'bcriticaladdrace' and race:
        return 'CRIT %s against %s monsters.' % (signed(v), race)
    if k in ('baddeff', 'baddeff2') and eff:
        who = 'an enemy' if k == 'baddeff' else 'yourself'
        return 'Enable a %s%% chance of inflicting the ^880000%s^000000 status on %s with each attack.' % (
            hundredths(v, 100), eff, who)
    if k == 'breseff' and eff:
        return 'Increase resistance to the ^880000%s^000000 status by %s%%.' % (eff, hundredths(v, 100))
    if k == 'bweaponcomarace' and race:
        return 'Enable a %s%% chance of inflicting Coma on %s monsters with each attack.' % (hundredths(v, 100), race)
    if k in ('bhpdrainrate', 'bspdrainrate') and x is not None:
        return 'Enable a %s%% chance of gaining %d%% of the damage inflicted on an enemy as %s with each attack.' % (
            hundredths(x, 10), v, 'HP' if k == 'bhpdrainrate' else 'SP')
    if k == 'bspvanishrate' and x is not None:
        return "Enable a %s%% chance of destroying %d%% of the enemy's SP with each attack." % (hundredths(x, 10), v)
    if k in ('bhpregenrate', 'bspregenrate') and x is not None:
        return 'Recover %d %s every %s.' % (x, 'HP' if k == 'bhpregenrate' else 'SP', span(v))
    if k == 'bhplossrate' and x is not None:
        return 'Lose %d HP every %s.' % (x, span(v))
    if k == 'baddmonsterdropitem':
        item = ctx.item(a[0])
        if item:
            return 'Enable a %s%% chance of gaining ^000088%s^000000 each time a monster is killed.' % (
                hundredths(v, 100), item)
    if k == 'badditemhealrate':
        item = ctx.item(a[0])
        if item:
            return 'Increase the recovery of ^000088%s^000000 by %d%%.' % (item, v)
    skill = ctx.skill(a[0]) if k in ('bskillatk', 'bskillheal', 'bcastrate', 'baddskillblow') else None
    if skill and v is not None:
        if k == 'bskillatk':
            return '%s damage of ^008800%s^000000 by %d%%.' % ('Increase' if more else 'Reduce', skill, av)
        if k == 'bskillheal':
            return '%s the healing of ^008800%s^000000 by %d%%.' % ('Increase' if more else 'Reduce', skill, av)
        if k == 'bcastrate':
            return '%s the cast time of ^008800%s^000000 by %d%%.' % ('Increase' if more else 'Reduce', skill, av)
        if k == 'baddskillblow':
            return '^008800%s^000000 pushes the target back %d cells.' % (skill, v)
    return None


MERGED = {'baddrace': ('%s damage on %s monsters by %d%%.', 'Increase', 'Decrease'),
          'bsubrace': ('%s damage from %s monsters by %d%%.', 'Reduce', 'Increase'),
          'bmagicaddrace': ('%s magic damage on %s monsters by %d%%.', 'Increase', 'Decrease'),
          'baddele': ('%s damage on %s property monsters by %d%%.', 'Increase', 'Decrease'),
          'bmagicaddele': ('%s magic damage on %s property monsters by %d%%.', 'Increase', 'Decrease'),
          'bsubele': ('%s damage from %s property attacks by %d%%.', 'Reduce', 'Increase'),
          'baddsize': ('%s damage on %s size monsters by %d%%.', 'Increase', 'Decrease')}


def listed(words):
    return ', '.join(words[:-1]) + ' and ' + words[-1] if len(words) > 1 else words[0]


def bonus_n(n, name, a, ctx):
    k = name.lower()
    if k in ('bautospell', 'bautospellwhenhit') and len(a) >= 3:
        skill, lv, rate = ctx.skill(a[0]), num(a[1]), num(a[2])
        if skill and lv is not None and rate is not None:
            when = 'with each attack' if k == 'bautospell' else 'when hit'  # on whom: the server's choice
            return 'Enable a %s%% chance of casting ^008800Level %d %s^000000 %s.' % (hundredths(rate, 10), lv, skill,
                                                                                    when)
    if k == 'baddmonsterdropitem' and n == 3 and len(a) >= 3:
        item, race, rate = ctx.item(a[0]), num(a[1]), num(a[2])
        if item and race is not None and 0 <= race < 12 and rate is not None:
            return 'Enable a %s%% chance of gaining ^000088%s^000000 each time a %s monster is killed.' % (
                hundredths(rate, 100), item, RACES[race])
    if k in ('baddeff', 'baddeff2') and n == 3:
        return bonus2(name, a[:2], ctx)
    return None


def heal(cmd, a):
    def amount(text):
        m = re.fullmatch(r'rand\((-?\d+),(-?\d+)\)', text.replace(' ', ''))
        if m:
            return '%s - %s' % (m.group(1), m.group(2))
        return text if re.fullmatch(r'\d+', text) else None
    if len(a) < 2:
        return None
    hp, sp = amount(a[0]), amount(a[1])
    if hp is None or sp is None:
        return None
    pct = '%' if cmd == 'percentheal' else ''
    of = ' of' if pct else ''
    parts = [('%s%s%s HP' % (hp, pct, of)) if hp != '0' else '', ('%s%s%s SP' % (sp, pct, of)) if sp != '0' else '']
    parts = [p for p in parts if p]
    if not parts:
        return None
    return 'Restores ^000088%s^000000.' % ' and '.join(parts)


STATUS = {
    'sc_strfood': 'STR %s', 'sc_incstr': 'STR %s', 'sc_agifood': 'AGI %s', 'sc_incagi': 'AGI %s',
    'sc_vitfood': 'VIT %s', 'sc_incvit': 'VIT %s', 'sc_intfood': 'INT %s', 'sc_incint': 'INT %s',
    'sc_dexfood': 'DEX %s', 'sc_incdex': 'DEX %s', 'sc_lukfood': 'LUK %s', 'sc_incluk': 'LUK %s',
    'sc_hitfood': 'HIT %s', 'sc_inchit': 'HIT %s', 'sc_fleefood': 'FLEE %s', 'sc_incflee': 'FLEE %s',
    'sc_inchitrate': 'HIT %s%%', 'sc_incfleerate': 'FLEE %s%%', 'sc_atkpotion': 'ATK %s', 'sc_matkpotion': 'MATK %s',
    'sc_matkfood': 'MATK %s', 'sc_incatkrate': 'ATK %s%%', 'sc_incmatkrate': 'MATK %s%%',
    'sc_incmhprate': 'Max HP %s%%', 'sc_incmsprate': 'Max SP %s%%', 'sc_incmhp': 'Max HP %s',
    'sc_incmsp': 'Max SP %s', 'sc_incallstatus': 'All Stats %s'}


def status(a):
    if len(a) < 3:
        return None
    sc, ms, v = a[0].lower(), num(a[1]), num(a[2])
    if ms is None or v is None:
        return None
    dur = span(ms)
    if sc in STATUS:
        return '%s for %s.' % (STATUS[sc] % signed(v), dur)
    if sc in ('sc_speedup0', 'sc_speedup1'):
        return 'Increase movement speed for %s.' % dur
    if re.fullmatch(r'sc_aspdpotion[0-3]', sc):
        return 'Increase attack speed for %s.' % dur
    if sc == 'sc_expboost':
        return 'Increase experience gained from monsters by %d%% for %s.' % (v, dur)
    if sc == 'sc_jexpboost':
        return 'Increase job experience gained from monsters by %d%% for %s.' % (v, dur)
    if sc == 'sc_itemboost':
        return 'Increase the item drop rate by %d%% for %s.' % (v, dur)
    if sc == 'sc_lifeinsurance':
        return 'Prevent the experience loss of one death for %s.' % dur
    if sc == 'sc_blessing':
        return 'Casts ^008800Level %d Blessing^000000 on you.' % v
    if sc == 'sc_increaseagi':
        return 'Casts ^008800Level %d Increase AGI^000000 on you.' % v
    if sc == 'sc_benedictio':
        return "Change the armor's property to Holy for %s." % dur
    m = re.fullmatch(r'sc_cp_(weapon|shield|armor|helm)', sc)
    if m:
        return 'Protect the %s from breaking and stripping for %s.' % (m.group(1), dur)
    if sc == 'sc_poison':
        return 'Poisons you.'
    if sc in ('sc_armor_element', 'sc_armor_resist') and len(a) >= 6:
        vals = [num(x) for x in a[2:6]]
        if None not in vals:
            parts = ['%s by %d%%' % (e, x) for e, x in zip(('Water', 'Earth', 'Fire', 'Wind'), vals) if x]
            if parts:
                return 'Reduce damage from %s for %s.' % (', '.join(parts[:-1]) + (' and ' if len(parts) > 1 else '')
                                                         + parts[-1], dur)
    return None


def effects(script, ctx, item_type):
    """the lines of what a script does, the weapon's property (bAtkEle) and whether a part had no words"""
    lines, gifts, cures, prop, special = [], [], [], None, False
    merged = {}  # (kind, value) -> the targets, its line where the first stood
    for st in statements(script):
        if re.fullmatch(r'end', st.strip(), re.I):  # the script stops: what follows never runs on the server
            break
        m = re.match(r'^(\w+)\s*(.*)$', st, re.S)
        if not m or '{' in st or re.match(r'^(if|for|while|switch)\b', st):
            special = True
            continue
        cmd, rest = m.group(1).lower(), m.group(2)
        a = args_of(rest)
        line = None
        if cmd in ('skilleffect', 'specialeffect', 'specialeffect2', 'misceffect', 'soundeffect'):
            continue
        if cmd == 'bonus' and a:
            if a[0].lower() == 'batkele' and len(a) > 1 and num(a[1]) is not None and 0 <= num(a[1]) < 10:
                if item_type in (4, 10):
                    prop = ELEMENTS[num(a[1])]
                    continue
                line = 'Endows the weapon with the %s property.' % ELEMENTS[num(a[1])]
            else:
                line = bonus1(a[0], a[1:], ctx)
        elif cmd == 'bonus2' and a:
            line = bonus2(a[0], a[1:], ctx)
        elif cmd in ('bonus3', 'bonus4', 'bonus5') and a:
            line = bonus_n(int(cmd[-1]), a[0], a[1:], ctx)
        elif cmd in ('itemheal', 'percentheal', 'heal'):
            line = heal('percentheal' if cmd == 'percentheal' else 'itemheal', a)
        elif cmd in ('sc_start', 'sc_start2', 'sc_start4'):
            line = status(a)
        elif cmd == 'sc_end' and a and a[0].lower() in CURES:
            cures.append(CURES[a[0].lower()])
            continue
        elif cmd == 'getitem' and len(a) >= 2 and ctx.item(a[0]) and num(a[1]) is not None and num(a[1]) > 0:
            gifts.append((num(a[1]), ctx.item(a[0])))
            continue
        elif cmd in ('getrandgroupitem', 'groupranditem'):
            line = 'Contains a random item.'
        elif cmd == 'rentitem' and len(a) >= 2 and ctx.item(a[0]) and num(a[1]):
            line = 'Lends ^000088%s^000000 for %s.' % (ctx.item(a[0]), span(num(a[1]) * 1000))
        elif cmd == 'itemskill' and len(a) >= 2 and ctx.skill(a[0]) and num(a[1]) is not None:
            line = 'Casts ^008800Level %d %s^000000.' % (num(a[1]), ctx.skill(a[0]))
        elif cmd == 'skill' and len(a) >= 2 and ctx.skill(a[0]) and num(a[1]) is not None:
            line = 'Enables use of ^008800Level %d %s^000000.' % (num(a[1]), ctx.skill(a[0]))
        elif cmd == 'pet' and a and ctx.mob(a[0]):
            line = 'Used to tame ^000088%s^000000.' % ctx.mob(a[0])
        if isinstance(line, tuple):
            key = (line[1], line[2])
            if key not in merged:
                merged[key] = []
                lines.append(key)
            merged[key].append(line[3])
        elif line is None:
            special = True
        else:
            lines.append(line)
    for k, line in enumerate(lines):
        if isinstance(line, tuple):
            form, more, less = MERGED[line[0]]
            lines[k] = form % (more if line[1] >= 0 else less, listed(merged[line]), abs(line[1]))
    if cures:
        lines.append('Cures %s.' % listed(cures))
    if len(gifts) == 1:
        lines.append('Contains ^000088%d %s^000000.' % gifts[0])
    elif gifts:  # a line a thing, its count last: our item card keeps each its own (core/item_desc goesOn)
        lines.append('Contains:')
        lines += ['^000088%s^000000 x %d' % (name, n) for n, name in gifts[:10]]
        if len(gifts) > 10:
            lines.append('and %d more.' % (len(gifts) - 10))
    return lines, prop, special


def head_position(loc):
    parts = [w for b, w in ((256, 'Upper'), (512, 'Middle'), (1, 'Lower')) if loc & b]
    return ', '.join(parts)


def armor_class(loc):
    if loc & (256 | 512 | 1):
        return 'Headgear'
    for b, w in ((16, 'Armor'), (32, 'Shield'), (4, 'Garment'), (64, 'Footgear'), (136, 'Accessory')):
        if loc & b:
            return w
    return 'Equipment'


def compound_on(loc):
    parts = [w for b, w in ((2, 'Weapon'), (256 | 512 | 1, 'Headgear'), (16, 'Armor'), (32, 'Shield'),
                            (4, 'Garment'), (64, 'Footgear'), (136, 'Accessory')) if loc & b]
    return ', '.join(parts) or 'Equipment'


def describe(line, ctx):
    """an item_db.txt line's description: '\\n' between its lines"""
    f, scripts = split_line(line)
    t = num(f[3]) or 0
    weight = num(f[6]) or 0
    atk, defense, slots = num(f[7]) or 0, num(f[8]) or 0, num(f[10]) or 0
    mask = int(f[11], 16) if f[11].lower().startswith('0x') else (num(f[11]) or 0)
    upper = num(f[12]) if f[12] else 7
    gender = num(f[13]) if f[13] else 2
    loc, wlv, elv, view = num(f[14]) or 0, num(f[15]) or 0, num(f[16]) or 0, num(f[18]) or 0
    lines, prop, special = effects(scripts[0], ctx, t)
    if statements(scripts[1]):  # what it does when worn
        special = True
    if special:
        lines.append(SPECIAL)
    jobs = jobs_of(mask, upper, gender)
    if t == 4:
        lines += [fact('Weapon Class', WEAPONS.get(view, 'Weapon')), fact('Attack Strength', atk),
                  fact('Weight', tenths(weight))]
        lines += [fact('Property', prop)] if prop else []
        lines += [fact('Weapon Level', wlv)] if wlv else []
    elif t == 5:
        kind = armor_class(loc)
        lines += [fact('Item Class', kind), fact('Defense', defense)]
        lines += [fact('Head Position', head_position(loc))] if kind == 'Headgear' else []
        lines += [fact('Weight', tenths(weight))]
    elif t == 6:
        lines += [fact('Item Class', 'Card'), fact('Compound on', compound_on(loc)), fact('Weight', tenths(weight))]
    elif t == 10:
        lines += [fact('Item Class', AMMO.get(view, 'Ammunition'))]
        lines += [fact('Attack Strength', atk)] if atk else []
        lines += [fact('Weight', tenths(weight))]
        lines += [fact('Property', prop)] if prop else []
    else:
        if lines:
            lines.append('^ffffff_^000000')
        lines.append(fact('Weight', tenths(weight)))
    if t in (4, 5):
        lines += [fact('Required Level', elv)] if elv else []
        lines += [fact('Slot', slots)] if slots else []
        lines += [fact('Jobs', jobs)] if jobs else []
    return '\n'.join(lines)


def unknown(line):
    """the unidentified description of a weapon or armor (as the client's num2itemdesctable.txt), else ''"""
    f, _ = split_line(line)
    if (num(f[3]) or 0) not in (4, 5):
        return ''
    return ('Unknown item\nrequiring Appraisal.\nCan be identified by\nusing a Magnifier.\n' +
            fact('Weight', tenths(num(f[6]) or 0)))


def slots_of(line):
    f, _ = split_line(line)
    return (num(f[10]) or 0) if (num(f[3]) or 0) in (4, 5) else 0
