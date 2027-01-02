# uaRO Graphics — how it is built

A map for a reviewer or a new session: which program does what, how a frame travels, where a map's world, the
interface and the settings live, and what new code is expected to use. What changed in each version is in
`dist/TEST.*.md`.

## The programs

| Program | Source | What it does |
|---|---|---|
| `ddraw.dll` (32-bit, in `uaRO.exe`) | `src/win`, `src/uikit`, `src/pad` | DirectDraw 7 and Direct3D 7 of our own (`src/win/dx7`): the game's draws recorded and handed to a renderer; the hooks in the client, the interface, the controller, the game's MCP server |
| `uaro-render64.exe` (64-bit) | `src/host`, `src/win/gpu` | The renderer in a process of its own: DLSS and frame generation (NVIDIA Streamline) exist only for 64-bit programs, and the 32-bit game's memory stays the game's. Also builds the AI textures (`--pack`) and serves the studio (`--studio`) |
| `uaro-graphics.exe` | `src/app` | The launcher: the settings that wait for the game's start, the updates, the installation and the removal, the reports; beside a running game it is the watcher (`--watch <pid>`). With the package appended it is `uaro-graphics-setup.exe` |
| `uaro-studio.exe` (64-bit) | `src/studio` | uaRO Studio: the AI textures side by side with the game's, made again, kept |
| `cps.dll`, `ijl15.dll`, `binkw32.dll`, `mss32.dll` | `src/clientlibs` | The client's old libraries replaced by ours (inflate, JPEG, no video, the sound) |

`src/core` holds everything without Windows headers — settings, formats (GRF, RSW, RSM, GND), the world's geometry,
the windows' rules, packets, texts — and is tested on Linux (`tests/`). `src/win` is compiled only for Windows: a
mistake there shows in the Windows builds alone.

## A frame

1. **Recording.** The client draws pre-transformed vertices through `Device7` (`src/win/dx7/device7.cpp`). Each call
   becomes a command of `FrameRecord` (`core/frame.hpp`: plain data, no pointers). Hooks into `uaRO.exe` tell what a
   draw is: the sprite and its folder, the skill's effect, the cell under the mouse, a hit, a sound, the actor. Crisp
   text (`src/win/crisp`) swaps the windows' tiles for twins at the screen's pixels.
2. **Present.** `Context::present` (`src/win/context_present.cpp`) is a list of steps, each a method in its place: the
   scene handed over, the settings' file looked at, the keys, the picture's size, the interface laid out for the next
   frame, the map followed, the effects told, the picture shown, what the consoles asked for. A new step is a method
   of `Context` in that list, not more lines in one of them.
3. **Drawing.** `gpu::Renderer` (`src/win/gpu/renderer.hpp`) has four back-ends: Direct3D 12 (`device.cpp`,
   `draw.cpp`, `pipeline.cpp`, an effect a file), Direct3D 11 (`renderer11.cpp`, `*11.cpp`), RTX Remix (`remix9.cpp`)
   and `Remote` (`remote.cpp`), which sends every call to `uaro-render64.exe`. The draws replay through one shader
   that does Direct3D 7's fixed function (`draw_vs`/`draw_ps`); the effects are passes over the world between and
   after them, each timed on the card (`core/effect_costs.hpp`).

**Direct3D 11 is maintained, not extended** (the audit of December 2026: 0.9 % of that month's play time, five
computers). Its bugs are mended; a new look is made for Direct3D 12 alone and says so in the catalogue
(`NeedKind::Direct3D12`), so that the settings tell the player why it does nothing on their card.

## The bridge to the 64-bit renderer

Since 3.0.29-beta.47 the renderer runs apart for everyone (`[renderer] bridge`, on by default; not under Wine, where a
picture does not cross processes). If it cannot start or is lost, the game's own process draws.

One block of shared memory with a ring each way (`core/bridge_ring.hpp`); the messages are `bridge::Msg`
(`core/bridge_protocol.hpp`), written and read field by field with `WireWriter`/`WireReader` (`core/bridge_wire.hpp`):
the two compilers lay structs out differently. Both sides are of one build: they tell each other a number made of the
version's words and refuse another one, so a message's contents may change freely. The settings travel by their
schema.

The game's loop keeps the host's pace: it may draw two frames ahead of the screen (`Remote::present`). With NVIDIA
Reflex on, Reflex holds each of the host's frames back until the card is about to be free, and the game draws none
ahead. The host's frame pacer (`gpu/frame_pacer`) keeps the frames shown, the generated ones too, under the monitor's
refresh.

## A map's world

- **Reading.** `gpu::MapWorld` (`map_world.cpp`) reads each map the player enters from the client's own files on a
  thread of its own, in steps that are functions in the order of `Reading::make` (`map_reading*.cpp`): the map's files
  (`map_files`), its own ground, the maps round it, their models, the land and the waters past them; under a roof, in
  place of those, the walls, ceilings and roofs of its rooms and caves. The map the player is walking to is read
  ahead. What the settings ask of a read is `core/map_wishes`; which wish must still be looked at, and when, is
  `core/map_reads`. The file's places are the game's world's, its axes too (`core/map_axes`).
- **Own ground** (`core/own_ground`, `core/terrain`; `gpu/own_ground.cpp`, `own_world11.cpp`): the ground drawn by the
  card in place of the game's cells, on past the game's far plane. Both renderers tell its shader by one function
  (`gpu/draw_constants.hpp` `tellGround`). Its third mesh is what the map itself has not: the land past the edges
  outdoors, the rooms' shells under a roof. Direct3D 11 draws that mesh alone.
- **Neighbouring maps** (`core/near_ring`): up to eight of them merged into one ground round ours, for the 3D view
  and, by choice, for the usual one; past them the real horizon (`core/real_horizon*`, baked once and kept on disk).
- **Rooms and caves** (`core/shells`: `shell_mesh`, `room_shell`, `cave_shell`; `gpu/map_reading_shell.cpp`), in the
  3D view: the game leaves a room's near sides and everything overhead open. A built room gets walls, a ceiling and
  beams of its own pictures, a cave a roof of its slopes' rock, both lit by the floor beside them. A court, a ship's
  deck and a hall made of models get nothing. Each face is seen from inside alone, and the beams are drawn up into
  their ceiling as the eye comes up to it (`core/own_ground_card` `beamDrawn`), so a room can be looked into from
  behind and from above. Only the shell of the room the player stands in is drawn, and the map's other rooms are
  painted over (`gpu/room_seen`, for both renderers). Where a map has no shell, the sky's pass lays a plain ceiling
  or a vault (`core/cave_vault`).
- **Models**: the census of the game's still models (`win/model_census`) lets the card draw them itself
  (`core/game_models_card`, `gpu/game_models.cpp`).
- **Seasons, weather, night** (`core/seasons`, `core/climate`, `core/snow_*`, `core/trodden_paths`, `core/night*`):
  what a place has is worked out here, how it looks in the shaders. The snow has one colour for the ground, the roofs,
  the crowns, the ice and the land on the horizon: the shaders' `snowColour` by `seasons::snowTone`.
- **3D view** (`win/view3d.cpp`, `core/view3d`): the same world from behind the character or from its eyes. It holds
  the game's camera meanwhile, and has its own distance, nearer in the game's buildings; the player's tilt and zoom
  wait in `win/game_camera` and are given back as it ends. Out of a portal (`core/arrival`, `win/arrival`) the
  character stands with its back to it, in every view, and this one looks along: the game itself turns everyone north
  on every map. The portals are the reference's.
- **The anime world** (`[effects] anime*`): passes over the drawn picture (`anime_light_ps`, `anime_ps`) and the
  ground, the water and the leaves drawn by hand in their own shaders; no texture is replaced.

## The interface

- **uaUI** (`src/win/uaui.hpp`): RmlUi 6.3 (`third_party/rmlui`, patched in place, each patch marked) in the driver.
  Documents are RML markup by hand with a data model (`src/uikit`, tested on Linux with the real font), one theme
  (`core/ui_theme_css.cpp`). Each frame: `begin()`, the parts fill their models, `end()` lays out and renders; the
  geometry is drawn at the scene's end like the game's own.
- **Parts.** `win/interface_parts.cpp` has one table of the panels, windows and marks (`kParts`). Each part's
  `frame()` runs at the present, its `draw` at the next scene's end; each is timed (the log's «the driver's parts»).
- **Windows.** One row a window in `win/windows_table.cpp`: its name, drawing, mouse, keys, closing. Their stack
  (`win/window_stack`) draws bottom up, gives the mouse and the keys top down and docks two beside each other. Those
  the game drops at a change of map and makes anew keep their order and places (`winstack::MapChange`). The kinds:

  | Row | A window | Base |
  |---|---|---|
  | `CARD` | of one document, standing where it opens | `win/live_card.hpp` |
  | `PLACED` | placed, sized and kept by the player | `win/placed_window.hpp`, `win/placed_part.hpp` |
  | `things<…>` | of things: the bag, the storage, the cart | `win/things_window.hpp` |

- **The parts on the screen** are placed by `win/hud_edit`: where the player put each, else where its own code stands
  it. The experience's strip tells its height (`setFoot`) and the parts at the bottom stand over it (`floorOf`); a
  part with no neighbour of its own keeps clear of the others (`placeClear`), one that stands under another by default
  goes over it at the screen's foot (`hudlayout::roomBy`). What a panel says of the thing pointed at is one document
  over everything (`win/hud_tip`), and a panel lets the pointer through its empty room (`pointer-events`).
- **The character's circle** (`win/hero_circle`, the block folded): three layers of triangles in a document of its own
  under the block's - what lies under the character, the character, what lies over it. What stands still is painted
  once for its size (`core/circle_sheet`) and the character cut from the game's sprites (`core/hero_bust`) on a thread
  of its own; each frame `core/circle_life` says how far the HP has flowed and which picture of it shows, and
  `core/circle_draw` lays the triangles. Till both are ready, or switched back, the block draws its plain rings.
- **The game's own windows** are found, told and hidden in one way (`win/game_wnd.hpp`): ours stand for them, answer
  as their buttons would and give them back when switched off. The game's mode — its messages and its drag — is
  `win/game_mode.hpp`.
- **Packets.** `win/packet_tap` shows each packet to the driver before the game takes it. Whose a blow is, one place
  says for every watcher (`core/hit_source`): the damage of a skill on the ground comes from the skill's own unit, not
  from its caster; what one's homunculus or mercenary kills is one's own (`packets::ownSide`). What a packet of the
  experience gives is counted in one place too (`core/exp_count`), over a new level as well. The bag, the storage, the
  cart, deals and trades are kept from them (`core/item_state`); an action of ours is a packet with its answer waited
  for (`core/item_actions`, `win/item_net`). An NPC's talk is the one the driver steps into (`core/npc_turns`): the
  server waits for one NPC a player, the game has one window for all - the one that waits keeps it.
- **Reading the client** goes through a guarded copy (`win/safe_read`). What is read has one reader: things
  (`win/game_item`), skills (`win/game_skill`), worn gear (`win/gear`), the guild (`win/guild_facts`), the homunculus
  and the mercenary (`win/companion_facts`), names and icons (`win/client_tables`).
- **Keys and the controller.** `win/window_switch.cpp` `gameProc` gives a key to the field being typed in, then to the
  stack, the chat, and last to the game. The controller (`src/pad`) walks the top window by its own table of buttons
  (`src/pad/win/runtime.cpp`); the keyboard's arrows use the same walk (`win/key_nav`).
- **The connection** (`src/pad/core/session`). Everything the driver sends - the controller's requests and the windows'
  packets - goes out between two packets of the client's own stream, which is therefore cut into packets too. The
  server's is cut for the controller's sake and looked for anew when its thread is lost (`proto/framer`). The lengths
  come from the server's sources: `tools/gen_packet_tables.py`, to be run again when it gets new packets. The game has
  a table of its own; where the server sends another number of bytes it is put right (`win/packet_lengths`).
- **The minimap and the map's window** (`win/minimap_proto`), **the reference** (`win/reference_window`,
  `core/reference_index`): the site's pack of NPCs, monsters and items kept fresh by the watcher.

## Settings

- **One row a setting.** `iniSettings()` (`core/settings/schema.cpp`): section, key, control, range, words, texts,
  marks and the `Config` member it lives in. Reading the file, writing it, live changes and the bridge all go by that
  row. A new setting is a member of `core/config.hpp`, a row there and a line in the catalogue
  (`core/settings/catalogue.cpp`: area, group, level, what it needs); the tests ask for all three.
- **Where it is shown follows from its nature** (`catalogue::homeOf`): what applies at once in the game's «Settings»
  (Alt+O), what waits for the start in the launcher, trials and diagnostics in the console (`~`), the rest in the file
  alone.
- **Live.** The driver looks at `uaro-graphics.ini` once a second (`Context::watchSettings`, `core/live_config`).
  Every writer replaces the file whole (`writeFileAtomic`).
- **Sets.** `core/effect_groups` turns the quality set and its groups into the switches the renderer draws. The driver
  asks them of `Context::effects()`; `config.effects` is what the file says, which a set leaves unread
  (`tests/test_effects_in_force.cpp` finds whoever decides by it).
- **Texts** are in `core/settings/strings.cpp`, three languages a row.
- **Headers.** `core/config.hpp` and `core/settings/strings.hpp` change often and are included by sources that read a
  member or name a text. A header that only hands them on includes `core/config_choices.hpp` or
  `core/settings/lang.hpp`.

## The launcher and the watcher

`MainWindow` shows the start page or one settings page at a time; a page is made anew at every change, so state that
must survive lives in the `Model` (the ini, the registry, pending changes, backups; tested on Linux over
`tests/fake_windows.cpp`). Controls get `WM_COMMAND` only for ids from 1000 on. Pressing «Play» starts the game with
the watcher beside it, which keeps the reference fresh, sends the statistics (with the player's leave) and, when the
game went badly, a report.

## MCP

With `[mcp] enabled` the game serves tools on `127.0.0.1` (`win/mcp_server`, `core/mcp*`): the state, a screenshot,
keys, clicks, settings, the log, the interface's documents, the frame's times. The server's thread takes the requests,
the game's thread runs each at its frame. The launcher has its own server on the next port (`app/mcp_watch`): the
game's start and stop, updates, the files. The full check of a build is driven through them.

## AI textures

`uaro-render64.exe --pack` builds `uaro-textures.zip` from the game's pictures with the Real-ESRGAN models
(`src/host/pack_builder.cpp`, `core/texture_pack.cpp`, `core/ai`). Each picture is made by its group's model: 38
groups (`core/ai/groups`), told from the game's files (`core/ai/file_groups`) — the world's by the kind of map that
takes them most, sprites and the interface by their folders. A group with no model of its own takes its family's. The
larger models come in `uaro-graphics-models.zip` when the AI textures are on.

## Updates

`release/update.ini` of the branch `main` (the channel «Release») or `beta` names the newest version, the five before
it of each kind, and each archive's commit, size and SHA-256 (`tools/release_ini.py`, `core/update_check`). Its last
section `[sign]` is an Ed25519 signature of every byte before it; since 3.0.29-beta.47 the launcher takes no other
(`core/update_sign`, `core/ed25519`; the public keys are `core/update_keys.hpp`, the private ones are not here).

The archives are in no branch: a version's three (`uaro-graphics.zip`, the DLSS and the models' ones) lie in a commit
without parents of their own, held by the ref `refs/downloads/VERSION`; `raw.githubusercontent.com` serves them by
that commit's hash. The 20 newest are kept, so the repository does not grow with each version. `git clone` does not
take them; `git fetch origin 'refs/downloads/*:refs/downloads/*'` does.

## uaRO Studio

- **Its own copy.** Started from `uaro-graphics\`, it copies itself to
  `%LOCALAPPDATA%\uaroGraphics\studio\<version>-<hex>\` and runs that copy (the last five builds kept), so that an
  update replaces the shipped file freely; one runs at a time (`Local\uaro-studio`).
- **The engine.** A copy of the installed `uaro-render64.exe` run as `--studio <pipe> --dir <game>`: one JSON object a
  line both ways over a named pipe (`core/studio_link`, `core/json`) — `hello`, `enlarge`, `build`, `stop`, `quit`. A
  newer installed engine takes over between two jobs; a lost one is started again and its job tried once more.
- **The jobs** run one at a time on a thread of their own (`src/studio/jobs.cpp`). Every write of the pack takes the
  builder's mutex and `Local\uaro-textures-zip` (`src/studio/pack_edit.cpp`); a job that would write while a game or a
  builder writes waits.
- **The catalog** (`core/texture_catalog`): every texture file with the archive that gives it and those it shadows,
  its pictures' keys, its maps and a ground texture's atlas grid; kept in `studio\catalog.bin` and read again only for
  archives that changed.
- **The pack's index** has three kinds of lines an older reader skips: `+<picture>` what it was made from, when and
  how; `!<key>` the game's own always; `#<key>` a texture's material scales.
- **The game linked:** the map's report `uaro-graphics\seen\<map>.txt`, the X-ray (Ctrl+Shift+F9), the pick
  (Ctrl+Shift+F8), A/B (Ctrl+Shift+F7), the live reload (`Local\uaro-studio-changed`). Direct3D 12 only.

## Shaders

One HLSL source, `src/win/gpu/shaders.cpp`, compiled by Microsoft's `d3dcompiler_47.dll` (FXC). The package brings the
code ready in `uaro-graphics\ready-shaders.bin` (`tools/ready_shaders.sh`, `src/host/shader_maker.cpp`). What that
file has not — an old card's shader model 4, the draw shaders of the game's own states — is compiled on the player's
computer and kept in `uaro-graphics\cache\shaders-*.bin`, each with the key of what it was made from
(`core/shader_cache.hpp`). A shader FXC will not take is compiled again with `UAGFX_SAFE`.

- Check every change with DXC `-HV 2018`: FXC keeps a loop's variable after the loop and refuses keywords as names.
- **A formula to be tested is a named function of the HLSL.** `tools/shader_functions.cpp` takes the functions named
  in `tests/shader_functions.txt` out of that source and the tests run them as C++ (`tests/shader_text.hpp`,
  `tests/hlsl.hpp`). No copy of a formula in C++, no search for its words in the source.
- Constants both renderers tell a shader are told by one function (`gpu/draw_constants.hpp`).

## Threads

The game's thread records, presents and runs the interface. The rest start through `win::startThread`
(`win/threads.hpp`): each has a name, and what its body throws is told in the log instead of ending the program; work
someone waits for goes through `win::attempt`. Helpers of a background thread (`gpu/helpers.hpp`) run below the normal
priority, in half the processor's threads at the most. Locks are `win/locks.hpp`'s. A lock of the game's is never waited
for with the driver's held: the game's own loader of a map's models waits the other way round. Inside a DirectDraw call
the driver's is given up for the wait (`core/res_lock enterBeside`). The watches that stop a thread for a moment to see
where it stands (`win/profiler`, `win/start_watch`, `host/*_looks`, `host/hang_watch`) copy its stack by
`win/stack_read` alone - never its guard page - and take no lock and no memory till it runs on.

## What new code uses

C++17, lines within 120 characters, comments in English. MinGW here has no `std::thread` and no `std::mutex`;
`ddraw.dll` imports only `kernel32`, `user32`, `gdi32` and `msvcrt`. A new visual effect comes switched off, each part
of the interface with a switch of its own. Before writing one's own, look here:

| For | Use |
|---|---|
| numbers in packets and files; words; the soft step; a seed or a picture's key | `core/bytes.hpp`, `core/text.hpp`, `core/ease.hpp`, `core/hash64.hpp` |
| what is under the mouse in a document; its boxes | `core/window_spots.hpp`, `uikit/hits.hpp` |
| a drag begun, let go, lost; the button held | `core/window_drag.hpp`, `win/held_button.hpp` |
| one click and two; a field one types into | `core/click_twice.hpp`, `uikit/typed_field.hpp`, `win/ui_field.hpp` |
| the place a window or panel keeps from the game's mouse | `win/window_input.hpp` `keepMouse`/`freeMouse` |
| what a panel says of the thing pointed at | `core/hover_tip.hpp`, `core/hud_tip.hpp`, `win/hud_tip.hpp` |
| a scroll bar, buttons' hints, a document's pictures | `core/scroll_bar.hpp`, `uikit/window_bits.hpp` |
| a data model's lists and events | `uikit/model.hpp` |
| shapes of one's own in a document, anew each frame | `core/uaui_mesh.hpp`, `uikit/triangles.hpp` |
| the game's code page | `win/code_page.hpp` |
| what both renderers decide alike | a module of its own in `win/gpu`, as `own_sea` and `room_seen` |
| COM objects, times, files | `win/com_drop.hpp`, `win/qpc.hpp`, `win/paths.hpp`, `win/game_files.hpp` |

## Checks before a release

`tests/` (Linux), both Windows builds, every shader by DXC and by FXC, and over the package: `tools/check_dll.py` (the
driver's imports), `tools/check_exe.py` (the launcher imports only what Windows 7 has), `tools/check_studio.py`,
`tools/check_client_libs.py`, `tools/check_layout.py` (our paths only in `core/layout`), `tools/check_texts.py` and
`tools/check_text_names.py` (every text is shown somewhere, every «name» in one is the interface's),
`tools/check_package.py` (the archive).
