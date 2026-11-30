# The 3D view's grass as cards — design

30.11.2026. The owner's words and decisions are quoted; everything else is my call, marked as such.

## Why

The owner: «а можем ли мы сделать так чтобы трава в 3д режиме (в 2д все ок) смотрелась лучше и меньше ресурсов
тратила? и таким образом подумать о том как сократить мигание?» What looks wrong today: «огромные стебли, не
выглядит как трава, толстые очень».

Today's 3D grass (3.0.20-beta.47 «meadow», core/grass3d): a tuft of four bent blades on a half-unit grid in three rings,
145 200 root slots and ~5.5 million vertices every frame. Each blade is 0.22–0.33 units wide and is widened past 27.5
units to keep its width on the screen, so far blades are 0.4–0.7 units wide.

## Approaches (shown on https://uaro.kiev.ua/docs/grass-3d/)

- А, thin blades: grass-like, but four times the blades and thin geometry shimmers under any antialiasing.
- **Б, cards — the owner: «Б».** A clump of crossed transparent cards, each a picture of many thin blades, mipmapped.
- В, 2D-style strokes on the picture: cheapest, but flat; the strokes slide over the ground as the camera moves.

## Decisions

- Б. «подкорректируем когда сделаешь»: density and height are tuned after the owner sees it.
- «будет там где и сейчас, трава будет много где»: the grass grows where it grows today. The roots stay found on the
  picture (meadow_roots_ps) and held from frame to frame (meadow_hold_ps, 3.0.24-beta.110). The «from the map files»
  part of the page's Б is dropped.

## Design (my calls)

- **Grid.** A clump each 0.9 units in the first ring (side 120: the same 54-unit reach), 1.8 and 3.6 in the next
  rings (216 units). Weak cards: side 80, 1.1 apart, two rings. Root slots: 43 200 instead of 145 200.
- **Clump.** Three crossed cards in the first ring, two further out; six vertices a card. About 605 000 vertices a
  frame instead of 5.5 million. Card width 1.3–1.9 units, wider with distance (1 + 0.6 a level wanted) so the sparser
  far rings still cover. Card height 0.8 of the root's tuft height. The top edge leans with the wind and the steps'
  push, as the blades do today.
- **The card picture** (core/grass_card, made once at start): 512×256 RGBA, two variants side by side; ~28 thin blades
  each, dark at the root and light to the tip (G), flower heads at the tips of three blades (R), coverage (A). A mip
  chain averaged by coverage. A card takes one variant, flipped or not, by its clump's hash.
- **Drawing.** As today: alpha-blended, far rings and rows first, into DLSS's mask (blend mode 4). meadow_ps samples
  the picture with a linear mip sampler (s1, t1) and colours it by the root's colour; a clump with a flower colours its
  first card's flower heads.
- **FXC.** meadow_roots_ps and meadow_hold_ps unchanged. meadow_vs and meadow_ps stay single entry points without
  helper functions that return from inside loops (3.0.24-beta.109 lost all grass that way).
- **Both renderers** (Direct3D 12 and 11).

## Not now

- Settings for density and height: after the owner looks.
- Grass from the map files instead of the picture.
