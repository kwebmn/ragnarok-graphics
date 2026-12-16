# Guild window on our own packets - implementation plan

> For agentic workers: executed inline (superpowers:executing-plans), betas via gship, no stops between stages
> (the owner: «делай все фазы без остановки»).

**Goal:** everything the guild window does, done by our own window and our own packets - the game's old guild
windows never needed (the owner 15.12: «надо чтобы у нас были свои интерфейсы и желательно удобнее чем в оригинале.
делай на своих пакетах, чтобы не зависить от старого интерфейса»).

**The owner's answers 15.12** (to /docs/guild/ questions, numbered as he saw them): 1 chat buttons in other windows -
«возможно да» (not now); 2 positions and expelling in our card - «да»; 3 «Leave the guild…» - «да»; 4 expelling - «все у
кого есть права»; 5 alliance request card, break alliance/enmity, emblem change - «все делать».

**Architecture:** core guildcard (views, no Windows) + core guildtabs (the server's packets in, ours out: byte layouts)
+ uikit guild (RML) + win guild_card (input, sending through uapad::runtime::sendPacket) + win ask_card (the game's
alliance request window 0x48 shown as our card).

## Server facts (uAthena, read-only: /root/uAthena)

| Packet | Bytes (client -> server) | Who (clif.c / guild.c) |
|---|---|---|
| 0x0155 change members' positions | len.W {aid.L cid.L position.L}* (12 each) | master only (gmaster_flag) |
| 0x015b expel | guild.L aid.L cid.L reason.40B = 54 | position mode & 0x10; never the master; not in a castle in WoE |
| 0x0159 leave | guild.L aid.L cid.L reason.40B = 54 | own aid/cid/guild; not in a castle in WoE; the master NOT refused (int_guild.c) - so never offered to him |
| 0x0161 positions' info | len.W {position.L mode.L ranking.L exp.L name.24B}* (40 each) | master only; mode & 0x11; exp capped 0..guild_exp_limit (50) |
| 0x0172 answer an alliance request | inviter aid.L answer.L (1 yes, 0 no) = 10 | the asked player |
| 0x0183 break alliance / enmity | guild.L relation.L (0 ally, 1 enemy) = 10 | master only; not in WoE |
| 0x0153 emblem | len.W zlib(the whole .bmp file) | master only; require_glory_guild: no |

Server -> client: 0x0156 positions changed (len, {aid cid position}); 0x015a left (name 24, reason 40); 0x015c expelled
(name 24, reason 40, account 24); 0x0174 positions' info (len, 40 each as 0x0161); 0x0171 alliance asked (aid,
guild name 24 - 30 bytes); 0x0173 its answer (1 byte); 0x0184 relation gone (guild, relation); 0x0185 relation added.
Limits: 3 allies, 3 enemies (guild_get_alliance_count), 20 positions, reason 40 bytes (39 + NUL).

## Game facts (uaRO.exe)

- The alliance request window: MakeWindow 0x48 -> manager + 0x138, class 0x697EA8, SendMsg 0x462A40 (6/0x76 accept,
  6/0x77 decline: DeleteWindow(0x48) + game mode 0x85 (aid at +0x60, answer) -> 0x0172). DeleteWindow 0x4D1E60.
  DeleteWindow switches on id - 1: its «case 0x47» is id 0x48 and clears manager + 0x138 (the alliance window).
- An unknown id returned from the packet tap makes the game flush its receive buffers (FUN_00418d80) - never hide a
  packet from the game that way; let the game make its window, hide it, answer with our packet, delete it.
- The emblem: the game lists <client>\emblem\*.bmp, loads one, checks 24x24, zlib compress() of the whole file, 0x0153.
- 0x016c: 0x74B6D4 guild, 0x74B6DC can invite, 0x74B6E0 can expel, 0x74B6E4 master (the player's own).

## Decisions (my calls - «предлагается» until the owner sees them)

1. Position select lists every position but the master's own (0): giving it is a mistake the server would allow.
2. No position select on the master's row; no expel of the master; no leave for the master.
3. A position change goes at once (no confirm) - it is undone the same way; expel and leave ask first, with a reason
   line at the window's foot (the mock-up's fig. 3), Enter = do, Esc = cancel.
4. The master's position 0 in the editor: name and tax only, its rights stay (the server checks expulsion by the
   position's mode even for the master).
5. Our model follows the server's answers (0x0156, 0x015a, 0x015c, 0x0174, 0x0184, 0x0185); the game's own list
   follows them itself.
6. Outgoing alliance / enmity requests are not in this round (they need another guild's player picked in the world).
7. Live sending is checked offline only (bytes against clif.c); in the game only the look (no real guild changes).

## Stages

- A (beta.4): the member card - position select (0x0155), «Expel from the guild…» for every position with the right
  (0x015b), «Leave the guild…» on one's own card (0x0159); the confirm line with the reason; the old members' window
  gone («Positions and expelling…», its note).
- B (beta.4): the positions editor on «Positions» (master): name, Invite / Expel, tax 0-50, Save (0x0161); the game's
  old positions window gone.
- C (beta.5): the alliance request as our card (ask card kind Alliance: our 0x0172, the game's 0x48 deleted); allies /
  enemies on «Information» pressable for the master -> confirm -> 0x0183; the model follows 0x0184 / 0x0185.
- D (beta.5): the emblem - the master presses the emblem on «Information» -> the pictures of <client>\emblem\*.bmp
  (24x24 only) -> «Set» -> 0x0153.

Each stage: tests first (views, packet bytes against the server's offsets, RML laid out with every new part
pressable), then code; strings en/uk/ru; checks_now cards; notes; gship; MCP look on TestHD / mntrade without
pressing anything real.

## Ledger
- Stage A: complete (11efc141) - tests 4215/4215; Ruling: no confirm for a position change (undone the same way); Ruling: the reason optional (the server takes an empty one)
- Stage B: complete (c60a50d2) - tests 4219/4219; Ruling: «Змінити» only once 0x0160 came (the master's position is sent with its rights unchanged); Ruling: a press on another row drops the editor's unsaved changes
- Stage C: complete - tests 4222/4222; Ruling: the alliance's end asks at the foot without a reason field (0x0183 takes none); Ruling: the asker's account read from the game's window (+0x60), 0x0171's as a fallback; Ruling: C and D ship with A and B in one beta 3.0.27-beta.4 (none shipped yet; fixes batched per beta)
- Stage D: complete - tests 4225/4225; Ruling: the emblem list replaces «Information»'s facts while open (12 rows at a time, the wheel, «N more» said); Ruling: «Open the emblem folder» shows it in Explorer (made when missing); Ruling: the folder looked at every 3 s while open, read again only when its files changed; Ruling: the game's own check kept (24x24) plus the server's 2000 packed bytes, each other picture listed greyed with why
- Final review: self-review (no fresh reviewer - the owner's rule: everything inline, no agents) - checked the packet lengths against the client's table (0x0159/0x015B 54, 0x015A 66, 0x015C 90, 0x016F 182, 0x0171 30, 0x0172/0x0183/0x0184 10) and the server's handlers; fixed: a question at the foot without the reason's field took letters (822071a8); the emblem folder's files read up to 64 KB only, so the game's thread never stalls (410dc1ea); Ruling: no controller path for the new questions (they open by mouse only, as the old windows did) - a pad player can't expel or change positions from the card yet
- Shipped: 3.0.27-beta.4 (b61f2854) - A-D together
- Laptop look (MCP, mntrade, 15.12 17:23-17:27): the editor's rights pills empty and «Права» gone from the list's head (a bare text in a flex box - RmlUi lays it at no width) -> each word its own span; ui_check counts such words cut; long names cut -> «…» on every clipped guild box (typed fields aside); the owner's «шрифт очень мелкий» -> auto size × the Windows scale left
- Shipped: 3.0.27-beta.5 (9528f057)

- beta.5 laptop look (15.12 18:00-18:02, look-only, 0 guild packets): pills, «Права», «…» verified; the owner's «ок» (18:05) to the small points -> beta.6
- beta.6: «без прав» #5e6575 -> #6e7587 (2.81 -> 3.57 on the picked row's gold; the readability test over every state, both looks, on the window's real ground #10141c; the host test texts lacked the word) (eee30250); the classic chat's round buttons solid (chatpanel::roundButton, 2.81 -> 3.33) (eee30250); an away member's card without whisper/party/friend (71e298c6); a too tall window in the middle (d368610e); ui_check: «…» is no cut (3b9ea0b4); checks (e8e2e0cc)
- Ruling: an away member's whisper/party/friend hidden, not greyed - the card's line already says «не в грі»; the server answers each «not online» - cost if wrong: a player wanting to whisper an away member looks for the button (the chat's «Кому» still works)
- Ruling: the tall window centred, its size kept (the text at 125 %) - fewer list rows would make it lower but every tab's content is laid for the 642 px body - cost if wrong: the window still 90 % of a 1080 screen's height
- Shipped: 3.0.27-beta.6 (2141e022); laptop look 15.12 18:29-18:31 (look-only, one 0x014F rights ask as the game's own): the window 52..1022 of 1080, the away member's card position box + «Вигнати…» alone, «без прав» readable on the picked row, the chat's round buttons #3d8bfd, the ui check empty; the game stopped after (closed before the check)

- beta.7 (the owner's «делай» 16.12 to «17 строк участников вместо 20»): the body 642 -> 558 at scale 1 - 17 members' rows, positions' rows 26 (all 20 unfolded fit), expelled 17 shown, the 14 skills and 4 groups 33 + 21 high; at 125 % on 1920x1080 the window 104..976, the hotbar's glass from 995 (guild_card_window_leaves_the_hotbar_free); a guard test keeps every word and pressable part above its place's bottom in every tab and state (uikit_guild_nothing_hidden_under_its_places_bottom, checked to fail at a 40rem place) (89c98fe8)
- Ruling: the skills' rows and lines made tighter (38 -> 33 px, the name 17 -> 16, the line under it 15 -> 14) rather than a scroll for the skills - the 14 skills stay on one screen - cost if wrong: the skills' rows a little denser than the members'
- Shipped: 3.0.27-beta.7 (a104793d) with the drop reports' filters (c21aa839); not seen in the game yet (no MCP tunnel up 16.12 ~14:20)
