# Combat in the 3D view by the crosshair — design

30.11.2026. Concept page with pictures: https://uaro.kiev.ua/docs/combat-3d/ . The owner's words and decisions are
quoted; everything else is my call, marked as such.

## Why

The owner: «нужно сделать удобную боевку в 3д режиме, сейчас есть определенные проблемы и неудобства. особенно это
связанно с выбором монстра для атаки». His way: «хочу навести на монстра и его атаковать, с закреплением тоже хорошо бы
сделать… возможно выбирать монстра прицелом», «прицел надо как-то стилизовать под игру». And a bug he sees: «ближайший
моб выбирается совсем не тот… когда бьешь он бежит к дальнему мобу».

## Today (facts)

- src/win/view3d.cpp `mouse()`: the game's cursor held at the screen's middle (the crosshair); `readAims` the
  monsters' pick boxes; `aimAt` pulls the cursor onto a monster only with [view3d] aim_pull (off: «автонаводка
  раздражает»); Tab `lockStep`/`nextLock` by the gap to the crosshair, the lock lost 5 s off the screen; the lock
  reaches only the keys: `uapad::runtime::preferTarget(locked ? locked : aimed)` -> Controller Attack/Slot.
- LMB is the game's click at the crosshair: a monster under it is attacked, else the character walks there.
- No mark of the lock in the world; the target card shows the game's target.
- **The bug:** with nothing locked the keys go to `aimed` - the monster under the crosshair, which looks over the
  character's head into the distance: the character runs to a far monster. The pad's world model
  (pad/core/world/world.cpp) records only whom the character hits (`lastHit_`), never who hits it.

## Decisions (the owner, 30.11)

1. The crosshair: «уголки или кольцо… выбор в настройках».
2. The catch zone: «в кадре» - as on the page's picture.
3. The locked one dies: «кто бьет» - the target goes to the one hitting the character.
4. Tab: «бьющие и потом ближайшие».
5. LMB off the monsters: «если мискликнул… считать это обычным ударом. если монстр не закреплен то идти».
6. The lock's marks (the game's ring under the feet, its gem over the head): «вроде нормально».
7. «считать ближайших в реальном времени» - monsters move; the nearest is the nearest now.

## Design (my calls where not his)

### Part 1 — the targets (fixes the far-monster bug)

- **Who hits me:** WorldState records `lastHitMe_[src] = now` for an action or a skill hit with `dst == self` and a
  monster `src`; «hitting me» = within the last 5 s.
- **The keys with nothing locked:** the nearest of those hitting the character, else the nearest to the character now
  (the world model's interpolated positions). Never the monster under the crosshair for the keys.
- **Until the first hit lands**, an auto-picked target is picked again each tick when another one is nearer by
  2 cells or more (no flapping). A target the player locked is never switched.
- **Tab in the 3D view:** those hitting the character first, nearest first, then the rest nearest first; round again.
  The world model's order, not the screen's.
- **The locked one dies or goes:** the nearest of those hitting the character, else none.
- **LMB:** a monster aimed (in the catch zone) - the game's click on it (attack) and it is locked; nothing aimed and
  one locked - the locked attacked (the character does not walk); nothing locked - the game's own click (walk).
- **The catch zone:** a round 6.4 % of the screen's height round the crosshair (46 px at 720 high - the page's
  picture); the aimed = the monster whose pick box is nearest the crosshair inside it. The camera never moves; the
  game's cursor point goes onto the aimed monster's box (its own hover and click find it) while the drawn crosshair
  stays in the middle.

### Part 2 — the looks

- **Our crosshair** in the middle, the game's own cursor hidden in the 3D view: [view3d] crosshair = corners | ring,
  «Кутики» by default (my call: named first). Three states: idle pale, a monster aimed warm, the locked one aimed red.
  Built at the start from the game's own data/sprite/cursors.spr (frames 6 gem, 18 dot, 23 ring).
- **The lock's marks:** the game's ring cursor (frame 23) under the locked monster's feet as wide as it, red; its gem
  (frame 6) bobbing over its head. Over the world at the monster's pick box, hidden where `seenActor` hides its bar.
- **The aimed monster:** its name and HP over it. Its outline later (it needs the sprite pass).
- **The target card** shows the locked monster.
- Both renderers: the marks and the crosshair are drawn over the picture (uaUI), not by either renderer.

## The scheme as a whole (approved 30.11: «да, годится»)

After a look at how popular 3D games do it (WoW's tab and action targeting, FFXIV's tab and enmity list, ESO's
soft lock with a large hitbox, GW2's action camera with «snap ground target to current target», TERA's free aim) the
owner asked «а как наиболее удобнее?»; proposed and approved: **aim only to pick someone specific; otherwise the game
guesses**.

- **Melee, ranged, single-target casters:** attack and skill keys with nothing locked - the one hitting the character,
  else the nearest. The locked one stays the target when the camera turns away; off the screen an arrow at its edge
  points to it.
- **Ground skills by their kind:** the offensive ones (Storm Gust, Lord of Vermilion, Heaven's Drive...) under the
  locked one, else under the nearest; the protective ones (Safety Wall, Pneuma, Sanctuary...) under the character.
  Placed by hand (approved as proposed: «зажать клавишу-модификатор: круг идёт за прицелом, ЛКМ ставит, ПКМ
  отменяет»): the modifier with the skill's key - the game's own wait for a place stays, its circle at the crosshair,
  LMB places it, RMB cancels. The modifier is my call: Ctrl (Shift orbits the camera and is the game's own while a
  skill waits; Alt frees the cursor - the game's chat macros are Alt+1...Alt+0, not the F-keys as I first said).
- **Support:** the crosshair on an ally - to that ally; a party member clicked in the party block - to them; else to
  the character itself. No aiming at a friend for each heal (TERA's way rejected).
- **Pick up and talk:** the keys already there (the keyboard concept, [keys] pick_up F and talk R, the walk mode's
  `Do::Pickup`/`Do::Talk` -> the pad's runtime `keyAction`). I proposed one interact key; two are already built, so no
  new key (my call, told to the owner). In the 3D view they take what is under the crosshair first, else the nearest.
- **The camera never turns by itself** (the 3D view's first concept, 13.11).

## Monsters in one cell (the owner asked «мобы спрайтовые и могут находиться в одной точке»; the fan decided 30.11:
«как справа»)

Monsters chasing the character gather in one cell; in the 3D view their sprites cover each other and the crosshair
cannot tell them apart; the game's own click takes the top one.

1. **A fan:** in the 3D view the monsters of one cell are drawn apart round the cell's middle, about a third of a cell,
   each its own place (by its id, steady from frame to frame); the real position stays - the monster is within the
   cell anyway.
2. **The hit goes to the monster itself,** not to a point on the screen: the pad's runtime attacks the aimed id.
3. **The wheel over a pile** steps through the ones in the catch zone (today the wheel steps the lock only in the
   first-person view: view3d.cpp `nextLock`, `Mode::First`).
4. **Picked by itself in a pile** (keys, Tab): the one hitting the character first, then the most hurt.
5. ~~A «×3» mark over a pile~~ - dropped 30.11: «как справа» is the fan without it (the owner asked what it was for);
   with the fan each monster is seen anyway.

My calls for the fan: monsters only (not players, pets or NPCs - the question was about the fight); only in the 3D
view (2D stays the game's own); the places spread evenly round the cell's middle in the order of the monsters' ids, so
a monster keeps its place while the pile changes; a monster walking out of the pile eases to its own place, not jumps.

## The pad in the 3D view (my call, not asked yet)

Today its right stick turns and tilts the 3D camera (view3d.cpp, beta.7), so it cannot pick a target as in 2D. Proposed:
the pad keeps the same rules as the keys - its attack and slots: the one hitting the character, else the nearest; its
target button steps in Tab's order; the right stick stays the camera, the crosshair aims as with the mouse.

## Build order (proposed)

1. The targets - fixes «бежит к дальнему мобу»: who hits me (WorldState), the keys' pick, Tab's order, the dead one's
   heir, LMB's rules, the catch zone.
2. The looks: [view3d] crosshair corners | ring, the lock's marks, the aimed one's name and HP, the target card.
3. Skills: ground skills by kind and Ctrl by hand, support (ally under the crosshair / the party block / self), F and R
   under the crosshair first, the edge arrow.
4. The fan and the wheel over a pile.

## Not now

- The aimed sprite's outline; a setting for the catch zone's size.
