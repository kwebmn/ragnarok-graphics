#include "core/ui_theme_css.hpp"

namespace uagfx::uitheme {

namespace {

const char* kTheme = R"(
body { font-family: Plex; font-size: 14dp; color: #e9edf2; }
.ua-screen { width: 100%; height: 100%; }
.ua-card { position: absolute; left: 50%; top: 96dp; margin-left: -160dp; width: 320dp; padding: 12dp 14dp;
           border-radius: 8dp; border: 1dp #ffffff22; background-color: #161b22e0; drag: drag; cursor: move;
           transition: opacity transform background-color border-color 0.16s quadratic-out; }
.ua-card.away { opacity: 0; transform: scale(0.96); }
.ua-card:hover { background-color: #1e2633f0; border-color: #3d7fd8aa; }
.ua-name { font-weight: bold; font-size: 15dp; }
.ua-sub { color: #9aa4b2; font-size: 12dp; margin-left: 8dp; }
.ua-row { display: block; margin-top: 8dp; }
.ua-num { font-size: 12dp; color: #c9d1d9; }
.ua-bar { display: block; height: 8dp; border-radius: 4dp; background-color: #2a313c; margin-top: 4dp; }
.ua-fill { display: block; height: 8dp; border-radius: 4dp; background-color: #3fb950; }
.ua-fill.sp { background-color: #388bfd; }
.ua-tag { display: block; margin-top: 10dp; font-size: 11dp; color: #7d8590; }
.ua-window { position: absolute; width: 440dp; border-radius: 8dp; border: 1dp #ffffff22;
             background-color: #161b22eb; transition: opacity transform 0.12s quadratic-out; }
.ua-window.away { opacity: 0; transform: scale(0.96); }
.ua-title { display: block; height: 40dp; padding-left: 16dp; border-bottom: 1dp #ffffff14; cursor: move; }
.ua-title-name { font-size: 15dp; font-weight: bold; line-height: 40dp; }
.ua-close { position: absolute; right: 8dp; top: 6dp; width: 28dp; height: 28dp; line-height: 28dp;
            text-align: center; border-radius: 6dp; color: #8b949e; transition: background-color color 0.1s; }
.ua-close:hover { background-color: #ffffff18; color: #e9edf2; }
.ua-content { display: block; padding: 12dp 16dp; }
.ua-hint { display: block; padding: 8dp 16dp 10dp 16dp; border-top: 1dp #ffffff14; font-size: 11dp; color: #8b949e; }
tabset { display: block; }
tabset tabs { display: block; margin-bottom: 12dp; }
tab { display: inline-block; margin-right: 18dp; padding-bottom: 4dp; color: #8b949e; border-bottom: 2dp #00000000;
      transition: color border-color 0.12s; cursor: pointer; }
tab:hover { color: #c9d1d9; }
tab:selected { color: #e9edf2; font-weight: bold; border-bottom-color: #3d7fd8; }
panels { display: block; }
.ua-grid { display: block; }
.ua-slot { display: inline-block; position: relative; width: 52dp; height: 52dp; margin: 0 6dp 6dp 0;
           border-radius: 8dp; border: 1dp #ffffff1a; background-color: #ffffff06;
           transition: background-color border-color 0.1s; }
.ua-slot:hover { background-color: #ffffff14; border-color: #3d7fd8aa; }
.ua-slot img { position: absolute; left: 6dp; top: 6dp; width: 40dp; height: 40dp; }
.ua-count { position: absolute; right: 4dp; bottom: 2dp; font-size: 11dp; font-weight: bold; }
.ua-list { display: block; height: 220dp; overflow-y: auto; }
.ua-list p { display: block; padding: 3dp 6dp; border-radius: 4dp; }
.ua-list p:hover { background-color: #ffffff0e; }
.ua-label { display: block; color: #8b949e; font-size: 12dp; margin: 10dp 0 6dp 0; }
.ua-button { display: inline-block; padding: 6dp 14dp; margin: 0 8dp 8dp 0; border-radius: 6dp;
             background-color: #2a313c; transition: background-color 0.1s; cursor: pointer; }
.ua-button:hover { background-color: #34404f; }
.ua-button:active { background-color: #3d7fd8; }
input.checkbox { display: inline-block; width: 16dp; height: 16dp; margin-right: 8dp; border-radius: 4dp;
                 border: 1dp #ffffff50; vertical-align: middle; transition: background-color border-color 0.1s; }
input.checkbox:checked { background-color: #3d7fd8; border-color: #3d7fd8; }
/* 3.0.18-beta.59 (the possibilities' item 9): the form's parts in the game's look */
input.radio { display: inline-block; width: 16dp; height: 16dp; margin-right: 8dp; border-radius: 8dp;
              background-color: #0000004d; border: 1dp #ffffff40; vertical-align: middle; }
input.radio:checked { background-color: #c9a55b; border-color: #e6cb8a; }
input.text, input.password, textarea { display: inline-block; box-sizing: border-box; width: 100%; height: 30dp;
    padding: 6dp 10dp; border-radius: 6dp; background-color: #00000059; border: 1dp #ffffff1a; color: #eceff5;
    cursor: text; }
input.text:focus, input.password:focus, textarea:focus { border-color: #c9a55b99; }
textarea { height: 80dp; }
input.range { display: inline-block; width: 100%; height: 18dp; }
input.range slidertrack { margin-top: 7dp; height: 4dp; border-radius: 2dp; background-color: #ffffff1f; }
input.range sliderbar { width: 16dp; height: 16dp; margin-top: 1dp; border-radius: 8dp; background-color: #e6cb8a;
                        border: 1dp #00000066; }
input.range sliderbar:hover { background-color: #f3d998; }
input.range sliderarrowdec, input.range sliderarrowinc { width: 0; height: 0; }
select { display: inline-block; box-sizing: border-box; width: 100%; height: 30dp; border-radius: 6dp;
         background-color: #00000059; border: 1dp #ffffff1a; color: #eceff5; }
select selectvalue { margin: 6dp 30dp 0 10dp; height: 18dp; }
select selectarrow { width: 24dp; height: 28dp; }
select selectbox { margin-top: 2dp; padding: 4dp 0; border-radius: 6dp; background-color: #10141cf5;
                   border: 1dp #ffffff24; }
select selectbox option { display: block; padding: 4dp 10dp; }
select selectbox option:hover { background-color: #ffffff14; }
select selectbox option:checked { color: #e6cb8a; }
.ua-row2 { display: block; margin-bottom: 10dp; }
/* 3.0.18-beta.17: the character block (win/char_block) - the concept's v17_char, in concept pixels (dp) */
/* 3.0.18-beta.221 (R-BN9TJA): every length in rem - 1rem a 14th of the block's font (14dp x its size in
   «Розміщення інтерфейсу»): the letters drawn at their size, not a picture scaled */
.cb { position: absolute; font-family: Plex; color: #eceff5; transform-origin: 0 0; }
.cb .card { position: absolute; left: 0; top: 0; border-radius: 0.714286rem; border: 0.071429rem #ffffff17;
            background-color: #10141ccc; transition: border-color 0.3s quadratic-out; }
.cb.flare .card { border-color: #e6cb8a; }
.cb .abs { position: absolute; }
.cb .portrait { position: absolute; border-radius: 999px; background-color: #1b1d24; overflow: hidden;
                cursor: pointer; }
.cb .portrait img { position: absolute; left: 7%; top: 7%; width: 86%; height: 86%; }
.cb .letter { display: block; width: 100%; text-align: center; font-weight: bold; color: #eceff5; }
.cb .name { font-size: 1.142857rem; font-weight: bold; }
.cb .job { font-size: 0.928571rem; color: #9aa3b5; margin-left: 0.571429rem; }
.cb .levels { position: absolute; right: 0.857143rem; top: 1rem; font-size: 0.928571rem; font-weight: bold;
              color: #e6cb8a; }
.cb .line { position: absolute; height: 1.214286rem; font-size: 0.892857rem; white-space: nowrap; }
.cb .muted { color: #9aa3b5; }
.cb .gold { color: #e6cb8a; }
.cb .warn { color: #f0a050; }
.cb .bad { color: #ff5a4e; }
.cb .fight { color: #f3d27a; font-weight: bold; }
.cb .chip { margin-right: 0.857143rem; }
/* 3.0.24-beta.50 (the audit 28.11, item 8): the free points a button - «+4 очки» opens «Характеристики» */
.cb .chip.btn { padding: 0 0.428571rem; border-radius: 0.428571rem; border: 0.071429rem #e6cb8a73;
    background-color: #e6cb8a1f; }
.cb .chip.btn:hover { background-color: #e6cb8a40; border-color: #e6cb8a; }
.cb .label { position: absolute; font-size: 0.785714rem; font-weight: bold; color: #9aa3b5; }
.cb .track { position: absolute; border-radius: 0.357143rem; background-color: #00000073; }
.cb .fill { position: absolute; left: 0; top: 0; height: 100%; border-radius: 0.357143rem; }
.cb .hp { background-color: #5bd36c; }
.cb .hp.low { background-color: #ff5a4e; }
.cb .sp { background-color: #4f8bff; }
.cb .base { background-color: #b7a6ff; }
.cb .jobx { background-color: #7fd3c3; }
.cb .weightfill { background-color: #c9a55b; }
.cb .num { position: absolute; font-size: 0.928571rem; font-weight: bold; text-align: right; }
.cb .num.low { color: #ff9a8f; }
.cb .small { position: absolute; font-size: 0.785714rem; white-space: nowrap; }
.cb .cell { position: absolute; border-radius: 0.428571rem; background-color: #1b1d24b3; }
.cb .cell .k { position: absolute; left: 0.5rem; top: 0.142857rem; font-size: 0.678571rem; font-weight: bold;
               color: #9aa3b5; }
.cb .cell .v { position: absolute; left: 0.5rem; top: 1rem; font-size: 0.892857rem; font-weight: bold; }
/* 3.0.24-beta.55 (the audit 28.11, H2: the first row unframed, the second framed): both rows the same edge */
.cb .button { position: absolute; border-radius: 0.5rem; background-color: #1b1d24b3; cursor: pointer;
              border-width: 0.071429rem; border-color: #ffffff14; transition: background-color 0.1s; }
.cb .button:hover { background-color: #2a2f3a; }
.cb .button:active { background-color: #3a3f4c; }
.cb .button img { position: absolute; left: 0.5rem; top: 0.285714rem; width: 1.285714rem; height: 1.285714rem; }
/* 3.0.18-beta.120 (the concept «Ігровий інтерфейс»): the second row - our windows, gold-edged while open */
.cb .button.own.lit { border-color: #e6cb8a; background-color: #e6cb8a22; }
.cb .button.more .dots { display: block; text-align: center; line-height: 1.714286rem; font-size: 1.142857rem;
                         color: #eceff5; }
/* 3.0.27-beta.86 (F208): a new level's buttons beside the small views - the free points */
.cb .button.mark { height: 1.857143rem; background-color: #10141ccc; border-color: #e6cb8a73; }
.cb .button.mark:hover { background-color: #2a2f3a; border-color: #e6cb8a; }
.cb .button.mark .n { display: block; margin-left: 1.928571rem; line-height: 1.857143rem; font-size: 0.928571rem;
                      font-weight: bold; color: #e6cb8a; }
.cb .badge { position: absolute; border-radius: 0.642857rem; background-color: #10141c; border: 0.071429rem #c9a55b;
             text-align: center; font-weight: bold; font-size: 0.857143rem; }
.cb .zone { position: absolute; }
/* 3.0.29-beta.91 (seen live): a room of its own for its words - the block folded to its circle is narrower than them,
   and their end stood past their plate */
.cb .warnroom { display: flex; position: absolute; left: 0; width: 26.571429rem; height: 2.142857rem; }
.cb .warning { padding: 0 0.857143rem; height: 2.142857rem; line-height: 2.142857rem;
               border-radius: 0.571429rem;
               background-color: #3a1414; font-size: 0.928571rem; font-weight: bold; white-space: nowrap;
               transition: opacity transform 0.18s quadratic-out; }
.cb .warning.away { opacity: 0; transform: translateY(-0.571429rem); }
/* 3.0.29-beta.86: what says or does something takes the pointer, the rest lets it through - the bars and the numbers to
   the block they are on, the warning not seen to the world */
.cb { pointer-events: none; }
.cb .zone, .cb .portrait, .cb .cell, .cb .button, .cb .chip.btn, .cb .says { pointer-events: auto; }
.cb .circle { cursor: pointer; }
/* 3.0.29-beta.90: the character's circle (win/hero_circle) under the block folded to it - HP and SP in figures out from
   behind it, its level on its plate (that one's ground is a picture, dark in the light theme too: its colour's own) */
.herocircle { position: absolute; font-family: Plex; color: #eceff5; pointer-events: none; }
.herocircle .figures { position: absolute; height: 2.142857rem; border: 0.071429rem #ffffff1a;
                       background-color: #10141cd6; border-radius: 0 0.571429rem 0.571429rem 0; }
.herocircle .row { position: absolute; line-height: 1rem; font-size: 0.857143rem; font-weight: bold;
                   white-space: nowrap; }
.herocircle .hp { top: 0.071429rem; }
.herocircle .sp { top: 1rem; color: #a9c8ff; }
.herocircle .hp.low { color: #ff8a7f; }
.herocircle.light .sp { color: #2f5fd0; }
.herocircle.light .hp.low { color: #c8321f; }
.herocircle .most { margin-left: 0.214286rem; font-size: 0.678571rem; font-weight: normal; color: #9aa3b5; }
.herocircle .level { position: absolute; text-align: center; font-weight: bold; white-space: nowrap; }
/* 3.0.18-beta.18: the target's card (win/target_card) - the concept's target16 */
.tc { position: absolute; font-family: Plex; color: #eceff5; text-align: center; transform-origin: 50% 0;
      transition: opacity transform 0.12s quadratic-out; }
.tc.away { opacity: 0; transform: translateY(-4dp); }
.tc .card { display: inline-block; position: relative; height: 48dp; padding: 0 8dp; border-radius: 10dp;
            border: 1dp #ffffff17; background-color: #10141ccc; text-align: left; white-space: nowrap;
            cursor: pointer; }
.tc .corner { position: absolute; width: 11dp; height: 11dp; border-color: #c9a55b; }
/* 3.0.27-beta.12 (RO Classic+ idea 17, [interface] boss_frame): an MVP's card framed gold, a boss's violet */
.tc .card.mvp { border: 2dp #e0b84acc; }
.tc .card.boss { border: 2dp #a070e0cc; }
.tc .card.mvp .corner { border-color: #f2cf6a; }
.tc .card.boss .corner { border-color: #b98cf0; }
.tc .tl { left: 0; top: 0; border-left-width: 2dp; border-top-width: 2dp; }
.tc .tr { right: 0; top: 0; border-right-width: 2dp; border-top-width: 2dp; }
.tc .bl { left: 0; bottom: 0; border-left-width: 2dp; border-bottom-width: 2dp; }
.tc .br { right: 0; bottom: 0; border-right-width: 2dp; border-bottom-width: 2dp; }
.tc .round { display: inline-block; vertical-align: top; margin-top: 8dp; width: 32dp; height: 32dp;
             border-radius: 16dp; background-color: #1b1d24; }
.tc .round img { width: 32dp; height: 32dp; }
.tc .mid { display: inline-block; vertical-align: top; margin-left: 10dp; }
.tc .name { font-size: 16dp; font-weight: bold; }
.tc .lv { font-size: 13dp; color: #9aa3b5; margin-left: 6dp; }
.tc .chip { display: inline-block; margin-left: 8dp; padding: 0 8dp; height: 22dp; line-height: 22dp;
            border-radius: 6dp; border-width: 1dp; font-size: 12.5dp; font-weight: bold; }
.tc .top { display: block; height: 22dp; line-height: 22dp; margin-top: 13dp; }
.tc .top.withhp { margin-top: 4dp; }
.tc .hpline { display: block; height: 16dp; }
.tc .hptrack { display: inline-block; vertical-align: middle; width: 80dp; height: 5dp; border-radius: 3dp;
               background-color: #0000008c; }
.tc .hpfill { display: block; height: 5dp; border-radius: 3dp; background-color: #5bd36c; }
.tc .hpfill.low { background-color: #e5534b; }
.tc .pct { margin-left: 6dp; font-size: 12dp; font-weight: bold; }
/* 3.0.18-beta.120 (the concept «Ігровий інтерфейс»): ✕ - the card hidden till the next target */
.tc .tcx { display: inline-block; vertical-align: top; margin: 13dp 0 0 8dp; width: 22dp; height: 22dp;
    line-height: 22dp; border-radius: 6dp; font-size: 12dp; font-weight: bold; color: #c9cfdb;
    background-color: #ffffff0f; }
.tc .tcx:hover { background-color: #ffffff29; color: #ffffff; }
.tc .book { display: inline-block; vertical-align: top; margin: 9dp 0 0 12dp; width: 30dp; height: 30dp;
            border-radius: 7dp; background-color: #ffffff0f; border: 1dp #c9a55b00;
            transition: background-color border-color 0.1s; }
.tc .book:hover { background-color: #ffffff24; border-color: #c9a55bcc; }
.tc .book img { margin: 5dp 0 0 5dp; width: 18dp; height: 18dp; }
.tc .book .lit { display: none; }
.tc .book:hover .lit { display: inline-block; }
.tc .book:hover .dim { display: none; }
.tc .hints { display: inline-block; vertical-align: top; margin: 6dp 0 0 13dp; padding-left: 7dp;
             border-left: 1dp #ffffff1a; font-size: 13dp; }
.tc .hints div { display: block; height: 19dp; }
.tc .hints img { width: 17dp; height: 17dp; margin-right: 7dp; vertical-align: middle; }
.tc .details { display: none; margin-top: 6dp; padding: 5dp 12dp 5dp 12dp; border-radius: 8dp;
               border: 1dp #ffffff1f; background-color: #10141cf0; text-align: left; white-space: nowrap; }
.tc:hover .details { display: inline-block; }
.tc .details p { display: block; height: 18dp; line-height: 18dp; font-size: 13dp; }
.tc .details p.first { font-weight: bold; }
/* 3.0.18-beta.19: the party's panel (win/party_panel) - the concept's v19_cave */
.pp { position: absolute; font-family: Plex; color: #eceff5; transform-origin: 0 0; }
.pp .glass { display: block; width: 260dp; padding: 0 8dp 8dp 8dp; border-radius: 10dp; border: 1dp #ffffff17;
             background-color: #10141ccc; }
.pp .head { display: block; position: relative; height: 26dp; line-height: 26dp; border-bottom: 1dp #ffffff1a;
            font-size: 12dp; color: #9aa3b5; }
.pp .head.folded { border-bottom-width: 0; }
.pp .title { position: absolute; left: 4dp; font-weight: bold; }
.pp .count { position: absolute; right: 82dp; }
.pp .hbtn { position: absolute; top: 3dp; width: 22dp; height: 20dp; line-height: 20dp; text-align: center;
            border-radius: 5dp; color: #eceff5; cursor: pointer; }
.pp .hbtn:hover { background-color: #ffffff18; }
.pp .viewb { right: 52dp; padding-top: 5dp; }  /* 3.0.18-beta.123: room for ✕ (R-7TVEJU: it stood over the title) */
.pp .vb { display: block; width: 11dp; height: 1.6dp; margin: 0 auto 2.4dp auto; background-color: #969eae; }
.pp .hbtn:hover .vb { background-color: #ffffff; }  /* 3.0.24-beta.26: the view's sign two or three bars */
.pp .foldb { right: 28dp; }
.pp .closeb { right: 2dp; }
.pp .row { display: block; position: relative; height: 40dp; border-radius: 7dp; border: 1dp #00000000;
    cursor: pointer; }
.pp .row.buffs { height: 58dp; }
.pp .row.low { background-color: #e5534b1a; border-color: #e5534bd9; }
.pp .row.target { background-color: #c9a55b14; border-color: #c9a55be6; }
.pp .row.chosen { background-color: #c9a55b38; border-color: #c9a55b; border-width: 2dp; }
.pp .row.dead { background-color: #3a14148c; border-color: #e5534b99; }
.pp .row.alarm { background-color: #e5534b4d; border-color: #e5534b; border-width: 2dp; }
.pp .buf.glow { border: 1.5dp #c9a55b; }
.pp .face { position: absolute; left: 2dp; top: 6dp; width: 28dp; height: 28dp; border-radius: 14dp;
    background-color: #1b1d24; }
.pp .face img { width: 28dp; height: 28dp; }
.pp .face.away img { opacity: 0.45; }
.pp .letter { display: block; text-align: center; line-height: 28dp; font-size: 10.5dp; font-weight: bold;
    color: #9aa3b5; }
.pp .name { position: absolute; left: 38dp; top: 5dp; height: 18dp; line-height: 18dp; font-size: 13dp;
            font-weight: bold; white-space: nowrap; }
.pp .name.bad { color: #ff9a8f; }
.pp .name.away { color: #9aa3b5; }
.pp .after { font-size: 11.5dp; font-weight: normal; color: #9aa3b5; margin-left: 6dp; }
.pp .after.cast { color: #7fc4ff; }
.pp .crown { width: 13dp; height: 13dp; margin-left: 4dp; vertical-align: middle; }
.pp .value { position: absolute; right: 4dp; top: 5dp; height: 18dp; line-height: 18dp; font-size: 13dp;
             font-weight: bold; white-space: nowrap; }
.pp .value.muted { color: #9aa3b5; font-size: 12dp; font-weight: normal; }
.pp .value.bad { color: #ff9a8f; }
.pp .value img { width: 12dp; height: 12dp; margin-right: 4dp; vertical-align: middle; }
.pp .bar { position: absolute; left: 38dp; top: 27dp; right: 48dp; height: 5dp; border-radius: 3dp;
           background-color: #00000073; }
.pp .bar .fill { display: block; height: 5dp; border-radius: 3dp; background-color: #5bd36c; }
.pp .bar .fill.bad { background-color: #e5534b; }
.pp .castline { position: absolute; left: 38dp; top: 33.5dp; right: 48dp; height: 2.5dp; border-radius: 1dp;
                background-color: #00000073; }
.pp .castline .fill { display: block; height: 2.5dp; background-color: #7fc4ff; }
.pp .where { position: absolute; right: 4dp; top: 22dp; width: 40dp; height: 14dp; font-size: 11dp; color: #9aa3b5;
             text-align: right; }
.pp .where img { position: absolute; left: 0; top: 0; width: 14dp; height: 14dp; }
.pp .bufrow { position: absolute; left: 38dp; top: 37dp; white-space: nowrap; }
.pp .buf { display: inline-block; position: relative; width: 16dp; height: 16dp; margin-right: 3dp;
           border-radius: 3dp; }
.pp .buf img { width: 16dp; height: 16dp; }
.pp .buf .time { position: absolute; left: 0; top: 17dp; width: 16dp; height: 2dp; background-color: #00000080; }
.pp .buf .time .fill { display: block; height: 2dp; background-color: #c9a55b; }
.pp .buf .time .fill.end { background-color: #e5534b; }
.pp .buf .secs { position: absolute; left: -3dp; bottom: -1dp; width: 22dp; text-align: center; font-size: 9dp;
                 line-height: 10dp; font-weight: bold; color: #ffffff; font-effect: outline(2px #000000d9); }
.pp .cells { display: block; }
.pp .cell { display: inline-block; position: relative; width: 125dp; height: 30dp; margin-right: 6dp; }
.pp .cell .face { left: 2dp; top: 6dp; width: 16dp; height: 16dp; border-radius: 8dp; }
.pp .cell .face img { width: 16dp; height: 16dp; }
.pp .cell .letter { line-height: 16dp; font-size: 9dp; }
.pp .cell .name { left: 23dp; top: 3dp; height: 15dp; line-height: 15dp; font-size: 11.5dp; }
.pp .cell .bar { left: 23dp; right: 3dp; top: 20dp; height: 4dp; }
.pp .cell .bar .fill { height: 4dp; }
/* 3.0.27-beta.13 (RO Classic+ idea 16): a party member's own frame (win/party_frames) - the panel's row on its own
   glass: the HP bar taller with its numbers over it, the buffs under it with their time */
.pf { position: absolute; font-family: Plex; color: #eceff5; transform-origin: 0 0; }
.pf .glass { display: block; position: relative; width: 196dp; height: 44dp; border-radius: 9dp; border: 1dp #ffffff17;
             background-color: #10141ccc; cursor: pointer; }
.pf .glass.buffs { height: 64dp; }
.pf .glass.low { background-color: #e5534b1a; border-color: #e5534bd9; }
.pf .glass.target { background-color: #c9a55b14; border-color: #c9a55be6; }
.pf .glass.chosen { background-color: #c9a55b38; border-color: #c9a55b; border-width: 2dp; }
.pf .glass.dead { background-color: #3a14148c; border-color: #e5534b99; }
.pf .glass.alarm { background-color: #e5534b4d; border-color: #e5534b; border-width: 2dp; }
.pf .face { position: absolute; left: 6dp; top: 7dp; width: 28dp; height: 28dp; border-radius: 14dp;
            background-color: #1b1d24; }
.pf .face img { width: 28dp; height: 28dp; }
.pf .face.away img { opacity: 0.45; }
.pf .letter { display: block; text-align: center; line-height: 28dp; font-size: 10.5dp; font-weight: bold;
              color: #9aa3b5; }
.pf .name { position: absolute; left: 40dp; top: 4dp; right: 24dp; height: 16dp; line-height: 16dp; font-size: 12.5dp;
            font-weight: bold; white-space: nowrap; overflow: hidden; }
.pf .name.bad { color: #ff9a8f; }
.pf .name.away { color: #9aa3b5; }
.pf .after { font-size: 11dp; font-weight: normal; color: #9aa3b5; margin-left: 5dp; }
.pf .after.cast { color: #7fc4ff; }
.pf .x { position: absolute; right: 3dp; top: 3dp; width: 18dp; height: 18dp; border-radius: 5dp; cursor: pointer; }
.pf .x:hover { background-color: #ffffff18; }
.pf .bar { position: absolute; left: 40dp; right: 7dp; top: 22dp; height: 14dp; border-radius: 4dp;
           background-color: #00000080; }
.pf .bar .fill { display: block; height: 14dp; border-radius: 4dp; background-color: #5bd36c; }
.pf .bar .fill.bad { background-color: #e5534b; }
.pf .hp { position: absolute; left: 0; right: 0; top: 0; height: 14dp; line-height: 14dp; text-align: center;
          font-size: 10.5dp; font-weight: bold; color: #ffffff; font-effect: outline(2px #000000d9); }
.pf .hp.muted { color: #c3c9d6; font-weight: normal; }
.pf .hp.bad { color: #ffd6d1; }
.pf .castline { position: absolute; left: 40dp; right: 7dp; top: 38dp; height: 2.5dp; border-radius: 1dp;
                background-color: #00000073; }
.pf .castline .fill { display: block; height: 2.5dp; background-color: #7fc4ff; }
.pf .bufrow { position: absolute; left: 40dp; top: 42dp; white-space: nowrap; }
.pf .buf { display: inline-block; position: relative; width: 17dp; height: 17dp; margin-right: 3dp;
           border-radius: 3dp; }
.pf .buf img { width: 17dp; height: 17dp; }
.pf .buf.glow { border: 1.5dp #c9a55b; }
.pf .buf .time { position: absolute; left: 0; top: 18dp; width: 17dp; height: 2dp; background-color: #00000080; }
.pf .buf .time .fill { display: block; height: 2dp; background-color: #c9a55b; }
.pf .buf .time .fill.end { background-color: #e5534b; }
.pf .buf .secs { position: absolute; left: -3dp; bottom: -1dp; width: 23dp; text-align: center; font-size: 9dp;
                 line-height: 10dp; font-weight: bold; color: #ffffff; font-effect: outline(2px #000000d9); }
/* 3.0.18-beta.20: the buffs' column (win/buff_column) - the concept's v19_vbuffs_ab; places in the target's pixels */
.bc { position: absolute; font-family: Plex; color: #eceff5; font-size: 1px;
      pointer-events: none; }  /* 3.0.29-beta.86: its room beside the icons (the tip's) the world's */
.bc .slot, .bc .toggle, .bc .more { pointer-events: auto; }
.bc .slot { position: absolute; cursor: pointer; }
.bc .shadow { position: absolute; background-color: #00000038; }
.bc .outline { position: absolute; background-color: #000000b3; }
.bc .icon { position: absolute; background-color: #1b1d24; }
.bc .icon img { width: 100%; height: 100%; }
.bc .badframe { position: absolute; border: 1.6rem #ff5a4ef2; }
.bc .hover { position: absolute; border: 1.5rem #ffffffd9; }
.bc .time { position: absolute; text-align: center; font-size: 11.5rem; font-weight: bold;
            font-effect: outline(2px #000000d9); }
.bc .time.warn { color: #f0a050; }
.bc .time.bad { color: #ff9a8f; }
.bc .name { position: absolute; text-align: right; font-size: 13rem; font-weight: bold; white-space: nowrap;
            font-effect: outline(2px #000000d9); }
.bc .name.bad { color: #ff9a8f; }
.bc .more { position: absolute; text-align: center; font-size: 12rem; font-weight: bold; cursor: pointer;
            font-effect: outline(2px #000000d9); }
.bc .toggle { position: absolute; background-color: #00000073; border: 1rem #ffffff47; cursor: pointer;
              transition: background-color 0.1s; }
.bc .toggle:hover { background-color: #0000009e; }
.bc .toggle.on { border-color: #e6cb8ad9; }
.bc .toggle .ln { position: absolute; left: 50%; margin-left: -5rem; width: 10rem; height: 1.5rem; border-radius: 1rem;
                  background-color: #ffffffe6; }
.bc .toggle.on .ln { background-color: #e6cb8ae6; }
/* 3.0.18-beta.21: the hotbar (win/hotbar) - the concept's cells; places in the target's pixels */
.xb { position: absolute; font-family: Plex; color: #eceff5; }
.xg { position: absolute; font-family: Plex; }
.it { position: absolute; font-family: Plex; }
.hpn { position: absolute; font-family: Plex; border-color: #ffffff17; }
.mp { position: absolute; font-family: Plex; border-color: #ffffff17; }
.trk { position: absolute; font-family: Plex; }
.mm { position: absolute; font-family: Plex; }
/* 3.0.18-beta.52 (R-W9WZ4G: the signs off the round buttons' middles): an edge inside the box, as roundRect's */
.mm div, .sh div, .ig div, .trk div, .hb div, .hpn, .mp { box-sizing: border-box; }
.ig { position: absolute; font-family: Plex; }
.sh { position: absolute; font-family: Plex; }
.sh div, .sh span, .sh .a, .sh .tf { position: absolute; }
.sh .a { left: 0; top: 0; }
.sh .clip { overflow: hidden; }
.sh .glass { border-color: #ffffff17; }
.sh .mark { display: none; left: 0; top: 0; width: 100%; height: 100%; border: 1.5dp #e6cb8ad9; border-radius: 12dp; }
.sh.marked .mark { display: block; }
.sh .hot { background-color: #ffffff1f; }
.sh .rule { background-color: #ffffff14; }
.sh .cell { background-color: #00000059; border-color: #ffffff14; }
.sh .cell.hot { border-color: #c9a55bf2; }
.sh .cell.late { border-color: #ff7d6ef2; }
.sh .plate { background-color: #000000b3; }
.sh .field { background-color: #00000059; border-color: #ffffff1a; }
.sh .field.typing { border-color: #c9a55b99; }
.sh .tf { display: block; overflow: hidden; }  /* 3.0.27-beta.84: the field typed in (uikit/typed_field) */
.sh .tf.bold { font-weight: bold; }
.sh .tf .caret { position: static; display: inline-block; width: 0.115em; height: 1.15em; margin: 0 0.5em 0 0.08em;
                 background-color: #eef2f8f2; vertical-align: middle; }
.sh .tf .caret.off { visibility: hidden; }
.sh .warn { background-color: #ff7d6e24; border-color: #ff7d6e80; }
.sh .ready { background-color: #5fd08a38; border-color: #5fd08ab3; }
.sh .dropping { background-color: #c9a55b0f; border-color: #f3c653e6; }
.sh .btn { background-color: #ffffff14; border-color: #ffffff24; }
.sh .btn.hot { background-color: #ffffff29; }
.sh .btn.off { border-color: #ffffff0d; }
.sh .btn.main { background-color: #f3c653d9; }
.sh .btn.main.hot { background-color: #f3c653f2; }
.sh .thumb { background-color: #ffffff40; }
.sh .tip { background-color: #10141c; border-color: #ffffff24; }
.sh .slothot { background-color: #ffffff0f; }
.sh .focus { background-color: #c9a55b14; border-color: #f3c653e6; }
.sh .fits { background-color: #c9a55b1f; border-color: #f3c653f2; }
.sh .tile { background-color: #1b1d24e6; border-color: #ffffff14; }
.sh .tile.round { background-color: #1b1d24; }
.sh .dot { background-color: #ffffff29; }
.sh .dot.card { background-color: #f3c653; }
.sh .picks { background-color: #1b1d24f2; border-color: #c9a55b80; }
.sh .pickhot { background-color: #ffffff12; }
.sh .word { white-space: nowrap; overflow: hidden; }
.sh .word.bold { font-weight: bold; }
.sh .word.right { text-align: right; }
.sh .word.centre { text-align: center; }
.sh .word.wrap { white-space: normal; }
.sh .word.halo { font-effect: outline(2px #000000d9); }
.sh .word.outline { font-effect: outline(1px #000000f0); }
.sh .word.outline2 { font-effect: outline(2px #000000e6); }
.ig div, .ig span, .ig .a { position: absolute; }
.ig .glass { border-color: #ffffff17; }
.ig .mark { display: none; position: absolute; left: 0; top: 0; width: 100%; height: 100%; border: 1.5dp #e6cb8ad9;
            border-radius: 12dp; }
.ig.marked .mark { display: block; }
.ig .hot { background-color: #ffffff1f; }
.ig .rule { background-color: #ffffff14; }
.ig .tab { background-color: #f3c653f2; }
.ig .field { background-color: #00000059; border-color: #ffffff1a; }
.ig .field.typing { border-color: #c9a55b99; }
.ig .caret { background-color: #eef2f8f2; }
.ig .cell { background-color: #00000059; border-color: #ffffff14; }
.ig .cell.hot { border-color: #c9a55bf2; }
.ig .plate { background-color: #000000b3; }
.ig .thumb { background-color: #ffffff40; }
.ig .bar { background-color: #ffffff1a; }
.ig .fill.green { background-color: #5fd08af2; }
.ig .fill.gold { background-color: #f3c653f2; }
.ig .fill.red { background-color: #ff7d6ef2; }
.ig .fresh { background-color: #f3c653f2; }
.ig .dropping { background-color: #c9a55b0f; border-color: #f3c653e6; }
.ig .flash { background-color: #f3c6534d; }
.ig .ring { border-color: #f3c653f2; }
.ig .tip { background-color: #10141c; border-color: #ffffff24; }
.ig .word { white-space: nowrap; overflow: hidden; }
.ig .word.bold { font-weight: bold; }
.ig .word.right { text-align: right; }
.ig .word.centre { text-align: center; }
.mm div, .mm span, .mm .a { position: absolute; }
.mm .edge { border-color: #ffffff29; }
.mm .gold { background-color: #e6cb8af2; }
.mm .btn { background-color: #0b0e14b8; border-color: #ffffff2e; }
.mm .btn.hot { background-color: #c9a55b8c; }
.mm .btn.scheme { background-color: #c9a55bbf; border-color: #e6cb8acc; }
.mm .card { border-color: #ffffff1f; }
.mm .card.list { border-color: #ffffff1a; }
.mm .card.route { border-width: 0; }
.mm .route { background-color: #c9a55b29; border-color: #c9a55b8c; }
.mm .hot { background-color: #ffffff1a; }
.mm .clear { background-color: #ffffff14; }
.mm .base { background-color: #ffffff1a; }
.mm .word { white-space: nowrap; overflow: hidden; }
.mm .word.bold { font-weight: bold; }
.mm .word.right { text-align: right; }
.mm .word.centre { text-align: center; }
.trk div, .trk span { position: absolute; }
.trk .glass { border-color: #ffffff17; }
.trk .rule { background-color: #ffffff14; }
.trk .hot { background-color: #ffffff1f; }
.trk .entry { background-color: #ffffff0a; }
.trk .entry.over { background-color: #ffffff13; }
.trk .more { background-color: #ffffff0f; }
.trk .word { white-space: nowrap; overflow: hidden; }
.trk .word.bold { font-weight: bold; }
.trk .word.right { text-align: right; }
.trk .word.centre { text-align: center; }
.mp .title, .mp .name, .mp .left, .mp .lit { position: absolute; white-space: nowrap; }
.mp .title { font-weight: bold; color: #e6cb8a; }
.mp .lit { background-color: #ffffff14; }
.mp .name { color: #9aa3b5; }
.mp .name.hot { color: #eef2f8; }
.mp .left { text-align: right; font-weight: bold; color: #eef2f8; }
.mp .left.back { color: #8fd19e; }
.hpn .title, .hpn .line, .hpn .reset { position: absolute; white-space: nowrap; }
.hpn .title { font-weight: bold; color: #e6cb8a; }
.hpn .line { color: #9aa3b5; overflow: hidden; text-overflow: ellipsis; }
.hpn .line.first { font-weight: bold; color: #eef2f8; }
.hpn .reset { text-align: center; font-weight: bold; color: #eef2f8; background-color: #ffffff0f; }
.hpn .reset.hot { background-color: #ffffff29; }
/* 3.0.18-beta.120 (the concept «Ігровий інтерфейс»: «✕ на каждом окне»): our panels' close, one look for them all */
.ownx { position: absolute; text-align: center; font-weight: bold; color: #eef2f8; background-color: #ffffff0f;
    white-space: nowrap; }
.ownx.hot { background-color: #ffffff29; }
/* 3.0.25-beta.22 (RO Classic+ 3 and 4): «Колекція» - its tabs, its rows (a dot held or not, a name, a count), the lines
   shown and ▲ ▼ drawn as two turned bars each (the font has no arrows) */
.colbook .ctab, .colbook .crow, .colbook .cfoot, .colbook .carrow { position: absolute; white-space: nowrap; }
.colbook .ctab { text-align: center; color: #9aa3b5; }
.colbook .ctab.hot { color: #eceff5; background-color: #ffffff0f; }
.colbook .ctab.on { color: #e6cb8a; font-weight: bold; background-color: #c9a55b1f; }
.colbook .crow { color: #9aa3b5; }
.colbook .crow.have { color: #eef2f8; }
.colbook .cdot, .colbook .cname, .colbook .ccount { position: absolute; white-space: nowrap; }
.colbook .cdot { left: 0; background-color: #ffffff1f; }
.colbook .crow.have .cdot { background-color: #e6cb8a; }
.colbook .cname { top: 0; overflow: hidden; }
.colbook .ccount { top: 0; text-align: right; color: #e6cb8a; }
.colbook .cfoot { color: #9aa3b5; }
.colbook .carrow { background-color: #ffffff0f; }
.colbook .carrow.hot { background-color: #ffffff29; }
.colbook .carrow.off { background-color: #ffffff05; }
.colbook .cva, .colbook .cvb { display: block; position: absolute; left: 50%; top: 50%; width: 8dp; height: 1.6dp;
                               background-color: #969eae; }
.colbook .carrow.up .cva { margin-left: -6.8dp; margin-top: 0.6dp; transform: rotate(-45deg); }
.colbook .carrow.up .cvb { margin-left: -1.2dp; margin-top: 0.6dp; transform: rotate(45deg); }
.colbook .carrow.down .cva { margin-left: -6.8dp; margin-top: -2.2dp; transform: rotate(45deg); }
.colbook .carrow.down .cvb { margin-left: -1.2dp; margin-top: -2.2dp; transform: rotate(-45deg); }
.colbook .carrow.hot .cva, .colbook .carrow.hot .cvb { background-color: #ffffff; }
.colbook .carrow.off .cva, .colbook .carrow.off .cvb { background-color: #5b6272; }
.it .toast { position: absolute; box-sizing: border-box; text-align: center; font-weight: bold; color: #f3c653;
             white-space: nowrap; background-color: #10141ceb; border-color: #f3c653b3; }
.xg .gain { position: absolute; width: 600dp; height: 22dp; line-height: 22dp; text-align: center; font-size: 15dp;
            font-weight: bold; color: #f3d27a; white-space: nowrap; font-effect: outline(2px #000000d9); }
.ta .far { position: absolute; width: 120dp; height: 22dp; line-height: 22dp; text-align: center; font-size: 15dp;
           font-weight: bold; color: #ff8a7a; white-space: nowrap; font-effect: outline(2px #000000d9); }
.xb .band { position: absolute; left: 0; width: 100%; background-color: #0000008c; }
.xb .bar { position: absolute; }
.xb .fill { position: absolute; left: 0; top: 0; height: 100%; }
.xb .fill.base { background-color: #b7a6ff; }
.xb .fill.job { background-color: #7fd3c3; }
.xb .fill.last { opacity: 0.45; }
.xb .tick { position: absolute; top: 0; width: 1dp; height: 100%; background-color: #00000099; }
/* 3.0.29-beta.75 (beta.74 seen live: a plain block of white): a streak of light, gone towards its ends */
.xb .flash { position: absolute; top: -1dp; height: 100%; padding-bottom: 2dp; width: 72dp; margin-left: -36dp;
             decorator: linear-gradient(90deg, #fffff000 0%, #fffff0ff 42%, #fffff0ff 58%, #fffff000 100%); }
.xb .gain { position: absolute; right: 12dp; margin-bottom: 2dp; padding: 0 6dp; height: 20dp; line-height: 20dp;
            font-size: 13dp; font-weight: bold; color: #f3d27a; white-space: nowrap;
            font-effect: outline(2px #000000d9); }
/* 3.0.29-beta.78 (the owner: «такая маленькая что вообще не понятно что там»): the looks with words in the bars
   (core/exp_strip) - deep fills, a light edge along their top, the words white in a dark outline on both */
.xb .band.words { background-color: #10141ceb; }
.xb .words .bar { overflow: hidden; background-color: #ffffff12; }
.xb .words .fill.base { background-color: #00000000;
   decorator: linear-gradient(180deg, #c3b5ff 0%, #c3b5ff 7%, #8570e4 7%, #5340ae 100%); }
.xb .words .fill.job { background-color: #00000000;
   decorator: linear-gradient(180deg, #93e2d2 0%, #93e2d2 7%, #38a08e 7%, #1b6b5f 100%); }
.xb .words .tick { background-color: #00000047; }
.xb .w { position: absolute; top: 0; height: 17dp; line-height: 17dp; font-size: 13dp; font-weight: bold;
         color: #ffffff; white-space: nowrap; font-effect: outline(2px #000000d9); }
.xb .w.pc { font-size: 15dp; }
.xb .w.gn { color: #ffe08a; }
/* 3.0.29-beta.86: what a panel says of the thing pointed at (win/hud_tip), one for all of them; a rem its scale */
.ht { position: absolute; font-family: Plex; color: #eceff5; font-size: 1px; }
.ht .glass { position: absolute; left: 0; top: 0; right: 0; bottom: 0; background-color: #10141c;
             border: 1rem #ffffff1f; border-radius: 8rem; }
.ht .line { position: absolute; white-space: nowrap; }
.ht .line.bold { font-weight: bold; }
.hb { position: absolute; font-family: Plex; color: #eceff5; font-size: 1px; }
.hb .a { position: absolute; }
.hb .glass { position: absolute; border: 1rem #ffffff17; background-color: #10141ccc; }
/* 3.0.24-beta.55 (the audit 28.11, H8): the cells' own near-whites - the dark look's as before, the light look's a
   white ground with an ink line (ui_theme lightAnchors, lightAlphas) */
.hb .cell { position: absolute; background-color: #fffffe0d; border: 1rem #fffffd1a; }
.hb .cell.hot { background-color: #ffffff1a; border-color: #ffffff33; }
.hb .cell.down { background-color: #0000004d; }
.hb .cell.lit { border-color: #c9a55bd9; border-width: 2rem; }
.hb .cell.chosen, .hb .cell.under { border-color: #c9a55b; border-width: 2rem; }
.hb .cell.combo { background-color: #e6cb8a1f; border-color: #c9a55b; border-width: 2rem; }
.hb .cell.ready { background-color: #4da3ff24; border-color: #4da3fff2; border-width: 2rem; }
.hb .flash { position: absolute; border: 2rem #f0a050; }
.hb .shade { position: absolute; background-color: #00000080; }
.hb .plate { position: absolute; background-color: #0000009e; text-align: center; font-size: 11rem; font-weight: bold;
             white-space: nowrap; }
.hb .plate.sp { background-color: #3d7eebf2; color: #ffffff; }
.hb .plate.lack { background-color: #c8443af2; color: #ffffff; }
.hb .plate.timer { background-color: #000000b8; font-size: 12rem; color: #c9a55b; }
.hb .bar { position: absolute; height: 3rem; }
.hb .bar.combo { background-color: #e6cb8a; }
.hb .bar.timer { background-color: #c9a55b; }
.hb .chip { position: absolute; background-color: #c0392be6; text-align: center; font-size: 12rem; font-weight: bold; }
.hb .hint { position: absolute; font-size: 11.5rem; color: #9aa3b5; white-space: nowrap; }
.hb .rowbox { position: absolute; background-color: #ffffff0a; }
.hb .rownum { position: absolute; text-align: center; font-size: 15rem; font-weight: bold; }
.hb .f12 { position: absolute; text-align: center; font-size: 10.5rem; color: #9aa3b5; }
.hb .label { position: absolute; text-align: center; font-size: 13rem; font-weight: bold; }
.hb .toggle { position: absolute; background-color: #ffffff0f; border: 1rem #c9a55b00; }
.hb .toggle.hot { background-color: #ffffff24; border-color: #c9a55bcc; }
.hb .toggle.battle { background-color: #c0392be6; }
.hb .toggle.battle.hot { background-color: #c0392b; }
.hb .profile { position: absolute; text-align: center; font-size: 10rem; font-weight: bold; color: #e6cb8a; }
.hb .setchip { position: absolute; background-color: #ffffff0f; border: 1rem #ffffff1f; text-align: center;
  font-size: 10rem; font-weight: bold; color: #9aa3b5; }
.hb .setchip.kept { color: #eceff5; border-color: #c9a55b66; }
.hb .setchip.worn { background-color: #c9a55b40; border-color: #c9a55b; color: #e6cb8a; }
.hb .setchip.hot { background-color: #ffffff24; border-color: #c9a55bcc; }
.hb .pill { position: absolute; background-color: #10141cd9; border: 1rem #ffffff1f; }
.hb .pilltext { position: absolute; font-size: 12.5rem; font-weight: bold; white-space: nowrap; }
.hb .dot { position: absolute; background-color: #ffffff14; border: 1rem #ffffff4d; }
.hb .dot.on { background-color: #e6cb8a; border-width: 0; }
/* 3.0.18-beta.61: [interface] uaui_effects - gradients, soft shadows, glows (the body's class «fx»); off: none */
.fx.sh .glass, .fx.ig .glass, .fx.hb .glass, .fx .ua-window { decorator: ua-shadow(16dp #00000059); }
.fx.hb .cell.ready { decorator: ua-shadow(6dp #4da3ff59); }
.fx.hb .cell.lit, .fx.hb .cell.combo { decorator: ua-shadow(6dp #e6cb8a4d); }
.fx.cb .hp, .fx.cb .sp, .fx.tc .hpfill, .fx.xb .fill, .fx.ig .fill, .fx .ua-fill {
    decorator: linear-gradient(180deg, #ffffff38 0%, #ffffff00 55%, #00000026 100%); }
.fx.sh .btn, .fx.ig .tab { decorator: linear-gradient(180deg, #ffffff14 0%, #ffffff00 100%); }
/* 3.0.27-beta.89: «Что дальше», the newcomer's card and its window */
.nsc { position: absolute; width: 226dp; padding: 10dp 12dp; border-radius: 10dp; border: 1dp #ffffff1c;
       font-family: Plex; color: #e9edf2; }
.nsc .h { display: block; font-size: 11.5dp; font-weight: bold; color: #e6cb8a; }
.nsc .of { float: right; font-weight: normal; color: #9aa3b5; }
.nsc .t { display: block; margin-top: 5dp; font-size: 14dp; line-height: 17dp; font-weight: bold; }
.nsc .d { display: block; margin-top: 4dp; font-size: 12dp; line-height: 16dp; color: #c0c8d4; }
.nsc .p { display: flex; margin-top: 9dp; }
.nsc .p div { display: block; flex: 1; height: 3dp; margin-right: 3dp; border-radius: 1.5dp; }
.nsc .p .left { background-color: #ffffff24; }
.nsc .p .done { background-color: #3fb950; }
.nsc .p .now { background-color: #e6cb8a; }
.nsc .r { display: flex; margin-top: 9dp; align-items: center; }
.nsc .btn { display: block; padding: 4dp 10dp; border-radius: 7dp; font-size: 12dp; cursor: pointer; }
.nsc .btn.main { background-color: #f3c65338; border: 1dp #f3c653cc; font-weight: bold; margin-right: 6dp; }
.nsc .btn.main:hover { background-color: #f3c65357; }
.nsc .btn.plain { color: #9aa3b5; border: 1dp #00000000; }
.nsc .btn.plain:hover { color: #ffffff; background-color: #ffffff1f; }
.nsw { width: 360dp; }
.nsw.choice { width: 640dp; }
.nsw .head.gold { font-size: 12.5dp; height: 20dp; font-weight: bold; color: #e6cb8a; }
.nsw .big { display: block; font-size: 17dp; font-weight: bold; }
.nsw .msg { display: block; margin: 5dp 0 12dp 0; font-size: 12.5dp; line-height: 17dp; color: #c0c8d4; }
.nsw .btns { display: flex; }
.nsw .btns .btn { margin: 0 8dp 0 0; }
.nsw .jobs { display: flex; flex-wrap: wrap; justify-content: space-between; }
.nsw .job { display: flex; box-sizing: border-box; width: 32.4%; min-height: 112dp; margin-bottom: 8dp; padding: 7dp;
            border-radius: 8dp; border: 1dp #ffffff1f; background-color: #ffffff0a; cursor: pointer; }
.nsw .job:hover { background-color: #ffffff17; }
.nsw .job.on { border-color: #e6cb8a; background-color: #c9a55b2e; }
.nsw .job img { display: block; width: 60dp; height: 96dp; }
.nsw .job .words { display: block; flex: 1; margin-left: 7dp; }
.nsw .job .name { display: block; font-size: 13.5dp; font-weight: bold; }
.nsw .job .line { display: block; margin-top: 2dp; font-size: 11.5dp; line-height: 15dp; color: #c0c8d4; }
.nsw .job .town { display: block; margin-top: 4dp; font-size: 11.5dp; color: #e6cb8a; }
.nsw .note { display: block; margin: 2dp 0 10dp 0; font-size: 11.5dp; color: #9aa3b5; }
/* 3.0.18-beta.73: live windows (input through RmlUi; layout by flexbox) - .lw the frame, then each window's own */
.lw { position: absolute; font-family: Plex; color: #eceff5; padding: 14dp 16dp 12dp 16dp; border-radius: 12dp;
      border: 1dp #ffffff17; }
.lw.marked { border-color: #e6cb8ad9; }
.lw .head { display: block; height: 26dp; padding-right: 30dp; }
.lw .title { font-size: 15dp; font-weight: bold; }
.lw .x { position: absolute; right: 10dp; top: 10dp; width: 24dp; height: 24dp; line-height: 24dp; text-align: center;
         border-radius: 6dp; color: #969eae; font-size: 13dp; }
.lw .x:hover { background-color: #ffffff24; color: #ffffff; }
/* 3.0.24-beta.26 (the spec: «стрелки, звёзды и треугольники — рисованные значки», Plex has no ✕): every window's
   close a drawn cross - two turned bars in the middle of its box (a box not positioned of itself: .xk) */
.xk { position: relative; }
.cxa, .cxb { display: block; position: absolute; left: 50%; top: 50%; width: 11dp; height: 1.6dp; margin-left: -5.5dp;
             margin-top: -0.8dp; background-color: #969eae; }
.cxa { transform: rotate(45deg); }
.cxb { transform: rotate(-45deg); }
.x:hover .cxa, .x:hover .cxb, .xk:hover .cxa, .xk:hover .cxb, .hbtn:hover .cxa, .hbtn:hover .cxb,
.gwx:hover .cxa, .gwx:hover .cxb, .hot .cxa, .hot .cxb { background-color: #ffffff; }
.lw .hint { display: block; margin-top: 6dp; font-size: 11.5dp; color: #9aa3b5; }
.lw .ring { position: absolute; display: none; box-sizing: border-box; border: 2dp #e6cb8a;
    border-radius: 8dp; background-color: #e6cb8a14; pointer-events: none; }
/* 3.0.27-beta.87 (F214): it lies over its control - the press is that one's */
.lw .row { display: block; padding: 5dp 10dp; border-radius: 6dp; }
.lw .row:hover { background-color: #c9a55b33; }
.lw .tabs { display: flex; margin-bottom: 8dp; }
.lw .tab { display: block; margin-right: 14dp; padding-bottom: 3dp; color: #9aa3b5; border-bottom: 2dp #00000000; }
.lw .tab:hover { color: #eceff5; }
.lw .tab.on { color: #e6cb8a; font-weight: bold; border-bottom-color: #c9a55b; }
.ew { width: 424dp; }
.ew .grid { display: flex; flex-wrap: wrap; }
.ew .cell { display: block; width: 52dp; height: 62dp; margin: 0 4dp 4dp 0; border-radius: 8dp;
            background-color: #fffffc0a; border: 1dp #ffffff14; text-align: center; }
/* 3.0.24-beta.55 (C9): #fffffc - in the light look a mid grey, its white emotes seen */
.ew .cell:hover { background-color: #c9a55b33; border-color: #c9a55bcc; }
.ew .cell img { display: block; margin: 3dp auto 0 auto; width: 40dp; height: 40dp; }
.ew .cell span { display: block; font-size: 10.5dp; color: #9aa3b5; white-space: nowrap; overflow: hidden; }
.cw { width: 520dp; }
.cw .grid { display: flex; flex-wrap: wrap; }
/* 3.0.29-beta.51: two in a row come to less than the width - to all of it, a rounding put the second under the first */
.cw .row { position: relative; width: 232dp; height: 24dp; line-height: 14dp; margin: 0 4dp 2dp 0;
           white-space: nowrap; overflow: hidden; }
.cw .key { color: #e6cb8a; font-weight: bold; font-size: 12dp; margin-right: 8dp; }
.cw .name { font-size: 12.5dp; }
.cw .state { position: absolute; right: 8dp; top: 5dp; font-size: 11dp; color: #9aa3b5; }
.cw .state.on { color: #eceff5; font-weight: bold; }
.mw { width: 420dp; }
.mw .msg { display: block; font-size: 13dp; line-height: 19dp; margin: 2dp 0 12dp 0; white-space: pre-line; }
.mw .btns { display: flex; justify-content: flex-end; }
.lw .btn { display: block; margin-left: 8dp; padding: 6dp 14dp; border-radius: 8dp; font-size: 12.5dp;
           background-color: #ffffff0f; border: 1dp #ffffff29; }
.lw .btn:hover { background-color: #ffffff1f; }
.lw .btn.main { background-color: #f3c65338; border-color: #f3c653cc; font-weight: bold; }
.lw .btn.main:hover { background-color: #f3c65357; }
.lw .btn .key { margin-left: 8dp; font-size: 10.5dp; color: #9aa3b5; font-weight: normal; }
/* 3.0.27-beta.83 (F199): the height with the padding and the frame in it, as it was meant - without them (RmlUi's
   default) the field came out 12dp higher, its words pressed to its top; before .mw's own, which this one had undone */
.lw .field { display: block; flex: 1; box-sizing: border-box; height: 30dp; line-height: 18dp; padding: 5dp 8dp;
             border-radius: 6dp; background-color: #00000059; border: 1dp #ffffff1a; font-size: 12.5dp;
             white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.lw .field.typing { border-color: #c9a55b99; }
/* 3.0.27-beta.84 (F202): a field one types into (uikit/typed_field) - every space seen, the caret off the frame at the
   end of a long line, no «...» while typed («typed»: its caret shown), what is chosen on the chat's gold (image-color:
   no picture here to colour); the caret blinks in its place. A number at the right or in the middle needs no room
   after its caret: it is never that long */
ua-field { white-space: pre; image-color: #c9a55b6b; }
.lw ua-field.field { white-space: pre; }
.lw ua-field.field.typed { text-overflow: clip; }
.lw ua-field .caret { margin-right: 7dp; }
.lw ua-field.price .caret { margin-right: 0; }
.lw .caret.off { visibility: hidden; }
.lw .caret { display: inline-block; width: 1.5dp; height: 14dp; margin-left: 1dp; background-color: #eef2f8;
             vertical-align: middle; }
.mw .field { display: block; height: 32dp; line-height: 18dp; padding: 6dp 10dp; margin-bottom: 8dp;
             border-radius: 7dp; background-color: #00000059; border: 1dp #f3c6538c; font-size: 13dp; }
.mw .caret { display: inline-block; width: 1.5dp; height: 15dp; margin-left: 1dp; background-color: #eef2f8;
             vertical-align: middle; }
.mw .quick { display: flex; margin-bottom: 10dp; }
.mw .quick .btn { margin-left: 0; margin-right: 6dp; }
/* 3.0.29-beta.58: the game's menu and its death (uikit/menu_live), as it was painted - the frame of the one under the
   pointer or the arrows is twice as thick and its words stand still */
.mnu { width: 288dp; padding: 15dp; }
.mnu.wide { width: 388dp; }
.mnu.keys { width: 528dp; }
.mnu .mnt { display: block; height: 28dp; line-height: 28dp; margin-bottom: 10dp; font-size: 17dp; font-weight: bold;
            white-space: nowrap; }
.mnu.dead .mnt { color: #ff5a4e; }
.mnu .mnb { display: flex; align-items: center; box-sizing: border-box; height: 38dp; margin-top: 8dp; padding: 0 13dp;
            border-radius: 8dp; background-color: #ffffff0d; border: 1dp #ffffff1a; font-size: 14dp; }
.mnu .mnb.apart { margin-top: 18dp; }
.mnu .mnb:hover, .mnu .mnb.on { padding: 0 12dp; background-color: #ffffff1f; border: 2dp #e6cb8acc; }
.mnu .mnb.first { background-color: #c9a55b29; border-color: #e6cb8a8c; color: #e6cb8a; font-weight: bold; }
.mnu .mnb.first:hover, .mnu .mnb.first.on { background-color: #c9a55b42; border-color: #e6cb8ae6; }
.mnu .mnbw { display: block; flex: 1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.mnu .mnbk { display: block; flex-shrink: 0; margin-left: 8dp; font-size: 12dp; font-weight: normal; color: #9aa3b5; }
.mnu .mnh { display: block; margin-bottom: 10dp; padding: 4dp 10dp 8dp 10dp; border-radius: 8dp;
            background-color: #00000040; }
.mnu .mnht { display: block; line-height: 20dp; font-size: 12.5dp; font-weight: bold; color: #ff5a4e; }
.mnu .mnhr { display: block; line-height: 19dp; font-size: 12dp; color: #9aa3b5; }
.mnu .mnhr.last { font-weight: bold; color: #eceff5; }
.mnu .mnk { display: block; overflow-y: auto; }
.mnu .mnkr { display: flex; margin-bottom: 4dp; line-height: 19dp; }
.mnu .mnkk { display: block; flex-shrink: 0; width: 180dp; margin-right: 14dp; font-size: 13dp; font-weight: bold;
             color: #e6cb8a; }
.mnu .mnkw { display: block; flex: 1; font-size: 12.5dp; }
/* 3.0.29-beta.58: the party's settings (uikit/party_setup_live) */
.pst { width: 384dp; padding: 17dp; }
.pst .pstt { display: block; height: 32dp; line-height: 32dp; margin-bottom: 4dp; font-size: 15dp; font-weight: bold; }
.pst .pstr { display: block; margin-bottom: 10dp; }
.pst .pstn { display: block; line-height: 20dp; margin-bottom: 2dp; font-size: 12dp; color: #9aa3b5; }
.pst .pstc { position: relative; display: flex; }
.pst .psto { display: block; flex: 1; box-sizing: border-box; height: 34dp; line-height: 32dp; border-radius: 8dp;
             background-color: #ffffff0a; border: 1dp #ffffff24; font-size: 13dp; text-align: center;
             white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.pst .psto.two, .pst .pstb .btn.two { margin-left: 10dp; }
.pst .psto:hover { background-color: #ffffff1a; }
.pst .psto.on { background-color: #c9a55b42; border-color: #c9a55bd9; font-weight: bold; }
.pst .lit .psto { border-color: #c9a55b99; }
.pst .lit .psto.on { border: 2dp #e6cb8a; line-height: 30dp; }
.pst .fixed .psto { background-color: #ffffff0a; color: #9aa3b5; }
.pst .fixed .psto.on { background-color: #c9a55b24; border-color: #c9a55b73; }
.pst .pstw { display: block; margin-bottom: 6dp; font-size: 11.5dp; text-align: center; color: #9aa3b5; }
.pst .pstb { display: flex; }
.pst .pstb .btn { box-sizing: border-box; flex: 1; height: 38dp; line-height: 24dp; margin-left: 0;
                  font-size: 13.5dp; text-align: center; }
.petw { width: 340dp; }
.lw .namerow { display: flex; justify-content: space-between; align-items: center; margin-bottom: 8dp; }
.lw .name { font-size: 15dp; font-weight: bold; color: #e6cb8a; }
.lw .lv { font-size: 12.5dp; color: #9aa3b5; }
.lw .stat { display: flex; justify-content: space-between; font-size: 12dp; margin-top: 6dp; }
.lw .stat .lbl { margin: 0; color: #9aa3b5; }
.lw .stat .val { font-weight: bold; }
.lw .gauge { display: block; height: 7dp; margin-top: 4dp; border-radius: 4dp; background-color: #ffffff1a; }
.lw .gauge .fill { display: block; height: 7dp; border-radius: 4dp; background-color: #5fd08a; }
.lw .gauge .fill.love { background-color: #f07aa8; }
/* 3.0.18-beta.140 (R-JA8NME, a clumsy look): two in a row - their padding inside the width (46% + 4% + padding was over
   100%: one a row, pushed right by .btns). 3.0.29-beta.52: heavier than .btns below, whose flex-end won over it */
.lw .btns.grid4 { flex-wrap: wrap; justify-content: space-between; margin-top: 12dp; }
.lw .grid4 .btn { box-sizing: border-box; width: 49%; margin: 0 0 6dp 0; text-align: center; }
.lw .btn.off { color: #9aa3b5; background-color: #ffffff08; }
.macw { width: 460dp; }
.macw .mrow { display: flex; align-items: center; margin-bottom: 4dp; }
.macw .mrow .key { width: 52dp; font-size: 12dp; font-weight: bold; color: #e6cb8a; }
.macw .mrow .field { height: 26dp; line-height: 14dp; }
.macw .hint { margin-bottom: 8dp; }
.crw { width: 380dp; }
.lw .lbl { display: block; margin: 8dp 0 4dp 0; font-size: 12dp; color: #9aa3b5; }
.lw .chips { display: flex; flex-wrap: wrap; margin-top: 4dp; }
.lw .chip { display: block; margin: 0 6dp 6dp 0; padding: 3dp 10dp; border-radius: 10dp; font-size: 12dp;
            background-color: #ffffff0f; border: 1dp #ffffff1f; }
.lw .chip:hover { background-color: #ffffff1f; }
.lw .chip.on { background-color: #c9a55b40; border-color: #e6cb8a; color: #e6cb8a; font-weight: bold; }
.lw .chips .tick { margin-right: 16dp; }
.lw .btns { display: flex; justify-content: flex-end; margin-top: 10dp; }
/* 3.0.27-beta.85 (F204): the talk of a whisper's window and of a chat room (uikit/talk_log) - read back by the wheel
   and its bar, a word longer than the window broken; the pill over its end while one reads above («3 new», pressed -
   the end); whole rows in sight */
ua-log { display: block; overflow-y: auto; }
.lw .talk { display: block; position: relative; }
.lw .talk .line { display: block; font-size: 12.5dp; line-height: 17dp; word-break: break-word; }
.lw .newer { display: block; position: absolute; right: 16dp; bottom: 8dp; height: 18dp; line-height: 18dp;
             padding: 0 10dp; border-radius: 10dp; border: 1dp #c9a55b; background-color: #232936; color: #e6cb8a;
             font-size: 11dp; font-weight: bold; white-space: nowrap; }
.lw .newer:hover { background-color: #343c4e; color: #ffffff; }
/* 3.0.27-beta.92: «Квесты» (win/quests_window) - by the mock-up the owner approved on 27.12 */
.qw { width: 712dp; padding: 0; }
.qw .qhead { display: flex; align-items: center; height: 46dp; padding: 0 44dp 0 16dp; border-bottom: 1dp #ffffff17; }
.qw .title { display: block; margin-right: 14dp; }
.qw .x { top: 11dp; }
.qw .qtab { display: block; margin-right: 8dp; padding: 4dp 12dp; border-radius: 14dp; font-size: 12dp;
            white-space: nowrap; color: #c0c8d4; border: 1dp #ffffff29; }
.qw .qtab:hover { background-color: #ffffff14; }
.qw .qtab.on { color: #e6cb8a; font-weight: bold; border-color: #c9a55b; background-color: #c9a55b33; }
.qw .empty { display: block; box-sizing: border-box; height: 150dp; padding: 24dp 28dp; font-size: 13dp;
             line-height: 19dp; color: #c0c8d4; }
.qw .cols { display: flex; height: 296dp; }
.qw .qleft { display: flex; flex-direction: column; box-sizing: border-box; flex: none; width: 262dp; height: 296dp;
             border-right: 1dp #ffffff17; }
.qw .qfind { display: block; position: relative; flex: none; margin: 10dp 10dp 0 10dp; height: 30dp;
             border-radius: 8dp; border: 1dp #ffffff1a; background-color: #00000066; }
.qw .qfind input { display: block; width: 100%; height: 30dp; padding: 0 10dp; line-height: 30dp; font-size: 13dp;
                   color: #eef2f8; box-sizing: border-box; }
/* 3.0.27-beta.94: a hint over a field takes no press - it is the field's */
.qw .qfind .ph { position: absolute; left: 10dp; top: 0; line-height: 30dp;
    pointer-events: none; font-size: 13dp; color: #9aa3b5; }
.qw .none { display: block; flex: none; padding: 14dp 14dp 0 14dp; font-size: 13dp; line-height: 18dp; color: #9aa3b5; }
.qw .qlist { display: block; box-sizing: border-box; flex: 1; padding: 10dp 10dp 3dp 10dp; overflow-y: auto; }
.qw .quest { display: block; margin-bottom: 7dp; padding: 8dp 11dp; border-radius: 7dp; border: 1dp #ffffff17;
             background-color: #ffffff08; }
.qw .quest:hover { background-color: #ffffff17; }
.qw .quest.on { border-color: #c9a55b; background-color: #c9a55b2e; }
.qw .quest .name { display: block; font-size: 13dp; line-height: 17dp; color: #eceff5; }
.qw .quest.town { display: flex; justify-content: space-between; margin-bottom: 5dp; padding: 5dp 11dp;
                  border-color: #00000000; background-color: #ffffff0f; }
.qw .quest.town .name { font-weight: bold; color: #c0c8d4; }
.qw .quest.town.open .name { color: #e6cb8a; }
.qw .quest.town:hover { background-color: #ffffff1f; }
.qw .quest .n { display: block; font-size: 12dp; line-height: 17dp; color: #9aa3b5; }
.qw .quest .step { display: block; font-size: 11.5dp; line-height: 15dp; color: #9aa3b5; }
.qw .bar { display: block; height: 4dp; margin-top: 5dp; border-radius: 2dp; background-color: #ffffff1f; }
.qw .bar .fill { display: block; height: 4dp; border-radius: 2dp; background-color: #5fd08a; }
.qw .side { display: flex; flex-direction: column; box-sizing: border-box; flex: 1; height: 296dp;
            padding: 13dp 17dp 13dp 17dp; }
.qw .over { display: block; flex: none; font-size: 12dp; line-height: 16dp; font-weight: bold; color: #e6cb8a; }
.qw .big { display: block; flex: none; margin: 3dp 0 6dp 0; font-size: 17dp; line-height: 22dp; font-weight: bold; }
.qw .words { display: block; flex: 1; overflow-y: auto; }
.qw .words .d { display: block; margin-bottom: 7dp; font-size: 13dp; line-height: 18dp; color: #c0c8d4; }
.qw .words .note { display: block; font-size: 13dp; line-height: 18dp; color: #eceff5; }
.qw .who { display: block; flex: none; margin-top: 8dp; padding: 8dp 12dp; border-radius: 7dp; border: 1dp #ffffff17;
           background-color: #ffffff08; }
.qw .who .name { display: block; font-size: 13dp; line-height: 17dp; color: #eceff5; }
.qw .who .place { display: block; font-size: 12dp; line-height: 16dp; color: #9aa3b5; }
.qw .qbtns { display: flex; flex: none; margin-top: 11dp; }
.qw .qbtns .btn { margin: 0 9dp 0 0; }
.qw .lag { display: block; padding: 7dp 16dp 9dp 16dp; font-size: 11.5dp; line-height: 15dp; color: #9aa3b5;
           border-top: 1dp #ffffff17; }
.whw { width: 386dp; }
.whw .lines { height: 136dp; padding: 4dp 4dp 4dp 8dp; border-radius: 8dp; background-color: #00000040;
              border: 1dp #ffffff0f; }
.whw .say { display: flex; align-items: center; margin-top: 8dp; }
.roomw { width: 620dp; }
.roomw .count { margin-left: 10dp; font-size: 11.5dp; color: #9aa3b5; }
.roomw .cols { display: flex; }
.roomw .left { display: block; flex: 1; margin-right: 12dp; }
.roomw .lines { height: 238dp; margin-bottom: 6dp; }
.roomw .right { display: block; width: 180dp; }
.lw .row.on { background-color: #c9a55b33; }
.roomw .acts { display: flex; flex-wrap: wrap; margin-top: 6dp; }
.roomw .crown { display: inline-block; width: 6.5dp; height: 6.5dp; margin: 0 2dp 1dp 7dp; background-color: #e6cb8a;
                transform: rotate(45deg); }  /* 3.0.24-beta.26: the owner's mark drawn (no ★ in Plex) */
.socw { width: 420dp; }
.socw .list { display: block; min-height: 40dp; max-height: 330dp; overflow-y: auto; margin: 4dp 0 8dp 0; }
.socw .row.off { color: #9aa3b5; }
/* 3.0.18-beta.141: a person a card - face, name ★ class, HP, where; quick buttons on hover; the menu under it */
.socw .shead { display: flex; align-items: center; margin: 2dp 0 4dp 0; font-size: 12dp; }
.socw .shead .lbl { flex: 1; margin: 0; font-weight: bold; color: #e6cb8a; }
.socw .cnt { color: #9aa3b5; margin-left: 8dp; }
.socw .sexp { color: #9aa3b5; margin-left: 8dp; }
.socw .sset { margin-left: 8dp; padding: 2dp 8dp; border-radius: 6dp; background-color: #ffffff14; }
.socw .sset:hover { background-color: #ffffff29; }
.socw .prow { display: block; margin-bottom: 3dp; }
.socw .row { display: flex; align-items: center; padding: 5dp 8dp; border-radius: 8dp; border: 1dp #00000000; }
.socw .row.pad { border-color: #f3c653d9; }
.socw .row.open { background-color: #c9a55b29; }
.socw .face { position: relative; width: 32dp; height: 32dp; margin-right: 9dp; border-radius: 16dp;
              background-color: #1b1d24f2; }
.socw .face img { width: 32dp; height: 32dp; }
.socw .face .lt { display: block; width: 32dp; line-height: 32dp; text-align: center; font-weight: bold;
                  color: #e6cb8a; font-size: 14dp; }
.socw .face .dot { position: absolute; right: -1dp; bottom: -1dp; width: 10dp; height: 10dp; border-radius: 5dp;
                   background-color: #5c6370; border: 1.5dp #10141c; }
.socw .face .dot.on { background-color: #4cc777; }
.socw .who { display: block; flex: 1; }
.socw .l1 { display: block; font-size: 12.5dp; }
.socw .l1 .name { font-size: 12.5dp; font-weight: bold; color: #eef2f8; }
.socw .row.off .l1 .name { color: #9aa3b5; }
.socw .l1 .crown { display: inline-block; width: 6.5dp; height: 6.5dp; margin: 0 2dp 1dp 7dp;
                   background-color: #e6cb8a; transform: rotate(45deg); }  /* 3.0.24-beta.26: the leader's, drawn */
.socw .l1 .job { font-size: 11dp; color: #9aa3b5; margin-left: 6dp; }
.socw .hpb { display: block; height: 4dp; margin: 3dp 0 2dp 0; border-radius: 2dp; background-color: #ffffff14; }
.socw .hpf { display: block; height: 4dp; border-radius: 2dp; background-color: #4cc777; }
.socw .hpf.bad { background-color: #ff7d6e; }
.socw .l2 { display: block; font-size: 11dp; color: #9aa3b5; }
.socw .l2.bad { color: #ff9a8f; }
.socw .qa { display: none; }
.socw .row:hover .qa, .socw .row.pad .qa { display: flex; }
.socw .qb { margin-left: 4dp; padding: 3dp 7dp; border-radius: 6dp; font-size: 11dp; background-color: #ffffff14; }
.socw .qb:hover { background-color: #c9a55b4d; }
.socw .pmenu { display: flex; flex-wrap: wrap; padding: 4dp 6dp 2dp 47dp; }
.socw .mi { margin: 0 5dp 5dp 0; padding: 4dp 9dp; border-radius: 7dp; font-size: 11.5dp; background-color: #ffffff12;
            border: 1dp #ffffff12; }
.socw .mi:hover { background-color: #ffffff26; }
.socw .mi.on { border-color: #f3c653d9; background-color: #c9a55b29; }
.socw .addf { display: flex; align-items: center; margin-top: 4dp; }
.socw .fld { display: block; position: relative; flex: 1; margin-right: 8dp; }
.socw .fld input { display: block; }  /* 3.0.27-beta.84: a line's letters' tails under it raised it over its button */
.socw .fld .ph { position: absolute; left: 10dp; top: 0; line-height: 30dp;
    pointer-events: none; font-size: 12dp; color: #9aa3b5; }
.socw .addf .btn { margin: 0; }
.socw .sfoot { display: block; margin-top: 8dp; font-size: 10.5dp; color: #9aa3b5; }
.pkw { width: 400dp; }
.pkw .list { display: block; min-height: 40dp; max-height: 280dp; overflow-y: auto; margin: 4dp 0 8dp 0; }
.pkw .row { display: flex; align-items: center; font-size: 12.5dp; min-height: 30dp; }
.pkw .row img { width: 26dp; height: 26dp; margin-right: 8dp; }
.pkw .pwho { display: block; flex: 1; }  /* 3.0.18-beta.142: the name, what is inside under it */
.pkw .pwho .name { display: block; font-size: 12.5dp; font-weight: normal; color: #eef2f8; }
.pkw .pwho .inside { display: block; font-size: 10.5dp; color: #b8c8ff; }
.pkw .field { margin: 4dp 0 2dp 0; }  /* 3.0.24-beta.24: the search, a list of more than 6 rows */
.pkw .field .ph { color: #9aa3b5; }
.npw { width: 560dp; }
.npw .count { margin-left: 10dp; font-size: 11.5dp; color: #9aa3b5; }
.npw .talk { display: block; margin: 4dp 0 10dp 0; overflow-y: auto; }  /* its height's limit: win/npc_talk */
.npw .tline { display: block; font-size: 13.5dp; line-height: 20dp; }
/* 3.0.18-beta.140: two answers a row - padding and border inside the width (48% + 2% + 18dp was over half: one a
   row, the right half empty) */
.npw .opts { display: flex; flex-wrap: wrap; justify-content: space-between; }
.npw .opt { box-sizing: border-box; display: flex; align-items: center; width: 49%; margin: 0 0 5dp 0;
            padding: 4dp 8dp; border-radius: 8dp;
            background-color: #ffffff0d; border: 1dp #ffffff0f; font-size: 12.5dp; }
.npw .opt:hover { background-color: #ffffff1a; }
.npw .opt.on { background-color: #c9a55b29; border-color: #f3c653d9; }
.npw .num { display: block; width: 22dp; height: 22dp; line-height: 22dp; margin-right: 8dp; text-align: center;
            border-radius: 6dp; background-color: #1b1d24f2; color: #e6cb8a; font-weight: bold; font-size: 11.5dp; }
.npw .otext { flex: 1; }
.npw .last { font-size: 10.5dp; color: #9aa3b5; margin-left: 6dp; }
/* 3.0.24-beta.27 (the spec: «выбор — отдельный список»): the choice's own list beside the talk, a column of rows */
.npm { width: 300dp; }
.npm .opts { display: block; max-height: 340dp; overflow-y: auto; }
.npm .opt { box-sizing: border-box; display: flex; align-items: center; width: 100%; margin: 0 0 5dp 0;
            padding: 5dp 8dp; border-radius: 8dp; background-color: #ffffff0d; border: 1dp #ffffff0f;
            font-size: 12.5dp; }
.npm .opt:hover { background-color: #ffffff1a; }
.npm .opt.on { background-color: #c9a55b29; border-color: #f3c653d9; }
.npm .num { display: block; width: 22dp; height: 22dp; line-height: 22dp; margin-right: 8dp; text-align: center;
            border-radius: 6dp; background-color: #1b1d24f2; color: #e6cb8a; font-weight: bold; font-size: 11.5dp; }
.npm .otext { flex: 1; }
.npm .last { font-size: 10.5dp; color: #9aa3b5; margin-left: 6dp; }
.npw .foot { margin-top: 10dp; padding-top: 6dp; border-top: 1dp #ffffff12; }
.vsw { width: 480dp; }
/* 3.0.24-beta.21 (R-WP985Q: no letter the font lacks): the shop's ✕ drawn - two bars */
.vsw .x .cxa, .vsw .x .cxb { margin: 0; display: block; position: absolute; left: 6dp; top: 11dp; width: 12dp;
    height: 1.6dp; background-color: #969eae; }
.vsw .x .cxa { transform: rotate(45deg); }
.vsw .x .cxb { transform: rotate(-45deg); }
.vsw .x:hover .cxa, .vsw .x:hover .cxb { background-color: #ffffff; }
.lw .list { display: block; max-height: 320dp; overflow-y: auto; margin: 4dp 0 8dp 0; }
.lw .ware { display: flex; align-items: center; padding: 4dp 6dp; border-radius: 6dp; margin-bottom: 2dp; }
.lw .ware.on { background-color: #c9a55b1f; }
.lw .ware img { width: 28dp; height: 28dp; margin-right: 8dp; }
.lw .wname { display: block; flex: 1; }
.lw .wname .name { display: block; font-size: 12.5dp; }
.lw .wname .stock { display: block; font-size: 10.5dp; color: #9aa3b5; }
/* 3.0.18-beta.138: a ware's cards and free slots; its name opens its card */
.vsw .wname .inside, .vstw .wname .inside { display: block; font-size: 10.5dp; color: #b8c8ff; }
/* 3.0.18-beta.143: «Моя лавка» - sold counts, the sales */
.vsw .wname .sold { color: #9fe07c; }
.vsw .srow .val.good { color: #9fe07c; }
.vsw .sales { display: block; max-height: 150dp; overflow-y: auto; margin: 2dp 0 6dp 0; }
.vsw .sale { display: flex; font-size: 11.5dp; padding: 2dp 4dp; }
.vsw .sale .t { width: 40dp; color: #9aa3b5; }
.vsw .sale .what { flex: 1; }
.vsw .sale .z { color: #9fe07c; }
.vstw .all { display: block; margin-top: 4dp; font-size: 12dp; font-weight: bold; color: #e6cb8a; }
.vsw .wname:hover .name { color: #e6cb8a; }
.lw .price { font-size: 12dp; color: #e6cb8a; margin-right: 10dp; }
.lw .pm { display: block; width: 22dp; height: 22dp; line-height: 22dp; text-align: center; border-radius: 6dp;
          background-color: #ffffff14; font-weight: bold; }
.lw .pm:hover { background-color: #ffffff29; }
.lw .pm.off { color: #6c7588; }
.lw .price.bad { color: #ff7d6e; }
.vsw .hint.bad { color: #ff9a8f; }
.lw .ware .n { display: block; width: 30dp; text-align: center; font-size: 12.5dp; font-weight: bold; }
.lw .sums { display: block; margin: 6dp 0; }
/* 3.0.27-beta.83 (F199): .lbl's own room (over a field) made the label stand 8dp under its value */
.lw .srow { display: flex; justify-content: space-between; font-size: 12.5dp; margin-bottom: 5dp; }
.lw .srow .lbl { margin: 0; font-size: 12.5dp; color: #9aa3b5; }
.lw .srow .val { font-weight: bold; }
.lw .srow .val.bad { color: #ff7d6e; }
.vstw { width: 720dp; }
.vstw .cols { display: flex; }
.vstw .col { display: block; flex: 1; margin-right: 10dp; }
.vstw .list { height: 260dp; }
/* 3.0.18-beta.104 (R-K5QG6Z «окно с ценой маленькое»): flex 0 had made the price field 0 wide (its basis 0) */
.vstw .field.price { flex: none; width: 140dp; height: 30dp; line-height: 18dp; margin: 0 8dp; text-align: right;
                     font-size: 14dp; font-weight: bold; color: #f3c653; }
.vstw .field.price.typing { background-color: #00000080; border-color: #f3c653e6; }
.vstw .wname .mkt { display: block; font-size: 10.5dp; color: #9fe07c; }
.ow { width: 380dp; }
.ow .orow { display: flex; align-items: center; justify-content: space-between; margin: 4dp 0; min-height: 24dp; }
.ow .orow input.range { width: 150dp; }
/* 3.0.18-beta.122 (the concept «Ігровий інтерфейс», mockup S5uscWfANyf6REjTWWm47C): «Налаштування» - the sections on
   the left, the search over them, a row a setting (a switch, a slider, choices) */
.ow.sw { width: 760dp; }
.sw .head .hk { margin-left: 8dp; font-size: 11dp; color: #9aa3b5; }
.sw .srch { display: block; position: relative; margin: 8dp 12dp 0 12dp; height: 30dp; border-radius: 8dp;
    border: 1dp #ffffff1a; background-color: #00000066; }
.sw .srch input { display: block; width: 100%; height: 30dp; padding: 0 10dp; line-height: 30dp; font-size: 13dp;
    color: #eef2f8; box-sizing: border-box; }
.sw .srch .ph { position: absolute; left: 10dp; top: 0; line-height: 30dp;
    pointer-events: none; font-size: 13dp; color: #9aa3b5; }
.sw .sbody { display: flex; flex-direction: row; height: 440dp; margin-top: 8dp; border-top: 1dp #ffffff1a; }
.sw .snav { display: block; width: 190dp; flex: none; padding: 6dp; overflow-y: auto; border-right: 1dp #ffffff1a; }
.sw .sn { display: flex; flex-direction: row; justify-content: space-between; padding: 7dp 9dp; border-radius: 7dp;
    font-size: 13dp; color: #cfd3dc; }
.sw .sn:hover { background-color: #ffffff10; }
.sw .sn.on { background-color: #e6cb8a22; color: #e6cb8a; }
.sw .sn .cnt { font-size: 11dp; color: #9aa3b5; }
.sw .spane { display: block; flex: 1; padding: 4dp 14dp 12dp 14dp; overflow-y: auto; }
.sw .sgrp { display: block; position: relative; margin: 14dp 0 2dp 0; font-size: 11dp; color: #9aa3b5; }
/* 3.0.21-beta.10: a group's way back to the shipped values, at the right end of its name; an entry's note */
.sw .srst { display: block; position: absolute; right: 0; top: -3dp; padding: 2dp 7dp; border-radius: 6dp;
    font-size: 11dp; color: #8cb4dc; }
.sw .srst:hover { color: #e6cb8a; background-color: #ffffff10; }
.sw .snote { display: block; margin: 10dp 0 0 0; font-size: 12dp; color: #d6a460; }
.sw .sro { display: flex; flex-direction: row; align-items: center; padding: 7dp 0; border-bottom: 1dp #ffffff0c; }
.sw .st { display: block; flex: 1; padding-right: 12dp; }
/* 3.0.21-beta.3: a part under its row */
.sw .sro.sub { padding-left: 16dp; }
/* 3.0.21-beta.11: a group's details at once (no line that opens them) - the small heading over them, and they
   set in from the rows over them with a rule on their left: the group's inner part */
.sw .ssub { display: block; margin-left: 8dp; padding: 10dp 0 3dp 10dp; border-left: 2dp #ffffff1f; font-size: 11dp;
    color: #9aa3b5; }
.sw .sro.det { margin-left: 8dp; padding-left: 10dp; border-left: 2dp #ffffff1f; }
.sw .sro.det.sub { padding-left: 26dp; }
.sw .sl { display: block; font-size: 13dp; color: #eef2f8; }
.sw .shn { display: block; font-size: 11.5dp; color: #9aa3b5; }
.sw .swn { display: block; font-size: 11.5dp; color: #d6a460; }
/* 3.0.26-beta.16: a row's own state in the warning's place but calm, and its one button after its switch */
.sw .swn.calm { color: #8cb4dc; }
.sw .sact { display: block; margin-left: 10dp; padding: 3dp 10dp; border-radius: 7dp; border: 1dp #e6cb8a88;
    font-size: 12dp; color: #e6cb8a; }
.sw .sact:hover { background-color: #e6cb8a1a; }
.sw .sctl { display: flex; flex-direction: row; align-items: center; flex: none; }
.sw .tg { display: block; position: relative; width: 38dp; height: 22dp; border-radius: 11dp;
    background-color: #ffffff22; }
.sw .tg .kn { position: absolute; left: 3dp; top: 3dp; width: 16dp; height: 16dp; border-radius: 8dp;
    background-color: #cfd3dc; }
.sw .tg.on { background-color: #3f7d53; }
.sw .tg.on .kn { left: 19dp; background-color: #ffffff; }
.sw .sctl input.range { width: 140dp; margin: 0 6dp 0 10dp; }
.sw .sv { display: block; width: 52dp; font-size: 12dp; color: #cfd3dc; text-align: center; }
.sw .chs { display: flex; flex-direction: row; flex-wrap: wrap; justify-content: flex-end; max-width: 330dp; }
/* 3.0.21-beta.8: the lists' own elements - plain wrappers (uikit/options_live): a row (in the line, as the row's
   unnamed wrapper was: a block would stand 2dp off the row over it), a slider's part, a choice */
.sw .srow { display: inline; }
.sw .slw { display: flex; flex-direction: row; align-items: center; flex: none; }
.sw .chw { display: block; margin: 2dp 0 2dp 4dp; }
.sw .chw .ch { margin: 0; }
.sw .ch { display: block; margin: 2dp 0 2dp 4dp; padding: 3dp 9dp; border-radius: 6dp; border: 1dp #ffffff1a;
    font-size: 12dp; color: #cfd3dc; }
.sw .ch:hover { background-color: #ffffff10; }
.sw .ch.on { border-color: #e6cb8a; color: #e6cb8a; background-color: #e6cb8a1a; }
/* 3.0.24-beta.19 (the design 2026-11-27-item-windows-redesign, the themes): the theme as two
   pictures of a window, the accent's chips with their dots, «свій колір»'s palette (3 x 10) and its field under them.
   The pictures' colours in rgb(): never repainted by the theme (core/ui_theme rewrites #rrggbb alone) - they show the
   themes as they are; the ring round the chosen one in the accent */
.sw .ch .dot { display: inline-block; width: 9dp; height: 9dp; margin-right: 5dp; border-radius: 5dp;
    vertical-align: middle; }
.sw .slp { display: flex; flex-direction: row; align-items: center; }
.sw .lkp { display: flex; flex-direction: row; }
.sw .lkw { display: block; margin-left: 10dp; }
.sw .tpic { display: block; text-align: center; }
.sw .tpg { display: block; position: relative; width: 96dp; height: 58dp; border-radius: 8dp;
    border: 2dp rgba(0, 0, 0, 0); background-color: rgb(16, 20, 28); }
.sw .tpic.lt .tpg { background-color: rgb(246, 248, 252); }
.sw .tpic:hover .tpg { border-color: #ffffff33; }
.sw .tpic.on .tpg { border-color: #e6cb8a; }
.sw .tpt { position: absolute; left: 8dp; top: 7dp; width: 46dp; height: 6dp; border-radius: 3dp;
    background-color: rgb(238, 242, 248); }
.sw .tpic.lt .tpt { background-color: rgb(24, 28, 38); }
.sw .tpl { position: absolute; left: 8dp; top: 19dp; width: 76dp; height: 11dp; border-radius: 3dp;
    background-color: rgb(27, 29, 36); }
.sw .tpic.lt .tpl { background-color: rgb(255, 255, 255); border: 1dp rgb(203, 211, 226); }
.sw .tpl.s2 { top: 34dp; width: 56dp; }
.sw .tpa { position: absolute; right: 8dp; bottom: 6dp; width: 22dp; height: 8dp; border-radius: 4dp;
    background-color: rgb(230, 203, 138); }
.sw .tpic.lt .tpa { background-color: rgb(47, 95, 208); }
.sw .tpn { display: block; margin-top: 4dp; font-size: 12dp; color: #9aa3b5; }
.sw .tpic.on .tpn { color: #eef2f8; }
.sw .acp { display: block; max-width: 260dp; }
.sw .acc { display: flex; flex-direction: row; flex-wrap: wrap; justify-content: flex-end; max-width: 260dp; }
.sw .phw { display: block; }
.sw .pal { display: block; width: 250dp; margin-top: 6dp; }
.sw .pcw { display: inline-block; }
.sw .pc { display: inline-block; width: 21dp; height: 21dp; margin: 0 4dp 4dp 0; border-radius: 4dp;
    border: 2dp rgba(0, 0, 0, 0); }
.sw .pc:hover { border-color: #ffffff66; }
.sw .pc.on { border-color: #eef2f8; }
.sw .phx { display: flex; flex-direction: row; align-items: center; margin-top: 2dp; }
.sw .phx .phh { display: block; margin-right: 8dp; font-size: 12dp; color: #9aa3b5; }
.sw .phx input { display: block; width: 96dp; height: 26dp; padding: 0 8dp; line-height: 26dp; font-size: 13dp;
    color: #eef2f8; border-radius: 6dp; border: 1dp #ffffff1a; background-color: #00000059; box-sizing: border-box; }
.sw .snone { display: block; margin-top: 20dp; font-size: 13dp; color: #9aa3b5; }
.sw .sfoot { display: flex; flex-direction: row; justify-content: space-between; align-items: center;
    padding: 9dp 12dp; border-top: 1dp #ffffff1a; }
.sw .sfoot .sfh { display: block; flex: 1; padding-right: 10dp; font-size: 12dp; color: #9aa3b5; }
/* 3.0.21-beta.7: two buttons at the right - «Розмістити інтерфейс», the way to the console */
.sw .sfoot .sfb { display: flex; flex-direction: row; flex: none; }
/* 3.0.24-beta.55 (the audit 28.11, C7): «Усе за замовчуванням» last, apart from the everyday buttons */
.sw .sfoot .sfb .btn.apart { margin-left: 18dp; }
.sw .sfoot .btn { display: block; margin-left: 8dp; padding: 4dp 10dp; border-radius: 7dp; border: 1dp #e6cb8a66;
    color: #e6cb8a; font-size: 12dp; }
/* 3.0.24-beta.2 (the simple mode, https://uaro.kiev.ua/docs/settings-simple/): «Просто / Повністю» in the head; the
   capability cards two in a line - a name, its words, «Детально · N ›», a switch */
.sw .sseg { display: inline-flex; flex-direction: row; margin-left: 12dp; border: 1dp #ffffff22; border-radius: 8dp; }
.sw .sseg span { display: block; padding: 3dp 11dp; font-size: 12dp; color: #cfd3dc; }
.sw .sseg span:hover { background-color: #ffffff10; }
.sw .sseg span.on { background-color: #e6cb8a22; color: #e6cb8a; }
/* two in a line: each a half of the pane, the gap between them its own right padding (a list's element carries no
   view of its own - nothing tells the first from the second) */
.sw .scw { display: inline-block; vertical-align: top; width: 50%; box-sizing: border-box; padding: 4dp 6dp 4dp 0; }
.sw .scard { display: flex; flex-direction: row; align-items: flex-start; min-height: 62dp; padding: 9dp 11dp;
    border-radius: 10dp;
    border: 1dp #ffffff14; background-color: #ffffff05; }
.sw .scb { display: block; flex: 1; padding-right: 10dp; }
.sw .scn { display: block; font-size: 13dp; font-weight: bold; color: #eef2f8; }
.sw .scard.off .scn { color: #aab1bf; }
.sw .scd { display: block; margin-top: 2dp; font-size: 11.5dp; line-height: 15dp; color: #9aa3b5; }
.sw .scm { display: block; margin-top: 4dp; font-size: 11dp; color: #8cb4dc; }
.sw .scm:hover { color: #e6cb8a; }
.sw .scard .tg { flex: none; margin-top: 2dp; }
/* 3.0.29-beta.75: a check of a choice - its values under its steps */
.sw .scc { display: flex; flex-direction: row; flex-wrap: wrap; }
.sw .scc .chw { margin: 6dp 6dp 0 0; }
/* 3.0.24-beta.3: «Перевіряємо зараз» - a check's two buttons under its steps */
.sw .sca { display: flex; flex-direction: row; flex-wrap: wrap; margin-top: 9dp; }
.sw .sca .btn { display: block; margin: 4dp 6dp 0 0; padding: 3dp 9dp; border-radius: 7dp; font-size: 11.5dp;
    white-space: nowrap; }
.sw .sca .btn.ok { border: 1dp #3f7d53; color: #8cd3a0; }
.sw .sca .btn.bad { border: 1dp #c0392b88; color: #f0a59a; }
.sw .sca .btn:hover { background-color: #ffffff10; }
.tw { width: 460dp; }
.tw .count { margin-left: 10dp; font-size: 11.5dp; color: #9aa3b5; }
.tw .msg { display: block; margin: 2dp 0 12dp 0; font-size: 13dp; line-height: 19dp; }
.tw .msg p { display: block; margin-bottom: 6dp; }
.tw .foot { margin-top: 10dp; }
.tw .foot .btns { margin-top: 0; }
.lw .foot { display: flex; justify-content: space-between; align-items: center; }
.lw .tick { display: block; font-size: 12dp; color: #9aa3b5; }
.lw .tick .box { display: inline-block; width: 13dp; height: 13dp; margin-right: 6dp; border-radius: 3dp;
                 border: 1dp #ffffff40; vertical-align: middle; }
.lw .tick.on .box { background-color: #c9a55b; border-color: #e6cb8a; }
.lw .foot .btns { display: flex; }
.popw { padding: 6dp; border-radius: 10dp; min-width: 150dp; }
.popw .row { font-size: 12.5dp; white-space: nowrap; }
.popw .sep { display: block; height: 1dp; margin: 4dp 6dp; background-color: #ffffff1f; }
.motion .lw .cell, .motion .lw .row, .motion .lw .x { transition: background-color border-color color 0.12s cubic-out; }
/* 3.0.18-beta.69: the screen's edges red at low HP (win/low_hp_edge) - the concept's .vign */
.lowhp { position: absolute; }
.lowhp .vign { position: absolute; left: 0; top: 0; width: 100%; height: 100%;
            decorator: radial-gradient(#ff2d2300 62%, #ff2d2366 100%); }
/* 3.0.18-beta.58: [interface] uaui_motion - the soft motion (the body's class «motion»); off: none of it */
.motion.win { transition: transform 0.16s cubic-out; }
.motion.win.away { transform: translateY(8dp); }
.motion.it { transition: opacity transform 0.2s cubic-out; }
.motion.it.away { opacity: 0; transform: translateY(-10dp); }
.motion.hb .cell, .motion.ig .cell, .motion.ig .hot, .motion.sh .cell, .motion.sh .btn, .motion.sh .tile,
.motion.sh .hot { transition: background-color border-color 0.12s cubic-out; }
.motion.hb .a { transition: transform 0.09s cubic-out; }
.motion.hb .a.hot { transform: scale(1.05); }
.motion.hb .a.down { transform: scale(0.92); }
@keyframes ua-pulse { from { opacity: 1; } to { opacity: 0.55; } }
.motion.cb .hp.low, .motion.tc .hpfill.low { animation: 0.7s sine-in-out infinite alternate ua-pulse; }
@keyframes ua-rise { from { opacity: 0; transform: translateY(10dp); } to { opacity: 1; transform: translateY(0dp); } }
.motion.xg .gain, .motion.xb .gain { animation: 0.35s cubic-out ua-rise; }
scrollbarvertical { width: 8dp; margin-left: 4dp; }
scrollbarvertical slidertrack { background-color: #ffffff0c; border-radius: 4dp; }
scrollbarvertical sliderbar { background-color: #ffffff40; border-radius: 4dp; min-height: 24dp; }
scrollbarvertical sliderbar:hover { background-color: #ffffff70; }
scrollbarvertical sliderarrowdec, scrollbarvertical sliderarrowinc { width: 0; height: 0; }
/* 3.0.18-beta.94: the things' grid live («Речі», «Склад», «Візок» - uikit/item_grid_live): its boxes are the
   window's hit places (refit), so the sizes here are the window's - cells 48dp with 8dp between. 3.0.24-beta.20
   (the design 2026-11-27-item-windows-redesign, the old game's layout): the head a row (the
   title with its count, the key, a drawn ✕), the six tabs one under another at the left (their words turned up),
   the keys' hint under the grid - 536dp wide */
.lw.igl { width: 44.6667rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.igl .head { display: flex; flex-direction: row; align-items: center; height: 3.8333rem; padding: 0 1.25rem 0 1.5rem; }
.igl .head .title { display: block; flex: none; font-size: 1.25rem; font-weight: bold; color: #eef2f8;
    white-space: nowrap; }
.igl .hk { display: block; flex: 1; margin-left: 0.6667rem; font-size: 0.9167rem; color: #7e889a; }
/* 3.0.27-beta.84: no `top`, no `right` of every window's cross (.lw .x) - they pulled this one 10dp off its title */
.igl .x { display: block; position: relative; right: 0; top: 0; flex: none; width: 2.1667rem; height: 2.1667rem;
    border-radius: 0.5833rem; }
.igl .x.hot { background-color: #ffffff24; }
.igl .x .cxa, .igl .x .cxb { margin: 0; display: block; position: absolute; left: 0.5rem; top: 1rem; width: 1.1667rem;
    height: 0.1667rem; background-color: #9aa3b5; }
.igl .x .cxa { transform: rotate(45deg); }
.igl .x .cxb { transform: rotate(-45deg); }
.igl .x.hot .cxa, .igl .x.hot .cxb { background-color: #ffffff; }
.igl .ibody { display: flex; flex-direction: row; margin: 0 1.5rem; }
.igl .tabs { display: flex; flex-direction: column; flex: none; width: 2.1667rem; margin: 1rem 0.8333rem 0 0; }
/* 3.0.24-beta.34 (R-AVW884): the live windows' .lw .tab gave these its 14dp right margin and 3dp padding - their own.
   3.0.24-beta.50 (the audit 28.11, item 6: the turned words hard to read): a picture in the tab's middle, the tab a
   little taller than wide; its name a tip beside it, over the grid, while pointed at */
.igl .tab { display: flex; justify-content: center; align-items: center; position: relative; height: 2.6667rem;
    margin: 0 0 0.3333rem 0; padding: 0; border-radius: 0.5rem;
    border: 0.0833rem #ffffff12; background-color: #ffffff08; }
.igl .tab.hot { background-color: #ffffff14; }
.igl .tab.on { border-color: #c9a55b; background-color: #c9a55b1f; }
.igl .tab img { display: block; }
.igl .tab .tip { display: block; position: absolute; left: 2.6667rem; top: 0.4167rem; z-index: 20; height: 1.6667rem;
    line-height: 1.6667rem; padding: 0 0.6667rem; border-radius: 0.4167rem; border: 0.0833rem #ffffff1f;
    background-color: #1b1f2a; font-size: 1rem; font-weight: bold; color: #eef2f8; white-space: nowrap;
    margin-right: -30rem; }  /* 3.0.29-beta.56: as wide as its name, past the tab */
.igl .tab .new { position: absolute; right: -0.4167rem; top: -0.3333rem; line-height: 1rem; font-size: 0.75rem;
    color: #f3c653; }
.igl .imain { display: block; flex: none; }
.igl .imain .search { margin: 1rem 0 0 0; }
.igl .imain .gridbox { margin: 1.1667rem 0 0 0; }
/* 3.0.24-beta.51 (the audit 28.11, S1): the window's own buttons under the grid - the storage's */
.igl .acts { display: flex; flex-wrap: wrap; margin: 0.5rem 1.5rem 0 1.5rem; }
.igl .act { display: block; height: 2rem; line-height: 2rem; padding: 0 0.8333rem; margin: 0 0.5rem 0.4167rem 0;
    border-radius: 0.5rem; border: 0.0833rem #ffffff1f; background-color: #ffffff0a; font-size: 1rem;
    color: #c9d1de; white-space: nowrap; }
.igl .act.hot { background-color: #ffffff1a; color: #eef2f8; }
.igl .act.on { border-color: #c9a55b; background-color: #c9a55b1f; color: #eef2f8; }
.igl .keys { display: block; margin: 0.3333rem 1.5rem 0 1.5rem; font-size: 0.9167rem; color: #7e889a;
    white-space: nowrap; overflow: hidden; }
.igl .search { display: flex; align-items: center; height: 2.8333rem; margin: 1rem 1.5rem 0 1.5rem;
    padding: 0 0.8333rem;
               border-radius: 0.6667rem; border: 0.0833rem #ffffff26; background-color: #0000002e; }
.igl .search.typing { border-color: #c9a55b99; }
.igl .search img { display: block; width: 1.25rem; height: 1.25rem; margin-right: 0.5833rem; }
.igl .search .q { font-size: 1.0417rem; color: #eef2f8; }
.igl .search .q.qh { font-size: 1rem; color: #7e889a; }
.igl .search .caret { display: block; width: 0.125rem; height: 1.3333rem; margin-left: 0.0833rem;
    background-color: #eef2f8; }
.igl .gridbox { display: block; position: relative; width: 36.6667rem; height: 22.6667rem;
    margin: 1.1667rem auto 0 auto; }
.igl .grid { display: flex; flex-wrap: wrap; width: 37.5rem; }
.igl .cell { display: flex; position: relative; justify-content: center; align-items: center; box-sizing: border-box;
             width: 4rem; height: 4rem; margin: 0 0.6667rem 0.6667rem 0; border-radius: 0.6667rem;
             border: 0.0833rem #ffffff14;
             background-color: #ffffff08;
             transition: background-color border-color 0.12s quadratic-out; }
.igl .cell.thing { background-color: #ffffff0d; }
.igl .cell.hot { border: 0.125rem #c9a55bcc; background-color: #c9a55b24; }
.igl .cell img { display: block; }
.igl .cell .cnt { position: absolute; right: 0.1667rem; bottom: 0.1667rem; height: 1rem; line-height: 1rem;
    padding: 0 0.25rem;
                  border-radius: 0.25rem; background-color: #000000a6; font-size: 0.875rem; font-weight: bold;
                  color: #eef2f8; }
.igl .cell .ref, .igl .cell .mk { position: absolute; left: 0.1667rem; top: 0.1667rem; height: 1rem; line-height: 1rem;
                  padding: 0 0.25rem; border-radius: 0.25rem; background-color: #000000a6; font-size: 0.875rem;
                  font-weight: bold; color: #f3c653; }
.igl .cell .mk.q { color: #9aa3b5; }
.igl .cell .mk.e { color: #5fd08a; }
.igl .cell .fresh { position: absolute; right: -0.25rem; top: -0.4167rem; height: 1.0833rem; line-height: 1.0833rem;
    padding: 0 0.3333rem;
                    border-radius: 0.5417rem; background-color: #f3c653; color: #10141c; font-size: 0.7917rem;
                    font-weight: bold; }
.igl .cell .star { display: block; position: absolute; left: 0.1667rem; bottom: 0.1667rem; width: 1.0833rem;
    height: 1.0833rem; }
/* 3.0.18-beta.155: things picked with Ctrl / Shift, the footer's button for them */
.igl .cell.picked { border-color: #f3c653; background-color: #c9a55b2e; }
.igl .foot .pk { margin-right: 0.6667rem; padding: 0.1667rem 0.6667rem; border-radius: 0.5rem;
    background-color: #c9a55b40; color: #f3c653; font-weight: bold; }
/* 3.0.18-beta.144: a thing's element - a short line in its colour along the cell's top */
.igl .cell .ele { position: absolute; left: 25%; top: 0.0833rem; width: 50%; height: 0.1667rem;
                  border-radius: 0.0833rem; }
.igl .cell .flash { position: absolute; left: 0; top: 0; right: 0; bottom: 0; border-radius: 0.6667rem;
                    background-color: #f3c6534d; }
.igl .cell .ring { display: block; position: absolute; left: -0.3333rem; top: -0.3333rem; right: -0.3333rem;
    bottom: -0.3333rem;
    border-radius: 0.9167rem;
                   border: 0.1667rem #f3c653; }
.igl .cell .rise { position: absolute; left: -2.5rem; right: -2.5rem; top: -1.3333rem; text-align: center;
    font-size: 1rem;
                   font-weight: bold; }
.igl .thumb { position: absolute; right: -0.6667rem; width: 0.25rem; border-radius: 0.125rem;
    background-color: #ffffff59; }
.igl .drop { position: absolute; left: -0.3333rem; top: -0.3333rem; right: -0.3333rem; bottom: -0.3333rem;
    border-radius: 0.8333rem;
             border: 0.1667rem #f3c653; background-color: #f3c65314; }
.igl .foot { display: flex; justify-content: flex-start; align-items: center; height: 3.6667rem; margin-top: 0.5rem;
    padding: 0 1.5rem;
             border-top: 0.0833rem #ffffff1f; font-size: 1rem; }
.igl .foot .w { color: #9aa3b5; margin-right: 1rem; }
.igl .foot .also { color: #f3c653; font-weight: bold; }
.igl .bar { display: block; width: 10.8333rem; height: 0.5rem; border-radius: 0.25rem; background-color: #ffffff1a; }
.igl .bar .fill { display: block; height: 0.5rem; border-radius: 0.25rem; background-color: #5fd08a; }
.igl .bar .fill.gold { background-color: #f3c653; }
.igl .bar .fill.red { background-color: #ff7d6e; }
.igl .foot .wt { margin-left: 1rem; color: #c9d1de; }
.igl .foot .z { margin-left: auto; font-weight: bold; color: #eef2f8; }
.igl .tip { position: absolute; padding: 0.3333rem 0.9167rem 0.4167rem 0.9167rem; border-radius: 0.6667rem;
    border: 0.0833rem #ffffff2e;
            background-color: #0b0e14; white-space: nowrap; }
.igl .tip .t1 { display: block; font-size: 1.0833rem; font-weight: bold; color: #eef2f8; line-height: 1.5833rem; }
.igl .tip .t2 { display: block; font-size: 0.9583rem; color: #9aa3b5; line-height: 1.4167rem; }
.igl .tip .t3 { display: block; font-size: 0.9583rem; font-weight: bold; color: #f2cf7a; line-height: 1.4167rem; }
.igl .tip .t4 { display: block; font-size: 0.9583rem; color: #9fe07c; line-height: 1.4167rem; }
/* 3.0.25-beta.23 (RO Classic+ 7): the blacksmith's chance */
.igl .tip .t5 { display: block; font-size: 0.9583rem; color: #9cc8ff; line-height: 1.4167rem; }
/* 3.0.27-beta.13 (RO Classic+ idea 18): the bonuses against the worn one's under the compare - better, worse */
.igl .tip .t6 { display: block; font-size: 0.9583rem; color: #7fe08a; line-height: 1.4167rem; }
.igl .tip .t7 { display: block; font-size: 0.9583rem; color: #ff8f84; line-height: 1.4167rem; }
/* 3.0.18-beta.95: «Обмін» live (uikit/trade_live) - two sides of five cells a row; its boxes are its hit places */
.lw.trl { width: 43.3333rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.trl .head { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.5rem; }
.trl .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.trl .x { position: absolute; right: 1.5rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
    line-height: 2.1667rem;
          text-align: center; border-radius: 0.5833rem; color: #9aa3b5; font-size: 1.0833rem; }
.trl .x.hot { background-color: #ffffff24; color: #ffffff; }
.trl .both { display: block; position: relative; padding: 0 1.5rem; }
.trl .sides { display: flex; justify-content: space-between; }
.trl .side { display: block; width: 19.3333rem; }
.trl .line { position: absolute; left: 50%; top: 0; width: 0.0833rem; height: 100%; margin-left: -0.0417rem;
    background-color: #ffffff1f; }
.trl .shead { display: flex; align-items: center; justify-content: space-between; height: 2.1667rem; }
.trl .who { font-size: 1.0833rem; font-weight: bold; color: #9aa3b5; }
.trl .them .who { color: #eef2f8; }
.trl .ready { padding: 0.1667rem 0.5833rem; border-radius: 0.6667rem; border: 0.0833rem #5fd08a99;
    background-color: #5fd08a26;
              font-size: 0.9167rem; font-weight: bold; color: #5fd08a; }
.trl .cells { display: flex; flex-wrap: wrap; position: relative; width: 20.0833rem; height: 7.3333rem;
    margin: 0.5rem 0 0 0.0833rem; }
.trl .dropframe { position: absolute; left: -0.3333rem; top: -0.3333rem; width: 20rem; height: 8rem;
    border-radius: 0.8333rem;
                  border: 0.1667rem #f3c653; background-color: #f3c65314; box-sizing: border-box; }
.trl .cell { display: flex; position: relative; justify-content: center; align-items: center; box-sizing: border-box;
             width: 3.3333rem; height: 3.3333rem; margin: 0 0.6667rem 0.6667rem 0; border-radius: 0.5833rem;
             border: 0.0833rem #ffffff14;
             background-color: #ffffff08; transition: background-color border-color 0.12s quadratic-out; }
.trl .cell.thing { background-color: #ffffff0d; }
.trl .cell.hot { border: 0.125rem #c9a55bcc; background-color: #c9a55b24; }
.trl .cell.late { border: 0.125rem #ff7d6ecc; background-color: #ff7d6e24; }
.trl .cell img { display: block; }
.trl .cell .cnt { position: absolute; right: 0.1667rem; bottom: 0.1667rem; height: 0.9167rem; line-height: 0.9167rem;
    padding: 0 0.25rem;
                  border-radius: 0.25rem; background-color: #000000a6; font-size: 0.8333rem; font-weight: bold; }
.trl .cell .ref { position: absolute; left: 0.1667rem; top: 0.1667rem; height: 0.9167rem; line-height: 0.9167rem;
    padding: 0 0.25rem;
                  border-radius: 0.25rem; background-color: #000000a6; font-size: 0.8333rem; font-weight: bold;
                  color: #f3c653; }
.trl .zrow { display: flex; align-items: center; height: 2.8333rem; margin-top: 0.1667rem; }
.trl .zl { width: 4.6667rem; color: #9aa3b5; }
.trl .zfield { display: flex; flex: 1; align-items: center; justify-content: flex-end; height: 2.3333rem;
               padding: 0 0.8333rem 0 0.6667rem; border-radius: 0.5833rem; border: 0.0833rem #ffffff26;
               background-color: #0000002e; }
.trl .zfield.typing { border-color: #c9a55b99; }
.trl .zv { font-size: 1.0417rem; font-weight: bold; color: #eef2f8; }
.trl .zv.them { flex: 1; text-align: right; color: #f3c653; padding-right: 0.8333rem; }
.trl .zv.them.late { color: #ff7d6e; }
.trl .caret { display: block; width: 0.125rem; height: 1.1667rem; margin-left: 0.0833rem; background-color: #eef2f8; }
.trl .warn { display: block; height: 1.8333rem; line-height: 1.8333rem; margin: 0.3333rem 1.5rem 0 1.5rem;
    border-radius: 0.5rem;
             text-align: center; font-weight: bold; color: #ff7d6e; border: 0.0833rem #ff7d6e66;
             background-color: #ff7d6e1a; }
.trl .hide { visibility: hidden; }
.trl .btns { display: flex; justify-content: space-between; margin: 0.3333rem 1.5rem 0 1.5rem; }
.trl .btn { display: block; box-sizing: border-box; width: 12.8333rem; height: 2.8333rem; line-height: 2.6667rem;
    margin: 0;
            padding: 0; text-align: center; border-radius: 0.6667rem; border: 0.0833rem #ffffff26;
            background-color: #ffffff12;
            font-size: 1.0833rem; font-weight: bold; color: #eef2f8; }
.trl .btn.hot { background-color: #ffffff24; }
.trl .btn.main { background-color: #f3c653; border-color: #f3c653; color: #10141c; }
.trl .btn.main.hot { background-color: #f6d473; }
.trl .btn.off { color: #7e889a; background-color: #ffffff08; }
.trl .hint { display: block; height: 2rem; line-height: 2rem; margin: 0.3333rem 1.5rem 0.5rem 1.5rem;
    text-align: center;
             font-size: 0.9583rem; color: #7e889a; }
.trl .tip { position: absolute; padding: 0.3333rem 0.9167rem 0.4167rem 0.9167rem; border-radius: 0.6667rem;
    border: 0.0833rem #ffffff2e;
            background-color: #0b0e14; white-space: nowrap; }
.trl .tip .t1 { display: block; font-size: 1.0833rem; font-weight: bold; color: #eef2f8; line-height: 1.5833rem; }
.trl .tip .t2 { display: block; font-size: 0.9583rem; color: #9aa3b5; line-height: 1.4167rem; }
/* 3.0.18-beta.96: «Спорядження» live (uikit/equip_live) - 640dp; .110 (the owner: «максимально похожем на
   оригинальный вариант»): the original window's places - five slots a column each side of the character, the ammo in
   the strip under the left one; its boxes are its hit places */
.lw.eql { width: 53.3333rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.eql .head { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.3333rem; }
.eql .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.eql .hk { margin-left: 0.6667rem; font-size: 0.9167rem; color: #7e889a; }
.eql .x { position: absolute; right: 1.3333rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
    border-radius: 0.5833rem; }
.eql .x.hot { background-color: #ffffff24; }
/* 3.0.24-beta.20 (R-WP985Q: no letter the font lacks): the ✕ drawn - two bars */
.eql .x .cxa, .eql .x .cxb { margin: 0; display: block; position: absolute; left: 0.5rem; top: 1rem; width: 1.1667rem;
    height: 0.1667rem; background-color: #9aa3b5; }
.eql .x .cxa { transform: rotate(45deg); }
.eql .x .cxb { transform: rotate(-45deg); }
.eql .x.hot .cxa, .eql .x.hot .cxb { background-color: #ffffff; }
/* .113 (the owner: «чтобы имена не обрезались и не добавлялись точки»): a long name goes on a second line, its slot
   grows; the columns and the middle as tall as they need */
.eql .cols { display: flex; justify-content: space-between; padding: 0.8333rem 1.3333rem 0 1.3333rem; }
.eql .col { display: block; width: 19rem; }
.eql .slot { display: flex; align-items: center; box-sizing: border-box; min-height: 3.8333rem; margin-bottom: 0.5rem;
             padding: 0.25rem 0.5rem; border-radius: 0.6667rem; border: 0.125rem #00000000;
             transition: background-color border-color 0.12s quadratic-out; }
.eql .right .slot { flex-direction: row-reverse; }
.eql .slot.hot { background-color: #ffffff0f; }
.eql .slot.focus { border-color: #f3c653e6; background-color: #c9a55b14; }
.eql .slot.fits { border: 0.1667rem #f3c653f2; background-color: #c9a55b1f; }
.eql .tile { display: flex; justify-content: center; align-items: center; box-sizing: border-box; width: 3rem;
             height: 3rem; margin: 0 0.1667rem; border-radius: 0.6667rem; border: 0.0833rem #ffffff14;
             background-color: #1b1d24e6; }
.eql .tile img { display: block; }
.eql .txt { display: block; flex: 1; margin: 0 0.8333rem; }
.eql .right .txt { text-align: right; }
.eql .lbl { display: block; margin: 0; height: 1.3333rem; line-height: 1.3333rem; font-size: 0.9583rem;
    color: #7e889a; }
.eql .nm { display: block; line-height: 1.4167rem; font-size: 1.0833rem; color: #7e889a; }
.eql .nm.worn { font-weight: bold; color: #eef2f8; }
.eql .nm.spill { font-weight: normal; color: #7e889a; }
.eql .dot { display: inline-block; width: 0.5833rem; height: 0.5833rem; margin: 0 0 0.0833rem 0.3333rem;
    vertical-align: middle; border-radius: 0.2917rem; border: 0.0833rem #ffffff40; box-sizing: border-box; }
.eql .right .dot { margin: 0 0.3333rem 0.0833rem 0; }
.eql .dot.card { background-color: #f3c653; border-color: #f3c653; }
.eql .ammorow { display: block; margin: 0.5rem 1.3333rem 0 1.3333rem; width: 19rem; }
.eql .slot.ammo { height: 3.8333rem; margin: 0; padding: 0 0.5rem; }
.eql .ammo .nm { font-size: 1.0417rem; }
/* The middle: the character over ◀ ▶ (a chevron each: two edges of a box turned); .114 (the owner: «нету кнопки для
   анманта пеко итд»), .116 (the owner chose «2 Значок між стрілками»): a round sign between them, its words in a tip
   over it; .117 (the owner: «при анмаунте надо сделать подтверждение да нет»): asked over the sign */
.eql .centre { display: block; position: relative; width: 12.6667rem; min-height: 21.6667rem; }
.eql .stage { display: flex; flex-direction: column; justify-content: flex-end; align-items: center; position: relative;
              height: 100%; min-height: 21.6667rem; padding-bottom: 2.8333rem; box-sizing: border-box; }
.eql .stage img { display: block; }
.eql .turn { position: absolute; left: 0.5rem; right: 0.5rem; bottom: 0.1667rem; display: flex;
    justify-content: space-between; align-items: center; }
.eql .tb { display: block; position: relative; width: 2.3333rem; height: 2.3333rem; border-radius: 0.6667rem;
    border: 0.0833rem #ffffff22; background-color: #ffffff0d; }
.eql .tb.hot { background-color: #ffffff24; border-color: #e6cb8a88; }
.eql .chv { display: block; position: absolute; left: 0.9167rem; top: 0.75rem; width: 0.6667rem;
    height: 0.6667rem; border-left: 0.1667rem #9aa3b5; border-bottom: 0.1667rem #9aa3b5; transform: rotate(45deg); }
.eql .chv.r { left: 0.5833rem; transform: rotate(-135deg); }
.eql .tb.hot .chv { border-color: #e6cb8a; }
.eql .mi { display: flex; justify-content: center; align-items: center; width: 2.3333rem; height: 2.3333rem;
    border-radius: 1.1667rem; border: 0.0833rem #e6cb8a88; background-color: #00000066; }
.eql .mi.hot { background-color: #ffffff24; border-color: #e6cb8a; }
.eql .mtip { position: absolute; left: 0; right: 0; bottom: 2.9167rem; display: flex; justify-content: center;
    z-index: 3; }
.eql .tp { display: block; height: 1.8333rem; line-height: 1.8333rem; padding: 0 0.6667rem; font-size: 0.9167rem;
    border-radius: 0.5rem; border: 0.0833rem #ffffff22; background-color: #000000cc; color: #e9e4ea;
    white-space: nowrap; }
.eql .ask { display: block; padding: 0.5rem 0.6667rem; border-radius: 0.5833rem; border: 0.0833rem #e6cb8a66;
    background-color: #000000e0; text-align: center; }
.eql .aq { display: block; font-size: 0.9167rem; color: #e9e4ea; white-space: nowrap; margin-bottom: 0.4167rem; }
.eql .ab { display: flex; justify-content: center; }
.eql .ay, .eql .an { display: block; width: 3.6667rem; height: 1.8333rem; line-height: 1.8333rem; margin: 0 0.25rem;
    border-radius: 0.5rem; text-align: center; font-size: 0.9167rem; border: 0.0833rem #ffffff22; }
.eql .ay { color: #e6cb8a; border-color: #e6cb8a88; }
.eql .an { color: #c9cfdb; }
.eql .ay.hot, .eql .an.hot { background-color: #ffffff24; }
/* What of the bag fits a slot, over the middle - 3.0.27-beta.87 (F215): as high as its rows, eight of them reach into
   the ammo's strip; 3.0.29-beta.55: over the sign's question too, a long name on two lines */
.eql .picks { display: block; position: absolute; left: 0; top: 0; right: 0; min-height: 21.5rem; z-index: 4;
              padding: 0 0.5rem; border-radius: 0.8333rem; border: 0.0833rem #ffffff1f; background-color: #10141cf5; }
.eql .ptitle { display: flex; justify-content: space-between; height: 2rem; line-height: 2rem;
               margin: 0.3333rem 0.3333rem 0.1667rem 0.3333rem; font-size: 1.0417rem; font-weight: bold;
               color: #eef2f8; }
.eql .ptw { display: block; flex: 1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.eql .pcnt { display: block; flex: none; margin-left: 0.3333rem; white-space: nowrap;
    font-size: 0.9583rem; font-weight: normal; color: #9aa3b5; }
.eql .pnone { display: block; margin: 0.5rem 0.3333rem; color: #7e889a; }
.eql .pick { display: flex; align-items: center; box-sizing: border-box; min-height: 2.6667rem;
             margin-bottom: 0.1667rem; border-radius: 0.5rem; border: 0.125rem #00000000; }
.eql .pick.hot { background-color: #ffffff12; }
.eql .pick.focus { border-color: #f3c653e6; }
.eql .pic { display: flex; justify-content: center; align-items: center; width: 2.5rem; height: 2.3333rem; }
.eql .pn { display: block; flex: 1; margin: 0 0.1667rem 0 0.5rem; font-size: 1rem; line-height: 1.1667rem;
    color: #eef2f8; }
/* 3.0.18-beta.154: the sets (the later clients' Equip Switch); .220 (the owner: «сделай явно чтобы было понятно»):
   rows - the number, the things' icons and names, «Надягти» / «✓ Надіто», «Зберегти надіте», «Очистити» */
.eql .sets { display: block; margin: 0.6667rem 1.3333rem 0 1.3333rem; }
.eql .setshead { display: flex; align-items: center; height: 1.6667rem; }
.eql .sht { display: block; font-size: 0.9583rem; font-weight: bold; color: #e6cb8a; }
.eql .setsnote { display: block; flex: 1; margin-left: 0.8333rem; font-size: 0.875rem; color: #9aa3b5;
    white-space: nowrap; overflow: hidden; }
.eql .setrow { display: flex; align-items: center; height: 2.5rem; margin-top: 0.3333rem; padding: 0 0.5rem;
    border-radius: 0.5rem; border: 0.0833rem #ffffff12; background-color: #ffffff08; }
.eql .setrow.on { border-color: #e6cb8a88; background-color: #c9a55b1a; }
.eql .setrow.focus { border-color: #f3c653e6; background-color: #c9a55b26; }  /* .225: the controller's, the keys' */
.eql .sn { display: block; width: 1.5rem; font-weight: bold; color: #e6cb8a; }
.eql .sicons { display: flex; align-items: center; }
.eql .si { display: block; margin-right: 0.1667rem; }
.eql .si img { display: block; }
.eql .stx { display: block; flex: 1; margin: 0 0.5rem; font-size: 0.9167rem; color: #e9e4ea; white-space: nowrap;
    overflow: hidden; }
.eql .stx.empty { color: #7e889a; }
.eql .sbtn { display: block; height: 1.8333rem; line-height: 1.8333rem; padding: 0 0.6667rem; margin-left: 0.4167rem;
    border-radius: 0.5rem; border: 0.0833rem #ffffff26; font-size: 0.9167rem; color: #e9e4ea; white-space: nowrap; }
.eql .sbtn.put { color: #f3d98f; border-color: #e6cb8a99; }
.eql .sbtn.worn { color: #9fdcae; border-color: #9fdcae55; }
.eql .sbtn.hot { background-color: #ffffff24; }
.eql .foot { display: flex; align-items: center; justify-content: space-between; height: 3.3333rem; margin-top: 1rem;
             padding: 0 1.3333rem; border-top: 0.0833rem #ffffff1f; font-size: 0.9583rem; color: #7e889a; }
.eql .pads { display: flex; align-items: center; }
.eql .pad { display: flex; align-items: center; margin-left: 1.3333rem; font-size: 1rem; color: #eef2f8; }
.eql .pad img { display: block; margin-right: 0.5rem; }
/* 3.0.18-beta.97: «Навички» live (uikit/skills_live) - the list 420dp wide, a row 46dp; the tree 1000dp, its view and
   the facts of a skill as high as eight rows (core/skill_window counts by the row and the view) */
.lw.skl { width: 35rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.lw.skl.treeon { width: 83.3333rem; }
.skl .head { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.3333rem; }
.skl .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.skl .hk { margin-left: 0.6667rem; font-size: 0.9167rem; color: #7e889a; }
.skl .gap { display: block; flex: 1; }
.skl .hbt { display: block; height: 2rem; line-height: 1.8333rem; padding: 0 0.9167rem; border-radius: 0.5833rem;
    font-size: 1rem; color: #9aa3b5; box-sizing: border-box; border: 0.0833rem #ffffff29;
    background-color: #ffffff08; }
.skl .hbt.hot { background-color: #ffffff12; }
.skl .hbt.on { background-color: #ffffff24; color: #eef2f8; font-weight: bold; }
.skl .hbt.plan { margin-right: 0.8333rem; }
.skl .hbt.v.l { border-right-width: 0; border-top-right-radius: 0; border-bottom-right-radius: 0; }
.skl .hbt.v.r { border-left-width: 0; border-top-left-radius: 0; border-bottom-left-radius: 0; }
.skl .hbt.plan.on { background-color: #6ea3ff3d; border-color: #6ea3ffcc; }
.skl .x { position: absolute; right: 1.3333rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
    border-radius: 0.5833rem; }
.skl .x.hot { background-color: #ffffff24; }
.skl .tabs { display: flex; height: 2.6667rem; margin: 0 1.3333rem; border-bottom: 0.0833rem #ffffff14; }
.skl .tab { display: block; height: 2.6667rem; line-height: 2.5rem; padding: 0 0.8333rem; margin-right: 0.3333rem;
    border-radius: 0.5rem; font-size: 1.0417rem; color: #9aa3b5; border-bottom: 0.1667rem #00000000;
    box-sizing: border-box; }
.skl .tab.hot { background-color: #ffffff0d; }
.skl .tab.on { color: #eef2f8; font-weight: bold; border-bottom-color: #f3c653; }
.skl .notice { display: block; line-height: 1.3333rem; margin: 0.5rem 1.3333rem 0 1.3333rem;
    padding: 0.4167rem 0.8333rem; border-radius: 0.5833rem; border: 0.0833rem #c9a55b73;
    background-color: #c9a55b1f; color: #eef2f8; }
.skl .choices { display: flex; margin: 0.5rem 1.3333rem 0 1.3333rem; }
.skl .choice { display: block; height: 2.1667rem; line-height: 2rem; padding: 0 1.0833rem; margin-right: 0.5rem;
    border-radius: 0.5833rem; border: 0.0833rem #ffffff29; background-color: #ffffff0a; color: #9aa3b5;
    box-sizing: border-box; }
.skl .choice.hot { background-color: #ffffff1a; }
.skl .choice.on { border-color: #f3c653cc; background-color: #c9a55b38; color: #eef2f8; font-weight: bold; }
.skl .body { display: flex; margin: 0.5rem 1.3333rem 0 1.3333rem; }
.skl.treeon .body { height: 30.6667rem; }
/* the list */
.skl .rows { display: block; position: relative; flex: 1; }
.skl .rows.scrolls { padding-right: 1rem; }
.skl .row { display: flex; align-items: center; position: relative; box-sizing: border-box; height: 3.8333rem;
    padding: 0 0.6667rem 0 0.5rem; border-radius: 0.5rem; border: 0.125rem #00000000;
    border-bottom: 0.0833rem #ffffff0d; transition: background-color 0.12s quadratic-out; }
.skl .row.last { border-bottom-color: #00000000; }
.skl .row.unused { visibility: hidden; }
.skl .row.hot { background-color: #ffffff0f; }
.skl .row.focus { border: 0.125rem #f3c653e6; background-color: #c9a55b14; }
.skl .row.shut { border-top: 0.0833rem #c9a55b8c; }
.skl .ic { display: flex; justify-content: center; align-items: center; width: 2.6667rem; height: 2.6667rem; }
.skl .ic img { display: block; flex-shrink: 0; }
.skl .row .ic img { opacity: 0.45; }
.skl .row.learned .ic img { opacity: 1; }
.skl .row.closed .ic img { opacity: 0.3; }
.skl .tx { display: block; flex: 1; margin-left: 0.8333rem; }
.skl .nm, .skl .inf { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.skl .tx .nm { height: 1.5833rem; line-height: 1.5833rem; font-size: 1.125rem; font-weight: bold; color: #9aa3b5; }
.skl .row.learned .nm { color: #eef2f8; }
.skl .row.closed .nm { color: #7e889a; }
.skl .inf { height: 1.3333rem; line-height: 1.3333rem; font-size: 0.9583rem; color: #9aa3b5; }
.skl .use { display: flex; align-items: center; margin-left: 0.8333rem; }
.skl .ar { display: block; width: 1.5rem; height: 1.8333rem; line-height: 1.8333rem; text-align: center;
    border-radius: 0.4167rem; font-size: 1.1667rem; font-weight: bold; color: #7e889a; background-color: #ffffff0f; }
.skl .ar.on { color: #eef2f8; }
.skl .ar.hot { background-color: #ffffff29; }
.skl .un { display: block; width: 2.1667rem; text-align: center; font-size: 1rem; font-weight: bold; color: #f3c653; }
.skl .minus, .skl .plus { display: block; width: 2rem; height: 2rem; line-height: 1.8333rem; text-align: center;
    border-radius: 0.5rem; font-weight: bold; box-sizing: border-box; }
.skl .minus { margin-left: 0.8333rem; border: 0.0833rem #6ea3ffb3; background-color: #ffffff1a;
    font-size: 1.1667rem; }
.skl .plus { border: 0.0833rem #c9a55bb3; background-color: #ffffff1f; font-size: 1.25rem; }
.skl .plus.plan { border-color: #6ea3ffb3; }
.skl .minus.hot, .skl .plus.hot { background-color: #ffffff38; }
.skl .lvl { display: block; width: 3.8333rem; margin-left: 0.8333rem; text-align: right; font-size: 1.0417rem;
    color: #7e889a; }
.skl .row.learned .lvl { color: #eef2f8; }
.skl .row.planned .lvl { color: #6ea3ff; font-weight: bold; }
.skl .pl { display: block; width: 2rem; height: 2rem; margin-left: 0.6667rem; }
/* what scrolls: the list's bar at its right, the tree's beside its view and under it */
.skl .bar { display: block; position: absolute; border-radius: 0.2083rem; background-color: #ffffff0d; }
.skl .bar .th { position: absolute; left: 0; top: 0; border-radius: 0.2083rem; background-color: #ffffff47; }
.skl .bar.up, .skl .bar.up .th { width: 0.4167rem; }
.skl .bar.level, .skl .bar.level .th { height: 0.4167rem; }
.skl .rows .bar.up { right: 0; top: 0.3333rem; bottom: 0.3333rem; }
.skl .tree .bar.up { left: 56.6667rem; top: 0.1667rem; height: 29.5rem; }
.skl .bar.level { left: 0.1667rem; top: 30.1667rem; width: 56rem; }
/* the tree. 3.0.18-beta.224 (R-3ZE2X9: the Rogue's tree drawn under the facts): RmlUi clips by overflow only when it
   counts content overflowing, and the nodes are absolute - «clip: always» */
.skl .tree { display: block; position: relative; flex: 1; height: 30.6667rem; }
.skl .view { display: block; position: relative; width: 56.3333rem; height: 29.8333rem; overflow: hidden;
    clip: always; }
.skl .sheet, .skl .ln, .skl .nd, .skl .fr { position: absolute; }
.skl .ln { background-color: #ffffff33; }
.skl .ln.met { background-color: #c9a55b73; }
.skl .lit .ln { background-color: #ffffff1f; }
.skl .lit .ln.met { background-color: #c9a55b1f; }
.skl .lit .ln.on { background-color: #f3c653f2; }
.skl .nd { width: 10.6667rem; height: 3.3333rem; }
.skl .fr { left: 0; top: 0; width: 10.6667rem; height: 3.3333rem; box-sizing: border-box; border-radius: 0.6667rem;
    border: 0.0833rem #ffffff4d; background-color: #ffffff12; }
.skl .nd.hot .fr { background-color: #ffffff21; }
.skl .nd.closed .fr { border-color: #ffffff2e; background-color: #ffffff0d; }
.skl .nd.closed.hot .fr { background-color: #ffffff1c; }
.skl .nd.learned .fr { border-color: #f3c65399; background-color: #c9a55b1a; }
.skl .nd.learned.hot .fr { background-color: #c9a55b29; }
.skl .nd.planned .fr { border-color: #6ea3ffd9; }
.skl .nd.chain .fr { border-color: #f3c653f2; }
.skl .nd.focus .fr { border: 0.15rem #f3c653; }
.skl .nd .ic { position: absolute; left: 0.25rem; top: 0.3333rem; }
.skl .nd .ic img { opacity: 0.6; }
.skl .nd.learned .ic img { opacity: 1; }
.skl .nd.closed .ic img { opacity: 0.45; }
.skl .nd .nm, .skl .nd .lvl { position: absolute; left: 3.1667rem; width: 7rem; margin-left: 0; text-align: left; }
.skl .nd .nm { top: 0.3333rem; height: 1.4167rem; line-height: 1.4167rem; font-size: 1rem; font-weight: bold;
    color: #c9d0dc; }
.skl .nd.learned .nm { color: #eef2f8; }
.skl .nd.closed .nm { color: #9aa3b5; }
.skl .nd .lvl { top: 1.75rem; height: 1.25rem; line-height: 1.25rem; font-size: 0.875rem; }
.skl .nd.learned .lvl { color: #c9a55b; }
.skl .nd.planned .lvl { color: #6ea3ff; font-weight: bold; }
.skl .nd .plus, .skl .nd .minus { position: absolute; top: -0.4167rem; width: 1.5rem; height: 1.5rem;
    line-height: 1.5rem; border-radius: 0.4167rem; margin-left: 0; }
.skl .nd .plus { left: 9.6917rem; border-width: 0; background-color: #f3c653d9; color: #10141c;
    font-size: 1.0833rem; }
.skl .nd .plus.plan { background-color: #6ea3ffd9; }
.skl .nd .plus.hot { background-color: #f3c653; }
.skl .nd .plus.plan.hot { background-color: #6ea3ff; }
.skl .nd .minus { left: 7.9417rem; line-height: 1.3333rem; background-color: #10141c; color: #eef2f8; }
.skl .nd .minus.hot { border-color: #6ea3ff; }
/* what is known of the skill pointed at; its description's lines that find no room go to a column past the edge */
.skl .side { display: flex; flex-direction: column; width: 22.3333rem; height: 30.6667rem; margin-left: 1.1667rem;
    padding: 1rem 1rem 0.8333rem 1.1667rem; border-radius: 0.75rem; border: 0.0833rem #ffffff17;
    background-color: #ffffff09; box-sizing: border-box; overflow: hidden; }
.skl .hint { margin: 0; line-height: 1.6667rem; font-size: 1rem; color: #7e889a; }
.skl .fname { line-height: 2rem; font-size: 1.2083rem; font-weight: bold; color: #eef2f8; }
.skl .flvl { line-height: 1.6667rem; color: #9aa3b5; }
.skl .flvl.learned { color: #c9a55b; }
.skl .flvl.planned { color: #6ea3ff; }
.skl .finfo { line-height: 1.8333rem; font-size: 0.9583rem; color: #9aa3b5; }
.skl .fpart { display: block; margin-top: 0.5rem; }
.skl .fhead { line-height: 1.5rem; font-size: 0.9167rem; font-weight: bold; color: #7e889a; }
.skl .need { display: flex; line-height: 1.5833rem; color: #c9d0dc; }
.skl .need.met { color: #eef2f8; }
.skl .nn { display: block; flex: 1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.skl .nh { display: block; width: 3.8333rem; text-align: right; font-weight: bold; color: #ef8fa0; }
.skl .need.met .nh { color: #f3c653; }
.skl .sps { display: flex; flex-wrap: wrap; }
.skl .sp { display: block; width: 19.9%; line-height: 1.4167rem; font-size: 0.9167rem; color: #9aa3b5; }
.skl .sp.now { font-weight: bold; color: #f3c653; }
.skl .sp.planned { color: #6ea3ff; }
.skl .opens { line-height: 1.6667rem; font-size: 0.9583rem; color: #9aa3b5; }
.skl .desc { display: flex; flex-direction: column; flex-wrap: wrap; flex: 1; margin-top: 0.8333rem;
    overflow: hidden; clip: always; }
.skl .dl { display: block; width: 20rem; line-height: 1.3333rem; font-size: 0.9167rem; color: #b7bfcc; }
.skl .dl.blank { height: 0.6667rem; }
.skl .path { line-height: 1.6667rem; font-weight: bold; color: #c9a55b; }
.skl .path.dear { color: #ef8fa0; }
/* the points and what to do; the narrow list has the controller's buttons under the points, the plan's beside two
   lines of them */
.skl .foot { display: flex; align-items: center; justify-content: space-between; height: 3.3333rem;
    margin-top: 0.5rem; padding: 0 1.3333rem; border-top: 0.0833rem #ffffff14; white-space: nowrap; }
.skl .pts { display: flex; font-weight: bold; color: #7e889a; }
.skl .pts.free { color: #f3c653; }
.skl .pts.planned { color: #6ea3ff; }
.skl .pln { margin-left: 0.4167rem; }
.skl .drag { font-size: 0.9583rem; color: #7e889a; }
.skl .pads, .skl .pbtns { display: flex; align-items: center; }
.skl .pad { display: flex; align-items: center; margin-left: 1.3333rem; color: #eef2f8; }
.skl .pad img { display: block; margin-right: 0.5rem; }
.skl .foot.two { flex-direction: column; align-items: stretch; justify-content: center; }
.skl .foot.two .pts { font-size: 0.9167rem; line-height: 1.25rem; }
.skl .foot.two .pads { justify-content: space-between; height: 1.6667rem; }
.skl .foot.two .pad { margin-left: 0; font-size: 0.9167rem; }
.skl .foot.tall .pts { display: block; line-height: 1.25rem; }
.skl .foot.tall .pts span { display: block; margin-left: 0; }
.skl .foot.tall .pln { font-size: 0.9167rem; }
.skl .fb { display: block; height: 2.1667rem; line-height: 2rem; padding: 0 1rem; margin-left: 0.6667rem;
    border-radius: 0.5833rem; border: 0.0833rem #ffffff2e; background-color: #ffffff0d; color: #9aa3b5;
    box-sizing: border-box; }
.skl .fb.hot { background-color: #ffffff1f; }
.skl .fb.go { border-color: #6ea3ff4d; background-color: #6ea3ff14; color: #7e889a; font-weight: bold; }
.skl .fb.go.on { border-color: #6ea3ffe6; background-color: #6ea3ff52; color: #eef2f8; }
/* 3.0.18-beta.98: the homunculus' and the mercenary's windows (uikit/companion_live) - 320dp */
.lw.cmp { width: 26.6667rem; padding: 1.3333rem 1.3333rem 0.6667rem 1.3333rem; font-size: 1rem;
    box-sizing: border-box; }
.cmp .head { display: block; height: 2.5rem; line-height: 2.5rem; padding-right: 2.3333rem; }
.cmp .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.cmp .x { position: absolute; right: 1.3333rem; top: 1.5833rem; width: 2rem; height: 2rem; line-height: 2rem;
          text-align: center; border-radius: 0.5rem; color: #eef2f8; font-size: 1rem; background-color: #ffffff0f; }
.cmp .x.hot { background-color: #ffffff24; }
.cmp .nrow { display: flex; justify-content: space-between; align-items: center; height: 2rem;
    margin: 0.1667rem 0 0.5rem 0; }
.cmp .cn { display: block; flex: 1; font-size: 1.25rem; font-weight: bold; color: #e6cb8a; white-space: nowrap;
    overflow: hidden; text-overflow: ellipsis; }
.cmp .clv { display: block; flex-shrink: 0; margin-left: 0.6667rem; font-size: 1.0417rem; color: #9aa3b5; }
.cmp .b { display: block; margin-bottom: 0.5833rem; }
.cmp .bl { display: flex; justify-content: space-between; height: 1.3333rem; line-height: 1.3333rem;
    margin-bottom: 0.0833rem;
           font-size: 0.9583rem; }
.cmp .k { color: #9aa3b5; }
.cmp .v { color: #eef2f8; }
.cmp .track { display: block; height: 0.5833rem; border-radius: 0.2917rem; background-color: #ffffff14; }
.cmp .track .fill { display: block; height: 0.5833rem; border-radius: 0.2917rem; }
.cmp .fill.bhp { background-color: #4cc777e6; }
.cmp .fill.bsp { background-color: #3d7eebe6; }
.cmp .fill.bexp { background-color: #c9a55be6; }
.cmp .fill.bfull { background-color: #8bc34ae6; }
.cmp .facts { display: block; margin-bottom: 0.6667rem; }
.cmp .f { display: flex; justify-content: space-between; height: 1.5rem; line-height: 1.5rem; font-size: 0.9583rem; }
.cmp .fv { font-size: 1rem; color: #eef2f8; }
.cmp .fv.love { font-weight: bold; color: #f06b8b; }
.cmp .fv.gold { font-weight: bold; color: #e6cb8a; }
.cmp .cstats { display: flex; flex-wrap: wrap; justify-content: space-between; margin-bottom: 0.8333rem; }
.cmp .cst { display: flex; justify-content: space-between; width: 11.6667rem; height: 1.5rem; line-height: 1.5rem;
            font-size: 0.9583rem; }
.cmp .cst .v { font-size: 1rem; font-weight: bold; }
.cmp .feed { display: block; height: 2.8333rem; line-height: 2.6667rem; margin-bottom: 0.8333rem; text-align: center;
             border-radius: 0.6667rem; border: 0.0833rem #c9a55b80; background-color: #c9a55b38; font-size: 1.0417rem;
             font-weight: bold; color: #eef2f8; box-sizing: border-box; }
.cmp .feed.hot { background-color: #c9a55b57; }
.cmp .feed.focus { border: 0.125rem #c9a55bf2; }
.cmp .shd { display: block; height: 1.6667rem; line-height: 1.5rem; margin-bottom: 0.3333rem; font-size: 1rem;
    font-weight: bold;
            color: #e6cb8a; border-bottom: 0.0833rem #c9a55b73; box-sizing: border-box; }
.cmp .sks { display: block; }
.cmp .sk { display: flex; align-items: center; height: 1.6667rem; margin-bottom: 0.1667rem;
    padding: 0 0.3333rem 0 0.5rem;
           border-radius: 0.5rem; border: 0.125rem #00000000; box-sizing: border-box; }
.cmp .sk.hot { background-color: #ffffff12; }
.cmp .sk.pad { border-color: #c9a55be6; }
.cmp .skn { display: block; flex: 1; font-size: 1rem; color: #eef2f8; white-space: nowrap; overflow: hidden;
    text-overflow: ellipsis; }
.cmp .dash { display: block; height: 1.6667rem; line-height: 1.6667rem; margin-bottom: 0.1667rem;
    padding-left: 0.625rem; font-size: 1rem; color: #9aa3b5; }
.cmp .ar { display: block; width: 1.3333rem; height: 1.3333rem; line-height: 1.3333rem; text-align: center;
    border-radius: 0.4167rem;
           font-size: 1rem; font-weight: bold; color: #eef2f8; background-color: #ffffff0f; }
.cmp .ar.hot { background-color: #ffffff29; }
.cmp .ar.off { visibility: hidden; }
.cmp .slv { display: block; width: 4.8333rem; text-align: center; font-size: 0.9583rem; color: #9aa3b5; }
.cmp .slv.gold { color: #e6cb8a; }
.cmp .plus { display: block; width: 1.8333rem; height: 1.5rem; line-height: 1.3333rem; margin-left: 0.3333rem;
    text-align: center;
             border-radius: 0.5rem; border: 0.0833rem #c9a55bd9; background-color: #c9a55b47; font-size: 1.0833rem;
             font-weight: bold; box-sizing: border-box; }
.cmp .plus.hot { background-color: #c9a55b73; }
.cmp .plus.off { visibility: hidden; }
.cmp .rm { display: block; width: 8.3333rem; height: 1.5rem; line-height: 1.5rem; margin: 1.3333rem auto 0 auto;
    text-align: center;
           border-radius: 0.5rem; font-size: 0.9167rem; color: #e0675c; }
.cmp .rm.hot { background-color: #e0675c1f; }
/* 3.0.29-beta.58: the controller's buttons, as high as the link they stand in for */
.cmp .pads { display: flex; justify-content: center; align-items: center; height: 1.5rem; margin-top: 1.3333rem; }
.cmp .pb { display: flex; align-items: center; flex-shrink: 0; margin: 0 0.5833rem; font-size: 0.9583rem;
    color: #eef2f8; white-space: nowrap; }
.cmp .pb img { display: block; flex-shrink: 0; margin-right: 0.4167rem; }
/* 3.0.18-beta.99: the NPC's shop live (uikit/shop_live) - 1000dp: the list 520dp, the cart 424dp beside it */
.lw.shl { width: 83.3333rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.shl .head { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.3333rem; }
.shl .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.shl .pl { margin-left: 0.6667rem; font-size: 0.9583rem; color: #7e889a; }
.shl .x { position: absolute; right: 1.3333rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
    border-radius: 0.5833rem; }
.shl .x.hot { background-color: #ffffff24; }
/* 3.0.24-beta.21 (R-WP985Q: no letter the font lacks): the ✕ drawn - two bars */
.shl .x .cxa, .shl .x .cxb { display: block; position: absolute; left: 0.5rem; top: 1rem; width: 1.1667rem;
    height: 0.1667rem; background-color: #9aa3b5; }
.shl .x .cxa { transform: rotate(45deg); }
.shl .x .cxb { transform: rotate(-45deg); }
.shl .x.hot .cxa, .shl .x.hot .cxb { background-color: #ffffff; }
.shl .tabs { display: flex; align-items: center; height: 2.6667rem; margin: 0 1.3333rem;
    border-bottom: 0.0833rem #ffffff1f; }
.shl .tg { display: block; margin-right: 0.6667rem; }
.shl .tab { display: block; height: 2.6667rem; line-height: 2.4167rem; margin: 0 1.5rem 0 0; padding: 0 0.1667rem;
    font-size: 1.0833rem;
            font-weight: bold; color: #7e889a; border-bottom: 0.1667rem #00000000; box-sizing: border-box; }
.shl .tab.hot { color: #c9d1de; }
.shl .tab.on { color: #eef2f8; border-bottom-color: #f3c653f2; }
.shl .cols { display: flex; margin: 1rem 1.3333rem 0 1.3333rem; }
.shl .lcol { display: block; width: 43.3333rem; }
.shl .rcol { display: block; width: 35.3333rem; margin-left: 2rem; }
.shl .search { display: flex; align-items: center; height: 2.8333rem; padding: 0 0.8333rem; border-radius: 0.6667rem;
               border: 0.0833rem #ffffff26; background-color: #00000059; box-sizing: border-box; }
.shl .search.typing { border-color: #c9a55b99; }
.shl .search img { display: block; width: 1.25rem; height: 1.25rem; margin-right: 0.5833rem; }
/* 3.0.29-beta.57: a field as every other (uikit/typed_field) - the caret in sight at the end of long words */
.shl .q { display: block; flex: 1; height: 1.6667rem; line-height: 1.6667rem; overflow: hidden;
    text-overflow: ellipsis; font-size: 1.0417rem; color: #eef2f8; }
.shl .q.typed { text-overflow: clip; }
.shl .qh { font-size: 1rem; color: #7e889a; }
.shl .caret { width: 0.125rem; height: 1.3333rem; margin-left: 0.0833rem; }
.shl .am .caret { display: block; }
.shl .lh, .shl .ch { display: flex; align-items: center; height: 1.8333rem; margin-top: 0.6667rem;
    padding: 0 0.9583rem 0 0.4583rem;
                     font-size: 0.9167rem; color: #7e889a; border-bottom: 0.0833rem #ffffff14; box-sizing: border-box; }
.shl .ch { padding-right: 0.625rem; }
.shl .hw { display: block; flex: 1; }
.shl .hp2 { display: block; width: 9.1667rem; text-align: right; margin-right: 1rem; }
.shl .hwt { display: block; width: 5.3333rem; text-align: right; }
.shl .ha { display: block; width: 8.6667rem; text-align: center; }
.shl .hs { display: block; width: 7.5rem; text-align: right; margin: 0 2.5rem 0 0.8333rem; }
.shl .wlist, .shl .cart { display: block; position: relative; }  /* as high as their rows are many */
.shl .none { display: block; margin: 0.5rem; font-size: 1rem; color: #7e889a; }
.shl .wlist .none { font-size: 1.0417rem; color: #9aa3b5; }
.shl .wr, .shl .line { display: flex; align-items: center; position: relative; height: 2.9167rem;
    padding: 0.125rem 0.9583rem 0 0.4583rem; border-radius: 0.5rem; border-bottom: 0.0833rem #ffffff0d;
    box-sizing: border-box; }
.shl .line { padding-right: 0.625rem; }
.shl .wr.hot, .shl .line.hot { background-color: #ffffff0f; }
/* 3.0.29-beta.57: the frame and the mark of what is in the cart lie over the row - as its own borders they moved its
   icon and its name aside */
.shl .fr, .shl .inc { display: block; position: absolute; left: 0; top: 0; width: 100%; height: 100%;
    border-radius: 0.5rem; box-sizing: border-box; }
.shl .fr { border: 0.125rem #f3c653e6; background-color: #c9a55b14; }
.shl .inc { border-left: 0.2083rem #f3c653e6; }
/* ... and more wares than rows: a bar beside them, in the space between the columns */
.shl .bar { display: block; position: absolute; top: 0; right: -1.1667rem; width: 1.1667rem; height: 100%; }
.shl .tr, .shl .th { display: block; position: absolute; left: 0.4167rem; width: 0.4167rem; border-radius: 0.2083rem; }
.shl .tr { top: 0; height: 100%; background-color: #ffffff0d; }
.shl .th { background-color: #ffffff47; }
.shl .bar.hot .th { background-color: #ffffff70; }
.shl .ic { display: flex; justify-content: center; align-items: center; width: 2.5rem; height: 2.5rem;
    margin-right: 0.8333rem; }
.shl .ic img { display: block; }
.shl .nm { display: flex; align-items: center; flex: 1; font-size: 1.0417rem; color: #eef2f8; overflow: hidden; }
.shl .nm.unknown { color: #9aa3b5; }
.shl .wn, .shl .ln { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.shl .ln { flex: 1; font-size: 1.0417rem; color: #eef2f8; }
.shl .cnt { display: block; flex-shrink: 0; margin-left: 0.4167rem; white-space: nowrap; }
.shl .mk { flex-shrink: 0; margin: 0 0.6667rem 0 0.5rem; font-size: 0.9583rem; font-weight: bold; color: #f3c653; }
.shl .pr { display: block; width: 9.1667rem; text-align: right; margin-right: 1rem; font-size: 1.0417rem;
    color: #eef2f8; }
.shl .wt { display: block; width: 5.3333rem; text-align: right; font-size: 1rem; color: #7e889a; }
.shl .st { display: block; width: 1.8333rem; height: 1.8333rem; line-height: 1.8333rem; text-align: center;
    border-radius: 0.4167rem;
           font-size: 1.0833rem; font-weight: bold; background-color: #ffffff12; }
.shl .st.hot { background-color: #ffffff29; }
.shl .am { display: flex; justify-content: center; align-items: center; width: 4.3333rem; height: 1.8333rem;
    margin: 0 0.3333rem;
           border-radius: 0.4167rem; border: 0.125rem #00000000; font-size: 1.0417rem; font-weight: bold;
           box-sizing: border-box; }
.shl .am.hot { background-color: #ffffff1a; }
.shl .am.typed { background-color: #00000073; border-color: #f3c653f2; }
.shl .sm { display: block; width: 7.5rem; text-align: right; margin: 0 0.6667rem 0 0.8333rem; font-size: 1.0417rem; }
.shl .dr { display: block; width: 1.8333rem; height: 1.8333rem; line-height: 1.8333rem; text-align: center;
    border-radius: 0.4167rem;
           font-size: 1.1667rem; color: #9aa3b5; }
.shl .dr.hot { background-color: #ff8a802e; color: #ff8a80; }
.shl .tots { display: block; margin-top: 0.8333rem; }
.shl .tot { display: flex; justify-content: space-between; height: 2rem; line-height: 2rem; padding-right: 0.5rem;
            font-size: 1.0833rem; }
.shl .tl { color: #9aa3b5; }
.shl .tv { font-weight: bold; color: #eef2f8; }
.shl .tv.red { color: #ff8a80; }
.shl .tv.amber { color: #f5bd4f; }
.shl .acts { display: flex; flex-wrap: wrap; margin-top: 0.8333rem; }
.shl .go { display: flex; align-items: center; height: 3rem; padding: 0 1.1667rem 0 1.6667rem; border-radius: 0.6667rem;
           border: 0.0833rem #ffffff1a; background-color: #ffffff12; color: #7e889a; box-sizing: border-box; }
.shl .go.ok { border-color: #f3c653; background-color: #f3c653; color: #1a1408; }
.shl .go.ok.hot { background-color: #f8d57a; }
.shl .gw { font-size: 1.125rem; font-weight: bold; margin-right: 0.8333rem; }
.shl .go img { display: block; }
.shl .cap { display: block; height: 1.5rem; line-height: 1.5rem; padding: 0 0.5rem; border-radius: 0.3333rem;
    font-size: 0.9167rem;
            font-weight: bold; background-color: #ffffff1f; border: 0.0833rem #ffffff2e; box-sizing: border-box; }
.shl .go.ok .cap { background-color: #1a140829; border-color: #00000000; }
.shl .clr { display: block; height: 3rem; line-height: 3rem; margin-left: 0.8333rem; padding: 0 1.1667rem;
    border-radius: 0.6667rem;
            background-color: #ffffff12; font-size: 1.0833rem; font-weight: bold; color: #7e889a; }
.shl .clr.on { color: #eef2f8; }
.shl .clr.hot { background-color: #ffffff24; }
.shl .note { display: block; height: 1.5rem; line-height: 1.5rem; margin-top: 0.5rem; font-size: 0.9167rem;
    color: #7e889a; }
.shl .note.told { color: #f3c653; }
.shl .foot { display: flex; justify-content: flex-start; align-items: center; height: 3.3333rem; margin-top: 0.8333rem;
             padding: 0 1.3333rem; border-top: 0.0833rem #ffffff14; }
.shl .foot.pad { justify-content: flex-end; }
.shl .key { display: flex; align-items: center; margin-right: 1.3333rem; }
.shl .foot.pad .key { margin: 0 0 0 1.3333rem; }
.shl .key img { display: block; margin-right: 0.5rem; }
.shl .key .cap { margin-right: 0.5rem; color: #eef2f8; }
.shl .kw { font-size: 1rem; color: #9aa3b5; }
.shl .foot.pad .kw { color: #eef2f8; }
/* 3.0.18-beta.101: a layered body (uikit/layered) - words, highlights and pressable places at their window's places */
.lay { display: block; position: relative; }
.lay .lb { position: absolute; box-sizing: border-box; }
.lay .lh { position: absolute; }
.lay .li img { position: absolute; }
.lay .w { position: absolute; white-space: nowrap; overflow: hidden; }
.lay .w.bold { font-weight: bold; }
.lay .w.right { text-align: right; }
.lay .w.centre { text-align: center; }
/* «Характеристики» live (uikit/stats_live): the head by flexbox, the body layered */
.lw.stl { padding: 0; font-size: 1rem; box-sizing: border-box; }
.stl .head { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.5rem; }
.stl .head .title { font-size: 1.25rem; font-weight: bold; color: #eef2f8; }
.stl .hk { margin: 0 1.8333rem 0 0.6667rem; font-size: 0.9167rem; color: #7e889a; }
.stl .tab { display: block; height: 2.1667rem; line-height: 2rem; margin: 0 0.5rem 0 0; padding: 0 1rem;
    border-radius: 1.0833rem;
            border: 0.0833rem #ffffff1a; font-size: 1rem; color: #9aa3b5; box-sizing: border-box; }
.stl .tab.hot { background-color: #ffffff14; }
.stl .tab.on { background-color: #ffffff24; border-color: #c9a55bb3; color: #f3c653; font-weight: bold; }
.stl .gap { display: block; flex: 1; }
.stl .chip { display: block; height: 1.8333rem; line-height: 1.6667rem; margin: 0; padding: 0 0.75rem;
             border-radius: 0.5rem;
             border: 0.0833rem #00000000; font-size: 0.9583rem; font-weight: bold; color: #7e889a;
             box-sizing: border-box; }
.stl .chip.on { border-color: #f3c65380; background-color: #f3c6532e; color: #f3c653; }
.stl .x { position: absolute; right: 1.5rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
    line-height: 2.1667rem;
          text-align: center; border-radius: 0.5833rem; color: #9aa3b5; font-size: 1.0833rem; }
.stl .x.hot { background-color: #ffffff24; color: #ffffff; }
/* 3.0.22-beta.26 (the plan 2026-11-19-guild-window): «Гільдія» as «Навички» (uikit/guild_live) -
   a head, six tabs underlined, the tab's list with the side panel, a foot; 760 at scale 1 */
.lw.gdw { width: 63.3333rem; padding: 0; font-size: 1rem; box-sizing: border-box; }
.gdw .gwh { display: flex; align-items: center; height: 3.8333rem; padding: 0 4.3333rem 0 1.3333rem; }
.gdw .gwe { display: block; margin-right: 0.8333rem; }
.gdw .gwn { font-size: 1.25rem; font-weight: bold; color: #e6cb8a; white-space: nowrap; }
.gdw .gws { margin-left: 0.8333rem; color: #9aa3b5; white-space: nowrap; }
.gdw .gwg { display: block; flex: 1; }
.gdw .gwk { font-size: 0.9167rem; color: #7e889a; }
.gdw .gwx { position: absolute; right: 1.1667rem; top: 0.8333rem; width: 2.1667rem; height: 2.1667rem;
            line-height: 2.1667rem; text-align: center; border-radius: 0.5833rem; color: #9aa3b5;
    font-size: 1.0833rem; }
.gdw .gwx.hot { background-color: #ffffff24; color: #ffffff; }
.gdw .gwts { display: flex; height: 2.6667rem; margin: 0 1.3333rem; border-bottom: 0.0833rem #ffffff14; }
.gdw .gwt { display: block; height: 2.6667rem; line-height: 2.5rem; padding: 0 0.8333rem; margin-right: 0.3333rem;
            border-radius: 0.5rem; font-size: 1.0417rem; color: #9aa3b5; border-bottom: 0.1667rem #00000000;
            box-sizing: border-box; white-space: nowrap; }
.gdw .gwt.hot { background-color: #ffffff0d; }
.gdw .gwt.on { color: #eef2f8; font-weight: bold; border-bottom-color: #f3c653; }
.gdw .gwt.off { color: #5e6575; }
.gdw .gwtn { margin-left: 0.4167rem; font-size: 0.9167rem; color: #7e889a; font-weight: normal; }
.gdw .gwtp { margin-left: 0.5rem; padding: 0 0.4167rem; border-radius: 0.6667rem; background-color: #f3c653;
             color: #141820; font-size: 0.875rem; font-weight: bold; }
/* 3.0.27-beta.7 (at 125 % it covered the bar's F5-F9; the owner's «делай» 16.12): 17 members' rows, not 20 */
.gdw .gwb { display: flex; height: 46.5rem; margin: 0.6667rem 1.3333rem 0 1.3333rem; }
.gdw .gwa { display: block; position: relative; flex: 1; height: 46.5rem; overflow: hidden; }
.gdw .gwp { display: block; position: relative; width: 22.3333rem; height: 46.5rem; margin-left: 1.1667rem;
            padding: 1.1667rem 1.1667rem 1rem 1.1667rem; border-radius: 0.75rem; border: 0.0833rem #ffffff17;
            background-color: #ffffff09; box-sizing: border-box; overflow: hidden; }
.gdw .gwf { display: flex; align-items: center; height: 3.3333rem; margin-top: 0.6667rem; padding: 0 1.3333rem;
            border-top: 0.0833rem #ffffff14; color: #7e889a; }
.gdw .gwfl { font-weight: bold; color: #7e889a; white-space: nowrap; }
.gdw .gwfl.gold { color: #f3c653; }
.gdw .gwfh { display: flex; align-items: center; margin-left: auto; }
.gdw .gwfi { display: block; margin-left: 1.3333rem; white-space: nowrap; }
.gdw .gwpi { display: flex; align-items: center; margin-left: 1.3333rem; color: #eef2f8; white-space: nowrap; }
.gdw .gwpi img { display: block; margin-right: 0.5rem; }
.gdw .gwgr { display: flex; align-items: flex-end; height: 1.75rem; padding: 0 0.5rem 0.25rem 0.5rem;
             font-size: 0.9167rem; font-weight: bold; color: #7e889a; border-bottom: 0.0833rem #ffffff12;
             box-sizing: border-box; white-space: nowrap; }
.gdw .gwgn { display: block; }
.gdw .gwgm { margin-left: 0.5rem; font-weight: normal; }
/* 3.0.27-beta.7: the body lower - the 14 skills and their 4 groups in it still (33 + 21 high, 546 of 558) */
.gdw .gwsr { display: flex; align-items: center; height: 2.75rem; padding: 0 0.6667rem 0 0.3333rem;
             border-radius: 0.5rem; border: 0.125rem #00000000; box-sizing: border-box; }
.gdw .gwsr.hot { background-color: #ffffff0f; }
.gdw .gwsr.focus { border-color: #f3c653e6; background-color: #c9a55b14; }
.gdw .gwic { display: flex; justify-content: center; align-items: center; width: 2.5rem; height: 2.5rem; }
.gdw .gwic img { display: block; }
.gdw .gwtx { display: block; flex: 1; margin-left: 0.6667rem; overflow: hidden; white-space: nowrap; }
.gdw .gwnm { display: block; height: 1.3333rem; line-height: 1.3333rem; font-size: 1.0833rem; font-weight: bold;
             color: #eef2f8; }
.gdw .gwnm.lock { color: #7e889a; }
.gdw .gwin { display: block; height: 1.1667rem; line-height: 1.1667rem; font-size: 0.9167rem; color: #9aa3b5; }
.gdw .gwin.need { color: #c9a55b; }
.gdw .gwkd { color: #9aa3b5; }
.gdw .gwkd.act { color: #7fd6c8; }
.gdw .gwds { display: flex; justify-content: flex-end; width: 3.8333rem; }
.gdw .gwdt { display: block; width: 0.5833rem; height: 0.5833rem; margin-left: 0.25rem; border-radius: 0.2917rem;
             background-color: #ffffff24; }
.gdw .gwdt.lv { background-color: #f3c653; }
.gdw .gwlv { display: block; width: 3.3333rem; text-align: right; font-size: 1.0417rem; color: #7e889a; }
.gdw .gwlv.learned { color: #eef2f8; }
.gdw .gwpl { display: block; width: 2rem; height: 2rem; margin-left: 0.6667rem; }
.gdw .gwplus { display: block; width: 2rem; height: 2rem; line-height: 1.9167rem; text-align: center;
               border-radius: 1rem; font-size: 1.25rem; font-weight: bold; box-sizing: border-box; }
/* 3.0.27-beta.3 (the owner 15.12: «как у чата я имел ввиду чтобы стиль кнопок. прозрачность не надо брать»): the
   buttons as the chat's classic ones (win/chat_window: 0x3D8BFD at 0.86, at 1 under the pointer, white pictures) -
   the main ones blue with round ends, the others a grey pill; the window's ground as it was. Each blue rule keeps its
   white words beside its ground (core/ui_theme wordOnGround: white on the blue in both looks) */
.gdw .gwplus { background-color: #3d8bfddb; color: #ffffff; }
.gdw .gwplus.hot { background-color: #3d8bfdff; }
.gdw .gwsh { display: flex; align-items: center; }
.gdw .gwsh img { display: block; }
.gdw .gwst { display: block; margin-left: 0.8333rem; }
.gdw .gwsn { display: block; font-size: 1.25rem; font-weight: bold; color: #eef2f8; white-space: nowrap; }
.gdw .gwsk { display: block; font-size: 0.9583rem; color: #9aa3b5; }
.gdw .gwsk.act { color: #7fd6c8; }
.gdw .gwab { display: block; margin-top: 0.8333rem; line-height: 1.4167rem; color: #d8dde6; }
.gdw .gwl { display: block; margin: 1rem 0 0.3333rem 0; font-size: 0.9167rem; font-weight: bold; color: #7e889a; }
.gdw .gwl.gwtop { margin-top: 0; }
.gdw .gwl.gwil { margin: 1.3333rem 0.3333rem 0.3333rem 0.3333rem; }
.gdw .gwln { display: block; line-height: 1.5rem; color: #c9ced8; }
.gdw .gwln.gwmute { color: #7e889a; margin-top: 0.5rem; }
.gdw .gwln.gwt8 { margin-top: 0.6667rem; }
.gdw .gwgood { color: #5fd08a; font-weight: bold; }
.gdw .gwgood.gwwait { color: #e6cb8a; }
.gdw .gwlr { display: flex; justify-content: space-between; height: 1.6667rem; line-height: 1.6667rem;
             padding: 0 0.6667rem; border-radius: 0.4167rem; color: #9aa3b5; }
.gdw .gwlr.now { background-color: #c9a55b26; color: #f3c653; font-weight: bold; }
.gdw .gwnd { display: block; line-height: 1.5rem; color: #c9ced8; white-space: nowrap; }
.gdw .gwck { color: #5fd08a; margin-right: 0.5rem; }
.gdw .gwck.gwno { color: #e0915b; }
.gdw .gwbs { position: absolute; left: 1.1667rem; bottom: 1rem; width: 20rem; display: flex; }
.gdw .gwbn { display: block; height: 2.5rem; line-height: 2.4167rem; padding: 0 1.25rem; text-align: center;
             border-radius: 1.25rem; background-color: #ffffff1f; font-size: 1.0417rem; color: #eceff5;
             box-sizing: border-box; white-space: nowrap; overflow: hidden; }
.gdw .gwbn.gwnext { margin-left: 0.6667rem; }
.gdw .gwbn.hot { background-color: #ffffff33; }
.gdw .gwbn.gwmain { background-color: #3d8bfddb; color: #ffffff; font-weight: bold; }
.gdw .gwbn.gwmain.hot { background-color: #3d8bfdff; }
.gdw .gwbn.gwdim { opacity: 0.45; }
.gdw .gwih { display: flex; align-items: center; padding: 0.5rem 0.3333rem 0 0.3333rem; }
.gdw .gwih img { display: block; }
.gdw .gwit { display: block; margin-left: 1.1667rem; }
.gdw .gwinm { display: block; font-size: 1.5rem; font-weight: bold; color: #e6cb8a; white-space: nowrap; }
.gdw .gwisb { display: block; color: #9aa3b5; white-space: nowrap; }
.gdw .gwtr { display: block; height: 0.5833rem; margin: 1.1667rem 0.3333rem 0.3333rem 0.3333rem;
    border-radius: 0.2917rem;
             background-color: #ffffff1a; }
.gdw .gwtf { display: block; height: 0.5833rem; border-radius: 0.2917rem; background-color: #c9a55be6; }
.gdw .gwcap { display: block; margin: 0 0.3333rem; font-size: 0.9583rem; color: #9aa3b5; }
.gdw .gwfs { display: block; margin: 1rem 0.3333rem 0 0.3333rem; }
.gdw .gwfr { display: flex; align-items: center; height: 2.3333rem; border-bottom: 0.0833rem #ffffff0d; }
.gdw .gwfk { display: block; width: 10.8333rem; color: #9aa3b5; }
.gdw .gwfv { display: block; flex: 1; font-size: 1.0417rem; color: #eef2f8; white-space: nowrap; overflow: hidden; }
.gdw .gwon { display: inline-block; width: 0.6667rem; height: 0.6667rem; margin-left: 0.6667rem;
    border-radius: 0.3333rem;
             background-color: #4cc777; }
.gdw .gwon.gwon0 { display: block; margin-left: 0; }
.gdw .gwchs { display: flex; flex: 1; overflow: hidden; }
.gdw .gwch { display: block; height: 1.6667rem; line-height: 1.5rem; margin-right: 0.5rem; padding: 0 0.75rem;
             border-radius: 0.8333rem; font-size: 0.9583rem; border: 0.0833rem #4cc77766; color: #a9e2b3;
             background-color: #4cc77714; box-sizing: border-box; white-space: nowrap; }
.gdw .gwch.gwfoe { border-color: #e06b6b66; color: #f0a5a5; background-color: #e06b6b14; }
.gdw .gwch.gwchp.hot { background-color: #4cc77733; }  /* 3.0.27-beta.4: the master's - pressable */
.gdw .gwch.gwfoe.gwchp.hot { background-color: #e06b6b33; }
.gdw .gwrh { display: block; margin: 0.3333rem 0.3333rem 0 0.3333rem; font-size: 0.9167rem; color: #7e889a; }
.gdw .gwasp { display: block; flex: 1; }
.gdw .gwbn.gwemb { margin-left: auto; }  /* 3.0.27-beta.4: the master's «Емблема…» and its list */
.gdw .gwbn.gwemb.open { border-color: #c9a55b; }
.gdw .gwel { margin: 0.6667rem 0.3333rem 0 0.3333rem; }
.gdw .gwel .gwdo { height: 2.6667rem; }
.gdw .gwel .gwdo img { display: block; margin-right: 0.6667rem; }
.gdw .gwel .gwdo.gwoff { color: #6f7889; }
.gdw .gwel .gwdo.gwoff .gwdor { color: #b98a7a; }
.gdw .gwel .gwdo.gwdir { color: #9aa3b5; }
.gdw .gwel .gwnone { display: block; padding: 0.5rem 0.75rem; color: #9aa3b5; }
.gdw .gwel .gwnone.gwmore { padding: 0.25rem 0.8333rem; font-size: 0.9167rem; color: #7e889a; }
.gdw .gwnt { display: block; margin: 1.1667rem 0.3333rem 0 0.3333rem; padding: 0.8333rem 1rem; border-radius: 0.5833rem;
             border: 0.0833rem #c9a55b73; background-color: #c9a55b1f; }
.gdw .gwnt.gwnt0 { margin: 0.3333rem 0 0 0; }
.gdw .gwntl { display: block; font-size: 0.9167rem; font-weight: bold; color: #c9a55b; }
.gdw .gwnts { display: block; margin-top: 0.25rem; font-size: 1.0833rem; font-weight: bold; color: #eef2f8; }
.gdw .gwntb { display: block; margin-top: 0.3333rem; line-height: 1.4167rem; color: #d8dde6; }
.gdw .gwgf { display: flex; align-items: center; height: 2.6667rem; margin: 0 0.3333rem;
    border-bottom: 0.0833rem #ffffff0d; }
.gdw .gwgf img { display: block; }
.gdw .gwgw { display: block; width: 10rem; margin-left: 0.8333rem; font-weight: bold; color: #5fd08a;
    white-space: nowrap; }
.gdw .gwgo { display: block; flex: 1; color: #9aa3b5; white-space: nowrap; overflow: hidden; }
.gdw .gwol { display: flex; align-items: center; height: 2.1667rem; }
.gdw .gwoln { display: block; flex: 1; margin-left: 0.6667rem; font-weight: bold; color: #eef2f8; white-space: nowrap;
              overflow: hidden; }
.gdw .gwolj { display: block; font-size: 0.9583rem; color: #9aa3b5; white-space: nowrap; }
.gdw .gwtl { display: flex; align-items: center; height: 2.5rem; margin-bottom: 0.5rem; }
.gdw .gwse { display: block; flex: 1; height: 2.3333rem; line-height: 2.1667rem; padding: 0 0.8333rem;
    border-radius: 0.5833rem;
             background-color: #00000059; border: 0.0833rem #ffffff1f; color: #7e889a; box-sizing: border-box;
             white-space: pre; overflow: hidden; }
.gdw .gwse.full { color: #eef2f8; }
.gdw .gwse.typing { border-color: #c9a55b99; color: #eef2f8; }
.gdw .gwse.hot { background-color: #0000007a; }
.gdw .gwcn { display: block; margin-left: 0.8333rem; font-size: 0.9583rem; color: #7e889a; white-space: nowrap; }
.gdw .gwcaret { display: inline-block; width: 0.125rem; height: 1.25rem; margin-left: 0.0833rem;
    background-color: #eef2f8;
                vertical-align: middle; }
.gdw ua-field .gwcaret { margin-right: 0.5833rem; }  /* 3.0.27-beta.84: off the frame at the end of a long line */
.gdw ua-field.gwtxf .gwcaret { margin-right: 0; }
.gdw .gwcaret.off { visibility: hidden; }
.gdw .gwmh { display: flex; align-items: center; height: 1.8333rem; padding: 0 0.6667rem; font-size: 0.875rem;
    color: #7e889a; }
.gdw .gwhc.on { color: #e6cb8a; font-weight: bold; }
.gdw .gwhc.hot { color: #eef2f8; }
.gdw .gwmr { display: flex; align-items: center; height: 2.3333rem; padding: 0 0.6667rem; border-radius: 0.5rem;
             border: 0.125rem #00000000; color: #c9ced8; box-sizing: border-box; }
.gdw .gwmr.hot { background-color: #ffffff0f; }
.gdw .gwmr.focus { border-color: #f3c653e6; background-color: #c9a55b14; }
.gdw .gwmr.gone { color: #7e889a; }
.gdw .gwmn { font-weight: bold; color: #eef2f8; }
.gdw .gwmr.gone .gwmn { font-weight: normal; color: #9aa3b5; }
.gdw .gwmr.me .gwmn { color: #e6cb8a; }
.gdw .gwc0 { display: block; width: 1.1667rem; }
.gdw .gwc1 { display: block; width: 9.5rem; white-space: nowrap; overflow: hidden; }
.gdw .gwc2 { display: block; width: 8.6667rem; white-space: nowrap; overflow: hidden; }
.gdw .gwc3 { display: block; width: 2.5rem; text-align: right; }
.gdw .gwc4 { display: block; width: 7.5rem; margin-left: 0.8333rem; white-space: nowrap; overflow: hidden; }
.gdw .gwc5 { display: block; width: 4.1667rem; text-align: right; white-space: nowrap; }
.gdw .gwdn { display: block; width: 0.6667rem; height: 0.6667rem; border-radius: 0.3333rem; background-color: #4cc777; }
.gdw .gwdn.gwdf { background-color: #5c6370; }
.gdw .gwsc { position: absolute; right: 0; top: 5rem; width: 1.25rem; height: 40rem; }  /* wider than it is drawn */
.gdw .gwsck { position: absolute; right: 0; top: 0; width: 0.4167rem; height: 40rem; border-radius: 0.2083rem;
              background-color: #ffffff0d; }
.gdw .gwsct { position: absolute; right: 0; width: 0.4167rem; border-radius: 0.2083rem; background-color: #ffffff47; }
.gdw .gwtall.gwchosen { background-color: #c9a55b6b; }  /* as ua-field shows the words chosen */
.gdw .gwsep { display: block; height: 0.0833rem; margin: 0.8333rem 0 0.3333rem 0; background-color: #ffffff14; }
.gdw .gwacs { display: flex; flex-wrap: wrap; }
.gdw .gwai { display: block; margin: 0.5rem 0.5rem 0 0; }
.gdw .gwac { display: flex; align-items: center; height: 2.5rem; padding: 0 1.0833rem 0 0.8333rem;
             border-radius: 1.25rem; background-color: #ffffff1f; font-size: 1.0417rem; color: #eceff5;
             box-sizing: border-box; white-space: nowrap; }
.gdw .gwac img { display: block; margin-right: 0.5rem; }
.gdw .gwac.hot { background-color: #ffffff33; }
.gdw .gwac.gwblue { background-color: #3d8bfddb; color: #ffffff; font-weight: bold; }
.gdw .gwac.gwblue.hot { background-color: #3d8bfdff; }
.gdw .gwac.gwdanger { color: #f0a5a5; }
/* 3.0.27-beta.4 (the owner 15.12: our own windows on our own packets; the mock-ups 1 and 3 on /docs/guild/): the
   master's position box on a member's card and its list; the foot's asking line - the reason, the red button */
.gdw .gwdd { display: flex; align-items: center; height: 2.3333rem; padding: 0 0.8333rem; border-radius: 0.5rem;
             background-color: #232833; border: 0.0833rem #ffffff29; color: #eceff5; box-sizing: border-box;
             white-space: nowrap; overflow: hidden; }
.gdw .gwdd.hot { background-color: #2b3140; }
.gdw .gwdd.open { border-color: #c9a55b99; }
.gdw .gwddt { display: block; flex: 1; overflow: hidden; }
.gdw .gwddc { display: block; position: relative; width: 0.8333rem; height: 0.8333rem; margin-left: 0.5rem; }
.gdw .gwcva, .gdw .gwcvb { display: block; position: absolute; top: 0.3333rem; width: 0.5833rem; height: 0.1333rem;
                           background-color: #c9ced8; }
.gdw .gwcva { left: -0.0417rem; transform: rotate(45deg); }
.gdw .gwcvb { left: 0.2917rem; transform: rotate(-45deg); }
.gdw .gwdl { display: block; margin-top: 0.1667rem; padding: 0.25rem 0; border-radius: 0.5rem;
             background-color: #232833; border: 0.0833rem #ffffff1a; box-sizing: border-box; }
.gdw .gwdo { display: flex; align-items: center; height: 2rem; padding: 0 0.8333rem; color: #eceff5;
             white-space: nowrap; }
.gdw .gwdo.hot { background-color: #ffffff14; }
.gdw .gwdo.on { background-color: #c9a55b1f; color: #e6cb8a; }
.gdw .gwdon { display: block; flex: 1; overflow: hidden; }
.gdw .gwdor { display: block; margin-left: 0.6667rem; font-size: 0.9583rem; color: #9aa3b5; }
.gdw .gwask .gwat { display: block; font-weight: bold; color: #eef2f8; white-space: nowrap; }
.gdw .gwask .gwafd { display: block; flex: 1; height: 2.3333rem; line-height: 2.1667rem; margin: 0 0.8333rem;
                     padding: 0 0.8333rem; border-radius: 0.5833rem; background-color: #00000059;
                     border: 0.0833rem #c9a55b99; color: #eef2f8; box-sizing: border-box; white-space: pre;
                     overflow: hidden; }
.gdw .gwask .gwafd.hot { background-color: #0000007a; }
.gdw .gwask .gwaph { color: #7e889a; }
.gdw .gwbn.gwyes { background-color: #c0392bdb; color: #ffffff; font-weight: bold; }
.gdw .gwbn.gwyes.hot { background-color: #d9432fff; }
.gdw .gwbn.gwno { margin-left: 0.5rem; }
.gdw .gwunf.hot { color: #c9ced8; }
.gdw .gwtxr { display: flex; align-items: center; }
.gdw .gwstp { display: block; width: 2.5rem; height: 2.5rem; line-height: 2.3333rem; text-align: center;
              border-radius: 1.25rem; background-color: #ffffff1f; font-size: 1.25rem; font-weight: bold;
              color: #eceff5; box-sizing: border-box; }
.gdw .gwstp.hot { background-color: #ffffff33; }
.gdw .gwfd.gwtxf { width: 6.6667rem; margin: 0 0.5rem; text-align: center; }
.gdw .gwnote { display: block; margin-top: 0.6667rem; font-size: 0.9167rem; line-height: 1.25rem; color: #7e889a; }
.gdw .gwpr { display: flex; align-items: center; height: 2.1667rem; padding: 0 0.6667rem; border-radius: 0.5rem;
             border: 0.125rem #00000000; font-size: 1.0417rem; box-sizing: border-box; }
.gdw .gwpr.hot { background-color: #ffffff0f; }
.gdw .gwpr.focus { border-color: #f3c653e6; background-color: #c9a55b14; }
.gdw .gwq1 { display: block; width: 9.1667rem; white-space: nowrap; overflow: hidden; }
/* 3.0.27-beta.5 (the laptop 15.12: «Reincarnated as a S» cut by the rights' column): a word cut where its box ends
   ends with an ellipsis - RmlUi's text-overflow is each box's own, never inherited; a field typed in keeps its end */
.gdw * { text-overflow: ellipsis; }
.gdw .gwtall, .gdw ua-field.typed { text-overflow: clip; }
.gdw .gwq2 { display: flex; flex: 1; }
.gdw .gwq3 { display: block; width: 4.1667rem; text-align: right; }
.gdw .gwq4 { display: block; width: 3.3333rem; text-align: right; }
.gdw .gwrt { display: block; height: 1.5rem; line-height: 1.3333rem; margin-right: 0.4167rem; padding: 0 0.5833rem;
             border-radius: 0.75rem; border: 0.0833rem #ffffff2e; font-size: 0.9167rem; color: #c9ced8;
    box-sizing: border-box;
             white-space: nowrap; }
/* 3.0.27-beta.6 (the laptop 15.12: 2.81 on the picked row's gold): quiet, yet 3.5 there, 4.5 in the light look */
.gdw .gwrt.gwrn { color: #6e7587; border-color: #ffffff12; }
.gdw .gwfold { display: block; padding: 0.6667rem; font-size: 0.9583rem; color: #7e889a; }
.gdw .gwer { display: flex; align-items: center; height: 2.5rem; padding: 0 0.6667rem; border-radius: 0.5rem;
             border: 0.125rem #00000000; box-sizing: border-box; }
.gdw .gwer.hot { background-color: #ffffff0f; }
.gdw .gwer.focus { border-color: #f3c653e6; background-color: #c9a55b14; }
.gdw .gwx1 { display: block; width: 10rem; white-space: nowrap; overflow: hidden; }
.gdw .gwx2 { display: block; flex: 1; color: #9aa3b5; white-space: nowrap; overflow: hidden; }
.gdw .gwfb { display: flex; justify-content: space-between; margin: 0.1667rem 0 0.3333rem 0; font-size: 0.9583rem;
             color: #9aa3b5; }
.gdw .gwfb.gwt8 { margin-top: 1rem; }
.gdw .gwfd { display: block; height: 2.5rem; line-height: 2.3333rem; padding: 0 0.8333rem; border-radius: 0.5833rem;
             background-color: #00000059; border: 0.0833rem #ffffff1f; font-size: 1.0417rem; color: #eef2f8;
             box-sizing: border-box; white-space: pre; overflow: hidden; }
.gdw .gwfd.typing { border-color: #c9a55b99; }
.gdw .gwfd.gwtall { height: 10rem; line-height: 1.5rem; padding-top: 0.5rem; white-space: normal; }
.gdw .gwfh2 { display: block; margin-top: 0.6667rem; font-size: 0.9583rem; color: #7e889a; }
/* 3.0.22-beta.27: no guild - how to join and how to make one, two cards a row */
.lw.gdw.gwsmall { width: 50rem; }
.gdw .gwng { display: block; padding: 0 1.3333rem 1.3333rem 1.3333rem; }
.gdw .gwngt { display: block; margin-top: 1rem; text-align: center; font-size: 1.3333rem; font-weight: bold;
    color: #eef2f8; }
.gdw .gwngs { display: block; margin-top: 0.25rem; text-align: center; color: #9aa3b5; }
.gdw .gwcds { display: flex; justify-content: space-between; margin-top: 1.3333rem; }
.gdw .gwcd { display: block; width: 48%; padding: 1rem 1.1667rem; border-radius: 0.75rem; border: 0.0833rem #ffffff17;
    background-color: #ffffff09; box-sizing: border-box; }
.gdw .gwcdt { display: block; margin-bottom: 0.5rem; font-size: 1.0833rem; font-weight: bold; color: #e6cb8a; }
.gdw .gwcdx { display: block; line-height: 1.4167rem; color: #d8dde6; }
/* 3.0.18-beta.106: the login screens live - the character make (win/char_make) */
.ckw { width: 620dp; padding: 22dp 22dp 18dp 22dp; }
.ckw .head .title { font-size: 18dp; }
.ckw .head { height: 40dp; }
.ckw .cols { display: flex; margin-top: 10dp; }
.ckw .lc { display: block; width: 200dp; }
.ckw .rc { display: block; flex: 1; margin-left: 20dp; }
.ckw .face { display: flex; justify-content: center; align-items: center; width: 128dp; height: 128dp;
             margin: 0 auto 14dp auto; border-radius: 64dp; background-color: #0000004d; border: 1dp #ffffff1f; }
.ckw .face img { display: block; }
.ckw .lc .lbl { text-align: center; margin: 4dp 0 2dp 0; }
.ckw .chooser { display: flex; justify-content: center; align-items: center; height: 34dp; border-radius: 9dp;
                border: 1.5dp #00000000; }
.ckw .chooser.focus { border-color: #c9a55bcc; }
.ckw .ar { display: block; width: 28dp; height: 28dp; line-height: 28dp; text-align: center; border-radius: 7dp;
           font-size: 16dp; font-weight: bold; background-color: #ffffff0f; }
.ckw .ar:hover { background-color: #ffffff24; }
.ckw .val { display: block; width: 60dp; text-align: center; font-size: 15dp; font-weight: bold; }
.ckw .field { height: 38dp; line-height: 26dp; font-size: 15dp; font-weight: bold; margin-bottom: 12dp; }
.ckw .field .ph { font-weight: normal; font-size: 14dp; color: #9aa3b5; }
.ckw .pair { display: flex; align-items: center; height: 34dp; margin-bottom: 6dp; padding: 0 4dp; border-radius: 9dp;
             border: 1.5dp #00000000; }
.ckw .pair.focus { border-color: #c9a55bcc; }
.ckw .pt { display: block; width: 28dp; height: 28dp; line-height: 28dp; text-align: center; border-radius: 7dp;
           font-size: 16dp; font-weight: bold; background-color: #ffffff0f; }
.ckw .pt:hover { background-color: #ffffff24; }
.ckw .pt.off { color: #9aa3b5; background-color: #ffffff05; }
.ckw .sl { display: block; width: 72dp; margin-left: 8dp; font-size: 13dp; font-weight: bold; color: #e6cb8a; }
.ckw .sr { display: block; width: 72dp; margin-right: 8dp; text-align: right; font-size: 13dp; font-weight: bold; }
.ckw .bar { display: block; flex: 1; height: 8dp; border-radius: 4dp; background-color: #3d7eebbf; }
.ckw .bar .fill { display: block; height: 8dp; border-radius: 4dp; background-color: #c9a55be6; }
.ckw .hexbox { position: relative; display: block; width: 260dp; height: 260dp; margin: 0 auto; }
.ckw .hexpic { position: absolute; left: 0; top: 0; width: 260dp; height: 260dp; }
.ckw .hc { position: absolute; display: block; width: 46dp; height: 46dp; border-radius: 23dp; text-align: center;
  background-color: #1b2131; border-width: 1dp; border-color: #46507a; }
.ckw .hc:hover { border-color: #c9a55bcc; background-color: #262d40; }
.ckw .hc.off { border-color: #2e3650; }
.ckw .hn { display: block; margin-top: 7dp; font-size: 12dp; font-weight: bold; line-height: 14dp; }
.ckw .hv { display: block; font-size: 14dp; font-weight: bold; line-height: 16dp; color: #e6cb8a; }
.ckw .prs { display: flex; justify-content: space-between; margin: 2dp 0 6dp 0; }
.ckw .pr { display: flex; align-items: center; height: 34dp; padding: 0 3dp; border-radius: 9dp; border-width: 1dp;
  border-color: #00000000; }
.ckw .pr.focus { border-color: #c9a55bcc; }
.ckw .pn { display: block; width: 62dp; text-align: center; font-size: 12dp; color: #9aa3b5; }
.ckw .btns { margin-top: 14dp; }
.ckw .btn { padding: 10dp 22dp; font-size: 14dp; }
/* 3.0.18-beta.106: the character select live (uikit/charselect_live) - its head and buttons by flexbox */
.lw.csl { padding: 0; font-size: 1rem; box-sizing: border-box; }
.csl .head { display: flex; align-items: center; height: 3.3333rem; margin: 1.8333rem 1.8333rem 0 1.8333rem; }
.csl .head .title { font-size: 1.5rem; font-weight: bold; color: #eef2f8; }
.csl .gap { display: block; flex: 1; }
.csl .pa { display: block; width: 2.3333rem; height: 2.3333rem; line-height: 2.3333rem; text-align: center;
    border-radius: 0.5833rem;
           font-size: 1.3333rem; font-weight: bold; background-color: #ffffff0f; }
.csl .pg { display: block; width: 5.3333rem; text-align: center; font-size: 1.0417rem; color: #9aa3b5; }
.csl .lay { margin-top: 0.6667rem; }
.csl .cbtns { display: flex; justify-content: space-between; margin: 0 1.8333rem 1.8333rem 1.8333rem; }
.csl .csb { display: block; flex: 1; height: 3.5rem; line-height: 3.3333rem; margin-right: 1.1667rem;
    text-align: center;
           border-radius: 0.75rem; border: 0.0833rem #ffffff29; background-color: #ffffff0f; font-size: 1.1667rem;
           color: #eef2f8;
           box-sizing: border-box; }
.csl .csb:last-child { margin-right: 0; }
.csl .csb.hot { background-color: #ffffff1f; }
.csl .csb.main { border-color: #c9a55bd9; background-color: #c9a55b3d; font-weight: bold; }
.csl .csb.main.hot { background-color: #c9a55b5c; }
.csl .csb.off { color: #9aa3b5; background-color: #ffffff05; border-color: #ffffff14; }
/* 3.0.18-beta.107: the login card live (uikit/login_live) - a form 31.6667rem wide */
.lw.lgl { width: 31.6667rem; padding: 2rem 2rem 2rem 2rem; font-size: 1rem; box-sizing: border-box; }
.lgl .back { position: absolute; left: 1.5rem; top: 1.5rem; height: 2rem; line-height: 2rem; padding: 0 0.5rem;
             font-size: 1.0417rem; color: #8cb8ff; }
.lgl .back.hot { color: #e6cb8a; }
.lgl .ttl { display: block; height: 2.8333rem; line-height: 2.8333rem; text-align: center; font-size: 1.8333rem;
    font-weight: bold;
            color: #eef2f8; }
.lgl .sub { display: block; height: 1.6667rem; line-height: 1.6667rem; margin-bottom: 1rem; text-align: center;
            font-size: 1.0417rem; color: #9aa3b5; }
.lgl .flbl { display: block; height: 1.5rem; line-height: 1.5rem; font-size: 1rem; font-weight: bold; color: #9aa3b5; }
.lgl .fld { display: flex; align-items: center; position: relative; height: 3.1667rem; margin-bottom: 0.6667rem;
            padding: 0 1rem; border-radius: 0.6667rem; border: 0.0833rem #ffffff29; background-color: #00000059;
            box-sizing: border-box; }
.lgl .fld.pw { margin-bottom: 0.8333rem; }
.lgl .fld.hot { border-color: #ffffff4d; }
.lgl .fld.on { border: 0.125rem #c9a55bd9; }
.lgl .fld.bad { border: 0.125rem #ff5a4ee6; }
/* 3.0.27-beta.84: fields one types into (uikit/typed_field), clear of ▾ and the eye */
.lgl .fv { display: block; flex: 1; margin-right: 2.1667rem; height: 1.8333rem; line-height: 1.8333rem;
           overflow: hidden; text-overflow: ellipsis; font-size: 1.1667rem; color: #eef2f8; }
.lgl .fv.typed { text-overflow: clip; }
.lgl .caret { width: 0.125rem; height: 1.5rem; margin-left: 0.0833rem; }
.lgl .drop, .lgl .eye { display: flex; justify-content: center; align-items: center; position: absolute; right: 0;
                        top: 0; width: 3rem; height: 100%; }
.lgl .eye { width: 3.1667rem; }
.lgl .drop img, .lgl .eye img { display: block; }
.lgl .errs { display: block; margin: -0.3333rem 0 0.3333rem 0; }
.lgl .err { display: block; height: 1.5rem; line-height: 1.5rem; font-size: 1rem; color: #ff5a4e; white-space: nowrap; }
.lgl .err.hint { color: #f5bd4f; }
.lgl .act { display: block; height: 1.5rem; line-height: 1.5rem; font-size: 1rem; color: #8cb8ff; }
.lgl .act.hot { color: #e6cb8a; }
.lgl .tk { display: flex; align-items: center; height: 2rem; margin-bottom: 0.3333rem; font-size: 1.0417rem;
    color: #eef2f8; }
.lgl .tk .box { display: block; width: 1.5rem; height: 1.5rem; line-height: 1.3333rem; margin-right: 0.8333rem;
    text-align: center;
                border-radius: 0.3333rem; border: 0.0833rem #ffffff59; background-color: #ffffff0f;
                font-size: 1.0833rem;
                font-weight: bold; color: #000000; box-sizing: border-box; }
.lgl .tk .box.on { border-color: #c9a55b; background-color: #c9a55bd9; }
.lgl .lbtns { display: flex; margin-top: 0.6667rem; }
.lgl .lb { display: block; flex: 1; height: 3.5rem; line-height: 3.3333rem; text-align: center; border-radius: 0.75rem;
           border: 0.0833rem #ffffff29; background-color: #ffffff0f; font-size: 1.1667rem; color: #eef2f8;
           box-sizing: border-box; }
.lgl .lb.go { margin-right: 1rem; border-color: #c9a55bd9; background-color: #c9a55b3d; font-weight: bold; }
.lgl .lb.hot { background-color: #ffffff1f; }
.lgl .lb.go.hot { background-color: #c9a55b5c; }
.lgl .links { display: flex; margin-top: 1rem; height: 1.6667rem; line-height: 1.6667rem; font-size: 1.0417rem; }
.lgl .lk { display: block; flex: 1; color: #8cb8ff; }
.lgl .lk.r { text-align: right; }
.lgl .lk.across { text-align: center; font-size: 1rem; }
.lgl .lk.hot { color: #e6cb8a; }
.lgl .note { display: block; margin-top: 0.5rem; text-align: center; font-size: 1rem; color: #9aa3b5; }
.lgl .site { display: block; height: 1.6667rem; line-height: 1.6667rem; margin-top: 0.6667rem; text-align: center;
    font-size: 1.0417rem;
             color: #8cb8ff; }
.lgl .site.hot { color: #e6cb8a; }
.lgl .site.chip { display: flex; text-align: left; }
.lgl .sc { display: block; flex: 1; color: #9aa3b5; }
.lgl .so { display: block; width: 5.8333rem; text-align: right; color: #8cb8ff; }
.lgl .so.hot { color: #e6cb8a; }
.lgl .lay { position: absolute; left: 0; top: 0; z-index: 5; }
/* 3.0.18-beta.132 (the pad analysis, variant A): the skill wheel - eight cells round a dark ring, the pointed one
   gold, its name in the middle */
.swh { position: absolute; font-family: Plex; }
/* 3.0.18-beta.133: the pad's cross on the big map */
.bmx { position: absolute; }
.bmx .r { position: absolute; left: 0; top: 0; border-width: 2px; border-color: #e6cb8a; background-color: #e6cb8a26; }
.bmx .d { position: absolute; left: 50%; top: 50%; width: 4px; height: 4px; margin: -2px 0 0 -2px;
    border-radius: 2px; background-color: #e6cb8a; }
/* 3.0.18-beta.151: a window's size grip - its bottom right corner under the pointer */
.wgr { position: absolute; }
.wgr .c { position: absolute; left: 0; top: 0; border-right-width: 3px; border-bottom-width: 3px;
    border-color: #e6cb8a; border-bottom-right-radius: 6px; }
/* 3.0.18-beta.135: the pad's ring on our panels' buttons */
.ppr { position: absolute; }
.ppr .r { position: absolute; left: 0; top: 0; border-width: 2px; border-color: #e6cb8a; border-radius: 6px;
    background-color: #e6cb8a1f; }
.swh .ring { position: absolute; left: 0; top: 0; background-color: #10141cb8; border-width: 1px;
    border-color: #ffffff1f; }
.swh .cell { position: absolute; display: flex; align-items: center; justify-content: center;
    background-color: #ffffff12; border-width: 1px; border-color: #ffffff22; }
.swh .cell.lit { background-color: #e6cb8a3a; border-color: #e6cb8a; }
.swh .cell .fk { position: absolute; left: 3px; top: 1px; font-size: 10px; color: #e6cb8a; }
.swh .mid { position: absolute; display: flex; flex-direction: column; align-items: center; justify-content: center;
    background-color: #00000066; }
.swh .mid .name { display: block; font-size: 13px; font-weight: bold; color: #eef2f8; text-align: center; }
.swh .mid .title { display: block; font-size: 11px; color: #9aa3b5; }
/* 3.0.18-beta.239 (the plan 2026-11-13-reference-rewrite): «Довідник» a live window (uikit
   reference_live) - its own classes under «rfw»; gold only for what is pressed and what is chosen, numbers white */
.rfw { position: absolute; display: flex; flex-direction: column; font-family: Plex; font-size: 13.5dp; color: #eceff5;
       border-radius: 14dp; border: 1dp #ffffff17; box-sizing: border-box; }
.rfw.marked { border-color: #e6cb8ad9; }
.motion.rfw .rr, .motion.rfw .rres, .motion.rfw .rri, .motion.rfw .rtile, .motion.rfw .rchp {
    transition: background-color border-color color 0.12s cubic-out; }
.rfw .rhead { display: flex; flex-direction: row; align-items: center; flex: none; height: 56dp; padding: 0 14dp;
    border-bottom: 1dp #ffffff17; }
.rfw .rbk { display: block; flex: none; height: 30dp; line-height: 30dp; padding: 0 11dp; margin-right: 8dp;
    border-radius: 8dp; background-color: #ffffff0f; color: #c9d1de; font-size: 13dp; white-space: nowrap; }
.rfw .rhm { display: block; flex: none; width: 30dp; height: 30dp; margin-right: 10dp; border-radius: 8dp;
    background-color: #ffffff0f; }
.rfw .rhm img { display: block; width: 18dp; height: 18dp; margin: 6dp; }
.rfw .rbk:hover, .rfw .rhm:hover, .rfw .rx:hover, .rfw .rst:hover { background-color: #ffffff21; color: #ffffff; }
.rfw .rtt { display: block; flex: none; font-size: 18dp; font-weight: bold; margin-right: 12dp; white-space: nowrap; }
.rfw .rcr { display: block; flex: 1; overflow: hidden; white-space: nowrap; font-size: 12.5dp; color: #9aa3b5; }
.rfw .rcb { margin-right: 4dp; }
.rfw .rcb .sep { margin-right: 4dp; color: #7d8597; }
.rfw .rsrch { display: block; position: relative; flex: none; width: 320dp; height: 32dp; margin-left: 10dp;
    border-radius: 9dp; border: 1dp #ffffff1a; background-color: #00000059; }
.rfw .rsrch input { display: block; width: 100%; height: 32dp; padding: 0 64dp 0 12dp; line-height: 32dp;
    font-size: 13dp; color: #eceff5; box-sizing: border-box; }
.rfw .rsrch .ph { position: absolute; left: 12dp; top: 0; line-height: 32dp;
    pointer-events: none; font-size: 13dp; color: #9aa3b5; }
.rfw .rsrch .kbd { position: absolute; right: 8dp; top: 7dp; height: 16dp; line-height: 16dp; padding: 0 5dp;
    font-size: 10.5dp; color: #9aa3b5; border: 1dp #ffffff29; border-radius: 4dp; }
.rfw .rst, .rfw .rx { display: block; flex: none; width: 30dp; height: 30dp; line-height: 30dp; margin-left: 8dp;
    text-align: center; border-radius: 8dp; background-color: #ffffff0f; color: #9aa3b5; }
.rfw .rst img { display: inline-block; width: 18dp; height: 18dp; margin-top: 6dp; }  /* 3.0.24-beta.26 */
.rfw .rst { font-size: 16dp; }
.rfw .rst.on { color: #e6cb8a; }
.rfw .rmid { display: flex; flex-direction: row; flex: 1; min-height: 0; }
.rfw .rrail { display: block; flex: none; width: 196dp; padding: 10dp 8dp; overflow-y: auto;
    border-right: 1dp #ffffff17; }
.rfw .rri { display: flex; flex-direction: row; align-items: center; height: 34dp; padding: 0 10dp; margin-bottom: 2dp;
    border-radius: 8dp; color: #c9d1de; }
.rfw .rri:hover { background-color: #ffffff10; }
.rfw .rri.on { background-color: #e6cb8a21; color: #e6cb8a; font-weight: bold; }
.rfw .rri img { display: block; flex: none; width: 18dp; height: 18dp; margin-right: 10dp; }
.rfw .rrn { display: block; flex: 1; white-space: nowrap; overflow: hidden; }
.rfw .rrc { display: block; flex: none; margin-left: 6dp; font-size: 11dp; color: #9aa3b5; }
.rfw.narrow .rrail { width: 52dp; padding: 10dp 6dp; }
.rfw.narrow .rrn, .rfw.narrow .rrc, .rfw.narrow .rcr { display: none; }
.rfw.narrow .rsrch { width: 200dp; }
.rfw .rscroll { display: block; flex: 1; overflow-y: auto; padding: 14dp 18dp 16dp 18dp; }
.rfw .rfix { display: block; margin-bottom: 12dp; padding: 9dp 12dp; border-radius: 9dp; border: 1dp #f3c65352;
    background-color: #f3c65317; }
.rfw .rbody { display: block; }
.rfw .rfoot { display: flex; flex-direction: row; align-items: center; flex: none; height: 36dp; padding: 0 14dp;
    border-top: 1dp #ffffff17; font-size: 12dp; color: #9aa3b5; }
.rfw .rchip { display: block; flex: none; height: 22dp; line-height: 22dp; padding: 0 9dp; margin-right: 8dp;
    border-radius: 11dp; background-color: #ffffff0f; white-space: nowrap; }
.rfw .rchip:hover { background-color: #ffffff21; color: #eceff5; }
.rfw .rchip.fresh { color: #9be7a9; }
.rfw .rchip.stale { color: #f0b46a; }
.rfw .rkeys { display: block; flex: 1; text-align: right; white-space: nowrap; overflow: hidden; }
.rfw .ring { position: absolute; display: none; box-sizing: border-box; border: 2dp #e6cb8a;
    border-radius: 8dp; background-color: #e6cb8a14; pointer-events: none; }
/* 3.0.18-beta.241 (the concept's pad): the cross on a map the pad took - two gold bars edged dark */
.rfw .rcross { position: absolute; display: none; width: 26dp; height: 26dp; }
.rfw .rch { position: absolute; left: 0; top: 11dp; width: 24dp; height: 2dp; background-color: #e6cb8a;
  border: 1dp #000000b3; }
.rfw .rcv { position: absolute; left: 11dp; top: 0; width: 2dp; height: 24dp; background-color: #e6cb8a;
  border: 1dp #000000b3; }
.rfw .rtitle { display: block; font-size: 24dp; font-weight: bold; margin: 2dp 0 6dp 0; }
.rfw .rtitle .rrt { margin-left: 10dp; font-size: 14dp; font-weight: normal; color: #9aa3b5; }
.rfw .rsubl { display: block; margin-bottom: 8dp; color: #9aa3b5; }
.rfw .rnote { display: block; padding: 4dp 6dp; font-size: 12.5dp; color: #9aa3b5; }
.rfw .rtext { display: block; padding: 4dp 6dp; line-height: 1.45; }
.rfw .rhint { display: block; margin: 6dp 0 10dp 0; font-size: 12dp; color: #9aa3b5; }
.rfw .rcap { display: block; margin: 2dp 0 6dp 0; font-size: 15dp; font-weight: bold; }
.rfw .rwarn { display: block; margin: 6dp 0; padding: 8dp 10dp; border-radius: 8dp; border: 1dp #f0b46a55;
    background-color: #f0b46a1c; color: #f6cf9a; }
.rfw .rmore { display: block; padding: 5dp 6dp; font-size: 13dp; color: #e6cb8a; }
.rfw .rmore:hover { color: #f3d998; }
.rfw .rempty { display: block; padding: 20dp 6dp; }
.rfw .rempty .rel { display: block; font-size: 15dp; }
.rfw .rempty .rsb { display: block; margin: 4dp 0 0 0; color: #9aa3b5; }
.rfw .rport { display: flex; flex-direction: row; align-items: center; margin: 0 0 14dp 0; }
.rfw .rpic { display: flex; flex: none; align-items: center; justify-content: center; width: 158dp; height: 158dp;
    margin-right: 16dp; border-radius: 12dp; border: 1dp #ffffff17; background-color: #ffffff08; }
.rfw .rpimg { display: block; flex: none; width: 150dp; height: 150dp; }
.rfw .rport.hasfacts { align-items: flex-start; }
.rfw .rpinfo { display: block; flex: 1; }
.rfw .rpl { display: block; font-size: 14dp; }
.rfw .rpr { display: block; margin-top: 3dp; color: #9aa3b5; }
/* 3.0.18-beta.242 (the concept's cards): an item's words from the game under its name; a monster's level by yours -
   fitting green, too strong red, too weak faint */
.rfw .rpd { display: block; margin-top: 6dp; font-size: 12.5dp; line-height: 17dp; color: #c9cfdb; }
.rfw .rlv.t1 { color: #7fd49a; }
.rfw .rlv.t2 { color: #ff8a7a; }
.rfw .rlv.t3 { color: #7d8597; }
.rfw .rtags { display: flex; flex-direction: row; flex-wrap: wrap; margin-top: 8dp; }
.rfw .rtag { display: flex; flex-direction: row; align-items: center; height: 24dp; padding: 0 10dp;
    margin: 0 6dp 6dp 0; border-radius: 12dp; background-color: #ffffff0f; font-size: 12.5dp; color: #c9d1de;
    white-space: nowrap; }
.rfw .rtag.gold { background-color: #c0392b33; color: #ffb3a8; }
.rfw .rdot { display: block; flex: none; width: 9dp; height: 9dp; margin-right: 7dp; border-radius: 5dp; }
.rfw .rtiles { display: flex; flex-direction: row; flex-wrap: wrap; margin: 4dp 0 14dp 0; }
.rfw .rtile { display: block; width: 19%; margin: 0 0.9% 10dp 0; padding: 12dp; border-radius: 12dp;
    border: 1dp #ffffff17; background-color: #ffffff05; box-sizing: border-box; }
.rfw .rtile:hover { background-color: #ffffff12; border-color: #ffffff29; }
.rfw .rtile .ri { width: 22dp; height: 22dp; }
.rfw .rtn { display: block; margin-top: 6dp; font-size: 14dp; font-weight: bold; }
.rfw .rtc { display: block; font-size: 12dp; color: #9aa3b5; }
.rfw .rts { display: block; margin-top: 3dp; font-size: 11.5dp; color: #7d8597; }
.rfw.narrow .rtile { width: 32%; }
.rfw .rcols { display: flex; flex-direction: row; align-items: flex-start; }
.rfw .rcol { display: block; flex: 1 1 0; min-width: 0; }
.rfw .rcol:first-child { margin-right: 8dp; }
.rfw .rcol:last-child { margin-left: 8dp; }
.rfw .rsec { display: block; margin-bottom: 14dp; padding: 10dp 12dp; border-radius: 12dp; border: 1dp #ffffff14;
    background-color: #ffffff05; }
.rfw .rsh { display: flex; flex-direction: row; align-items: center; height: 26dp; margin-bottom: 4dp; font-size: 13dp;
    font-weight: bold; color: #9aa3b5; }
.rfw .rsh.ctl:hover { color: #eceff5; }
.rfw .rshn { display: block; flex: 1; white-space: nowrap; overflow: hidden; }
.rfw .rshr { display: block; flex: none; margin-left: 8dp; font-weight: normal; }
.rfw .rgroup { color: #c9d1de; }
.rfw .rsplit { display: flex; flex-direction: row; align-items: flex-start; }
.rfw .rspc { display: block; flex: 1 1 0; min-width: 0; margin-right: 14dp; }
.rfw .rspc:last-child { margin-right: 0; }
.rfw .rjump { display: flex; flex-direction: row; flex-wrap: wrap; margin-bottom: 12dp; }
.rfw .rjc { display: block; height: 24dp; line-height: 24dp; padding: 0 10dp; margin: 0 6dp 6dp 0; border-radius: 12dp;
    background-color: #ffffff0f; font-size: 12dp; color: #e6cb8a; }
.rfw .rjc:hover { background-color: #e6cb8a26; }
.rfw .rr, .rfw .rres { display: flex; flex-direction: row; align-items: center; min-height: 30dp; padding: 0 6dp;
    border-radius: 7dp; }
.rfw .rres { min-height: 38dp; }
.rfw .rr.ctl:hover, .rfw .rres.ctl:hover, .rfw .rstep.ctl:hover, .rfw .rchp.ctl:hover, .rfw .rgrid.ctl:hover,
.rfw .rleg.ctl:hover { background-color: #ffffff12; }
.rfw .rr.hl { background-color: #ffffff0a; }
.rfw .sel, .rfw .sel:hover { background-color: #e6cb8a26; }
.rfw .ri { display: block; flex: none; width: 24dp; height: 24dp; margin-right: 8dp; }
/* 3.0.18-beta.250 (the owner: «картинки сделай побольше в базе»): the lists' monsters and things bigger */
.rfw .rr .ri.rim, .rfw .rres .ri.rim { width: 44dp; height: 44dp; margin-right: 10dp; }
.rfw .rr .ri.rit, .rfw .rres .ri.rit { width: 32dp; height: 32dp; margin-right: 10dp; }
.rfw .rl { display: block; flex: 1; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.rfw .rsb { display: block; flex: none; margin-left: 10dp; font-size: 12dp; color: #9aa3b5; white-space: nowrap; }
/* 3.0.18-beta.255 (the owner: «что падает не показывает шанс»): .253's max-width 60% with overflow hidden left it no
   width in RmlUi's flex layout - the note whole again (the long ones are entries now, cut there) */
.rfw .rrt { display: block; flex: none; margin-left: 10dp; font-size: 12.5dp; color: #eceff5; white-space: nowrap; }
/* 3.0.18-beta.253 (the owner's review of the reference: R-N7GPT5 «список сделан совсем ни о чём», R-U5HAJ6, R-9CD8YA
   - a craft's things over the next column): a list's entry - its picture, its name and a line under it (cut with «…»),
   its figures at the right in columns, a value over its label */
.rfw .rent { display: flex; flex-direction: row; align-items: center; min-height: 48dp; padding: 3dp 8dp;
    border-radius: 8dp; }
.rfw .rent.ctl:hover { background-color: #ffffff12; }
.rfw .rent .ri { margin-right: 10dp; }
.rfw .rent .ri.rim { width: 44dp; height: 44dp; }
.rfw .rent .ri.rit { width: 32dp; height: 32dp; margin-left: 6dp; margin-right: 16dp; }
.rfw .ren { display: block; flex: 1 1 0; min-width: 0; overflow: hidden; }
.rfw .renn { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; font-size: 14dp; }
.rfw .rent.hl .renn { color: #e6cb8a; }
.rfw .rens { display: block; margin-top: 2dp; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
    font-size: 12dp; color: #9aa3b5; }
.rfw .rec { display: block; flex: none; width: 58dp; margin-left: 6dp; text-align: right; }
.rfw .rec.w { width: 104dp; }
.rfw .recv { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; font-size: 13.5dp; }
.rfw .recl { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; font-size: 10.5dp;
    color: #7d8597; }
.rfw .recv.t1, .rfw .rfv.t1 { color: #7fd49a; }
.rfw .recv.t2, .rfw .rfv.t2 { color: #ff8a7a; }
.rfw .recv.t3, .rfw .rfv.t3 { color: #7d8597; }
.rfw .recv.t4, .rfw .rfv.t4 { color: #e6cb8a; }
/* 3.0.18-beta.253 (R-JSWF77 «дай полную инфу, статы», R-WP985Q): a card's facts - a grid of small boxes, a label over
   its value, four to a line (a wide one the whole line) */
.rfw .rfacts { display: flex; flex-direction: row; flex-wrap: wrap; margin-top: 10dp; }
.rfw .rfact { display: block; width: 23.8%; margin: 0 1% 6dp 0; padding: 5dp 9dp; border-radius: 8dp;
    background-color: #ffffff0b; box-sizing: border-box; }
.rfw .rfact.wide { width: 98.2%; }
.rfw .rfl { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; font-size: 10.5dp;
    color: #8a93a3; }
.rfw .rfv { display: block; margin-top: 1dp; font-size: 13.5dp; }
.rfw .rfrow { display: block; }
.rfw .rres .rrs { display: block; flex: 1; overflow: hidden; }
.rfw .rres .rl, .rfw .rres .rsb { display: block; margin-left: 0; }
.rfw .rres .rrt { color: #9aa3b5; }
.rfw .mk { color: #e6cb8a; font-weight: bold; }
.rfw .rchips { display: flex; flex-direction: row; flex-wrap: wrap; margin: 2dp 0 4dp 0; }
.rfw .rchp { display: flex; flex-direction: row; align-items: center; height: 30dp; padding: 0 10dp 0 6dp;
    margin: 0 6dp 6dp 0; border-radius: 15dp; background-color: #ffffff0f; }
.rfw .rchp .ri { width: 22dp; height: 22dp; margin-right: 6dp; }
.rfw .rcn { display: block; white-space: nowrap; }
.rfw .rcs { display: block; margin-left: 6dp; font-size: 11.5dp; color: #9aa3b5; white-space: nowrap; }
.rfw .rgrid { display: flex; flex-direction: row; align-items: center; height: 26dp; padding: 0 6dp; }
.rfw .rgrid.hd { font-size: 11.5dp; color: #9aa3b5; }
.rfw .rgl { display: block; flex: none; width: 90dp; white-space: nowrap; }
.rfw .rgc { display: block; flex: 1 1 0; text-align: center; font-size: 12.5dp; }
.rfw .rgrid.hd .rgc { font-size: 11.5dp; white-space: nowrap; overflow: hidden; }
.rfw .rgc.up { color: #9be7a9; }
.rfw .rgc.dn { color: #8a93a3; }
.rfw .rgc.heal { color: #ff9b9b; }
.rfw .rwbar { display: flex; flex-direction: row; flex-wrap: wrap; align-items: center; margin-bottom: 10dp; }
.rfw .rwtab { display: flex; flex-direction: row; align-items: center; height: 30dp; padding: 0 12dp; margin-right: 6dp;
    border-radius: 8dp; background-color: #ffffff0f; color: #c9d1de; white-space: nowrap; }
.rfw .rwtab.on { background-color: #e6cb8a26; color: #e6cb8a; font-weight: bold; }
.rfw .rwtab .ri { width: 18dp; height: 18dp; margin-right: 6dp; }
.rfw .rwtool { display: block; height: 30dp; margin-left: 6dp; border-radius: 8dp; background-color: #ffffff0f; }
.rfw .rwtool .ri { width: 18dp; height: 18dp; margin: 6dp; }
.rfw .rwtab.ctl:hover, .rfw .rwtool:hover { background-color: #ffffff21; }
.rfw .rwrow { display: flex; flex-direction: row; align-items: flex-start; }
.rfw .rwleft { display: block; flex: none; }
.rfw .rwmap { display: block; position: relative; overflow: hidden; border-radius: 10dp; border: 1dp #ffffff17; }
.rfw .rwmap img { display: block; }
.rfw .ww { position: absolute; white-space: nowrap; font-effect: outline(2px #000000b3); }
.rfw .ww.b { font-weight: bold; }
.rfw .ww.wrap { white-space: normal; }
.rfw .rwpanel { display: block; flex: 1; margin-left: 14dp; overflow-y: auto; }
.rfw .rleg { display: flex; flex-direction: row; align-items: center; height: 24dp; font-size: 12.5dp; color: #c9d1de; }
.rfw .lg { display: block; flex: none; width: 14dp; height: 14dp; margin-right: 8dp; border-radius: 7dp; }
.rfw .lg-here { background-color: #f3c653; }
.rfw .lg-players { background-color: #3fb950; border-radius: 4dp; }
.rfw .lg-route { height: 3dp; border-radius: 2dp; background-color: #e6cb8a; }
.rfw .lg-jump { height: 3dp; border-radius: 2dp; background-color: #e0447c; }
.rfw .rstep { display: flex; flex-direction: row; align-items: flex-start; padding: 6dp; border-radius: 8dp; }
.rfw .rsn { display: block; flex: none; width: 22dp; height: 22dp; line-height: 22dp; margin-right: 10dp;
    text-align: center; border-radius: 11dp; background-color: #ffffff17; font-size: 12dp; }
.rfw .rstep.paid .rsn { background-color: #e0447c40; }
.rfw .rss { display: block; flex: 1; }
.rfw .rss .rl, .rfw .rss .rsb { display: block; margin-left: 0; white-space: normal; }
.rfw .rbtn { display: block; height: 32dp; line-height: 32dp; margin: 8dp 0 0 0; padding: 0 14dp; border-radius: 9dp;
    text-align: center; background-color: #ffffff12; }
.rfw .rbtn:hover { background-color: #ffffff21; }
.rfw .rbtn.main { background-color: #f3c653; color: #1a1406; font-weight: bold; }
.rfw .rbtn.main:hover { background-color: #f6d27a; }
.rfw .rmrow { display: flex; flex-direction: row; align-items: flex-start; margin-bottom: 14dp; }
.rfw .rmleft { display: block; flex: none; }
.rfw .rmbar { display: flex; flex-direction: row; flex-wrap: wrap; align-items: center; margin-bottom: 8dp; }
.rfw .rlay { display: block; height: 26dp; line-height: 26dp; padding: 0 10dp; margin-right: 6dp; border-radius: 13dp;
    background-color: #ffffff0f; font-size: 12dp; color: #9aa3b5; }
.rfw .rlay.on { background-color: #e6cb8a26; color: #e6cb8a; }
.rfw .rlay:hover { background-color: #ffffff21; }
.rfw .rmview { display: block; position: relative; overflow: hidden; border-radius: 10dp; border: 1dp #ffffff17; }
.rfw .rmview ua-map { display: block; }
.rfw .rmside { display: block; flex: 1; margin-left: 14dp; }
.rfw.narrow .rmrow { flex-direction: column; }
.rfw.narrow .rmside { margin: 12dp 0 0 0; flex: none; width: 100%; }
/* 3.0.24-beta.20 (the design 2026-11-27-item-windows-redesign, «Общие детали»; the concept's
   bag_equip_dark.jpg): every item window's parts - the head (its title with the count, its key, a drawn ✕), the six
   tabs one under another on the left, the keys' hint under the window's body, the weight (places) and zeny at the
   bottom with its bar (ok, warn from 70 %, full - red - from 90 %: core/item_ui fillOf), the buttons (main, plain,
   danger) and a list's rows (icon, name, caption, price, «− N +») */
.uw { display: flex; flex-direction: column; font-family: Plex; font-size: 13dp; color: #eceff5; border-radius: 10dp;
      border: 1dp #ffffff17; padding: 0 10dp 6dp 10dp; box-sizing: border-box; }
.uw .uhd { display: flex; flex-direction: row; align-items: center; flex: none; height: 34dp; }
.uw .ut { display: block; flex: 1; font-size: 14dp; font-weight: bold; color: #eef2f8; white-space: nowrap; }
.uw .uk { display: block; margin-right: 10dp; font-size: 11.5dp; color: #7e889a; }
.uw .ux { display: block; position: relative; flex: none; width: 22dp; height: 22dp; border-radius: 5dp; }
.uw .ux:hover { background-color: #ffffff14; }
.uw .ux .cxa, .uw .ux .cxb { display: block; position: absolute; left: 5dp; top: 10dp; width: 12dp; height: 1.6dp;
      background-color: #9aa3b5; }
.uw .ux .cxa { transform: rotate(45deg); }
.uw .ux .cxb { transform: rotate(-45deg); }
.uw .ux:hover .cxa, .uw .ux:hover .cxb { background-color: #eef2f8; }
.uw .ubody { display: flex; flex-direction: row; flex: 1; }
.uw .vt { display: flex; flex-direction: column; flex: none; width: 26dp; margin-right: 6dp; }
.uw .vb { display: block; position: relative; height: 62dp; margin-bottom: 4dp; border-radius: 6dp;
      border: 1dp #ffffff12; background-color: #ffffff08; }
.uw .vb:hover { background-color: #ffffff12; }
.uw .vb.on { border-color: #e6cb8a; background-color: #e6cb8a1f; }
.uw .vb .vl { display: block; position: absolute; left: -18dp; top: 22dp; width: 60dp; height: 16dp; font-size: 11dp;
      line-height: 16dp; text-align: center; color: #9aa3b5; white-space: nowrap; transform: rotate(-90deg); }
.uw .vb.on .vl { color: #e6cb8a; }
.uw .umain { display: flex; flex-direction: column; flex: 1; }
.uw .uhint { display: block; flex: none; padding: 5dp 2dp 3dp 2dp; font-size: 11dp; color: #7e889a;
      white-space: nowrap; overflow: hidden; }
.uw .uft { display: flex; flex-direction: row; align-items: center; flex: none; height: 26dp;
      border-top: 1dp #ffffff12; }
.uw .uwt { display: block; flex: none; margin-right: 8dp; font-size: 12dp; color: #cfd3dc; }
.uw .ubar { display: block; position: relative; flex: none; width: 60dp; height: 5dp; border-radius: 3dp;
      background-color: #ffffff17; }
.uw .ufill { display: block; height: 100%; border-radius: 3dp; background-color: #5fd08a; }
.uw .ufill.warn { background-color: #f0b46a; }
.uw .ufill.full { background-color: #e5534b; }
.uw .uz { display: block; flex: 1; text-align: right; font-size: 12.5dp; color: #e6cb8a; }
.uw .ub { display: inline-block; padding: 5dp 12dp; border-radius: 7dp; border: 1dp #ffffff22; font-size: 12.5dp;
      color: #eceff5; }
.uw .ub:hover { background-color: #ffffff10; }
.uw .ub.main { background-color: #e6cb8a; border-color: #e6cb8a; color: #10141c; }
.uw .ub.main:hover { background-color: #f3c653; }
.uw .ub.danger { border-color: #e5534b; color: #ff8a80; }
.uw .ur { display: flex; flex-direction: row; align-items: center; height: 36dp; padding: 0 6dp; border-radius: 6dp; }
.uw .ur:hover { background-color: #ffffff0c; }
.uw .ur .ui { display: block; flex: none; width: 28dp; height: 28dp; margin-right: 8dp; }
.uw .ur .un { display: block; flex: 1; font-size: 12.5dp; color: #eef2f8; white-space: nowrap; overflow: hidden; }
.uw .ur .uc { display: block; font-size: 11dp; color: #9aa3b5; }
.uw .ur .up { display: block; flex: none; margin-left: 8dp; font-size: 12.5dp; color: #e6cb8a; }
.uw .ur .uq { display: flex; flex-direction: row; align-items: center; flex: none; margin-left: 8dp; }
)";

}  // namespace

const char* builtInCss() { return kTheme; }

}  // namespace uagfx::uitheme
