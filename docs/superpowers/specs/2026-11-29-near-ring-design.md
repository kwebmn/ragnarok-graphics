# The near ring: the neighbouring maps in 3D past the map's edge - design

## Intent

The owner, 29.11 (after 3.0.24-beta.59/.60 of the real horizon): «смотрится прикольно, но вот ближайшее растояние
всетаки все портит, можем ли мы сделать также и ближайшее растояние от горизонта», «давай серьезно посмотрим варианты
чтобы это действительно красиво смотрелось». Of the three ways offered he picked 1: «Настоящие соседи в 3D вплотную».

Today, in the 3D view (Direct3D 12):

- the map itself: the game's draws and the renderer's own ground (`OwnGround`: its smooth ground, its models
  «Дома и деревья вдали», its water - built by MapWorld's thread, drawn by own_ground.cpp past the game's far plane);
- past its edges `core/outskirts`: an invented land 320 cells wide in the edge's most common texture, flat under the
  horizon panorama;
- beyond, the real horizon's strip (3.0.24-beta.58-.60): the neighbours as a picture baked from the map's middle.

Reports R-56R8F6, R-3G7PXB (prt_fild08, a high camera): the invented band between the map and the strip reads as a flat
desert; the strip close by is a picture with the wrong parallax.

## Goals, non-goals, anti-goals

- Goal: from inside a map, at any camera height, the land past its edge is the neighbouring maps' real land - their
  relief, textures, shadows, water, trees and buildings - joined to the map with no step and no seam band, the strip's
  picture taking over only far off.
- Non-goal: walking into a neighbour (the game's own map change stays); the neighbours' monsters, NPCs, effects.
- Non-goal: Direct3D 11 - it draws no own ground at all; there the far strip alone, as now.
- Anti-goal: a stall in the game's frames or a map change slower than today (the neighbours are read on MapWorld's
  thread after the map's own ground and fade in when ready); a card's memory past its budget (their textures small).

## The way (picked: 1)

1. MapWorld's thread, after the map's own ground: the neighbours one grid step round it on the world sheet (the
   eight, `realhz::neighbours(sheet, map, 1)`), each read as the game reads it (gamefiles::Reader) and built with the
   functions the own ground uses: `terrain::build` at the distant quality (one quad a cell), its lightmap atlas, its
   models (`own_models::place`), its water - moved to its place on the sheet and lifted to this map's level (the far
   bake's rules: the median, or the water for a sea map).
2. Kept: its ground within kNearGround cells of this map's edge, its models within kNearModels; textures at most
   kNearTexels a side (their mipmaps from there).
3. The seam: a neighbour's first kStitch cells by this map's edge take this edge's heights, easing into their own - no
   step; the textures meet as they are.
4. The outskirts: kept only where no neighbour lies (the sheet's gaps, the corners without a map, a map off the sheet).
5. The far strip: its neighbours' land and models within this map's place plus kNearGround left out (the near ring
   draws them), so the same land is never shown twice.
6. The renderer (Direct3D 12): each neighbour drawn as the own ground draws the map - its chunks culled by the view,
   its atlas and pictures, the map's sun and the game's shading - its models as the own models, its water as the own
   water; faded in once all are up.
7. The 3D haze: whole at the near ring's end when it is shown (today at the game's sight, about 1450 units).
8. A setting, [view3d] near_maps: off / ground / ground and models.

## Numbers (proposed, the owner's to confirm)

- kNearGround = 160 cells past the edge (800 units), kNearModels = 100 cells, kStitch = 8 cells, kNearTexels = 256.
- Memory: eight neighbours x ~30 textures x ~0.35 MB = ~85 MB in system memory and on the card, their meshes ~30 MB.
- Time: their reading and building on MapWorld's thread, ~1-2 s after the map's own ground; nothing on the frames.

## Tests and checks

- core: the stitch (a step at the edge eased over kStitch cells), the near cut (cells and models past kNearGround /
  kNearModels left out), the outskirts kept where no neighbour lies, the strip's cut by the near ring.
- Windows (MCP): the frame's cost with the near ring on the laptop (Radeon 610M) and the desktop; prt_fild08 (Prontera
  north, Izlude east), gef_fild07 (Geffen east), a sea map (Alberta), a map in a corner of the sheet.

## Open (to the owner)

1. The reach: ground 160 cells and models 100 cells past the edge - or further (more of the card's time and memory)?
2. The default: on for everyone (ground and models), or on with weak cards at «ground» alone, or off?
