# The chat window, way B — design

13.12.2026. Analysis page with pictures: https://uaro.kiev.ua/docs/chat/ . The owner's words and decisions are
quoted; everything else is my call, marked as such.

## Why

The owner: «хочется чтобы он был похож на тот который в игре, не глючил с новыми фишками и имел современные
возможности». The page found two roots of the glitches: two owners of the keys (the game's hidden field holds the focus
nearly always, 23 hooks each decide «mine or not») and guessed line kinds (a line's kind by the return address of the
game's push; the guild tab stayed empty until 3.0.26-beta.2).

## Decisions (the owner, 13.12)

1. «Б» — own chat by the original's rules; default look «Класичний», today's card = «Сучасний».
2. «стрелки работают в чате когда там курсор» — ↑↓←→ are the chat's only while the caret is in the line; without it
   they walk (when «Ходьба стрілками» is on) or go to the game.
3. Tab — «следующий канал», as now.
4. «ок» — the labels «Поруч» (the near channel's chip) and «Події» (the tab «Бій» renamed).
5. «делай как лучше» — my call: in «Усі» an event is one dim row; in full in «Події»; the «Усі» filters stay.
6. «надо все сразу сделать» — all five stages now, without stops.
7. All ten modern features: whisper tabs per person, mention, «N нових ↓», mouse selection and copy, item into the
   line, name menu (+ «Запросити в групу», «Додати в друзі»), blocked list, line times, events as one line, own tabs.

## Goals, non-goals

- Goal: one owner of the keys, visible (caret = the chat writes; grey line without caret = the game plays).
- Goal: the line kind from the server's packet, not from the code address or the words.
- Goal: own input line with modern editing; sending still goes through the game (commands «/…», whispers, battle
  mode, the server's checks — all as before).
- Non-goal: changing the game server or its packets (uAthena is another programmer's; we only read what comes).
- Non-goal: a new chat protocol — players with the plain client see «[Jellopy]» as text.
- Anti-goal: anything that types a letter twice, loses a letter, or sends a line where the player did not mean
  (a party line with no party goes nowhere, as 3.0.24-beta.47).

## Approaches (from the page)

A — patch the overlay (one table of rules, the game's field stays): fewer glitches, two owners stay, 70 letters.
B — own chat by the original's rules (approved). C — the game's chat back with safe extras: like the original, no
modern features. B removes the cause, so it gives all three things the owner asked for.

## Design

### Stage 1 — one key router (core/chat_keys)

A pure function `route(key, facts) -> what` with a table test. Facts: in a map, our chat shown, another field has
the keys (the game's or ours), the caret in the line (engaged), the line empty, the walk mode and its typing, the
game's battle mode and its typing, «Ходьба стрілками», «Пробіл — дія». Owner: Window (another field) / Chat (caret) /
Game. Keys and what they do (Classic and Modern alike):

| Key | Chat (caret) | Game (no caret) |
|---|---|---|
| letter, space | into the line | takes the chat up, into the line; walk mode: its keys; Space «дія» if on and empty |
| Enter | send (empty: let go) | empty: take up; with words: send; walk mode: the line for one message |
| Ctrl+Enter | send to the party | the same |
| ↑ ↓ | lines sent before | walk (if on), else the game's |
| ← → Home End | the caret (Shift: select) | walk (if on), else the game's |
| Ctrl+← → | by words | the game's |
| Backspace, Delete | edit | with words: take up and edit; empty: the game's |
| Tab | next channel | next channel |
| Esc | let go, nothing else (the owner 15.12, 3.0.26-beta.34: the game's menu and the windows with the next Esc; the battle mode's typing and the walk mode's own as before) | the game's (windows close) |
| PgUp PgDn End | scroll | scroll while the pointer is over the chat |
| Ctrl+A C V X Z | the line's | the game's |
| Ctrl+F | the chat's search | «Довідник» (as now) |
| F10, Alt+F10 | as now | as now |

Battle mode (/bm): the caret follows the game's own typing switch (its Enter opens and sends), letters are its keys
otherwise. Other handlers (arrows walk, Space action, NPC talk, Esc of windows) ask the router instead of combining
`inputEmpty() && focusInChat() && !engaged()` each.

### Stage 2 — own input line (core/chat_line)

UTF-8 text with caret and anchor; insert, Backspace, Delete, ←→ (Shift selects), Home/End, Ctrl+←/→ by words, Ctrl+A,
Ctrl+C/X/V (one line), Ctrl+Z (undo steps of typing), the counter «N / 70» (letters; over 70 → «· 2» pieces). The line
holds up to 255 letters. Send: the words (or each 68-byte piece, cut at spaces) into the game's field, the whisper's
name into the game's name field, the channel into its mode, the game's focus to the field, then the game's own Enter
(the last piece) or the chat window's Enter message 6 (the pieces before). Commands «/p /g /w /r» as now; other «/…»
go whole. The old way (the game's field) stays: `[interface] chat_own_line = 0`.

### Stage 3 — line kinds from packets (core/chat_match)

The packet tap sees each packet before the game handles it. Chat packets (0x008d near, 0x008e own or the server's,
0x0097 whisper, 0x0098 whisper result, 0x0109 party, 0x017f guild, 0x009a and 0x01c3 announcements) go into a short
queue; each pushed line takes the kind of the packet whose words it carries (equal, or a piece of them for the game's
94-byte cut; a whisper's words at its end; 0x0098's next line). No packet → the game's own line → «system». The return
address table stays only when the tap is missing. Events: our «Підібрано» line kept, the game's own pickup line for the
same thing within 1.5 s dropped; my call (no buff line text known): short game lines (≤ 40 letters) within 1.5 s of
each other merge into one «·»-joined line; a screenshot's path → «Знімок збережено: file.jpg»; the server's experience
line with both gains 0 dropped. «Бій» renamed «Події»; in «Усі» event lines are one dim row.

### Stage 4 — the looks

`[interface] chat_look = classic | modern` (default classic). Classic: a dark see-through strip with square corners,
lines in the original's format and colours («Луна : …», «( From Луна ) : …», own green, party amber/pink, guild light
green, whisper yellow) with a dark outline; ▲▼ at the right; the input a white line across the strip: the whisper's
name field at its left («Кому (шепіт)»), the channel chip («● Поруч»), the words, the counter, two round buttons
(the whisper list, the channel list). Walk mode: the line grey with the hint. Modern = today's card. Both: the spaces
at span joins kept (a piece's leading spaces move its box), the chat never wider than the screen (960×540 at 200 %).

### Stage 5 — modern features

1. Whisper tabs: the people row becomes tabs after the fixed ones (most recent first, as many as fit, up to 4), an
   unread badge each; RMB «Закрити вкладку».
2. Mention: own name (whole word, any case) in another's line — a gold mark at the left and a light tint, a soft chime
   (`[interface] chat_mention`, on).
3. «N нових ↓»: while scrolled up, new lines do not move what is read; the pill counts them; a click goes down.
4. Mouse selection: drag over lines selects (across rows), Ctrl+C or the menu copies; in the input, press places the
   caret, drag selects. A press on a name or link still clicks if the pointer did not move.
5. Item into the line: Shift+click on a thing in «Речі» (no storage or cart open) puts «[Name]».
6. Name menu: «Шепнути», «Запросити в групу» (0x02c4), «Додати в друзі» (the game's 0x0202), «Копіювати ім'я»,
   «Копіювати рядок», «Блокувати шепіт».
7. Blocked list: the gear menu's «Заблоковані» — the server's list (/ex → 0x00d4) with «Розблокувати» (/in name).
8. Line times: `[interface] chat_times` (off) — «14:32» before each line; hover time stays.
9. Events as one line — stage 3.
10. Own tabs: «+» after the tabs — a tab of one «Усі» filter («Системні рядки», «Підібране й досвід», «Оголошення»,
    «Торгівля»), up to 3, kept in chat-state.txt; RMB «Закрити вкладку».

## Constraints

uaRO.exe addresses as the code has them; every new setting in Alt+O «Інтерфейс» › «Чат» with its own box; texts uk, en,
ru; host tests for all core logic; betas 3.0.26-beta.3 on, one stage or two each; MCP checks on TestHD only after the
owner's word.

## Left to the builder

Exact pixel sizes, the order of hit tests, log lines (one per new path, capped), the popup menu's look (the name
menu's), what the round buttons show when lists are empty.
