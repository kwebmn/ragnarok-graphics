#include "core/checks_now.hpp"

#include <algorithm>
#include <functional>
#include <sstream>

namespace uagfx::checksnow {

const std::vector<Check>& all() {
    static const std::vector<Check> list = {
        // 3.0.24-beta.158 (6.12, the owner's «давай» to my offer to cut it to what is still open): 156
        // checks cut to 29 - out the ones seen working (in the game, over MCP, by his logs or his word), the ones a
        // later beta redid, the windows he uses every day in the dark theme and two released in 3.0.23; the small ones
        // of one place merged into one card each
        // 3.0.25-beta.15 (the owner 10.12 «слабый снег на карте, то есть оно все не такое белое как должно быть. при
        // загрузке кстати более белее и потом становится серее», the winter page's 1-4 «давай», 5-6 «сразу», 9 «да»,
        // 10 «добавить»). 3.0.25-beta.14's sakura card out: seen working over MCP 9.12
        // 3.0.25-beta.16 (the desktop check of .15 10.12 over MCP: the snow white, its colour past the mock-up's -
        // Geffen's bluer than Lutie's own; the field roads' steps, Geffen's dark spots): the .15 card redone for .16
        // 3.0.25-beta.17 (the desktop check of .16 10.12 over MCP: the colours as the mock-up's, Geffen's spots gone;
        // the field roads' edge still in the tiles' steps, a road a tile wide in pieces): the card moved to .17
        // 3.0.25-beta.22 (RO Classic+ 4 and 3 of the owner's pick 10.12, each its own switch): the kills for all time
        // on the target's card; «Колекція» - the cards and pets the account held, the kills
        // 3.0.25-beta.23 (RO Classic+ 7 of the owner's pick 10.12, each its own switch): the chances as the server
        // counts them - the refine in the tips and Equipment, taming on the target's card, Pharmacy's making list
        // 3.0.25-beta.24 (RO Classic+ 5 and 6 of the owner's pick 10.12, each its own switch): Smart Cast; the party
        // panel's buffs - all as before, the character's own with seconds, none
        // 3.0.25-beta.27 (a player via the owner 10.12: «если на вендинге есть одинаковые итемы в продаже, то когда
        // чел тянит одну штуку, то в корзину перетягиваются все такие же»): «Лавка»'s purchase by each thing's place
        // 3.0.25-beta.28 (R-WVP27C «дуже довго почалось прогружати склад»; the tester's log 10.12: 123 icons over
        // 12.0 s for 289.5 ms of reading): the icons put off by the read budget read ahead a few a frame
        // 3.0.25-beta.29 (R-3GTWBA «в воздухе висит чтото», malangdo on .155: the ship's node left to the renderer,
        // which had none of it): the frame's nodes the renderer has none of named to the driver - the game draws them
        // 3.0.25-beta.30-.34's Hugel rim card out: seen working over MCP 11.12 (the owner's desktop)
        // 3.0.25-beta.36: the look as the mock-up's (the .35 check over the MCP 11.12); 3.0.25-beta.37: narrower;
        // 3.0.25-beta.38: white at every wall's foot (the .37 check: faint) - by the distance from it, as the mock-up
        // 3.0.25-beta.39 (the .38 check over the MCP 11.12): the roads' banks and step, the ripples as the mock-up's;
        // the window's size after an update (the desktop's first start came up 1024 x 768 real pixels at 175 %)
        // 3.0.25-beta.40 (the .39 check): the roads' floor in the shade, wider banks; the ripples whatever the sun
        // 3.0.25-beta.35 (the owner 11.12 on the drifts page /docs/snow-drifts/: «рандомно ... где-то много, где-то
        // мало», a slider too; the posts «да»; the trees, rocks and cliffs «делаем»; the road «опционально»; the
        // ripples «надо»; the height «чтобы менялась»)
        // 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): no snow of ours on Lutie's tree - its own and
        // the copy on Prontera's square; the birds pecking on the ground gone («утки ... убери»)
        // 3.0.25-beta.42's footprints by gait card out: seen working over MCP 11.12 on the owner's desktop, Direct3D
        // 12 and 11 (the lunatics' dents, the fabres' furrows; the hornets and the creamies nothing)
        // 3.0.25-beta.43 (the owner 11.12 «делай 1,2,3» to the .42 check's findings): payon's south river's end in
        // the 3D view - the band's lid at the bed's height and in its picture; no splashes from steps on dry ground
        // 3.0.25-beta.44 (the owner 11.12 on the ripples a map showed with going a few seconds later, «прикольно»:
        // «1», «и 2», «делай»): the ripples on the roads too, their own box; the ripples waiting for the map's cells
        // 3.0.25-beta.44/.45's road ripples card out: seen over the MCP 11.12 on the owner's desktop (3.0.25-beta.45,
        // Direct3D 12, Prontera 156,96): with the box off no ripples on the streets at any moment of the entry (their
        // share -0.39 -> 0.01 as the roads came, .44's +0.11 at 4.2 s gone); with it on as .44's - they come with the
        // roads and stay
        // 3.0.26-beta.2 (the testers' doc 13.12: «в чаті гі общаємось, а вкладка ГІ пуста, тіки в Усі»; «в пустий
        // чат ... нажати пробел реагує якесь НПЦ»): the guild's words as the guild's; Space's action off by default
        // 3.0.26-beta.26 (R-84HRND, the owner 14.12 «делай»): a drop after the game's loop stood - the drop's report
        // says what the pause was (core/net_trail sleptMs/wholeMs/stoodAt)
        {"drop_pause_26b26", "3.0.26-beta.26", "",
         {"A drop after a long pause says what it was", "Розрив після довгої паузи каже, що це було",
          "Разрыв после долгой паузы говорит, что это было"},
         {"On a map, put the computer to sleep for two minutes, then wake it: the server has dropped the game by then, "
          "and its automatic drop report (and uaro-graphics.log, «net trail: the game's loop stood») says «the "
          "computer asleep N s of it». Awake: Resource Monitor → CPU → right-click uaRO.exe → «Suspend Process», two "
          "minutes, then «Resume Process» - it says «the whole game stood». A pause of the game's thread alone - "
          "where it stood.",
          "На карті відправте комп'ютер у сон на дві хвилини й розбудіть: сервер на той час уже відключить гру, і "
          "автоматичний звіт про розрив (і uaro-graphics.log, «net trail: the game's loop stood») скаже «З цієї паузи "
          "комп'ютер спав …». Без сну: Монітор ресурсів → ЦП → правою кнопкою на uaRO.exe → «Призупинити процес», "
          "дві хвилини, потім «Відновити процес» — скаже «Стояла вся гра, усі її потоки». Якщо стояв лише потік "
          "гри — скаже, де саме.",
          "На карте отправьте компьютер в сон на две минуты и разбудите: сервер к тому времени уже отключит игру, и "
          "автоматический отчёт о разрыве (и uaro-graphics.log, «net trail: the game's loop stood») скажет «З цієї "
          "паузи комп'ютер спав …». Без сна: Монитор ресурсов → ЦП → правой кнопкой на uaRO.exe → «Приостановить "
          "процесс», две минуты, затем «Возобновить процесс» — скажет «Стояла вся гра, усі її потоки». Если стоял "
          "только поток игры — скажет, где именно."}},
        // 3.0.26-beta.25 (R-USV3X7, 14.12: «в описании на хотбаре кажется не все описание влезло в темный фон»): a
        // skill's tip on the bar - its third line (the wheel's level) was left under the two-line dark box
        {"bar_tip_26b25", "3.0.26-beta.25", "",
         {"The bar's tip holds all its lines", "Підказка панелі вміщає всі рядки",
          "Подсказка панели вмещает все строки"},
         {"Point at a skill on the bar learned past level 1 (Improve Concentration, Double Strafe...): the tip's dark "
          "box holds all three lines, the third «wheel — level (1–N)» too (before - that one under the box). The bar "
          "at the top or at the bottom of the screen alike.",
          "Наведіть на навичку на панелі, вивчену вище 1-го рівня (Improve Concentration, Double Strafe…): темна "
          "підкладка підказки вміщає всі три рядки, і третій «колесо — рівень (1–N)» теж (раніше — він під "
          "підкладкою). Панель угорі чи внизу екрана — однаково.",
          "Наведите на навык на панели, изученный выше 1-го уровня (Improve Concentration, Double Strafe…): тёмная "
          "подложка подсказки вмещает все три строки, и третью «колесо — уровень (1–N)» тоже (раньше — она под "
          "подложкой). Панель вверху или внизу экрана — одинаково."}},
        // 3.0.26-beta.24 (the owner 14.12: «когда делаю обкаст в пронтере через блесинг мастера то асумтио не
        // видно»): the NPC sends the skill's cast before its status, and the game takes the glow off as the status
        // comes on (core/assumptio_exe) - kept now, one at most
        {"assumptio_npc_26b24", "3.0.26-beta.24", "effects.fix_assumptio_glow",
         {"Assumptio's glow from the Blessing Master", "Сяйво Assumptio від Blessing Master",
          "Свечение Assumptio от Blessing Master"},
         {"Take the buffs from the Blessing Master in Prontera: Assumptio's glow round the character stays while "
          "Assumptio lasts (before - its icon alone, no glow). A Priest's Assumptio as before; cast again while it "
          "lasts - one glow, not two. uaro-graphics.log: «Assumptio: a glow kept as its status came on 1 time(s)». "
          "The way back - the switch on this card, or Alt+O → «Full» → «Picture» → «Game fixes», under «More» → "
          "«Assumptio's glow from buffer NPCs» off: as the game shows it.",
          "Візьміть бафи в Blessing Master у Пронтері: сяйво Assumptio навколо персонажа тримається, доки діє "
          "Assumptio (раніше — лише значок, без сяйва). Assumptio від Priest — як раніше; кинуте ще раз, поки діє, — "
          "одне сяйво, не два. uaro-graphics.log: «Assumptio: a glow kept as its status came on 1 time(s)». "
          "Повернути як було — перемикач на цій картці або Alt+O → «Повністю» → «Картинка» → «Виправлення гри», "
          "під «Додатково» → «Сяйво Assumptio від NPC-баферів» вимкнути: як у грі.",
          "Возьмите бафы у Blessing Master в Пронтере: свечение Assumptio вокруг персонажа держится, пока действует "
          "Assumptio (раньше — только значок, без свечения). Assumptio от Priest — как раньше; брошенное ещё раз, "
          "пока действует, — одно свечение, не два. uaro-graphics.log: «Assumptio: a glow kept as its status came on "
          "1 time(s)». Вернуть как было — переключатель на этой карточке или Alt+O → «Полностью» → «Картинка» → "
          "«Исправления игры», под «Дополнительно» → «Свечение Assumptio от NPC-баферов» выключить: как в игре."}},
        // 3.0.26-beta.24 (a player 14.12, passed on by the owner: «Item Appraisal ... can't be placed on the
        // hotbar»): the bar's own drop wanted the skill's SP not 0 too (core/skill_sp_gate_exe, its three last sites)
        {"skill_drop_26b24", "3.0.26-beta.24", "",
         {"Item Appraisal and Prepare Potion go onto the bar", "Item Appraisal і Prepare Potion кладуться на панель",
          "Item Appraisal и Prepare Potion кладутся на панель"},
         {"A Merchant drags Item Appraisal (an Alchemist - Prepare Potion) from the skills window (Alt+S) onto the "
          "bar: it stays there, and its key uses it (before - let go, nothing came onto the bar). Other skills, a "
          "homunculus's and a mercenary's go onto the bar as before; a passive skill still does not. "
          "uaro-graphics.log: «skills at 0 SP: ... put on the bar too».",
          "Торговець перетягує Item Appraisal (алхімік — Prepare Potion) з вікна навичок (Alt+S) на панель: навичка "
          "там лишається, і її клавіша її застосовує (раніше — відпустили, і на панель нічого не лягало). Інші "
          "навички, навички гомункула й найманця кладуться як раніше; пасивна — як і раніше, ні. uaro-graphics.log: "
          "«skills at 0 SP: ... put on the bar too».",
          "Торговец перетаскивает Item Appraisal (алхимик — Prepare Potion) из окна навыков (Alt+S) на панель: навык "
          "там остаётся, и его клавиша его применяет (раньше — отпустили, и на панель ничего не ложилось). Другие "
          "навыки, навыки гомункула и наёмника кладутся как раньше; пассивный — по-прежнему нет. uaro-graphics.log: "
          "«skills at 0 SP: ... put on the bar too»."}},
        // 3.0.26-beta.23 (the owner 14.12: «давай» - on by default; then, beta.22's light blue seen: «хотя давай
        // золотой на снегу», «синий не очень»): Assumptio on the winter's snow gold again and on by default - on once
        // for every install (settings::seasonHaloOnce); beta.22's light blue card out. Seen over the MCP 14.12 18:48
        // (Direct3D 12, prt_fild08 179,374): the desktop's ini [effects] season_halo = 0 before the update, 1 with
        // [utility] season_halo_on = 1 after it - the settings app's start did it; the ring gold on the snow
        {"season_halo_26b23", "3.0.26-beta.23", "effects.season_halo",
         {"Assumptio in gold on the winter's snow - on by default", "Assumptio золотом на зимовому снігу — увімкнено",
          "Assumptio золотом на зимнем снегу — включено"},
         {"On by default now, and turned on once for those who had it off (uaro-graphics.log: «settings: Assumptio in "
          "gold on the snow on once (3.0.26-beta.23)»). A character under Assumptio on a field where the winter's snow "
          "lies: the glow round the body is gold and seen on the snow (in beta.22 light blue). On the grass and in "
          "houses as before. The way back - the switch on this card, or Alt+O → «Picture» → «Day, night and "
          "seasons» → «Seasons on the map», «In detail · N ›» → «Assumptio in gold on the snow» off: white, as the "
          "game draws it. uaro-graphics.log: «Assumptio: an actor's frame added as light over the winter's snow - "
          "laid over in gold».",
          "Тепер увімкнено за замовчуванням і один раз увімкнено тим, у кого було вимкнено (uaro-graphics.log: "
          "«settings: Assumptio in gold on the snow on once (3.0.26-beta.23)»). Персонаж під Assumptio на полі, де "
          "лежить зимовий сніг: сяйво навколо тіла золоте і його видно на снігу (у beta.22 було блакитне). На траві "
          "й у будинках — як раніше. Повернути як було — перемикач на цій картці або Alt+O → «Картинка» → «День, ніч "
          "і пори року» → «Пори року на карті», «Детально · N ›» → «Assumptio золотом на снігу» вимкнути: біле, як у "
          "грі. uaro-graphics.log: «Assumptio: an actor's frame added as light over the winter's snow - laid over in "
          "gold».",
          "Теперь включено по умолчанию и один раз включено тем, у кого было выключено (uaro-graphics.log: "
          "«settings: Assumptio in gold on the snow on once (3.0.26-beta.23)»). Персонаж под Assumptio на поле, где "
          "лежит зимний снег: свечение вокруг тела золотое и его видно на снегу (в beta.22 было голубое). На траве и "
          "в домах — как раньше. Вернуть как было — переключатель на этой карточке или Alt+O → «Картинка» → «День, "
          "ночь и времена года» → «Времена года на карте», «Подробно · N ›» → «Assumptio золотом на снегу» "
          "выключить: белое, как в игре. uaro-graphics.log: «Assumptio: an actor's frame added as light over the "
          "winter's snow - laid over in gold»."}},
        // 3.0.26-beta.21 (the owner 14.12 «делаем»): minimised on the mains 10 frames a second ([frames] save_power).
        // 3.0.26-beta.22: its log line the models' (a line a game frame), not uaui's «in 10 s N frames» - that one
        // counts uaUI's layers drawn (the beta.21 check 14.12: 1200 in 10 s at 60 frames a second, a window open).
        // Seen over the MCP 14.12 18:22-18:32 (3.0.26-beta.22, Direct3D 12, prt_fild08, minimised 9 minutes): 1075
        // frames each 30 s while the MCP drove it, 265 after (the 100 ms nap and the game's own frame - some 9 a
        // second); the game's thread 7-10 % of a core -> 2-4 %
        {"minimised_fps_26b21", "3.0.26-beta.21", "",
         {"The game minimised: 10 frames a second", "Згорнута гра: 10 кадрів на секунду",
          "Свёрнутая игра: 10 кадров в секунду"},
         {"Minimise the game (its «_» button or Win+D) for a few minutes, then open it again. Whispers, the party's "
          "and the trade's notices come as before; opened, the game moves at once. uaro-graphics.log while it is "
          "minimised on a field or in a town: «models: ... in N frames» each 30 s - N some 265 (were some 1075), "
          "the card quieter still. Alt+O → «Speed and screen» → «Frames» → «Save power in the background» off: as "
          "before.",
          "Згорніть гру (її кнопка «_» або Win+D) на кілька хвилин, потім відкрийте знову. Шепіт, сповіщення групи й "
          "обміну приходять як раніше; відкрита гра рухається одразу. uaro-graphics.log, поки гра згорнута на полі "
          "чи в місті: «models: ... in N frames» кожні 30 с — N близько 265 (було близько 1075), відеокарта ще "
          "тихіша. Alt+O → «Швидкість і екран» → «Кадри» → «Економити енергію у фоні» вимкнено: як раніше.",
          "Сверните игру (её кнопка «_» или Win+D) на несколько минут, затем откройте снова. Шёпот, уведомления "
          "группы и обмена приходят как раньше; открытая игра движется сразу. uaro-graphics.log, пока игра свёрнута "
          "на поле или в городе: «models: ... in N frames» каждые 30 с — N около 265 (было около 1075), видеокарта "
          "ещё тише. Alt+O → «Скорость и экран» → «Кадры» → «Экономить энергию в фоне» выключено: как раньше."}},
        // 3.0.26-beta.21 (the beta.20 check 14.12, prt_fild08 179,374 on both renderers): the snowdrifts' snow up a
        // wall's foot in upright streaks - each column lit by the one ground pixel under it. 3.0.26-beta.22: its path
        // through «Seasons on the map»'s «In detail» (effects_layout: a part of effects.seasons), its switch on the
        // card; seen over the MCP 14.12 18:02 (Direct3D 12, prt_fild08 179,374): the thin streaks gone - the band's
        // step from a pixel to the next 7.0 -> 3.2 (the open snow's 2)
        {"wall_snow_26b21", "3.0.26-beta.21", "effects.season_snowdrifts",
         {"The snow at the walls' feet without streaks", "Сніг біля підніжжя стін без смуг",
          "Снег у подножия стен без полос"},
         {"In winter, on a field or in a town by a house's or a wall's foot, with the switch on this card (Alt+O → "
          "«Picture» → «Day, night and seasons» → «Seasons on the map», «In detail · N ›» → «Snowdrifts by walls and "
          "trees») on: the snow climbing the wall's foot is smooth, as the snow on the ground beside it - no thin "
          "upright streaks, light and grey by turns, across it.",
          "Узимку на полі чи в місті біля підніжжя будинку або стіни, з перемикачем на цій картці (Alt+O → "
          "«Картинка» → «День, ніч і пори року» → «Пори року на карті», «Детально · N ›» → «Замети біля стін і "
          "дерев») увімкненим: сніг, що піднімається на підніжжя стіни, гладкий, як сніг на землі поруч, — без тонких "
          "вертикальних смуг, світлих і сірих по черзі.",
          "Зимой на поле или в городе у подножия дома или стены, с переключателем на этой карточке (Alt+O → "
          "«Картинка» → «День, ночь и времена года» → «Времена года на карте», «Подробно · N ›» → «Сугробы у стен и "
          "деревьев») включённым: снег, поднимающийся на подножие стены, гладкий, как снег на земле рядом, — без "
          "тонких вертикальных полос, светлых и серых по очереди."}},
        // 3.0.26-beta.20 (the owner 14.12: «если игра долго в фоне начинает гудеть видеокарта», «когда открываю с
        // фона игру она какбы лагает и потом отлагивает»; the owner's log: the minimised frames' model list kept)
        {"background_gpu_26b20", "3.0.26-beta.20", "",
         {"The game minimised: the card rests, the way back without a lag",
          "Гра згорнута: відеокарта відпочиває, повернення без лагу",
          "Игра свёрнута: видеокарта отдыхает, возвращение без лага"},
         {"On a field or in a town, minimise the game (its «_» button or Win+D) for 5-10 minutes, then open it again. "
          "While it is minimised the card is quiet - no hum, the Task Manager's GPU for uaRO near 0 %; opened, the "
          "game moves at once, with no lag of a few seconds. Before, the card worked the harder the longer the game "
          "stayed minimised. uaro-graphics.log after the return: «render64: game models: drawn by us in ... pictures "
          "- ... triangles a picture, N nodes» - N as small as before minimising, not thousands; no «the game's "
          "thread: stood still» right after «the game's window is back».",
          "На полі чи в місті згорніть гру (її кнопка «_» або Win+D) на 5-10 хвилин, потім відкрийте знову. Поки гра "
          "згорнута, відеокарта тиха — не гуде, у Диспетчері завдань GPU для uaRO близько 0 %; відкрита гра рухається "
          "одразу, без лагу на кілька секунд. Раніше відеокарта працювала тим сильніше, чим довше гра була згорнута. "
          "uaro-graphics.log після повернення: «render64: game models: drawn by us in ... pictures - ... triangles a "
          "picture, N nodes» — N таке ж мале, як до згортання, не тисячі; немає «the game's thread: stood still» "
          "одразу після «the game's window is back».",
          "На поле или в городе сверните игру (её кнопка «_» или Win+D) на 5-10 минут, затем откройте снова. Пока "
          "игра свёрнута, видеокарта тихая — не гудит, в Диспетчере задач GPU для uaRO около 0 %; открытая игра "
          "движется сразу, без лага на несколько секунд. Раньше видеокарта работала тем сильнее, чем дольше игра была "
          "свёрнута. uaro-graphics.log после возвращения: «render64: game models: drawn by us in ... pictures - ... "
          "triangles a picture, N nodes» — N такое же маленькое, как до сворачивания, не тысячи; нет «the game's "
          "thread: stood still» сразу после «the game's window is back»."}},
        // 3.0.26-beta.20 (R-WCCPRM: Magnum Break's rays white with HDR on): HDR's brightest places by a slider
        {"hdr_highlights_26b20", "3.0.26-beta.20", "",
         {"HDR: the brightest places' slider", "HDR: повзунок найсвітліших місць",
          "HDR: ползунок самых светлых мест"},
         {"On a monitor with Windows' HDR on and HDR on in the game (the settings program: «Main» → «HDR», after a "
          "restart): Alt+O → «Speed and screen» → «Screen» → «Brightest places in HDR». At 100 % the fires and the "
          "skills' flashes are as before - up to twice white; at 0 % none of them brighter than white, the rest of "
          "the picture the same. Applies at once. uaro-graphics.log: «settings: uaro-graphics.ini changed: "
          "hdr_highlights 100 -> 0».",
          "На моніторі з увімкненим HDR у Windows і з HDR у грі (програма налаштувань: «Головне» → «HDR», після "
          "перезапуску): Alt+O → «Швидкість і екран» → «Екран» → «Найсвітліші місця в HDR». На 100 % вогні й спалахи "
          "вмінь — як раніше, до двох білих; на 0 % жоден не яскравіший за білий, решта картинки та сама. Діє одразу. "
          "uaro-graphics.log: «settings: uaro-graphics.ini changed: hdr_highlights 100 -> 0».",
          "На мониторе с включённым HDR в Windows и с HDR в игре (программа настроек: «Главное» → «HDR», после "
          "перезапуска): Alt+O → «Скорость и экран» → «Экран» → «Самые светлые места в HDR». На 100 % огни и вспышки "
          "умений — как раньше, до двух белых; на 0 % ни одна не ярче белого, остальная картинка та же. Действует "
          "сразу. uaro-graphics.log: «settings: uaro-graphics.ini changed: hdr_highlights 100 -> 0»."}},
        {"chat_guild_26b2", "3.0.26-beta.2", "interface.chat",
         {"The guild's words in the chat's «Guild»",
          "Слова гільдії у вкладці чату «Гільдія»",
          "Слова гильдии во вкладке чата «Гильдия»"},
         {"A character in a guild, the new chat on: a guildmate's words and your own to the guild (Tab in the chat "
          "line until the channel is the guild's, then Enter) come as «[Guild] Name: words» in the guild's colour, in "
          "«All» and in «Guild». Before they came as the game's own lines - «Guild» stayed empty. «Party» and "
          "«Whisper» as before.",
          "Персонаж у гільдії, новий чат увімкнено: слова гільдійця і ваші в гільдію (Tab у рядку чату, доки канал не "
          "стане гільдійським, потім Enter) приходять як «[Гільдія] Ім'я: слова» кольором гільдії — в «Усі» і в "
          "«Гільдія». Раніше вони приходили як власні рядки гри — «Гільдія» лишалася порожньою. «Група» і «Шепіт» — "
          "як раніше.",
          "Персонаж в гильдии, новый чат включён: слова согильдийца и ваши в гильдию (Tab в строке чата, пока канал "
          "не станет гильдейским, затем Enter) приходят как «[Гильдия] Имя: слова» цветом гильдии — во «Все» и в "
          "«Гильдия». Раньше они приходили как собственные строки игры — «Гильдия» оставалась пустой. «Группа» и "
          "«Шёпот» — как раньше."}},
        {"space_types_26b2", "3.0.26-beta.2", "",
         {"Space in the empty chat line types",
          "Пробіл у порожньому рядку чату пише",
          "Пробел в пустой строке чата пишет"},
         {"Without the walk mode, in a town beside an NPC: send a line in the chat, then press Space with the line "
          "empty - a space goes into the line; no talk with the NPC, no walk to it. «Space acts» (Alt+O → «Controls» "
          "→ «Keys») is now off by default; switched on, Space with the empty line acts again - uaro-graphics.log "
          "«keys: Space acts on MAP ...». In the walk mode (`) Space attacks as before.",
          "Без режиму ходьби, у місті біля NPC: надішліть рядок у чат, потім натисніть пробіл, коли рядок порожній, — "
          "у рядок іде пробіл; ні розмови з NPC, ні ходу до нього. «Пробіл — дія» (Alt+O → «Керування» → «Клавіші») "
          "тепер типово вимкнено; увімкнений — пробіл у порожньому рядку знову діє, у uaro-graphics.log «keys: Space "
          "acts on MAP ...». У режимі ходьби (`) пробіл б'є, як і раніше.",
          "Без режима ходьбы, в городе рядом с NPC: отправьте строку в чат, затем нажмите пробел, когда строка пуста, "
          "— в строку идёт пробел; ни разговора с NPC, ни хода к нему. «Пробел — действие» (Alt+O → «Управление» → "
          "«Клавиши») теперь по умолчанию выключен; включённый — пробел в пустой строке снова действует, в "
          "uaro-graphics.log «keys: Space acts on MAP ...». В режиме ходьбы (`) пробел бьёт, как и раньше."}},
        // 3.0.26-beta.3 (the chat's way B, approved 13.12 - «Б», «стрелки работают в чате когда там курсор»,
        // «следующий канал»): the chat's own line, one owner of the keys
        {"chat_own_line_26b3", "3.0.26-beta.3", "interface.chat_own_line",
         {"The chat's own line: the caret decides",
          "Власний рядок чату: курсор вирішує",
          "Собственная строка чата: курсор решает"},
         {"The new chat on. 1) Type a letter anywhere in the world - it goes into the chat's line and the caret "
          "blinks; ← → move it, ↑ ↓ bring the lines sent before. 2) Click the world (or Esc) - the caret goes, the "
          "words stay; now the arrows walk (with «Walking with the arrows», Alt+O → «Controls» → «Keys»). A click "
          "in the line brings the caret back where you clicked. 3) Shift+arrows or the mouse choose words; Ctrl+A, "
          "Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z, Ctrl+← →. 4) Over 70 letters (up to 255) the line goes as several, cut "
          "between words; «N / 70» at its right. 5) Tab - the next channel, Ctrl+Enter - to the party, «/w Name "
          "words» and «/r» as before. 6) The game's battle mode: Enter opens and closes the typing as before. The pad's "
          "keyboard types into the same line. uaro-graphics.log: «chat: the own line sent». Off: Alt+O → "
          "«Interface» → «Chat» → «The chat's own input line» - the game's field as before.",
          "Новий чат увімкнено. 1) Наберіть літеру будь-де у світі — вона йде в рядок чату, курсор блимає; ← → "
          "водять його, ↑ ↓ повертають надіслані рядки. 2) Клацніть по світу (або Esc) — курсора немає, слова "
          "лишаються; тепер стрілки ведуть персонажа (з «Ходьба стрілками», Alt+O → «Керування» → «Клавіші»). "
          "Клацання в рядку повертає курсор туди, де клацнули. 3) Shift+стрілки або миша виділяють слова; Ctrl+A, "
          "Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z, Ctrl+← →. 4) Понад 70 літер (до 255) рядок іде кількома, розрізаний між "
          "словами; праворуч «N / 70». 5) Tab — наступний канал, Ctrl+Enter — у групу, «/w Ім'я слова» і «/r» — як "
          "раніше. 6) Бойовий режим гри: Enter відкриває й закриває набір, як раніше. Клавіатура геймпада пише в той "
          "самий рядок. uaro-graphics.log: «chat: the own line sent». Вимкнути: Alt+O → «Інтерфейс» → «Чат» → "
          "«Власний рядок введення чату» — поле гри, як раніше.",
          "Новый чат включён. 1) Наберите букву где угодно в мире — она идёт в строку чата, курсор мигает; ← → "
          "водят его, ↑ ↓ возвращают отправленные строки. 2) Щёлкните по миру (или Esc) — курсора нет, слова "
          "остаются; теперь стрелки ведут персонажа (с «Ходьба стрелками», Alt+O → «Управление» → «Клавиши»). "
          "Щелчок в строке возвращает курсор туда, где щёлкнули. 3) Shift+стрелки или мышь выделяют слова; Ctrl+A, "
          "Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z, Ctrl+← →. 4) Больше 70 букв (до 255) строка уходит несколькими, разрезанная "
          "между словами; справа «N / 70». 5) Tab — следующий канал, Ctrl+Enter — в группу, «/w Имя слова» и «/r» — "
          "как раньше. 6) Боевой режим игры: Enter открывает и закрывает набор, как раньше. Клавиатура геймпада "
          "пишет в ту же строку. uaro-graphics.log: «chat: the own line sent». Выключить: Alt+O → «Интерфейс» → "
          "«Чат» → «Собственная строка ввода чата» — поле игры, как раньше."}},
        // 3.0.26-beta.15 (the owner 13.12 on .14: «курсор в чате, хотя там и активный чат но полоска стала серенькой»)
        {"chat_name_keys_26b15", "3.0.26-beta.15", "interface.walk_mode",
         {"Walk mode: the chat's line white while the whisper's name field has the caret",
          "Режим ходьби: рядок чату білий, поки курсор у полі імені для шепоту",
          "Режим ходьбы: строка чата белая, пока курсор в поле имени для шёпота"},
         {"With «Walk mode (` key)» on and the classic chat, turn the channel chip at the chat's line to «Whisper» "
          "(click it until it says so): the caret blinks in the name field at the left. The line is white now, "
          "without «Walking · Enter: type», and the letters type the name. Back to «All»: the line grey again while "
          "the keys walk.",
          "З увімкненим «Режим ходьби (клавіша `)» і класичним чатом перемкніть чип каналу біля рядка на «Шепіт» "
          "(клацайте, доки не з'явиться): курсор блимає в полі імені ліворуч. Рядок тепер білий, без «Ходьба · Enter "
          "— писати», і літери пишуть ім'я. Назад на «Усі» — рядок знову сірий, поки клавіші ходять.",
          "С включённым «Режим ходьбы (клавиша `)» и классическим чатом переключите чип канала у строки на «Шёпот» "
          "(щёлкайте, пока не появится): курсор мигает в поле имени слева. Строка теперь белая, без «Ходьба · Enter "
          "— писать», и буквы пишут имя. Обратно на «Все» — строка снова серая, пока клавиши ходят."}},
        // 3.0.26-beta.13 (R-B3F24Y, R-QCJNUC: a quick restart's held entry stood still while the game was behind)
        {"entry_behind_26b13", "3.0.26-beta.13", "connection.entry_pause",
         {"Back into the game right after closing it, with the game behind other windows",
          "Знову в гру одразу після закриття, коли гра за іншими вікнами",
          "Снова в игру сразу после закрытия, когда игра за другими окнами"},
         {"Close the game on a map and start it again at once; enter with «Straight into the game» (or a "
          "character's «Enter»). The veil «Entering the game…» counts down up to half a minute - switch to another "
          "window (Alt+Tab) or minimise the game meanwhile. When the count ends, the character goes onto the map by "
          "itself, unseen - no «Disconnected from Server.» a minute on (uaro-graphics.log: «map entry: the "
          "character's selection sent» while the game is behind).",
          "Закрийте гру на карті й одразу запустіть знову; увійдіть через «Одразу в гру» (або «Увійти» персонажа). "
          "Завіса «Вхід у гру…» відлічує до пів хвилини — тим часом перейдіть в інше вікно (Alt+Tab) або згорніть "
          "гру. Коли відлік скінчиться, персонаж сам виходить на карту, навіть невидимо — без «Disconnected from "
          "Server.» за хвилину (uaro-graphics.log: «map entry: the character's selection sent», поки гра позаду).",
          "Закройте игру на карте и сразу запустите снова; войдите через «Сразу в игру» (или «Войти» персонажа). "
          "Завеса «Вход в игру…» отсчитывает до полуминуты — тем временем перейдите в другое окно (Alt+Tab) или "
          "сверните игру. Когда отсчёт кончится, персонаж сам выходит на карту, даже невидимо — без «Disconnected "
          "from Server.» через минуту (uaro-graphics.log: «map entry: the character's selection sent», пока игра "
          "позади)."}},
        // 3.0.26-beta.12 (the MCP check 13.12 of beta.11: in the walk mode the letters after a Shift+click walked)
        {"chat_put_walk_26b12", "3.0.26-beta.12", "",
         {"Walk mode: after a Shift+click on a thing the letters type into the chat",
          "Режим ходьби: після Shift+кліку по речі літери пишуться в чат",
          "Режим ходьбы: после Shift+клика по вещи буквы пишутся в чат"},
         {"With «Walk mode (` key)» on, open «Items» (Alt+E) and Shift+click a thing: its «[Name]» goes into the "
          "chat's line and the letters you press now type after it - the character does not walk. Enter sends the "
          "line, Esc clears it and the keys walk again (uaro-graphics.log: «keys: the walk mode's typing opened»).",
          "З увімкненим «Режим ходьби (клавіша `)» відкрийте «Речі» (Alt+E) і Shift+клікніть по речі: її «[Назва]» "
          "стає в рядок чату, і літери, які ви натискаєте далі, пишуться після неї — персонаж не йде. Enter надсилає "
          "рядок, Esc стирає його, і клавіші знову ведуть (uaro-graphics.log: «keys: the walk mode's typing opened»).",
          "С включённым «Режим ходьбы (клавиша `)» откройте «Вещи» (Alt+E) и Shift+кликните по вещи: её «[Название]» "
          "встаёт в строку чата, и буквы, которые вы нажимаете дальше, пишутся после неё — персонаж не идёт. Enter "
          "отправляет строку, Esc стирает её, и клавиши снова ведут (uaro-graphics.log: «keys: the walk mode's "
          "typing opened»)."}},
        // 3.0.26-beta.10 (the MCP check 13.12 of beta.9: a drag over the chat's rows moved its window)
        {"chat_drag_26b10", "3.0.26-beta.10", "",
         {"Chat: a drag over the rows chooses words, the tabs move the window",
          "Чат: перетягування по рядках виділяє слова, вікно — за вкладки",
          "Чат: перетаскивание по строкам выделяет слова, окно — за вкладки"},
         {"Press on the chat's rows and drag: the words get chosen, the window stays; Ctrl+C copies them "
          "(uaro-graphics.log: «chat: words chosen in the rows by the mouse», «chat: the chosen words copied»). Drag "
          "the chat by its tabs or its frame: the window moves as before. The first times the pointer is over the rows "
          "a hint line says both.",
          "Натисніть на рядки чату й потягніть: слова виділяються, вікно стоїть; Ctrl+C копіює їх (uaro-graphics.log: "
          "«chat: words chosen in the rows by the mouse», «chat: the chosen words copied»). Потягніть чат за "
          "вкладки чи рамку: вікно пересувається, як раніше. Перші рази, коли вказівник над рядками, рядок підказки "
          "каже про обидва.",
          "Нажмите на строки чата и потяните: слова выделяются, окно стоит; Ctrl+C копирует их (uaro-graphics.log: "
          "«chat: words chosen in the rows by the mouse», «chat: the chosen words copied»). Потяните чат за "
          "вкладки или рамку: окно передвигается, как раньше. Первые разы, когда указатель над строками, строка "
          "подсказки говорит об обоих."}},
        // 3.0.26-beta.9 (the MCP check 13.12 of beta.8)
        {"chat_option_26b9", "3.0.26-beta.9", "",
         {"Chat: the events' one row switch at once, the no-guild line",
          "Чат: перемикач подій одним рядком одразу, рядок без гільдії",
          "Чат: переключатель событий одной строкой сразу, строка без гильдии"},
         {"1) Kill a monster or two, then Alt+O → «Interface» → «Chat» → «Events as one faint row each» on: in "
          "«All» the experience and the kills turn faint at once, not with the next line; off - their colours back "
          "at once. 2) With no guild, words in the chat line and Alt+Enter: «You are not in a guild - the line was "
          "not sent», the channel as it was (no more «the channel is «All» again»); Ctrl+Enter with no party likewise.",
          "1) Убийте одного-двох монстрів, потім Alt+O → «Інтерфейс» → «Чат» → «Події одним блідим рядком» увімкніть: "
          "в «Усі» досвід і вбивства блякнуть одразу, а не з наступним рядком; вимкніть — кольори повертаються одразу. "
          "2) Без гільдії, зі словами в рядку чату — Alt+Enter: «Ви не в гільдії — рядок не надіслано», канал як був "
          "(без «канал знову «Усі»»); Ctrl+Enter без групи так само.",
          "1) Убейте одного-двух монстров, затем Alt+O → «Интерфейс» → «Чат» → «События одной бледной строкой» "
          "включите: во «Все» опыт и убийства бледнеют сразу, а не со следующей строкой; выключите — цвета "
          "возвращаются сразу. 2) Без гильдии, со словами в строке чата — Alt+Enter: «Вы не в гильдии — строка не "
          "отправлена», канал как был (без «канал снова «Все»»); Ctrl+Enter без группы так же."}},
        // 3.0.26-beta.8 (the owner 13.12: «коли батлмод включений пробіл чат активує»; players: «перестало працювати
        // альт + ентер»; «тексти системних повідомлень не видно, там експа, получені речі»)
        {"chat_keys_26b8", "3.0.26-beta.8", "",
         {"Chat: Space in the battle mode, Alt+Enter to the guild, the experience and the loot",
          "Чат: пробіл у режимі бою, Alt+Enter у гільдію, досвід і здобич",
          "Чат: пробел в режиме боя, Alt+Enter в гильдию, опыт и добыча"},
         {"1) /bm (the battle mode), the chat shut: Space opens nothing, the letters stay the skills; Enter opens the "
          "typing as before. uaro-graphics.log: «chat: Space kept». With «Space acts» on (Alt+O → «Controls» → "
          "«Keys») Space acts in the battle mode too. 2) Words in the chat line, Alt+Enter: they go to the guild, as "
          "the original's; with no guild a line says so and the words stay. uaro-graphics.log: «chat: the own line "
          "sent» with «to the guild». 3) Kill a monster and pick up its loot: in «All» the experience and the things "
          "picked up are whole lines in their own colours. The old way (a faint row each): Alt+O → «Interface» → "
          "«Chat» → «Events as one faint row each».",
          "1) /bm (режим бою), чат закритий: пробіл нічого не відкриває, літери лишаються скілами; Enter відкриває "
          "набір, як раніше. uaro-graphics.log: «chat: Space kept». З увімкненим «Пробіл — дія» (Alt+O → "
          "«Керування» → «Клавіші») пробіл діє і в режимі бою. 2) Слова в рядку чату, Alt+Enter: вони йдуть у "
          "гільдію, як в оригіналі; без гільдії рядок про це, а слова лишаються. uaro-graphics.log: «chat: the own "
          "line sent» з «to the guild». 3) Убийте монстра й підберіть здобич: в «Усі» досвід і підібрані речі — "
          "цілі рядки у своїх кольорах. Як було (блідий рядок кожне): Alt+O → «Інтерфейс» → «Чат» → «Події одним "
          "блідим рядком».",
          "1) /bm (режим боя), чат закрыт: пробел ничего не открывает, буквы остаются скилами; Enter открывает "
          "набор, как раньше. uaro-graphics.log: «chat: Space kept». С включённым «Пробел — действие» (Alt+O → "
          "«Управление» → «Клавиши») пробел действует и в режиме боя. 2) Слова в строке чата, Alt+Enter: они "
          "уходят в гильдию, как в оригинале; без гильдии строка об этом, а слова остаются. uaro-graphics.log: "
          "«chat: the own line sent» с «to the guild». 3) Убейте монстра и подберите добычу: во «Все» опыт и "
          "подобранные вещи — целые строки в своих цветах. Как было (бледная строка на каждое): Alt+O → "
          "«Интерфейс» → «Чат» → «События одной бледной строкой»."}},
        // 3.0.26-beta.7 (the chat's way B, stage 5b; the owner 13.12: the ten modern ones «надо»)
        {"chat_select_26b7", "3.0.26-beta.7", "",
         {"Chat: mouse selection, items, the name menu, the blocked list, after a teleport",
          "Чат: виділення мишею, предмети, меню імені, заблоковані, після телепорту",
          "Чат: выделение мышью, предметы, меню имени, заблокированные, после телепорта"},
         {"1) Hold the left button on the chat's lines and drag over two lines: the words light up; Ctrl+C, then "
          "paste anywhere - the same words, each line on its own. A click on a name without moving still whispers to "
          "it. uaro-graphics.log: «chat: the chosen words copied». 2) Alt+E, Shift+click a thing (no storage or cart "
          "open): «[Name]» at the end of the chat line, a link once sent. 3) Right click a name: «Invite to the "
          "party» and «Add as a friend» work (the game answers as usual). 4) The gear on «All» → «Blocked…»: the "
          "names you refused with /ex, the list not repeated in the chat; «Unblock» - the name leaves the list. 5) "
          "The name menu over the lines: no line's words show through it. 6) In the battle mode (/bm) hold Enter "
          "through a warper's talk to its teleport: on the new map the letters are the skills, the chat stays shut; "
          "a Fly Wing likewise; without /bm the arrows walk. uaro-graphics.log: «chat: Enter kept».",
          "1) Затисніть ліву кнопку на рядках чату й проведіть через два рядки: слова підсвічуються; Ctrl+C, потім "
          "вставте будь-де — ті самі слова, кожен рядок окремо. Клік по імені без руху, як і раніше, шепоче цій "
          "людині. uaro-graphics.log: «chat: the chosen words copied». 2) Alt+E, Shift+клік по предмету (склад і "
          "візок закрито): «[Назва]» у кінці рядка чату, після надсилання — посилання. 3) Правий клік по імені: "
          "«Запросити в групу» й «Додати в друзі» працюють (гра відповідає, як завжди). 4) Шестірня на «Усі» → "
          "«Заблоковані…»: імена, яким ви закрили шепіт через /ex, а в чаті список не повторюється; «Розблокувати» — "
          "ім'я зникає зі списку. 5) Меню імені над рядками: слова рядків крізь нього не видно. 6) У режимі бою "
          "(/bm) тримайте Enter через розмову телепортиста до самого телепорту: на новій карті літери — скіли, чат "
          "закритий; з крилом так само; без /bm стрілки ведуть персонажа. uaro-graphics.log: «chat: Enter kept».",
          "1) Зажмите левую кнопку на строках чата и проведите через две строки: слова подсвечиваются; Ctrl+C, затем "
          "вставьте куда угодно — те же слова, каждая строка отдельно. Щелчок по имени без движения, как и раньше, "
          "шепчет этому человеку. uaro-graphics.log: «chat: the chosen words copied». 2) Alt+E, Shift+щелчок по "
          "предмету (склад и тележка закрыты): «[Название]» в конце строки чата, после отправки — ссылка. 3) Правый "
          "щелчок по имени: «Пригласить в группу» и «Добавить в друзья» работают (игра отвечает, как обычно). 4) "
          "Шестерёнка на «Все» → «Заблокированные…»: имена, которым вы закрыли шёпот через /ex, а в чате список не "
          "повторяется; «Разблокировать» — имя пропадает из списка. 5) Меню имени над строками: слова строк сквозь "
          "него не видны. 6) В режиме боя (/bm) держите Enter через разговор телепортиста до самого телепорта: на "
          "новой карте буквы — скилы, чат закрыт; с крылом так же; без /bm стрелки ведут персонажа. "
          "uaro-graphics.log: «chat: Enter kept»."}},
        // 3.0.26-beta.6 (the chat's way B, stage 5a; the owner 13.12: the ten modern ones «надо»)
        {"chat_tabs_26b6", "3.0.26-beta.6", "interface.chat_person_tabs",
         {"Whisper tabs, your name, new lines, times, own tabs",
          "Вкладки шепоту, ваше ім'я, нові рядки, час, свої вкладки",
          "Вкладки шёпота, ваше имя, новые строки, время, свои вкладки"},
         {"1) Someone whispers you: a tab with their name after «Whisper» (four at most, they never move), a number "
          "on it while unread. A click: their whispers alone, the line set to whisper them; a right click → «Close "
          "the tab». 2) Someone writes your character's name near, in the party or the guild: a gold mark left of the "
          "line and a soft chime (Alt+O → «Interface» → «Chat» → «Your name in the chat»: «A mark» - no sound). "
          "uaro-graphics.log: «chat: one's own name in another one's line - marked, a chime». 3) Scroll up and wait "
          "for new lines: the rows you read stay still, the pill at the bottom right says «N new ↓», a click takes "
          "you down. 4) Alt+O → «Interface» → «Chat» → «Times before the lines»: «14:32» before each line. 5) «+» "
          "after the tabs: «System», «Loot», «Announcements» - a tab with those lines alone, kept after a restart; a "
          "right click closes it.",
          "1) Вам шепочуть: після «Шепіт» з'являється вкладка з ім'ям (до чотирьох, вони не переставляються), на ній "
          "число, поки не прочитано. Клік — лише шепіт цієї людини, рядок уже шепоче їй; правий клік → «Закрити "
          "вкладку». 2) Хтось пише ім'я вашого персонажа поруч, у групі чи гільдії: золота риска ліворуч від рядка й "
          "тихий дзвіночок (Alt+O → «Інтерфейс» → «Чат» → «Ваше ім'я в чаті»: «Позначка» — без звуку). "
          "uaro-graphics.log: «chat: one's own name in another one's line - marked, a chime». 3) Прокрутіть угору й "
          "дочекайтеся нових рядків: прочитане не з'їжджає, праворуч унизу «N нових ↓», клік — донизу. 4) Alt+O → "
          "«Інтерфейс» → «Чат» → «Час перед рядками»: «14:32» перед кожним рядком. 5) «+» після вкладок: «Система», "
          "«Підібране», «Оголошення» — вкладка лише з такими рядками, лишається після перезапуску; правий клік "
          "закриває.",
          "1) Вам шепчут: после «Шёпот» появляется вкладка с именем (до четырёх, они не переставляются), на ней "
          "число, пока не прочитано. Клик — только шёпот этого человека, строка уже шепчет ему; правый клик → "
          "«Закрыть вкладку». 2) Кто-то пишет имя вашего персонажа рядом, в группе или гильдии: золотая черта слева "
          "от строки и тихий колокольчик (Alt+O → «Интерфейс» → «Чат» → «Ваше имя в чате»: «Отметка» — без звука). "
          "uaro-graphics.log: «chat: one's own name in another one's line - marked, a chime». 3) Прокрутите вверх и "
          "дождитесь новых строк: прочитанное не съезжает, справа внизу «N новых ↓», клик — вниз. 4) Alt+O → "
          "«Интерфейс» → «Чат» → «Время перед строками»: «14:32» перед каждой строкой. 5) «+» после вкладок: "
          "«Система», «Подобранное», «Объявления» — вкладка только с такими строками, остаётся после перезапуска; "
          "правый клик закрывает."}},
        // 3.0.26-beta.5 (the chat's way B, stage 4; the owner 13.12: «Б», the default «Класичний»): the looks
        {"chat_look_26b5", "3.0.26-beta.5", "interface.chat_look",
         {"The chat's «Classic» look, as the original's",
          "Вигляд чату «Класичний», як в оригіналі",
          "Вид чата «Классический», как в оригинале"},
         {"The new chat on. 1) The chat is a dark see-through strip with square corners; the rows as the game writes "
          "them, with a dark outline: «Name : words» white, your own green, the party's amber or pink with no "
          "«[Party]», the guild's light green, «( From Name ) : words» yellow. 2) At the bottom a white line across "
          "the strip: «To (whisper)», the chip «Near» with a green dot (amber «Party», green «Guild», yellow "
          "«Whisper»), the words, «N / 70», two round blue buttons. 3) The left button: the ones you whispered with "
          "(«No whispers yet» if none) - a name clicked, the whisper goes to them. The right one: Near, Party, Guild "
          "(dim when you have none) - a click switches. Esc closes the list. 4) Click «To (whisper)», type a name: "
          "the words go as a whisper; «×» clears it. 5) The arrows right of the rows: one row up or down. 6) The "
          "walk mode (`): the line grey with the walk's hint. 7) Shift+arrows or the mouse: the chosen words lit "
          "blue (unseen in .3 and .4). 8) Alt+O → «Interface» → «Chat» → «The chat's look» → «Modern»: the card as "
          "before. uaro-graphics.log: «chat: [interface] chat_look = classic».",
          "Новий чат увімкнено. 1) Чат — темна напівпрозора смуга з прямими кутами; рядки так, як пише гра, з темним "
          "обведенням: «Ім'я : слова» білим, ваші — зеленим, групи — бурштиновим або рожевим без «[Група]», гільдії "
          "— світло-зеленим, «( From Ім'я ) : слова» — жовтим. 2) Унизу білий рядок на всю ширину: «Кому (шепіт)», "
          "чип «Поруч» із зеленою крапкою (бурштинова «Група», зелена «Гільдія», жовтий «Шепіт»), слова, «N / 70», "
          "дві круглі сині кнопки. 3) Ліва кнопка — з ким ви шепотілися («Шепоту ще не було», якщо ні з ким): клік "
          "на ім'я — шепіт іде цій людині. Права — Поруч, Група, Гільдія (тьмяні, якщо їх немає): клік перемикає. "
          "Esc закриває список. 4) Клацніть «Кому (шепіт)», введіть ім'я: слова йдуть шепотом; «×» очищає. "
          "5) Стрілки праворуч від рядків: на один рядок угору чи вниз. 6) Режим ходьби (`): рядок сірий з "
          "підказкою ходьби. 7) Shift+стрілки або миша: вибрані слова підсвічено синім (у .3 і .4 їх не було "
          "видно). 8) Alt+O → «Інтерфейс» → «Чат» → «Вигляд чату» → «Сучасний»: картка, як раніше. "
          "uaro-graphics.log: «chat: [interface] chat_look = classic».",
          "Новый чат включён. 1) Чат — тёмная полупрозрачная полоса с прямыми углами; строки так, как пишет игра, с "
          "тёмной обводкой: «Имя : слова» белым, ваши — зелёным, группы — янтарным или розовым без «[Группа]», "
          "гильдии — светло-зелёным, «( From Имя ) : слова» — жёлтым. 2) Внизу белая строка во всю ширину: «Кому "
          "(шёпот)», чип «Рядом» с зелёной точкой (янтарная «Группа», зелёная «Гильдия», жёлтый «Шёпот»), слова, "
          "«N / 70», две круглые синие кнопки. 3) Левая кнопка — с кем вы шептались («Шёпота ещё не было», если ни "
          "с кем): клик по имени — шёпот идёт этому человеку. Правая — Рядом, Группа, Гильдия (тусклые, если их "
          "нет): клик переключает. Esc закрывает список. 4) Щёлкните «Кому (шёпот)», введите имя: слова идут "
          "шёпотом; «×» очищает. 5) Стрелки справа от строк: на одну строку вверх или вниз. 6) Режим ходьбы (`): "
          "строка серая с подсказкой ходьбы. 7) Shift+стрелки или мышь: выбранные слова подсвечены синим (в .3 и .4 "
          "их не было видно). 8) Alt+O → «Интерфейс» → «Чат» → «Вид чата» → «Современный»: карточка, как раньше. "
          "uaro-graphics.log: «chat: [interface] chat_look = classic»."}},
        // 3.0.26-beta.4 (the chat's way B, stage 3; «Події» - the owner 13.12 «ок»; the events my call for his «делай
        // как лучше будет»): each line's kind from its packet; the events; the server's lines out of «Гільдія»
        {"chat_events_26b4", "3.0.26-beta.4", "interface.chat",
         {"The chat's «Events» and the lines' kinds by the server's packets",
          "«Події» чату і види рядків за пакетами сервера",
          "«События» чата и виды строк по пакетам сервера"},
         {"The new chat on. 1) The tab «Battle» is «Events» now: the hits, kills, things picked up, experience and the "
          "game's short lines. In «All» each of these is one dim row, «…» where it is cut. 2) Pick up a thing: one "
          "line «Picked up: NAME ×N», no «You got NAME (N).». 3) Print Screen: «Screenshot saved: screen….jpg» - no "
          "folder path. 4) Two or three buffs at once from a priest: one line «A · B». 5) The server's own lines "
          "(the welcome, «Experience Gained» with @showexp, NPC messages to you) are no longer «[Guild] ...» and not "
          "in «Guild» (they were since 3.0.26-beta.2); an experience of 0 and 0 is not shown. 6) A long whisper "
          "(two rows): under the person's own whisper tab both rows. uaro-graphics.log: «chat: a line's kind by its "
          "packet».",
          "Новий чат увімкнено. 1) Вкладка «Бій» тепер «Події»: удари, вбивства, підібране, досвід і короткі рядки "
          "гри. В «Усі» кожен такий — один тьмяний рядок, «…» там, де обрізано. 2) Підберіть річ: один рядок "
          "«Підібрано: НАЗВА ×N», без «You got НАЗВА (N).». 3) Print Screen: «Знімок збережено: screen….jpg» — без "
          "шляху до теки. 4) Два-три бафи від прієста разом: один рядок «A · B». 5) Власні рядки сервера (привітання, "
          "«Experience Gained» з @showexp, повідомлення NPC вам) більше не «[Гільдія] ...» і не в «Гільдія» (так було "
          "з 3.0.26-beta.2); досвід 0 і 0 не показується. 6) Довгий шепіт (два рядки): у вкладці шепоту з цією "
          "людиною — обидва рядки. uaro-graphics.log: «chat: a line's kind by its packet».",
          "Новый чат включён. 1) Вкладка «Бой» теперь «События»: удары, убийства, подобранное, опыт и короткие "
          "строки игры. Во «Все» каждая такая — одна тусклая строка, «…» там, где обрезано. 2) Подберите вещь: одна "
          "строка «Подобрано: НАЗВАНИЕ ×N», без «You got НАЗВАНИЕ (N).». 3) Print Screen: «Снимок сохранён: "
          "screen….jpg» — без пути к папке. 4) Два-три бафа от приста сразу: одна строка «A · B». 5) Собственные "
          "строки сервера (приветствие, «Experience Gained» с @showexp, сообщения NPC вам) больше не «[Гильдия] ...» "
          "и не в «Гильдия» (так было с 3.0.26-beta.2); опыт 0 и 0 не показывается. 6) Длинный шёпот (две строки): "
          "во вкладке шёпота с этим человеком — обе строки. uaro-graphics.log: «chat: a line's kind by its packet»."}},
        // 3.0.25-beta.48 (the owner 12.12 «2 делай»): Ctrl+Shift+S - Santa's sleigh called at once, for filming
        {"sleigh_key_25b48", "3.0.25-beta.48", "effects.holiday_sleigh",
         {"Ctrl+Shift+S calls Santa's sleigh at once",
          "Ctrl+Shift+S кличе сани Санти одразу",
          "Ctrl+Shift+S зовёт сани Санты сразу"},
         {"With «Santa's sleigh in the night sky» on (the sleigh's card above: «Holiday» → «Always», night, the 3D "
          "view, Direct3D 12) on an open map: at the bottom middle the hint «Ctrl+Shift+S - Santa's sleigh now» comes "
          "after the 3D view's own. Press Ctrl+Shift+S: within a few seconds the sleigh comes in from the side of the "
          "view and crosses the sky ahead of where you look, its bells coming in soft; press it again during the pass "
          "- a new one from the start, ahead of where you look now. The next passes go every two and a half minutes "
          "from that one. No letter «s» in the chat line. uaro-graphics.log: «sleigh: Ctrl+Shift+S - its pass N now, "
          "from the left ...» and the renderer's «sleigh: ... - Santa's sleigh crosses the sky ...»; by day: «... but "
          "it cannot fly here ...», nothing in the sky.",
          "З увімкненими «Сани Санти в нічному небі» (картка саней нижче: «Свято» → «Завжди», ніч, 3D-режим, Direct3D "
          "12) на відкритій карті: унизу посередині після підказки 3D-режиму з'являється «Ctrl+Shift+S — Сани Санти "
          "зараз». Натисніть Ctrl+Shift+S: за кілька секунд сани з'являються збоку й перетинають небо попереду, куди "
          "ви дивитеся, дзвіночки наростають тихо; натисніть ще раз під час прольоту — нові сани з початку, попереду, "
          "куди дивитеся тепер. Наступні прольоти — кожні дві з половиною хвилини від цього. Літери «і» в рядку чату "
          "немає. У uaro-graphics.log: «sleigh: Ctrl+Shift+S - its pass N now, from the left ...» і від рендерера "
          "«sleigh: ... - Santa's sleigh crosses the sky ...»; удень: «... but it cannot fly here ...», у небі нічого.",
          "С включёнными «Сани Санты в ночном небе» (карточка саней ниже: «Праздник» → «Всегда», ночь, 3D-режим, "
          "Direct3D 12) на открытой карте: внизу посередине после подсказки 3D-режима появляется «Ctrl+Shift+S — Сани "
          "Санты сейчас». Нажмите Ctrl+Shift+S: через несколько секунд сани появляются сбоку и пересекают небо "
          "впереди, куда вы смотрите, бубенцы нарастают тихо; нажмите ещё раз во время пролёта — новые сани с начала, "
          "впереди, куда смотрите теперь. Следующие пролёты — каждые две с половиной минуты от этого. Буквы «ы» в "
          "строке чата нет. В uaro-graphics.log: «sleigh: Ctrl+Shift+S - its pass N now, from the left ...» и от "
          "рендерера «sleigh: ... - Santa's sleigh crosses the sky ...»; днём: «... but it cannot fly here ...», в "
          "небе ничего."}},
        // 3.0.25-beta.46 (the Christmas ideas' 1): Santa's sleigh across the 3D view's night sky - Lutie's model,
        // its reindeer and Santa, its trail and bells (their own boxes under it); off by default
        {"sleigh_25b46", "3.0.25-beta.46", "effects.holiday_sleigh",
         {"Santa's sleigh across the 3D view's night sky",
          "Сани Санти в нічному небі 3D-режиму",
          "Сани Санты в ночном небе 3D-режима"},
         {"Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map» on → «In detail · N ›»: tick «Santa's "
          "sleigh in the night sky» (its «The sleigh's golden trail» and «The sleigh's bells» are on); before 15.12 "
          "also «Holiday» → «Always». For the bells: Alt+O → «Sound and notifications» → «Sound» → «Sounds of the "
          "world». Direct3D 12. On an open map at night (or «Clock» → «Sunset 18:30», Ctrl+Shift+T - the time runs, "
          "Ctrl+Shift+T again when it is dark) in the 3D view (Ctrl+Shift+V) look ahead: within two and a half "
          "minutes the sleigh comes from the left or the right, high over the land a way off, and crosses the sky in "
          "about 45 s - two pairs of Lutie's reindeer ahead on reins, Santa in it, golden sparks falling behind; the "
          "bells come from its side, loudest as it passes in front, and go to the other. uaro-graphics.log: «sleigh: "
          "Lutie's sleigh read - ...», «sleigh: ... - Santa's sleigh crosses the sky from the left ...», «world "
          "sounds: the sleigh's bells - pass N, from the left». The box off: the sky as before.",
          "Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті» увімкнені → «Детально · N ›»: позначте "
          "«Сани Санти в нічному небі» («Золотий слід за санями» і «Дзвіночки саней» під ними увімкнені); до 15.12 ще "
          "«Свято» → «Завжди». Для дзвіночків: Alt+O → «Звук і сповіщення» → «Звук» → «Звуки світу». Direct3D 12. На "
          "відкритій карті вночі (або «Годинник» → «Захід 18:30», Ctrl+Shift+T — час біжить, Ctrl+Shift+T ще раз, "
          "коли стемніє) у 3D-режимі (Ctrl+Shift+V) дивіться вперед: протягом двох з половиною хвилин зліва або справа "
          "з'являються сани, високо над землею трохи віддалік, і за ~45 с перетинають небо — попереду дві пари оленів "
          "Лютьє на віжках, у санях Санта, позаду сиплються золоті іскри; дзвіночки чути з їхнього боку, найгучніше, "
          "коли пролітають попереду, і йдуть на інший бік. У uaro-graphics.log: «sleigh: Lutie's sleigh read - ...», "
          "«sleigh: ... - Santa's sleigh crosses the sky from the left ...», «world sounds: the sleigh's bells - pass "
          "N, from the left». Галочку знято — небо як раніше.",
          "Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте» включены → «Подробно · N ›»: "
          "отметьте «Сани Санты в ночном небе» («Золотой след за санями» и «Бубенцы саней» под ними включены); до "
          "15.12 ещё «Праздник» → «Всегда». Для бубенцов: Alt+O → «Звук и уведомления» → «Звук» → «Звуки мира». "
          "Direct3D 12. На открытой карте ночью (или «Часы» → «Закат 18:30», Ctrl+Shift+T — время бежит, Ctrl+Shift+T "
          "ещё раз, когда стемнеет) в 3D-режиме (Ctrl+Shift+V) смотрите вперёд: в течение двух с половиной минут "
          "слева или справа появляются сани, высоко над землёй чуть поодаль, и за ~45 с пересекают небо — впереди две "
          "пары оленей Лютье на вожжах, в санях Санта, позади сыплются золотые искры; бубенцы слышны с их стороны, "
          "громче всего, когда пролетают впереди, и уходят на другую сторону. В uaro-graphics.log: «sleigh: Lutie's "
          "sleigh read - ...», «sleigh: ... - Santa's sleigh crosses the sky from the left ...», «world sounds: the "
          "sleigh's bells - pass N, from the left». Галочка снята — небо как раньше."}},
        // 3.0.25-beta.46 (the Christmas ideas' 6): the Santa hats on the characters with nothing on top of the head,
        // on this client alone - their own box, off by default
        {"santa_hats_25b46", "3.0.25-beta.46", "effects.holiday_hats",
         {"Santa hats on the characters with nothing on top of the head",
          "Шапки Санти на персонажах, у яких нічого немає на голові",
          "Шапки Санты на персонажах, у которых ничего нет на голове"},
         {"Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map» on → «In detail · N ›»: tick «Santa "
          "hats on the characters»; before 15.12 also «Holiday» → «Always». Esc → «Character select» and in again: "
          "your characters with nothing on top of the head wear the red Santa Hat - in the choice and in the game; in "
          "a town the others without a hat on top too, the ones in hats as they are, the NPCs and monsters as they "
          "are. Take your hat off and put it on: the Santa Hat comes in its place and goes. uaro-graphics.log: "
          "«holiday: Santa hats on N of the own characters in the list ...», «holiday: Santa hats on the characters "
          "... - the first by 0x....». The box off: after the next character select all as before.",
          "Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті» увімкнені → «Детально · N ›»: позначте "
          "«Шапки Санти на персонажах»; до 15.12 ще «Свято» → «Завжди». Esc → «Вибір персонажа» і знову в гру: ваші "
          "персонажі, у яких нічого немає на голові згори, — у червоній шапці Санти, і у виборі, і в грі; у місті інші "
          "без капелюха згори теж, у капелюхах — як є, NPC і монстри — як є. Зніміть свій капелюх і вдягніть: шапка "
          "Санти з'являється на його місці й зникає. У uaro-graphics.log: «holiday: Santa hats on N of the own "
          "characters in the list ...», «holiday: Santa hats on the characters ... - the first by 0x....». Галочку "
          "знято — після наступного вибору персонажа все як раніше.",
          "Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте» включены → «Подробно · N ›»: "
          "отметьте «Шапки Санты на персонажах»; до 15.12 ещё «Праздник» → «Всегда». Esc → «Выбор персонажа» и снова в "
          "игру: ваши персонажи, у которых ничего нет на голове сверху, — в красной шапке Санты, и в выборе, и в игре; "
          "в городе другие без шляпы сверху тоже, в шляпах — как есть, NPC и монстры — как есть. Снимите свою шляпу и "
          "наденьте: шапка Санты появляется на её месте и исчезает. В uaro-graphics.log: «holiday: Santa hats on N of "
          "the own characters in the list ...», «holiday: Santa hats on the characters ... - the first by 0x....». "
          "Галочка снята — после следующего выбора персонажа всё как раньше."}},
        // 3.0.25-beta.46 (the Christmas ideas' 5): the first star of the Holy Supper in the 3D view's sky, its own
        // box, off by default
        {"first_star_25b46", "3.0.25-beta.46", "effects.holiday_star",
         {"The first star at dusk in the 3D view's sky",
          "Перша зірка в сутінках у небі 3D-режиму",
          "Первая звезда в сумерках в небе 3D-режима"},
         {"Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map» on → «In detail · N ›»: tick «The "
          "first star on Christmas Eve» and set «Holiday» → «Always» (else it waits for 24.12). Wait for the dusk (or "
          "«Clock» → «Sunset 18:30», then Ctrl+Shift+T: the time runs into the night) on an open map and look in the "
          "3D view towards where the sun went down, a little up: one bright white-gold star with four thin rays comes "
          "out first, while the other stars are hardly there; it stays all night, hides behind the clouds, none in "
          "towns' houses or dungeons. uaro-graphics.log: «3D sky: the first star over ... - N of 256 round the horizon "
          "...». The box off: the sky as before.",
          "Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті» увімкнені → «Детально · N ›»: позначте "
          "«Перша зірка на Святвечір» і поставте «Свято» → «Завжди» (інакше вона чекає 24.12). Дочекайтеся сутінків "
          "(або «Годинник» → «Захід 18:30», потім Ctrl+Shift+T — час біжить у ніч) на відкритій карті й подивіться в "
          "3D-режимі туди, де сіло сонце, трохи вгору: першою виходить одна яскрава біло-золота зірка з чотирма "
          "тонкими променями, коли інших зірок ще майже не видно; світить усю ніч, ховається за хмарами, у будинках і "
          "підземеллях її немає. У uaro-graphics.log: «3D sky: the first star over ... - N of 256 round the horizon "
          "...». Галочку знято — небо як раніше.",
          "Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте» включены → «Подробно · N ›»: "
          "отметьте «Первая звезда в Сочельник» и поставьте «Праздник» → «Всегда» (иначе она ждёт 24.12). Дождитесь "
          "сумерек (или «Часы» → «Закат 18:30», потом Ctrl+Shift+T — время бежит в ночь) на открытой карте и "
          "посмотрите в 3D-режиме туда, где село солнце, чуть вверх: первой выходит одна яркая бело-золотая звезда с "
          "четырьмя тонкими лучами, когда других звёзд ещё почти не видно; светит всю ночь, прячется за облаками, в "
          "домах и подземельях её нет. В uaro-graphics.log: «3D sky: the first star over ... - N of 256 round the "
          "horizon ...». Галочка снята — небо как раньше."}},
        // 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 4): Lutie's tree on five more
        // towns' squares, its own box, off by default
        {"town_trees_25b46", "3.0.25-beta.46", "effects.holiday_town_trees",
         {"Lutie's tree on the squares of Payon, Geffen, Alberta, Aldebaran and Juno",
          "Ялинка Лютьє на площах Пайона, Гефена, Альберти, Альдебарана й Юнони",
          "Ёлка Лютье на площадях Пайона, Гефена, Альберты, Альдебарана и Юноны"},
         {"Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map» on → «In detail · N ›»: tick «Lutie's "
          "tree in other towns»; before 15.12 also «Holiday» → «Always». Enter each town anew and look: Geffen - "
          "the flowerbed north-west of the fountain (113, 55), its lamp post gone; Alberta - the square's north-west "
          "flowerbed (109, 65), its lamp post gone; Aldebaran - the stand by the clock tower's steps (145, 125) in "
          "place of its small tree; Payon - the lawn before the palace (144, 223); Juno - the middle of the square's "
          "emblem (157, 168). Each the same decorated tree as Prontera's, its lights twinkling, green under the "
          "winter's snow; turn the camera round it - it does not vanish at the screen's edge. uaro-graphics.log: "
          "«holiday: ...geffen.rsw - Lutie's tree on its square (29 models, 13 twinkles ...)». The box off and the "
          "town entered anew: the square as before, its lamp post or tree back.",
          "Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті» увімкнені → «Детально · N ›»: "
          "позначте «Ялинка Лютьє в інших містах»; до 15.12 ще «Свято» → «Завжди». Знову зайдіть у кожне місто й "
          "подивіться: Гефен — клумба на північний захід від фонтана (113, 55), її ліхтаря немає; Альберта — "
          "північно-західна клумба площі (109, 65), її ліхтаря немає; Альдебаран — підставка біля сходів годинникової "
          "вежі (145, 125) замість її деревця; Пайон — галявина перед палацом (144, 223); Юнона — середина "
          "емблеми на площі (157, 168). Скрізь та сама прикрашена ялинка, що й у Пронтері, вогники мерехтять, зелена "
          "під зимовим снігом; поверніть камеру довкола — вона не зникає біля краю екрана. У uaro-graphics.log: "
          "«holiday: ...geffen.rsw - Lutie's tree on its square (29 models, 13 twinkles ...)». Галочку знято й місто "
          "зайдено знову — площа як раніше, ліхтар чи деревце на місці.",
          "Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте» включены → «Подробно · N ›»: "
          "отметьте «Ёлка Лютье в других городах»; до 15.12 ещё «Праздник» → «Всегда». Снова зайдите в каждый "
          "город и посмотрите: Гефен — клумба к северо-западу от фонтана (113, 55), её фонаря нет; Альберта — "
          "северо-западная клумба площади (109, 65), её фонаря нет; Альдебаран — подставка у ступеней часовой башни "
          "(145, 125) вместо её деревца; Пайон — лужайка перед дворцом (144, 223); Юнона — середина эмблемы на "
          "площади (157, 168). Везде та же украшенная ёлка, что и в Пронтере, огоньки мерцают, зелёная под зимним "
          "снегом; поверните камеру вокруг — она не пропадает у края экрана. В uaro-graphics.log: «holiday: "
          "...geffen.rsw - Lutie's tree on its square (29 models, 13 twinkles ...)». Галочка снята и город зайден "
          "снова — площадь как раньше, фонарь или деревце на месте."}},
        {"splashes_dry_25b43", "3.0.25-beta.43", "effects.splashes",
         {"Splashes from steps: none on dry ground, in shallow water as before",
          "Бризки від кроків: жодних на сухій землі, у мілкій воді — як і були",
          "Брызги от шагов: никаких на сухой земле, в мелкой воде — как и были"},
         {"Alt+O → «Picture» → «Water» → «Splashes from steps» on (Direct3D 12). On Prontera's south field "
          "(prt_fild00) on the road around 61, 266 and wherever it is dry: no drops fly up from your steps or the "
          "monsters'. In shallow water (Comodo's beach) drops fly up from each step as before. uaro-graphics.log may "
          "say «splashes: none from a step on dry ground on …» or «water: … not its water …» - the fix at work. If "
          "drops fly up on dry ground, send a report with a screenshot.",
          "Alt+O → «Картинка» → «Вода» → увімкніть «Бризки від кроків» (Direct3D 12). На південному полі Пронтери "
          "(prt_fild00) на дорозі близько 61, 266 і всюди, де сухо: з ваших кроків і кроків монстрів краплі не "
          "злітають. У мілкій воді (пляж Комодо) краплі злітають з кожного кроку, як і були. У uaro-graphics.log "
          "може бути «splashes: none from a step on dry ground on …» чи «water: … not its water …» — це працює "
          "виправлення. Якщо краплі злітають на сухій землі, надішліть звіт зі знімком.",
          "Alt+O → «Картинка» → «Вода» → включите «Брызги от шагов» (Direct3D 12). На южном поле Пронтеры "
          "(prt_fild00) на дороге около 61, 266 и везде, где сухо: из ваших шагов и шагов монстров капли не "
          "взлетают. В мелкой воде (пляж Комодо) капли взлетают с каждого шага, как и были. В uaro-graphics.log "
          "может быть «splashes: none from a step on dry ground on …» или «water: … not its water …» — это "
          "работает исправление. Если капли взлетают на сухой земле, отправьте отчёт со снимком."}},
        {"lutie_tree_25b41", "3.0.25-beta.41", "effects.season_snow",
         {"Lutie's tree stays green under the winter's snow",
          "Ялинка Лютьє лишається зеленою під зимовим снігом",
          "Ёлка Лютье остаётся зелёной под зимним снегом"},
         {"«Season» → «Winter» (or «Auto»), Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map» with "
          "«Snow in winter» on. In Lutie (xmas) the big tree in the square is green with its own painted snow on the "
          "branches, as in the game without the driver - not white all over; the ground, the gifts at its foot and "
          "the roofs round it are white as before. The same for the small copy in Prontera by the fountain (holiday "
          "days, «Lutie's tree in Prontera»). uaro-graphics.log: «snow: none on Lutie's tree on xmas …». The birds "
          "pecking on the ground are gone (no «Birds» box any more). If the tree is white, send a report with a "
          "screenshot.",
          "«Пора року» → «Зима» (або «Авто»), Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті» "
          "з увімкненим «Сніг узимку». У Лютьє (xmas) велика ялинка на площі зелена, зі своїм намальованим снігом на "
          "гілках, як у грі без драйвера, — не вся біла; земля, подарунки біля неї й дахи навколо білі, як і були. "
          "Те саме з маленькою копією в Пронтері біля фонтана (у свята, «Ялинка Лютьє в Пронтері»). У "
          "uaro-graphics.log: «snow: none on Lutie's tree on xmas …». Пташок, що клювали на землі, більше немає "
          "(перемикача «Птахи» теж). Якщо ялинка біла, надішліть звіт зі знімком.",
          "«Время года» → «Зима» (или «Авто»), Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на "
          "карте» с включённым «Снег зимой». В Лютье (xmas) большая ёлка на площади зелёная, со своим нарисованным "
          "снегом на ветках, как в игре без драйвера, — не вся белая; земля, подарки у неё и крыши вокруг белые, как "
          "и были. То же с маленькой копией в Пронтере у фонтана (в праздники, «Ёлка Лютье в Пронтере»). В "
          "uaro-graphics.log: «snow: none on Lutie's tree on xmas …». Птичек, клевавших на земле, больше нет "
          "(переключателя «Птицы» тоже). Если ёлка белая, отправьте отчёт со снимком."}},
        {"snowdrifts_25b40", "3.0.25-beta.40", "effects.season_snowdrifts",
         {"Snowdrifts by walls and trees, heaps round the posts, the roads sunk or banked, ripples on the snow",
          "Замети біля стін і дерев, купки біля стовпів, утоплені дороги чи вали, брижі на снігу",
          "Сугробы у стен и деревьев, горки у столбов, утопленные дороги или валы, рябь на снегу"},
         {"«Season» → «Winter» (or «Auto» - December is winter). Alt+O → «Picture» → «Day, night and seasons» → "
          "«Seasons on the map», «In detail · N ›»: turn on «Snowdrifts by walls and trees», «Snow round posts and "
          "lamps» and «Wind ripples on the snow»; «Roads in the snow» - «Sunk», then «With banks»; «Drift height» "
          "as you like (100 % the usual). In Prontera, Geffen and on prt_fild08: the snow lies heaped along the "
          "houses' walls, round the trees, the rocks and the cliffs - a white rim along the foot of every wall, from "
          "a third of a cell to a cell wide, whitest by the wall and thinner away from it (the ground through its "
          "outer edge), a little wider on one side, wide in some places and slight in others; it climbs a little up "
          "the walls' feet with a sharp top edge in the "
          "snow's colour (not grey); small heaps round the lamp posts and the thin trees; in patches on the open "
          "snow a few long winding ridges some two cells apart, lit on the sun's side and blue in their shade; the "
          "roads below the snow - a narrow step at the packed snow's edge, the road's floor in a blue shade (a "
          "narrow road all of it, a wide one along its edges) - or with a lumpy white ridge right at that edge and "
          "the road in its shade; the paved streets of the towns as they were (under Direct3D 12 too). No square "
          "steps along the cells. The posts' heaps come a "
          "few seconds after the map. uaro-graphics.log: «snowdrifts: prontera - N cells under a drift», «snow "
          "heaped round N posts' feet» and «snowdrifts: on prontera - by the walls …». If something looks wrong, "
          "send a report with a screenshot.",
          "«Пора року» → «Зима» (або «Авто» — грудень і так зима). Alt+O → «Картинка» → «День, ніч і пори року» → "
          "«Пори року на карті», «Детально · N ›»: увімкніть «Замети біля стін і дерев», «Сніг навколо стовпів і "
          "ліхтарів» і «Брижі від вітру на снігу»; «Дороги в снігу» — «Утоплені», потім «З валами»; «Висота "
          "заметів» — на смак (100 % — звичайна). У Пронтері, Гефені та на prt_fild08: сніг лежить заметами вздовж "
          "стін будинків, навколо дерев, каменів і скель — біла облямівка біля підніжжя кожної стіни, завширшки "
          "від третини клітинки до клітинки, найбіліша біля стіни й тоншає від неї (по зовнішньому краю "
          "просвічує земля), з одного боку трохи ширша, десь широка, десь ледь помітна; трохи піднімається по низу "
          "стін із чітким верхнім краєм, кольору снігу (не сірий); невеликі "
          "купки навколо ліхтарів і тонких дерев; плямами на відкритому снігу кілька довгих звивистих гребенів "
          "приблизно за дві клітинки, освітлених з боку сонця й блакитних у своїй тіні; дороги нижче за сніг — "
          "вузька сходинка біля краю утоптаного снігу, дно дороги в блакитній тіні (вузька дорога вся, широка "
          "вздовж країв) — або з бугристим білим валом просто біля цього краю й дорогою в його тіні; бруковані "
          "вулиці міст як були (і в Direct3D 12). Без квадратних сходинок по клітинках. Купки біля стовпів "
          "з'являються за кілька "
          "секунд після карти. У uaro-graphics.log: «snowdrifts: prontera - N cells under a drift», «snow heaped "
          "round N posts' feet» і «snowdrifts: on prontera - by the walls …». Якщо щось виглядає не так, надішліть "
          "звіт зі знімком.",
          "«Время года» → «Зима» (или «Авто» — декабрь и так зима). Alt+O → «Картинка» → «День, ночь и времена "
          "года» → «Времена года на карте», «Подробно · N ›»: включите «Сугробы у стен и деревьев», «Снег вокруг "
          "столбов и фонарей» и «Рябь от ветра на снегу»; «Дороги в снегу» — «Утоплены», потом «С валами»; «Высота "
          "сугробов» — по вкусу (100 % — обычная). В Пронтере, Гефене и на prt_fild08: снег лежит сугробами вдоль "
          "стен домов, вокруг деревьев, камней и скал — белая кайма у подножия каждой стены, шириной от трети "
          "клетки до клетки, самая белая у стены и тоньше от неё (по внешнему краю просвечивает земля), с одной "
          "стороны чуть шире, где-то широкая, где-то едва заметная; немного поднимается по низу стен с чётким верхним "
          "краем, цвета снега (не серый); небольшие "
          "горки вокруг фонарей и тонких деревьев; пятнами на открытом снегу несколько длинных извилистых гребней "
          "примерно в двух клетках друг от друга, освещённых со стороны солнца и голубых в своей тени; дороги "
          "ниже снега — "
          "узкая ступенька у края утоптанного снега, дно дороги в голубой тени (узкая дорога вся, широкая вдоль "
          "краёв) — или с бугристым белым валом прямо у этого края и дорогой в его тени; мощёные улицы городов "
          "как были (и в Direct3D 12). Без квадратных ступенек по клеткам. Горки у столбов появляются через несколько "
          "секунд после карты. В uaro-graphics.log: «snowdrifts: prontera - N cells under a drift», «snow heaped "
          "round N posts' feet» и «snowdrifts: on prontera - by the walls …». Если что-то выглядит не так, "
          "отправьте отчёт со снимком."}},
        {"window_size_25b39", "3.0.25-beta.39", "",
         {"The game window at its size on the first start after an update",
          "Вікно гри свого розміру на першому запуску після оновлення",
          "Окно игры своего размера на первом запуске после обновления"},
         {"With Windows scaling over 100 % and the game in a window: after an update the first start (the one that "
          "takes longer - the renderer gets its shaders ready) opens the window at the same size as the start before, "
          "not small. uaro-graphics.log: «window: … in the game's points». If it came up small, send a report.",
          "Із масштабом Windows понад 100 % і грою у вікні: після оновлення перший запуск (той, що довший — рендерер "
          "готує свої шейдери) відкриває вікно такого ж розміру, як запуск перед ним, а не маленьким. У "
          "uaro-graphics.log: «window: … in the game's points». Якщо воно відкрилося маленьким, надішліть звіт.",
          "С масштабом Windows больше 100 % и игрой в окне: после обновления первый запуск (тот, что дольше — рендерер "
          "готовит свои шейдеры) открывает окно того же размера, что и запуск перед ним, а не маленьким. В "
          "uaro-graphics.log: «window: … in the game's points». Если оно открылось маленьким, отправьте отчёт."}},
        {"malangdo_ship_25b29", "3.0.25-beta.29", "",
         {"Malangdo: nothing hangs in the air over the ship's deck",
          "Малангдо: над палубою корабля нічого не висить у повітрі",
          "Малангдо: над палубой корабля ничего не висит в воздухе"},
         {"Malangdo around 172, 158, from above and in the 3D view (Ctrl+Shift+V): the ship's deck, mast and sides "
          "are drawn under the moss, the barrels and the banner's pole - nothing floats in the air. Go in and out of "
          "the houses (mal_in01, mal_in02) a few times, in the 3D view too. If uaro-graphics.log has «models: our "
          "renderer had none of N node(s) left to it», the loss came again and was put right at once - send a report "
          "then: its lines show where the node went missing.",
          "Малангдо біля 172, 158, згори і в 3D-режимі (Ctrl+Shift+V): палуба, щогла й борти корабля намальовані під "
          "мохом, бочками й держаком прапора — у повітрі нічого не висить. Кілька разів зайдіть у будинки (mal_in01, "
          "mal_in02) і вийдіть, також у 3D-режимі. Якщо в uaro-graphics.log є «models: our renderer had none of N "
          "node(s) left to it», втрата повторилася й одразу виправилася — тоді надішліть звіт: його рядки покажуть, "
          "де загубився вузол.",
          "Малангдо около 172, 158, сверху и в 3D-режиме (Ctrl+Shift+V): палуба, мачта и борта корабля нарисованы под "
          "мхом, бочками и древком флага — в воздухе ничего не висит. Несколько раз зайдите в дома (mal_in01, "
          "mal_in02) и выйдите, также в 3D-режиме. Если в uaro-graphics.log есть «models: our renderer had none of N "
          "node(s) left to it», потеря повторилась и сразу исправилась — тогда отправьте отчёт: его строки покажут, "
          "где потерялся узел."}},
        {"store_icons_25b28", "3.0.25-beta.28", "",
         {"«Storage»: its icons in a second or two, not over 10 s",
          "«Склад»: значки за секунду-дві, а не за 10 с",
          "«Склад»: значки за секунду-две, а не за 10 с"},
         {"A Kafra storage with many different things (100 and more), opened the first time after the game's start: "
          "their icons fill in within a second or two - before, the cells stood empty and filled a few at a time over "
          "10-12 s. The game stays smooth meanwhile. uaro-graphics.log, once they are in: «client tables: N icons "
          "read over X s on the game's thread ...» - X about 1-2 s for some 100 icons (it was 12.0 s for 123).",
          "Склад Кафри з великою кількістю різних речей (100 і більше), відкритий уперше після запуску гри: їхні "
          "значки з'являються за секунду-дві — раніше клітинки стояли порожні й заповнювалися по кілька 10–12 с. Гра "
          "тим часом лишається плавною. У uaro-graphics.log, коли всі прийшли: «client tables: N icons read over X s "
          "on the game's thread ...» — X близько 1–2 с на ~100 значків (було 12.0 s на 123).",
          "Склад Кафры с большим количеством разных вещей (100 и больше), открытый впервые после запуска игры: их "
          "значки появляются за секунду-две — раньше клетки стояли пустыми и заполнялись по несколько 10–12 с. Игра "
          "тем временем остаётся плавной. В uaro-graphics.log, когда все пришли: «client tables: N icons read over X "
          "s on the game's thread ...» — X около 1–2 с на ~100 значков (было 12.0 s на 123)."}},
        {"vend_same_25b27", "3.0.25-beta.27", "",
         {"«Shop»: one of two same items chosen - only it, and only it bought",
          "«Лавка»: з двох однакових речей вибрана одна — лише вона, і купується лише вона",
          "«Лавка»: из двух одинаковых вещей выбрана одна — только она, и покупается только она"},
         {"A merchant's shop with two or more of one item (two Knives, a Knife and a +7 Knife): + on one line. Only "
          "that line shows 1, the others 0; «Total» is its price alone; «Buy» buys that one only - the bag gets one, "
          "the zeny goes down by its price. + on the second line: it shows 1 too, «Buy» buys both. uaro-graphics.log: "
          "«vending: #N +1 into the purchase» and «vending: a click on «Купити» - 1 row(s) for ... z». Before the "
          "fix every line of that item showed 1 and «Buy» bought them all.",
          "Лавка торговця, де є дві чи більше однакових речей (два Ножі, Ніж і +7 Ніж): + на одному рядку. Лише цей "
          "рядок показує 1, інші — 0; «Разом» — лише його ціна; «Купити» купує лише його — у сумку приходить одна "
          "річ, зені меншає на її ціну. + на другому рядку: він теж показує 1, «Купити» купує обидві. У "
          "uaro-graphics.log: «vending: #N +1 into the purchase» і «vending: a click on «Купити» - 1 row(s) for ... "
          "z». До виправлення кожен рядок цієї речі показував 1, і «Купити» купувало їх усі.",
          "Лавка торговца, где есть две или больше одинаковых вещей (два Ножа, Нож и +7 Нож): + на одной строке. "
          "Только эта строка показывает 1, остальные — 0; «Итого» — только её цена; «Купить» покупает только её — в "
          "сумку приходит одна вещь, зени уменьшаются на её цену. + на второй строке: она тоже показывает 1, «Купить» "
          "покупает обе. В uaro-graphics.log: «vending: #N +1 into the purchase» и «vending: a click on «Купити» - 1 "
          "row(s) for ... z». До исправления каждая строка этой вещи показывала 1, и «Купить» покупало их все."}},
        // 3.0.25-beta.26 (the owner 10.12 on the test page's 1, «включать ли их по умолчанию в праздничные дни
        // 15.12–15.01»: «включай»): the snowmen with gifts and Lutie's tune in Prontera on by default - the .21 card
        // moved here
        {"holiday_on_25b26", "3.0.25-beta.26", "effects.holiday_snowmen",
         {"Snowmen, gifts and Lutie's tune in Prontera - now on by default on the holiday's days",
          "Сніговики, подарунки й мелодія Лютьє в Пронтері — тепер увімкнені за замовчуванням у дні свята",
          "Снеговики, подарки и мелодия Лютье в Пронтере — теперь включены по умолчанию в дни праздника"},
         {"Both are on by default now, as the garlands and Lutie's tree: shown with «Seasons on the map» on, on the "
          "holiday's days 15.12-15.01. Alt+O → «Picture» → «Day, night and seasons» → «In detail · N ›»: «Snowmen "
          "and gifts in Prontera» and «Lutie's music in Prontera» ticked without touching them; before 15.12 "
          "«Holiday» → «Always» shows them. Enter Prontera anew: in the three flowerbeds by the fountain without "
          "the tree a snowman each, its face to the camera, with gifts round it, and a Santa poring in the two "
          "southern ones; nothing on the stone rims or the paths. Prontera's tune is Lutie's, in its houses too. "
          "uaro-graphics.log: «holiday: Prontera's tune ... plays as Lutie's ...» and «holiday: ... by the fountain "
          "- ... the snowmen's 12». Either box off: that part as before.",
          "Обидва тепер увімкнені за замовчуванням, як гірлянди й ялинка Лютьє: показуються з увімкненими «Пори "
          "року на карті» у дні свята 15.12–15.01. Alt+O → «Картинка» → «День, ніч і пори року» → «Детально · N ›»: "
          "«Сніговики й подарунки в Пронтері» і «Музика Лютьє в Пронтері» позначені без ваших дій; до 15.12 їх "
          "показує «Свято» → «Завжди». Знову зайдіть у Пронтеру: у трьох клумбах біля фонтана без ялинки — по "
          "сніговику обличчям до камери, з подарунками довкола, а у двох південних ще й Санта-порінг; нічого на "
          "кам'яних бортиках чи доріжках. Мелодія Пронтери — мелодія Лютьє, і в її будинках. У uaro-graphics.log: "
          "«holiday: Prontera's tune ... plays as Lutie's ...» і «holiday: ... by the fountain - ... the snowmen's "
          "12». Вимкнена галочка — ця частина як раніше.",
          "Оба теперь включены по умолчанию, как гирлянды и ёлка Лютье: показываются с включёнными «Времена года "
          "на карте» в дни праздника 15.12–15.01. Alt+O → «Картинка» → «День, ночь и времена года» → «Подробно · N "
          "›»: «Снеговики и подарки в Пронтере» и «Музыка Лютье в Пронтере» отмечены без ваших действий; до 15.12 "
          "их показывает «Праздник» → «Всегда». Снова зайдите в Пронтеру: в трёх клумбах у фонтана без ёлки — по "
          "снеговику лицом к камере, с подарками вокруг, а в двух южных ещё и Санта-поринг; ничего на каменных "
          "бортиках или дорожках. Мелодия Пронтеры — мелодия Лютье, и в её домах. В uaro-graphics.log: «holiday: "
          "Prontera's tune ... plays as Lutie's ...» и «holiday: ... by the fountain - ... the snowmen's 12». "
          "Выключенная галочка — эта часть как раньше."}},
        // 3.0.25-beta.25 (RO Classic+ 8 of the owner's pick 10.12, its own switch): the damage digits' look - the
        // game's own digits outlined, or outlined and gold
        {"number_style_25b25", "3.0.25-beta.25", "display.number_style",
         {"Damage numbers' look: outlined or gold (as the game by default)",
          "Вигляд цифр урону: з обвідкою або золоті (за замовчуванням — як у грі)",
          "Вид цифр урона: с обводкой или золотые (по умолчанию — как в игре)"},
         {"Alt+O → «Speed and screen» → «Screen» → «In detail · N ›» → «Damage numbers' look» → «Outlined». Hit a "
          "monster: your damage digits have a thick dark edge round them, the game's own digits inside - easier to "
          "read on snow. «Gold»: the same edge, your hits gold (light at the top, deeper below), hits on you red, "
          "heals green; a critical hit's digits on its red star yellow and a fifth larger. Miss, Guard, Critical!! "
          "and Lucky as they are. uaro-graphics.log: «number style: the first digit drawn ...», «number style: the "
          "game draws digits in ...» (each colour the game used), with a critical hit «number style: the first "
          "critical hit's digit ...». «As the game»: as before.",
          "Alt+O → «Швидкість і екран» → «Екран» → «Детально · N ›» → «Вигляд цифр урону» → «З обвідкою». Вдарте "
          "монстра: у ваших цифр урону товста темна обвідка, усередині — власні цифри гри; на снігу їх легше "
          "читати. «Золоті»: та сама обвідка, ваші удари золоті (світлі вгорі, глибші внизу), удари по вас червоні, "
          "лікування зелене; цифри критичного удару на його червоній зірці жовті й на п'яту більші. Miss, Guard, "
          "Critical!! і Lucky — як є. У uaro-graphics.log: «number style: the first digit drawn ...», «number style: "
          "the game draws digits in ...» (кожен колір, що дала гра), із критичним ударом — «number style: the first "
          "critical hit's digit ...». «Як у грі» — як раніше.",
          "Alt+O → «Скорость и экран» → «Экран» → «Подробно · N ›» → «Вид цифр урона» → «С обводкой». Ударьте "
          "монстра: у ваших цифр урона толстая тёмная обводка, внутри — собственные цифры игры; на снегу их легче "
          "читать. «Золотые»: та же обводка, ваши удары золотые (светлые вверху, глубже внизу), удары по вам "
          "красные, лечение зелёное; цифры критического удара на его красной звезде жёлтые и на пятую крупнее. Miss, "
          "Guard, Critical!! и Lucky — как есть. В uaro-graphics.log: «number style: the first digit drawn ...», "
          "«number style: the game draws digits in ...» (каждый цвет, что дала игра), с критическим ударом — "
          "«number style: the first critical hit's digit ...». «Как в игре» — как раньше."}},
        {"smart_cast_25b24", "3.0.25-beta.24", "interface.smart_cast",
         {"Skills on what is under the cursor - Smart Cast (off by default)",
          "Уміння на те, що під курсором — Smart Cast (вимкнено за замовчуванням)",
          "Умения на то, что под курсором — Smart Cast (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Skills on what is under the cursor» on. Point at a "
          "monster and press a skill's key (F1-F9 or the battle mode's letter: Bash, Fire Bolt...): it is cast at "
          "once, no «Select a target», no click. A heal or a buff: point at a player, the character itself or a "
          "member's row on the party panel. A ground skill (Fire Wall, Safety Wall, Storm Gust): on the cell under "
          "the cursor. Nothing under the cursor, or Ctrl held with the key: the game's aim, a click casts (a line at "
          "the bottom says so). The 3D view: its crosshair as before. uaro-graphics.log: «smart cast: skill N Lv N "
          "(an enemy) at once on ...». Off: as the game.",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Уміння на те, що під курсором» увімкнути. Наведіть на "
          "монстра й натисніть клавішу вміння (F1-F9 або літеру бойового режиму: Bash, Fire Bolt...): воно одразу "
          "застосовується, без «Select a target» і без кліку. Лікування чи баф — наведіть на гравця, на самого "
          "персонажа або на рядок учасника в панелі групи. Уміння по землі (Fire Wall, Safety Wall, Storm Gust) — "
          "на клітинку під курсором. Під курсором нічого або з клавішею затиснуто Ctrl — приціл гри, застосовує "
          "клік (про це каже рядок унизу). 3D-режим — приціл, як раніше. У uaro-graphics.log: «smart cast: skill N "
          "Lv N (an enemy) at once on ...». Вимкнено — як у грі.",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Умения на то, что под курсором» включить. Наведите на "
          "монстра и нажмите клавишу умения (F1-F9 или букву боевого режима: Bash, Fire Bolt...): оно сразу "
          "применяется, без «Select a target» и без клика. Лечение или баф — наведите на игрока, на самого "
          "персонажа или на строку участника в панели группы. Умение по земле (Fire Wall, Safety Wall, Storm Gust) "
          "— на клетку под курсором. Под курсором ничего или с клавишей зажат Ctrl — прицел игры, применяет клик "
          "(об этом говорит строка внизу). 3D-режим — прицел, как раньше. В uaro-graphics.log: «smart cast: skill "
          "N Lv N (an enemy) at once on ...». Выключено — как в игре."}},
        {"party_buffs_25b24", "3.0.25-beta.24", "interface.party_buffs",
         {"Buffs on the party panel: all, mine with seconds, off",
          "Бафи на панелі групи: усі, мої із секундами, вимкнено",
          "Бафы на панели группы: все, мои с секундами, выключено"},
         {"Alt+O → «Interface» → «Panels on the screen» → «In detail · N ›» → under «Party»: «Buffs on the party "
          "panel» → «Mine, with seconds». In a party cast a buff on a member near the character (Blessing, Increase "
          "AGI): on its row the buff's icon with the seconds left in white, counting down; others' buffs not shown. "
          "«Off»: no buffs on the rows. «All»: as before, everyone's buffs with a time line under each. And a click "
          "on a member's row that casts the skill the game waits for now ends that aim (the cursor an arrow again).",
          "Alt+O → «Інтерфейс» → «Панелі на екрані» → «Детально · N ›» → під «Група»: «Бафи на панелі групи» → «Мої, "
          "із секундами». У групі накладіть баф на учасника поруч із персонажем (Blessing, Increase AGI): у його "
          "рядку значок бафу з білими секундами, що лишилися, — зменшуються; чужі бафи не показуються. «Вимкнено» — "
          "у рядках жодних бафів. «Усі» — як раніше, бафи всіх зі смужкою часу під кожним. І клік по рядку "
          "учасника, що застосовує вміння, на яке чекає гра, тепер закінчує цей приціл (курсор знову стрілка).",
          "Alt+O → «Интерфейс» → «Панели на экране» → «Подробно · N ›» → под «Группа»: «Бафы на панели группы» → "
          "«Мои, с секундами». В группе наложите баф на участника рядом с персонажем (Blessing, Increase AGI): в его "
          "строке значок бафа с белыми секундами, что остались, — уменьшаются; чужие бафы не показываются. "
          "«Выключено» — в строках никаких бафов. «Все» — как раньше, бафы всех с полоской времени под каждым. И "
          "клик по строке участника, применяющий умение, которого ждёт игра, теперь заканчивает этот прицел (курсор "
          "снова стрелка)."}},
        {"refine_chance_25b23", "3.0.25-beta.23", "interface.refine_chance",
         {"Refine chance in the tips and Equipment (off by default)",
          "Шанс заточки в підказках і «Спорядженні» (вимкнено за замовчуванням)",
          "Шанс заточки в подсказках и «Снаряжении» (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Main» → «In detail · N ›» → «Refine chance in tips» on. Point at a weapon or "
          "armour in the bag (Alt+E), the cart or the storage: the tip's last line, blue - «Refine to +5: 60 % · a "
          "failure breaks it», the same chance the refiner NPC says before a refine (DEX and LUK add to it above the "
          "safe level); a sure one without the risk words, a +20 one «Refine: +20, the highest». Accessories and "
          "other things that are not refined: no line. Alt+Q (Equipment): after a worn slot's name «to +5: 60 %». "
          "Off: no such lines.",
          "Alt+O → «Інтерфейс» → «Головне» → «Детально · N ›» → «Шанс заточки в підказках» увімкнути. Наведіть на "
          "зброю чи обладунок у сумці (Alt+E), візку або на складі: останній рядок підказки, блакитний, — «Заточка "
          "до +5: 60 % · невдача зламає річ», той самий шанс, що каже NPC-зброяр перед заточкою (вище безпечного "
          "рівня до нього додають DEX і LUK); напевний — без слів про ризик, на +20 — «Заточка: +20, найвища». "
          "Прикраси й інше, що не точиться, — без рядка. Alt+Q («Спорядження»): після назви вдягнутого слоту «до +5: "
          "60 %». Вимкнено — таких рядків немає.",
          "Alt+O → «Интерфейс» → «Главное» → «Подробно · N ›» → «Шанс заточки в подсказках» включить. Наведите на "
          "оружие или доспех в сумке (Alt+E), тележке или на складе: последняя строка подсказки, голубая, — «Заточка "
          "до +5: 60 % · неудача сломает вещь», тот же шанс, что говорит NPC-оружейник перед заточкой (выше "
          "безопасного уровня к нему добавляют DEX и LUK); верный — без слов о риске, на +20 — «Заточка: +20, "
          "наивысшая». Украшения и прочее, что не точится, — без строки. Alt+Q («Снаряжение»): после названия "
          "надетого слота «до +5: 60 %». Выключено — таких строк нет."}},
        {"taming_chance_25b23", "3.0.25-beta.23", "interface.taming_chance",
         {"Taming chance on the target card (off by default)",
          "Шанс приручення на картці цілі (вимкнено за замовчуванням)",
          "Шанс приручения на карточке цели (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Taming chance on the target card» on. Target a "
          "monster that can become a pet (Poring, Lunatic, Spore...): after its level «taming 22.9 %», higher as its "
          "HP falls; a higher base level than its and more LUK help. Monsters that are not pets: no such words. Off: "
          "as before.",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Шанс приручення на картці цілі» увімкнути. Візьміть у "
          "ціль монстра, якого можна приручити (Poring, Lunatic, Spore...): після рівня — «приручення 22.9 %», "
          "більше, коли його HP падає; допомагають вищий за його базовий рівень і більше LUK. Монстри, яких не "
          "приручають, — без цих слів. Вимкнено — як раніше.",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Шанс приручения на карточке цели» включить. Возьмите в "
          "цель монстра, которого можно приручить (Poring, Lunatic, Spore...): после уровня — «приручение 22.9 %», "
          "больше, когда его HP падает; помогают более высокий, чем у него, базовый уровень и больше LUK. Монстры, "
          "которых не приручают, — без этих слов. Выключено — как раньше."}},
        {"pharmacy_chance_25b23", "3.0.25-beta.23", "interface.pharmacy_chance",
         {"Pharmacy chance in the making list (off by default)",
          "Шанс фармації у списку виготовлення (вимкнено за замовчуванням)",
          "Шанс фармации в списке изготовления (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Windows in the new look» → «Show each window (N)» → «Pharmacy chance in the making "
          "list» on («Choice of things» on too). An Alchemist uses Pharmacy with the materials in the bag: under "
          "each potion of the list «chance 87.5 %» (Learning Potion, Pharmacy, job level, INT, DEX, LUK; a baby's 80 "
          "%). uaro-graphics.log: «chances: a making list of N things». Forging's list: no chance. Off: the names "
          "alone.",
          "Alt+O → «Інтерфейс» → «Вікна в новому вигляді» → «Показати кожне вікно (N)» → «Шанс фармації у списку "
          "виготовлення» увімкнути («Вибір речі» теж). Алхімік застосовує Pharmacy з матеріалами в сумці: під кожним "
          "зіллям списку — «шанс 87.5 %» (Learning Potion, Pharmacy, рівень професії, INT, DEX, LUK; у малюка 80 %). "
          "У uaro-graphics.log: «chances: a making list of N things». Список кування — без шансу. Вимкнено — лише "
          "назви.",
          "Alt+O → «Интерфейс» → «Окна в новом виде» → «Показать каждое окно (N)» → «Шанс фармации в списке "
          "изготовления» включить («Выбор вещи» тоже). Алхимик применяет Pharmacy с материалами в сумке: под каждым "
          "зельем списка — «шанс 87.5 %» (Learning Potion, Pharmacy, уровень профессии, INT, DEX, LUK; у малыша 80 "
          "%). В uaro-graphics.log: «chances: a making list of N things». Список ковки — без шанса. Выключено — "
          "только названия."}},
        {"kill_counts_25b22", "3.0.25-beta.22", "interface.kill_counts",
         {"Kills for all time on the target's card (off by default)",
          "Вбито за весь час на картці цілі (вимкнено за замовчуванням)",
          "Убито за всё время на карточке цели (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Kills for all time» on. Kill a few monsters of one "
          "kind: the target's card says «Lv 3 · killed N» after the level, one more with each kill (a monster the "
          "character hit that dies within 15 s). Another character on this computer counts its own. They are kept "
          "in uaro-graphics\\kills.txt; uaro-graphics.log: «collection: a kill of #1002 - N for all time». Off: the "
          "level alone, as before.",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Вбито за весь час» увімкнути. Вбийте кількох монстрів "
          "одного виду: на картці цілі після рівня — «Lv 3 · вбито N», з кожним вбивством на одного більше (монстр, "
          "якого бив персонаж і який помер за 15 с). Інший персонаж на цьому комп'ютері лічить своїх. Лічба — в "
          "uaro-graphics\\kills.txt; у uaro-graphics.log: «collection: a kill of #1002 - N for all time». "
          "Вимкнено — лише рівень, як раніше.",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Убито за всё время» включить. Убейте нескольких "
          "монстров одного вида: на карточке цели после уровня — «Lv 3 · убито N», с каждым убийством на одного "
          "больше (монстр, которого бил персонаж и который умер за 15 с). Другой персонаж на этом компьютере "
          "считает своих. Счёт — в uaro-graphics\\kills.txt; в uaro-graphics.log: «collection: a kill of #1002 - N "
          "for all time». Выключено — только уровень, как раньше."}},
        {"collection_25b22", "3.0.25-beta.22", "interface.collection",
         {"«Collection»: cards, pets and kills (off by default)",
          "«Колекція»: карти, улюбленці й вбиті (вимкнено за замовчуванням)",
          "«Коллекция»: карты, питомцы и убитые (выключено по умолчанию)"},
         {"Alt+O → «Interface» → «Panels on the screen» → «In detail · N ›» → «Collection: cards, pets, kills» on. "
          "A card icon shows in the character block's second row; it, Ctrl+L or the pad's Start tile opens "
          "«Collection». Open the bag (Alt+E), the cart and the storage once: their cards and pet eggs get a gold dot "
          "on the tabs «Cards N/M» and «Pets N/M»; a card in a worn thing's slot counts too, and a thing picked up "
          "counts at once. «Kills» lists this character's kills, the most first. The wheel or the arrows under the "
          "list scroll; its cross or Esc closes. Off: no icon, Ctrl+L stays the game's.",
          "Alt+O → «Інтерфейс» → «Панелі на екрані» → «Детально · N ›» → «Колекція: карти, улюбленці, вбиті» "
          "увімкнути. У другому ряду блоку персонажа з'являється значок картки; він, Ctrl+L або плитка Start на "
          "паді відкривають «Колекцію». Відкрийте сумку (Alt+E), візок і склад один раз: їхні карти й яйця "
          "улюбленців дістають золоту крапку на вкладках «Карти N/M» і «Улюбленці N/M»; карта в слоті вдягнутої "
          "речі теж рахується, а підібрана річ — одразу. «Вбито» — вбиті цим персонажем, спершу найчастіші. Колесо "
          "або стрілки під списком гортають; хрестик чи Esc закривають. Вимкнено — значка немає, Ctrl+L лишається "
          "за грою.",
          "Alt+O → «Интерфейс» → «Панели на экране» → «Подробно · N ›» → «Коллекция: карты, питомцы, убитые» "
          "включить. Во втором ряду блока персонажа появляется значок карты; он, Ctrl+L или плитка Start на паде "
          "открывают «Коллекцию». Откройте сумку (Alt+E), тележку и склад один раз: их карты и яйца питомцев "
          "получают золотую точку на вкладках «Карты N/M» и «Питомцы N/M»; карта в слоте надетой вещи тоже "
          "считается, а подобранная вещь — сразу. «Убито» — убитые этим персонажем, сначала самые частые. Колесо "
          "или стрелки под списком листают; крестик или Esc закрывают. Выключено — значка нет, Ctrl+L остаётся за "
          "игрой."}},
        // 3.0.25-beta.21 (RO Classic+'s «no loading screens», the owner's pick 10.12 «1, 3,4,5,6,7,8,9», each its own
        // switch): a map changed from the world keeps the world's picture while it loads
        {"seamless_maps_25b21", "3.0.25-beta.21", "",
         {"Map change without the loading screen",
          "Зміна карти без екрана завантаження",
          "Смена карты без экрана загрузки"},
         {"Alt+O → «Interface» → «Main» → «Map change without the loading screen» on. Go through a warp, a Kafra's "
          "teleport, a Butterfly Wing: the world's picture stands for half a second, then the new map - no loading "
          "picture. The first map after choosing a character and a load longer than 2.5 s show the loading picture as "
          "in the game. Off: the loading picture as ever. uaro-graphics.log: «map X: the world's last picture stood "
          "N s while it loaded».",
          "Alt+O → «Інтерфейс» → «Головне» → «Зміна карти без екрана завантаження» увімкнути. Пройдіть через варп, "
          "телепорт Кафри, Крило метелика: картинка світу стоїть пів секунди, потім нова карта — без картинки "
          "завантаження. Перша карта після вибору персонажа й завантаження довше за 2,5 с показують картинку "
          "завантаження, як у грі. Вимкнено — картинка завантаження, як завжди. У uaro-graphics.log: «map X: the "
          "world's last picture stood N s while it loaded».",
          "Alt+O → «Интерфейс» → «Главное» → «Смена карты без экрана загрузки» включить. Пройдите через варп, "
          "телепорт Кафры, Крыло бабочки: картинка мира стоит полсекунды, потом новая карта — без картинки "
          "загрузки. Первая карта после выбора персонажа и загрузка дольше 2,5 с показывают картинку загрузки, как в "
          "игре. Выключено — картинка загрузки, как всегда. В uaro-graphics.log: «map X: the world's last picture "
          "stood N s while it loaded»."}},
        // 3.0.25-beta.20 (option 1 of 10.12, the owner's «делай по рекомендациям»; R-5CCAWA and the three deaths
        // before it): the first map that begins while DLSS starts in the background waits for that start
        {"dlss_first_map_25b20", "3.0.25-beta.20", "",
         {"DLSS: the first map waits for DLSS's start, the renderer does not die",
          "DLSS: перша карта чекає запуску DLSS, рендерер не вмирає",
          "DLSS: первая карта ждёт запуска DLSS, рендерер не умирает"},
         {"An NVIDIA RTX card with DLSS on (Alt+O → «Screen and renderer» → «Smoothing» → «NVIDIA DLSS»): start the "
          "game and enter a map at once, in its first 5-8 seconds. The map's loading may stand a few seconds longer "
          "(10 s at most), then the game goes on with DLSS. uaro-graphics.log: «DLSS: a map begins while its start "
          "runs in the background ... the map waits for it», then «DLSS: the map waited N s for its start» and «... "
          "ready (NVIDIA DLSS through Streamline ...)»; never «the picture stops here, restart the game».",
          "Відеокарта NVIDIA RTX з увімкненим DLSS (Alt+O → «Екран і рендер» → «Згладжування» → «NVIDIA DLSS»): "
          "запустіть гру й одразу увійдіть на карту, у перші 5-8 секунд. Завантаження карти може постояти на кілька "
          "секунд довше (щонайбільше 10 с), потім гра йде далі з DLSS. У uaro-graphics.log: «DLSS: a map begins while "
          "its start runs in the background ... the map waits for it», далі «DLSS: the map waited N s for its start» "
          "і «... ready (NVIDIA DLSS through Streamline ...)»; ніколи «the picture stops here, restart the game».",
          "Видеокарта NVIDIA RTX с включённым DLSS (Alt+O → «Экран и рендер» → «Сглаживание» → «NVIDIA DLSS»): "
          "запустите игру и сразу войдите на карту, в первые 5-8 секунд. Загрузка карты может постоять на несколько "
          "секунд дольше (не больше 10 с), потом игра идёт дальше с DLSS. В uaro-graphics.log: «DLSS: a map begins "
          "while its start runs in the background ... the map waits for it», затем «DLSS: the map waited N s for its "
          "start» и «... ready (NVIDIA DLSS through Streamline ...)»; никогда «the picture stops here, restart the "
          "game»."}},
        // 3.0.25-beta.19 (R-TWJ76D, R-KQNW22 «від'єднав ігровий майстер» right after the player's own packet): the
        // server's @autotrade in its own words, no drop report
        {"autotrade_words_25b19", "3.0.25-beta.19", "",
         {"@autotrade: «your shop trades on without you», not «a game master disconnected you»",
          "@autotrade: «лавка торгує далі без вас», а не «вас від'єднав ігровий майстер»",
          "@autotrade: «лавка торгует дальше без вас», а не «вас отключил игровой мастер»"},
         {"A merchant: open a shop (Vending), then type @autotrade in the chat. The game's «Disconnected from "
          "Server.» box says under it «Your shop trades on without you (@autotrade) ...», not «A game master "
          "disconnected you.»; the game does not log in again by itself, and the shop stays on the map. No "
          "disconnect report goes: uaro-graphics.log «net trail: not sent - the character's shop trades on without "
          "the game (@autotrade)».",
          "Торговець: відкрийте лавку (Vending), потім напишіть у чат @autotrade. Під вікном гри «Disconnected from "
          "Server.» написано «Ваша лавка торгує далі без вас (@autotrade) ...», а не «Вас від'єднав ігровий "
          "майстер.»; гра сама не входить знову, а лавка лишається на карті. Звіт про розрив не йде: у "
          "uaro-graphics.log «net trail: not sent - the character's shop trades on without the game (@autotrade)».",
          "Торговец: откройте лавку (Vending), затем напишите в чат @autotrade. Под окном игры «Disconnected from "
          "Server.» написано «Ваша лавка торгует дальше без вас (@autotrade) ...», а не «Вас отключил игровой "
          "мастер.»; игра сама не входит снова, а лавка остаётся на карте. Отчёт о разрыве не уходит: в "
          "uaro-graphics.log «net trail: not sent - the character's shop trades on without the game (@autotrade)»."}},
        // 3.0.25-beta.18 (the reports since 6.12): R-WCCPRM «магнум брейк некорректно, взрив білим» - a face of three
        // corners laid over stays faceted only in a mage's ice and stone; R-U5M8GQ «ставлю 1 лям зені ... ставить
        // рандомно або 1 зені або 10 зені» - the zeny typed in «Обмін» reaches the game's own field whole
        {"magnum_break_25b18", "3.0.25-beta.18", "",
         {"Magnum Break's burst is fire again, not a white shape",
          "Вибух Magnum Break знову вогняний, а не біла пляма",
          "Взрыв Magnum Break снова огненный, а не белое пятно"},
         {"Alt+O → «Effects» → «Skills» → «Skills' look»: «Redrawn» or «Redrawn, soft». A Swordsman's, Knight's or "
          "Crusader's Magnum Break: the burst around the character is the fire's ring as the game paints it, "
          "tinted - no flat white shape over it. Bash, Bowling Bash and the other skills that are not a mage's keep "
          "their sparks and bursts the same way. Storm Gust's ice spikes and the mages' ice and stone stay faceted, "
          "as before.",
          "Alt+O → «Ефекти» → «Уміння» → «Вигляд умінь»: «Перемальовані» або «Перемальовані, м'які». Magnum Break "
          "мечника, лицаря чи хрестоносця: вибух навколо персонажа — вогняне кільце, як його малює гра, "
          "підфарбоване, — без пласкої білої плями поверх. Bash, Bowling Bash та інші вміння не магів так само "
          "зберігають свої іскри й вибухи. Шипи льоду Storm Gust і лід та камінь магів лишаються гранчастими, як "
          "раніше.",
          "Alt+O → «Эффекты» → «Умения» → «Вид умений»: «Перерисованные» или «Перерисованные, мягкие». Magnum Break "
          "мечника, рыцаря или крестоносца: взрыв вокруг персонажа — огненное кольцо, как его рисует игра, "
          "подкрашенное, — без плоского белого пятна поверх. Bash, Bowling Bash и другие умения не магов так же "
          "сохраняют свои искры и взрывы. Шипы льда Storm Gust и лёд и камень магов остаются гранёными, как "
          "раньше."}},
        {"trade_zeny_25b18", "3.0.25-beta.18", "interface.trade",
         {"Trade: the zeny you type is the zeny offered - 1 000 000 stays 1 000 000",
          "Обмін: скільки зені вписали, стільки й пропонується — 1 000 000 лишається 1 000 000",
          "Обмен: сколько зени вписали, столько и предлагается — 1 000 000 остаётся 1 000 000"},
         {"Trade a friend (or your second character): in «Trade» type a sum into «Zeny» - a big one, 1000000 - and "
          "press «Ready». The friend's side shows exactly that sum, not 1 or 10; after «Trade» the zeny moves whole. "
          "Then type a smaller sum before «Ready» once more - it is the one offered. uaro-graphics.log has no line "
          "«trade: the game's zeny field ... - the zeny typed not offered».",
          "Обмін із другом (або своїм другим персонажем): у вікні «Обмін» впишіть суму в «Зені» — велику, 1000000 — "
          "і натисніть «Готово». У друга видно саме цю суму, а не 1 чи 10; після «Обмін» зені переходять повністю. "
          "Потім ще раз впишіть меншу суму перед «Готово» — пропонується саме вона. У uaro-graphics.log немає рядка "
          "«trade: the game's zeny field ... - the zeny typed not offered».",
          "Обмен с другом (или своим вторым персонажем): в окне «Обмен» впишите сумму в «Зени» — большую, 1000000 — "
          "и нажмите «Готово». У друга видна именно эта сумма, а не 1 или 10; после «Обмен» зени переходят целиком. "
          "Потом ещё раз впишите меньшую сумму перед «Готово» — предлагается именно она. В uaro-graphics.log нет "
          "строки «trade: the game's zeny field ... - the zeny typed not offered»."}},
        {"winter_white_25b17", "3.0.25-beta.17", "effects.seasons",
         {"White winter snow, not lilac: no grey after the map loads, Geffen no bluer than Lutie, smooth road edges",
          "Білий зимовий сніг, не бузковий: не сіріє після завантаження, Гефен не синіший за Лютіє, рівний край доріг",
          "Белый зимний снег, не лиловый: не сереет после загрузки, Гефен не синее Лютие, ровный край дорог"},
         {"«Season» → «Winter» (or «Auto» - December is winter). The snow lies white and whole in Prontera, Geffen "
          "and the fields; in the light it stays white - «Cool winter colours» now cool the shade above all, the "
          "lit snow half as much. In Geffen the snow is no bluer than in Lutie itself: its own violet look leaves "
          "the winter's cool colours and lilac light little room, and Lutie has its own colours alone, as before "
          "the seasons. Geffen's squares are trodden snow with the stone through in rare light spots (no dark "
          "slush patches); the field roads' edge smooth, no steps along the tiles (3.0.25-beta.17), and a road a "
          "tile wide whole along its length. Right after a map loads the roads ease "
          "in over 3 s (was 1.5); uaro-graphics.log «living ground: X's roads, roofs and paths under the snow from "
          "now - the cells came N s after the map showed». Between the snowfalls a few flakes fall all the time "
          "(Payon and Alberta now and then): Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», "
          "«In detail · N ›» - «Light snow between the snowfalls», «Winter light as in Lutie», «Icicles on the "
          "eaves» and «Breath in the frost» all on. In Payon and Alberta in January the snow lies nearly whole "
          "(«Season» → «Winter» shows January).",
          "«Пора року» → «Зима» (або «Авто» — грудень і так зима). Сніг лежить білий і суцільний у Пронтері, "
          "Гефені та в полях; на світлі він лишається білим — «Холодні зимові барви» тепер холодять передусім "
          "тінь, освітлений сніг удвічі менше. У Гефені сніг не синіший, ніж у самій Лютіє: його власний фіалковий "
          "вигляд лишає зимовим холодним барвам і бузковому світлу мало місця, а Лютіє має лише свої барви, як до "
          "пір року. Площі Гефена — утоптаний сніг, камінь видно рідкими світлими плямами (без темних плям, схожих "
          "на сльоту); край доріг у полях рівний, без сходинок по плитках (3.0.25-beta.17), а дорога завширшки в "
          "одну плитку суцільна по всій довжині. Одразу після завантаження карти дороги "
          "проявляються за 3 с (було 1,5); у uaro-graphics.log «living ground: X's roads, roofs and paths under "
          "the snow from now - the cells came N s after the map showed». Між снігопадами весь час падають рідкі "
          "сніжинки (у Пайоні й Альберті — часом): Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на "
          "карті», «Детально · N ›» — «Легкий сніг між снігопадами», «Зимове світло, як у Лютіє», «Бурульки на "
          "карнизах» і «Пара з рота на морозі» увімкнені. У Пайоні й Альберті в січні сніг лежить майже суцільно "
          "(«Пора року» → «Зима» показує січень).",
          "«Время года» → «Зима» (или «Авто» — декабрь и так зима). Снег лежит белый и сплошной в Пронтере, Гефене "
          "и в полях; на свету он остаётся белым — «Холодные зимние краски» теперь холодят прежде всего тень, "
          "освещённый снег вдвое меньше. В Гефене снег не синее, чем в самой Лютие: его собственный фиолетовый вид "
          "оставляет зимним холодным краскам и лиловому свету мало места, а у Лютие только свои краски, как до "
          "времён года. Площади Гефена — утоптанный снег, камень виден редкими светлыми пятнами (без тёмных пятен, "
          "похожих на слякоть); край дорог в полях ровный, без ступенек по плиткам (3.0.25-beta.17), а дорога "
          "шириной в одну плитку сплошная по всей длине. Сразу после загрузки карты дороги "
          "проявляются за 3 с (было 1,5); в uaro-graphics.log «living ground: X's roads, roofs and paths under the "
          "snow from now - the cells came N s after the map showed». Между снегопадами всё время падают редкие "
          "снежинки (в Пайоне и Альберте — иногда): Alt+O → «Картинка» → «День, ночь и времена года» → «Времена "
          "года на карте», «Подробно · N ›» — «Лёгкий снег между снегопадами», «Зимний свет, как в Лютие», "
          "«Сосульки на карнизах» и «Пар изо рта на морозе» включены. В Пайоне и Альберте в январе снег лежит "
          "почти сплошь («Время года» → «Зима» показывает январь)."}},
        // 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи (по умолчанию выключены): сосульки по карнизам ... пар изо рта
        // на морозе», «ты про елку говорил в пронте. я ее так и не нашел», «а чего сакура в пронте постоянно летает
        // даже зимой?»)
        {"winter_trifles_25b13", "3.0.25-beta.13", "effects.seasons",
         {"Icicles on the eaves, breath in the frost; the holiday's days told in Alt+O; nothing falls from frosted trees",
          "Бурульки на карнизах, пара з рота на морозі; дні свята в Alt+O; із заінеєних дерев нічого не падає",
          "Сосульки на карнизах, пар изо рта на морозе; дни праздника в Alt+O; с заиндевевших деревьев ничего не "
          "падает"},
         {"Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», in the group's «In detail · N ›» two "
          "boxes, on since 3.0.25-beta.15: «Icicles on the eaves» and «Breath in the frost»; «Season» → «Winter» (or "
          "«Auto» - December is winter). In Prontera icicles hang along the roofs' eaves - most short, now and then a "
          "long one, a glint running down one now and then; uaro-graphics.log «map objects: prontera - … garland bulbs "
          "and N icicles along its roofs' eaves» and «holiday lights: on prontera - … N icicles (M in sight)». Stand on "
          "the snow under the open sky: your character and the other players breathe out a little cloud at the face "
          "every few seconds, it rises and melts away - the log «breath: on prontera - N characters breathing in the "
          "frost»; no snow (summer, dungeons, houses) - none. With «Holiday» on «Auto» before 15 December the rows of "
          "the garlands, the tree and the fireworks say their days and how to see them now («Holiday» → «Always»); the "
          "tree's says where it stands (the flowerbed north-west of the fountain) and that it comes with Prontera "
          "entered anew. «Season» → «Winter» with Alt+O → «Picture» → «Grass and trees» → «Leaves from the trees»: "
          "nothing falls from the frosted crowns; «Spring» - sakura petals from the blooming ones (Direct3D 12).",
          "Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті», у «Детально · N ›» групи дві нові "
          "галочки, увімкнені з 3.0.25-beta.15: «Бурульки на карнизах» і «Пара з рота на морозі»; «Пора року» → "
          "«Зима» (або «Авто» — грудень і так зима). У Пронтері вздовж карнизів дахів висять бурульки — здебільшого "
          "короткі, зрідка довга, часом по одній пробігає відблиск; у uaro-graphics.log «map objects: prontera - … "
          "garland bulbs and N icicles along its roofs' eaves» і «holiday lights: on prontera - … N icicles (M in "
          "sight)». Постійте на снігу під відкритим небом: ваш персонаж та інші гравці що кілька секунд видихають "
          "хмаринку біля обличчя, вона піднімається й тане — у лозі «breath: on prontera - N characters breathing in "
          "the frost»; без снігу (літо, підземелля, будинки) — нічого. Зі «Свято» на «Авто» до 15.12 рядки гірлянд, "
          "ялинки й феєрверку пишуть свої дні й як побачити зараз («Свято» → «Завжди»); у ялинки — де вона стоїть (у "
          "квітнику на північний захід від фонтана) і що з'являється, коли знову зайти в Пронтеру. «Пора року» → "
          "«Зима» з Alt+O → «Картинка» → «Трава й дерева» → «Листя з дерев»: із заінеєних крон нічого не падає; "
          "«Весна» — з квітучих падають пелюстки сакури (Direct3D 12).",
          "Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте», в «Подробно · N ›» группы две "
          "новые галочки, включённые с 3.0.25-beta.15: «Сосульки на карнизах» и «Пар изо рта на морозе»; «Время "
          "года» → «Зима» (или «Авто» — декабрь и так зима). В Пронтере вдоль карнизов крыш висят сосульки — в "
          "основном короткие, изредка длинная, иногда по одной пробегает блик; в uaro-graphics.log «map objects: "
          "prontera - … garland bulbs and N icicles along its roofs' eaves» и «holiday lights: on prontera - … N "
          "icicles (M in sight)». Постойте на снегу под открытым небом: ваш персонаж и другие игроки каждые несколько "
          "секунд выдыхают облачко у лица, оно поднимается и тает — в логе «breath: on prontera - N characters "
          "breathing in the frost»; без снега (лето, подземелья, дома) — ничего. С «Праздник» на «Авто» до 15.12 "
          "строки гирлянд, ёлки и фейерверка пишут свои дни и как увидеть сейчас («Праздник» → «Всегда»); у ёлки — "
          "где она стоит (в цветнике к северо-западу от фонтана) и что появляется, когда снова зайти в Пронтеру. "
          "«Время года» → «Зима» с Alt+O → «Картинка» → «Трава и деревья» → «Листья с деревьев»: с заиндевевших крон "
          "ничего не падает; «Весна» — с цветущих падают лепестки сакуры (Direct3D 12)."}},
        // 3.0.25-beta.12 (the owner 9.12 «сделай» - the MCP check's proposal): the game's own camera turned back as the
        // 3D view ends - not left where the 3D view looked
        {"camera_back_25b12", "3.0.25-beta.12", "",
         {"The 2D camera after the 3D view: turned back as it was",
          "2D-камера після 3D-режиму: повертається, як була",
          "2D-камера после 3D-режима: возвращается, как была"},
         {"In Prontera turn the 3D view on (its button on the interface or Ctrl+Shift+V), look the other way - south - "
          "and leave it: the 2D camera is turned as it was before the 3D view (north, as a rule), not where the 3D view "
          "looked; a house no longer hides the character. uaro-graphics.log: «3D view: the game's own camera turned "
          "back to …». Went into a building while in the 3D view - after it the camera as the game puts it there (45°).",
          "У Пронтері увімкніть 3D-режим (його кнопка на інтерфейсі або Ctrl+Shift+V), подивіться в інший бік — на "
          "південь — і вийдіть: 2D-камера повернута так, як була до 3D-режиму (зазвичай на північ), а не туди, куди "
          "дивився 3D-режим; будинок більше не закриває персонажа. У uaro-graphics.log: «3D view: the game's own "
          "camera turned back to …». Зайшли в будинок у 3D-режимі — після виходу камера така, як гра ставить її там "
          "(45°).",
          "В Пронтере включите 3D-режим (его кнопка на интерфейсе или Ctrl+Shift+V), посмотрите в другую сторону — на "
          "юг — и выйдите: 2D-камера повернута так, как была до 3D-режима (обычно на север), а не туда, куда смотрел "
          "3D-режим; дом больше не закрывает персонажа. В uaro-graphics.log: «3D view: the game's own camera turned "
          "back to …». Зашли в дом в 3D-режиме — после выхода камера такая, как игра ставит её там (45°)."}},
        // 3.0.25-beta.7 (the seasons page's 10, 11, 26-28, the seasons' fourth beta): spring's blossom, the bright
        // autumn, the winter's windows, login screen, launcher and minimap
        {"winter_25b7", "3.0.25-beta.7", "effects.seasons",
         {"Seasons, part 4: blossom in spring, bright autumn, snow on the windows, the login screen and the minimap",
          "Пори року, частина 4: цвітіння навесні, яскрава осінь, сніг на вікнах, екран входу й мінікарта",
          "Времена года, часть 4: цветение весной, яркая осень, снег на окнах, экран входа и миникарта"},
         {"Turn on Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», and in the group's «In detail "
          "· N ›» the new boxes under it («Blossom in spring», «Bright autumn», «Winter interface», «Winter login "
          "screen», «Winter minimap»); the crowns need «Autumn and winter crowns» and «Trees of different shades». "
          "«Season» → «Spring» (April): on prt_fild08 or pay_fild01 some of the trees bloom whole, white to pink - "
          "uaro-graphics.log «trees: prt_fild08 - the crowns blossom» (Rachel's lands bloom in May alone). «Season» → "
          "«Autumn»: most crowns turned whole, each its own yellow, gold, orange or red, the grass drier (with «Grass "
          "by the season»), the 3D view's grass yellow - the log «trees: … - the crowns bright autumn»; without "
          "«Bright autumn» the old patches. «Season» → «Winter» (by itself December to February): the new interface's "
          "windows (NPC talk, pets, shops, emotions…) with snow lying along their top edge and frost in their corners "
          "- the log «uaui: the theme …, winter's frost on the windows ([effects] season_ui)»; snow falling on the "
          "login screen (the log «login: the winter's snow over the login screen on»); the minimap and the big map "
          "whiter where snow lies, the water kept - the log «minimap: prt_fild08's picture whitened by the snow lying "
          "(…)». The launcher: snow falling over its winter picture (December to February, while that picture shows "
          "and the launcher is in front); from 3.0.25-beta.8 the flakes bigger and more, each with a soft grey-blue "
          "rim - seen over the light snow too, round on the login screen. Direct3D 12 and 11 alike.",
          "Увімкніть Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті», а в «Детально · N ›» групи — "
          "нові галочки під нею («Цвітіння навесні», «Яскрава осінь», «Зимовий інтерфейс», «Зимовий екран входу», "
          "«Зимова мінікарта»); кронам потрібні «Осінні та зимові крони» і «Дерева різних відтінків». «Пора року» → "
          "«Весна» (квітень): на prt_fild08 чи pay_fild01 частина дерев цвіте цілком, від білого до рожевого — у "
          "uaro-graphics.log «trees: prt_fild08 - the crowns blossom» (землі Рахель цвітуть лише в травні). «Пора "
          "року» → «Осінь»: більшість крон жовтіє цілком, кожна своїм жовтим, золотим, помаранчевим чи червоним, трава "
          "сухіша (з «Трава за сезоном»), трава 3D-режиму жовта — у лозі «trees: … - the crowns bright autumn»; без "
          "«Яскрава осінь» — старі плями. «Пора року» → «Зима» (саме — з грудня по лютий): вікна нового інтерфейсу "
          "(розмова з NPC, улюбленці, крамниці, емоції…) зі снігом уздовж верхнього краю й інеєм у кутах — у лозі "
          "«uaui: the theme …, winter's frost on the windows ([effects] season_ui)»; на екрані входу падає сніг (у "
          "лозі «login: the winter's snow over the login screen on»); мінікарта й велика карта біліші там, де лежить "
          "сніг, вода лишається — у лозі «minimap: prt_fild08's picture whitened by the snow lying (…)». Лаунчер: над "
          "зимовою картинкою падає сніг (з грудня по лютий, поки ця картинка на екрані й лаунчер попереду); з "
          "3.0.25-beta.8 сніжинки більші й частіші, кожна з м'яким сіро-блакитним обідком — їх видно й над світлим "
          "снігом, на екрані входу круглі. Direct3D 12 і 11 однаково.",
          "Включите Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте», а в «Подробно · N ›» "
          "группы — новые галочки под ней («Цветение весной», «Яркая осень», «Зимний интерфейс», «Зимний экран входа», "
          "«Зимняя миникарта»); кронам нужны «Осенние и зимние кроны» и «Деревья разных оттенков». «Время года» → "
          "«Весна» (апрель): на prt_fild08 или pay_fild01 часть деревьев цветёт целиком, от белого до розового — в "
          "uaro-graphics.log «trees: prt_fild08 - the crowns blossom» (земли Рахель цветут только в мае). «Время года» "
          "→ «Осень»: большинство крон желтеет целиком, каждая своим жёлтым, золотым, оранжевым или красным, трава "
          "суше (с «Трава по сезону»), трава 3D-режима жёлтая — в логе «trees: … - the crowns bright autumn»; без "
          "«Яркая осень» — старые пятна. «Время года» → «Зима» (само — с декабря по февраль): окна нового интерфейса "
          "(разговор с NPC, питомцы, лавки, эмоции…) со снегом вдоль верхнего края и инеем в углах — в логе «uaui: the "
          "theme …, winter's frost on the windows ([effects] season_ui)»; на экране входа падает снег (в логе «login: "
          "the winter's snow over the login screen on»); миникарта и большая карта белее там, где лежит снег, вода "
          "остаётся — в логе «minimap: prt_fild08's picture whitened by the snow lying (…)». Лаунчер: над зимней "
          "картинкой падает снег (с декабря по февраль, пока эта картинка на экране и лаунчер впереди); с "
          "3.0.25-beta.8 снежинки крупнее и чаще, у каждой мягкий серо-голубой ободок — их видно и над светлым снегом, "
          "на экране входа круглые. Direct3D 12 и 11 одинаково."}},
        // 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page, winter's third beta): the
        // roofs white, the holiday (garlands, Lutie's tree in Prontera, the new year's fireworks), the windows lit
        // earlier, the winter's sounds
        {"winter_25b6", "3.0.25-beta.6", "effects.seasons",
         {"Winter's roofs and the holiday: white roofs, garlands, the tree in Prontera, fireworks, winter sounds",
          "Зимові дахи й свято: білі дахи, гірлянди, ялинка в Пронтері, феєрверк, звуки зими",
          "Зимние крыши и праздник: белые крыши, гирлянды, ёлка в Пронтере, фейерверк, звуки зимы"},
         {"Turn on Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», and in the group's «In detail "
          "· N ›» the new boxes under it («White roofs», «Windows lit earlier in winter», «Winter sounds», «Snow "
          "crunching underfoot», «Garlands on the roofs», «Lutie's tree in Prontera», «New Year's fireworks»); "
          "«Season» → «Winter»; «Holiday» → «Always» shows the holiday on any day (by itself from 15.12 to 15.01). "
          "prt_fild08 or Prontera: the houses' sloping roofs white, a soft darker line along their edges (with «Snow "
          "in winter»; the log «living ground: … the roofs white»). Prontera: coloured bulbs along the houses' eaves, "
          "twinkling, brighter at night, hidden behind the roofs - uaro-graphics.log «map objects: prontera - N "
          "garland bulbs along its roofs' eaves» (some 3000) and «holiday lights: on prontera - …»; any town likewise. "
          "Lutie's tree in the flowerbed north-west of the fountain - after entering Prontera again (the log «holiday: "
          "Lutie's tree in prontera - 29 models and 13 twinkles…»). With Alt+O → «Sound and notifications» → «Sound» → "
          "«Sounds of the world»: on a winter field the wind, no birds or insects, the brooks quieter, your steps "
          "crunch on the snow (the log «world sounds: winter on …»). With «Windows lit at night» the windows light up "
          "earlier at dusk. The fireworks: on New Year's night 00:00-00:10 by the computer's clock, with «Holiday» → "
          "«Always» also each hour's first minute - rockets rise and burst over the picture, in the 3D view in the sky "
          "before the camera, behind the houses hidden. Direct3D 12 and 11 alike - from 3.0.25-beta.9 «Holiday» → "
          "«Always» under Direct3D 12 too (before it, there only the holiday's own days showed garlands and "
          "fireworks).",
          "Увімкніть Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті», а в «Детально · N ›» групи — "
          "нові галочки під нею («Білі дахи», «Вікна раніше взимку», «Звуки зими», «Скрип снігу під ногами», «Гірлянди "
          "на дахах», «Ялинка Лютьє в Пронтері», «Новорічний феєрверк»); «Пора року» → «Зима»; «Свято» → «Завжди» "
          "показує свято будь-якого дня (саме — з 15.12 по 15.01). prt_fild08 чи Пронтера: похилі дахи будинків білі, "
          "по їхньому краю м'яка темніша лінія (з «Сніг узимку»; у лозі «living ground: … the roofs white»). Пронтера: "
          "кольорові лампочки вздовж карнизів будинків, мерехтять, уночі яскравіші, за дахами сховані — у "
          "uaro-graphics.log «map objects: prontera - N garland bulbs along its roofs' eaves» (близько 3000) і "
          "«holiday lights: on prontera - …»; у будь-якому місті так само. Ялинка Лютьє на клумбі на північний захід "
          "від фонтана — після нового входу в Пронтеру (у лозі «holiday: Lutie's tree in prontera - 29 models and 13 "
          "twinkles…»). З Alt+O → «Звук і сповіщення» → «Звук» → «Звуки світу»: на зимовому полі вітер, без птахів і "
          "комах, струмки тихіші, кроки по снігу скриплять (у лозі «world sounds: winter on …»). З «Вікна світяться "
          "вночі» вікна в сутінках спалахують раніше. Феєрверк: у новорічну ніч 00:00-00:10 за годинником комп'ютера, "
          "зі «Свято» → «Завжди» ще й першу хвилину кожної години — ракети злітають і розриваються над картинкою, у "
          "3D-режимі в небі перед камерою, за будинками сховані. Direct3D 12 і 11 однаково — з 3.0.25-beta.9 «Свято» → "
          "«Завжди» і під Direct3D 12 (раніше там гірлянди й феєрверк були лише у святкові дні).",
          "Включите Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте», а в «Подробно · N ›» "
          "группы — новые галочки под ней («Белые крыши», «Окна раньше зимой», «Звуки зимы», «Скрип снега под ногами», "
          "«Гирлянды на крышах», «Ёлка Лютье в Пронтере», «Новогодний фейерверк»); «Время года» → «Зима»; «Праздник» → "
          "«Всегда» показывает праздник в любой день (сам — с 15.12 по 15.01). prt_fild08 или Пронтера: скатные крыши "
          "домов белые, по их краю мягкая тёмная линия (с «Снег зимой»; в логе «living ground: … the roofs white»). "
          "Пронтера: цветные лампочки вдоль карнизов домов, мерцают, ночью ярче, за крышами скрыты — в "
          "uaro-graphics.log «map objects: prontera - N garland bulbs along its roofs' eaves» (около 3000) и «holiday "
          "lights: on prontera - …»; в любом городе так же. Ёлка Лютье на клумбе к северо-западу от фонтана — после "
          "нового входа в Пронтеру (в логе «holiday: Lutie's tree in prontera - 29 models and 13 twinkles…»). С Alt+O "
          "→ «Звук и уведомления» → «Звук» → «Звуки мира»: на зимнем поле ветер, без птиц и насекомых, ручьи тише, "
          "шаги по снегу скрипят (в логе «world sounds: winter on …»). С «Окна светятся ночью» окна в сумерках "
          "загораются раньше. Фейерверк: в новогоднюю ночь 00:00-00:10 по часам компьютера, с «Праздник» → «Всегда» "
          "ещё и первую минуту каждого часа — ракеты взлетают и рвутся над картинкой, в 3D-режиме в небе перед "
          "камерой, за домами скрыты. Direct3D 12 и 11 одинаково — с 3.0.25-beta.9 «Праздник» → «Всегда» и под "
          "Direct3D 12 (раньше там гирлянды и фейерверк были только в праздничные дни)."}},
        // 3.0.25-beta.5 (the owner 9.12 «делай все, все нравится» - the seasons page, winter's second beta): its
        // air and water - the schedule's snowfall and the snow it lays, the north's blizzards, ice, frozen falls, the
        // sea, the sky, the short day, the cool colours
        {"winter_25b5", "3.0.25-beta.5", "effects.seasons",
         {"Winter's air and water: snowfalls, blizzards, ice, frozen waterfalls, the sea, the sky, the short day",
          "Зимове повітря й вода: снігопади, хуртовини, лід, замерзлі водоспади, море, небо, короткий день",
          "Зимний воздух и вода: снегопады, метели, лёд, замёрзшие водопады, море, небо, короткий день"},
         {"Turn on Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», and in the group's «In detail "
          "· N ›» the new boxes under it («Snowfall by the schedule», «Snow builds up and melts», «Blizzards in the "
          "north», «Ice on lakes and rivers», «Frozen waterfalls», «The sea in winter», «Winter sky and horizon», "
          "«Short winter day», «Cool winter colours»); «Season» → «Winter». The snowfalls and blizzards need «Weather: "
          "rain, snow, sand» → «Precipitation», the ice and the sea «Water» → «Modern water». geffen: the lake round "
          "the town under ice - light, matte, cracked, snow along its banks and in drifts. izlude or alberta: the sea "
          "greyer and calmer, slush along the shore. Prontera's fields: once in two hours some twenty minutes of snow, "
          "for everyone at the same moment - uaro-graphics.log on entering a map: «weather: the winter's next snowfall "
          "over prt_fild08 in N min»; while it falls the ground grows whiter, after it melts for an hour. Where it "
          "rains, in winter it snows (with «Weather» → «Auto (the map's own)»); no leaves fall in Payon. ra_fild01 "
          "(Rachel) or Lutie: in a snowfall, once in half an hour, a minute or so of blizzard - thick fast snow on the "
          "wind, white air, the distance hidden; the log «weather: a blizzard over …». In the 3D view the sky paler, "
          "the clouds greyer and more, dawn and dusk pink, the panorama's far land white. With «Clock» → «Auto (the "
          "computer's clock)» the winter's day breaks at 7:30 and darkens at 17:00. The colours a little cooler on the "
          "snow. «Season» → «Spring» on ra_fild01: the last snow in patches, the ground wet, with puddles. Direct3D 12 "
          "only: the map file's waterfalls frozen, with icicles (the log «waterfalls: … frozen»). The rest Direct3D 12 "
          "and 11 alike. From 3.0.25-beta.9 no pollen in the air while snow lies (with «Snow in winter»; the log "
          "«weather: pollen over …» only where the ground is green). From 3.0.25-beta.10 Izlude's and Alberta's water "
          "a sea (before it, taken for a lake: Izlude's sea froze over) - the log «water: izlude's a sea (0.49 of its "
          "outline under the water)». From 3.0.25-beta.11 no snow on the water (before it, «Snow in winter» lay on the "
          "sea's floor seen through it: Izlude's sea white) - the log «snow: none under izlude's water - its line …».",
          "Увімкніть Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті», а в «Детально · N ›» групи — "
          "нові галочки під нею («Снігопад за розкладом», «Сніг накопичується й тане», «Хуртовини на півночі», «Лід на "
          "озерах і річках», «Замерзлі водоспади», «Море взимку», «Зимове небо й обрій», «Короткий зимовий день», "
          "«Холодні зимові барви»); «Пора року» → «Зима». Снігопадам і хуртовинам потрібні «Погода: дощ, сніг, пісок» "
          "→ «Опади», льоду й морю — «Вода» → «Сучасна вода». geffen: озеро навколо міста під льодом — світлим, "
          "матовим, у тріщинах, зі снігом біля берегів і наметами. izlude чи alberta: море сіріше й тихіше, біля "
          "берега шуга. Поля Пронтери: раз на дві години хвилин двадцять іде сніг, в усіх в одну мить — у "
          "uaro-graphics.log при вході на карту: «weather: the winter's next snowfall over prt_fild08 in N min»; поки "
          "падає, земля білішає, потім з годину тане. Де йде дощ, узимку падає сніг (з «Погода» → «Авто (своя погода "
          "карти)»); у Пайоні листя не летить. ra_fild01 (Рахель) чи Лютіє: у снігопад раз на пів години "
          "хвилину-півтори хуртовина — густий швидкий сніг за вітром, біле повітря, далечінь ховається; у лозі "
          "«weather: a blizzard over …». У 3D-режимі небо блідіше, хмари сіріші й густіші, світанок і захід рожеві, "
          "далека земля панорами біла. З «Годинник» → «Авто (годинник комп'ютера)» зимовий день світає о 7:30 і "
          "смеркає о 17:00. Барви на снігу трохи холодніші. «Пора року» → «Весна» на ra_fild01: останній сніг плямами, "
          "мокра земля з калюжами. Лише Direct3D 12: водоспади з файлу карти замерзлі, з бурульками (у лозі "
          "«waterfalls: … frozen»). Решта — Direct3D 12 і 11 однаково. З 3.0.25-beta.9 у повітрі немає пилку, поки "
          "лежить сніг (з «Сніг узимку»; у лозі «weather: pollen over …» лише там, де земля зелена). З 3.0.25-beta.10 "
          "вода Ізлюда й Альберти — море (раніше її брало за озеро: море Ізлюда замерзало) — у лозі «water: izlude's a "
          "sea (0.49 of its outline under the water)». З 3.0.25-beta.11 снігу на воді немає (раніше «Сніг узимку» "
          "лягав на дно, видне крізь воду: море Ізлюда біле) — у лозі «snow: none under izlude's water - its line …».",
          "Включите Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте», а в «Подробно · N ›» "
          "группы — новые галочки под ней («Снегопад по расписанию», «Снег копится и тает», «Метели на севере», «Лёд "
          "на озёрах и реках», «Замёрзшие водопады», «Море зимой», «Зимнее небо и горизонт», «Короткий зимний день», "
          "«Холодные зимние краски»); «Время года» → «Зима». Снегопадам и метелям нужны «Погода: дождь, снег, песок» → "
          "«Осадки», льду и морю — «Вода» → «Современная вода». geffen: озеро вокруг города подо льдом — светлым, "
          "матовым, в трещинах, со снегом у берегов и сугробами. izlude или alberta: море серее и тише, у берега шуга. "
          "Поля Пронтеры: раз в два часа минут двадцать идёт снег, у всех в один момент — в uaro-graphics.log при "
          "входе на карту: «weather: the winter's next snowfall over prt_fild08 in N min»; пока падает, земля белеет, "
          "потом около часа тает. Где идёт дождь, зимой падает снег (с «Погода» → «Авто (своя погода карты)»); в "
          "Пайоне листья не летят. ra_fild01 (Рахель) или Лютие: в снегопад раз в полчаса минуту-полторы метель — "
          "густой быстрый снег по ветру, белый воздух, даль скрывается; в логе «weather: a blizzard over …». В "
          "3D-режиме небо бледнее, облака серее и гуще, рассвет и закат розовые, дальняя земля панорамы белая. С "
          "«Часы» → «Авто (часы компьютера)» зимний день светает в 7:30 и темнеет в 17:00. Краски на снегу чуть "
          "холоднее. «Время года» → «Весна» на ra_fild01: последний снег пятнами, мокрая земля с лужами. Только "
          "Direct3D 12: водопады из файла карты замёрзшие, с сосульками (в логе «waterfalls: … frozen»). Остальное — "
          "Direct3D 12 и 11 одинаково. С 3.0.25-beta.9 в воздухе нет пыльцы, пока лежит снег (с «Снег зимой»; в логе "
          "«weather: pollen over …» только там, где земля зелёная). С 3.0.25-beta.10 вода Излюда и Альберты — море "
          "(раньше её принимало за озеро: море Излюда замерзало) — в логе «water: izlude's a sea (0.49 of its outline "
          "under the water)». С 3.0.25-beta.11 снега на воде нет (раньше «Снег зимой» ложился на дно, видное сквозь "
          "воду: море Излюда белое) — в логе «snow: none under izlude's water - its line …»."}},
        // 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится» - the seasons page, winter's first beta): Lutie's
        // snow by the land's winter, its roads and paths, the prints in it, rime and snow on the trees, the 3D grass's
        // straw; Direct3D 11 as 12
        {"winter_25b4", "3.0.25-beta.4", "effects.seasons",
         {"Winter on the maps: Lutie's snow, packed roads, rime, snowy pines",
          "Зима на картах: сніг як у Лютіє, утоптані дороги, іній, ялини в снігу",
          "Зима на картах: снег как в Лютие, утоптанные дороги, иней, ели в снегу"},
         {"Turn on Alt+O → «Picture» → «Day, night and seasons» → «Seasons on the map», and in the group's «In detail "
          "· N ›» its boxes under it («Snow in winter», «Roads of packed snow», «Paths trodden in the snow», «Snow on "
          "the trees», «Grass by the season»); «Season» → «Winter» for January's deep snow. On prt_fild08 south of "
          "Prontera: the ground under whole snow, cool white in the light and grey in the map's own shadows; the "
          "painted road packed, greyer, the earth showing here and there; the paths between the portals trodden in it; "
          "the crowns in rime, snow on the pines' tiers; in the 3D view dry straw out of the snow, lower and sparser, "
          "no flowers; with «Characters and monsters» → «In detail · N ›» → «Footprints in snow and sand» your steps "
          "leave prints where the snow lies. pay_fild01 - a light winter in patches; ra_fild01 deep; Morocc none. "
          "Direct3D 12 and 11 alike. uaro-graphics.log: «living ground: on prt_fild08 (…, the season), the snow 0.70, "
          "its roads packed, the paths trodden in it».",
          "Увімкніть Alt+O → «Картинка» → «День, ніч і пори року» → «Пори року на карті», а в «Детально · N ›» групи — "
          "галочки під нею («Сніг узимку», «Дороги з утоптаного снігу», «Стежки, протоптані в снігу», «Сніг на "
          "деревах», «Трава за сезоном»); «Пора року» → «Зима» — глибокий сніг січня. На prt_fild08 на південь від "
          "Пронтери: земля під суцільним снігом, холодно-білим на світлі й сірим у власних тінях карти; намальована "
          "дорога утоптана, сіріша, подекуди видно землю; стежки між порталами протоптані в ньому; крони в інеї, сніг "
          "на ярусах ялин; у 3D-режимі з-під снігу стирчить суха солома, нижча й рідша, без квітів; з «Персонажі та "
          "монстри» → «Детально · N ›» → «Сліди на снігу й піску» ваші кроки лишають сліди там, де лежить сніг. "
          "pay_fild01 — легка зима плямами; ra_fild01 — глибока; у Мороку зими немає. Direct3D 12 і 11 однаково. У "
          "uaro-graphics.log: «living ground: on prt_fild08 (…, the season), the snow 0.70, its roads packed, the "
          "paths trodden in it».",
          "Включите Alt+O → «Картинка» → «День, ночь и времена года» → «Времена года на карте», а в «Подробно · N ›» "
          "группы — галочки под ней («Снег зимой», «Дороги из утоптанного снега», «Тропы, протоптанные в снегу», «Снег "
          "на деревьях», «Трава по сезону»); «Время года» → «Зима» — глубокий снег января. На prt_fild08 к югу от "
          "Пронтеры: земля под сплошным снегом, холодно-белым на свету и серым в собственных тенях карты; нарисованная "
          "дорога утоптана, серее, местами видна земля; тропы между порталами протоптаны в нём; кроны в инее, снег на "
          "ярусах елей; в 3D-режиме из-под снега торчит сухая солома, ниже и реже, без цветов; с «Персонажи и монстры» "
          "→ «Подробно · N ›» → «Следы на снегу и песке» ваши шаги оставляют следы там, где лежит снег. pay_fild01 — "
          "лёгкая зима пятнами; ra_fild01 — глубокая; в Мороке зимы нет. Direct3D 12 и 11 одинаково. В "
          "uaro-graphics.log: «living ground: on prt_fild08 (…, the season), the snow 0.70, its roads packed, the "
          "paths trodden in it»."}},
        // 3.0.25-beta.3 (Reddit 9.12, a player's remake: paths joining the map's portals; the owner «бери все»): the
        // paths trodden between the portals on the fields, off at first
        {"trodden_paths_25b3", "3.0.25-beta.3", "effects.trodden_paths",
         {"Trodden paths between the portals on the fields", "Протоптані стежки між порталами на полях",
          "Протоптанные тропы между порталами на полях"},
         {"Turn on Alt+O → «Picture» → «Ground and walls» → «In detail · N ›» → «Trodden paths», and in «Grass and "
          "trees» → «In detail · N ›» → «Grass thinned on the paths» (with «Grass» on). Go out to a field - "
          "prt_fild08 south of Prontera, pay_fild01: within a few seconds the grass between the map's portals is worn "
          "into earthen paths; where two ways meet they run as one, where they part each branch is fainter; the map's "
          "own roads stay as drawn; no path over a wall, a cliff or water. The blades of grass thin out on the paths, "
          "ragged at their edges. uaro-graphics.log: «trodden paths: prt_fild08 - N warps joined, …» and «living "
          "ground: on prt_fild08 (…, the trodden paths)».",
          "Увімкніть Alt+O → «Картинка» → «Земля і стіни» → «Детально · N ›» → «Протоптані стежки», а в «Трава й "
          "дерева» → «Детально · N ›» → «Рідша трава на стежках» (з увімкненою «Трава»). Вийдіть у поле - prt_fild08 "
          "на південь від Пронтери, pay_fild01: за кілька секунд трава між порталами карти протоптується в земляні "
          "стежки; де два шляхи сходяться, вони йдуть одним, де розходяться - кожна гілка блідіша; власні дороги "
          "карти лишаються як намальовані; жодної стежки через стіну, урвище чи воду. Травинки на стежках рідшають, "
          "нерівно по краях. У uaro-graphics.log: «trodden paths: prt_fild08 - N warps joined, …» і «living ground: "
          "on prt_fild08 (…, the trodden paths)».",
          "Включите Alt+O → «Картинка» → «Земля и стены» → «Подробно · N ›» → «Протоптанные тропы», а в «Трава и "
          "деревья» → «Подробно · N ›» → «Реже трава на тропах» (при включённой «Трава»). Выйдите в поле - "
          "prt_fild08 к югу от Пронтеры, pay_fild01: через несколько секунд трава между порталами карты "
          "протаптывается в земляные тропы; где два пути сходятся, они идут одним, где расходятся - каждая ветка "
          "бледнее; собственные дороги карты остаются как нарисованы; ни одной тропы через стену, обрыв или воду. "
          "Травинки на тропах редеют, неровно по краям. В uaro-graphics.log: «trodden paths: prt_fild08 - N warps "
          "joined, …» и «living ground: on prt_fild08 (…, the trodden paths)»."}},
        // 3.0.25-beta.3 (Reddit 9.12: «convey the areas you cannot walk»; the owner «бери все»): the cell under the
        // mouse red over a wall, deep water or a cliff, off at first
        {"wall_cell_25b3", "3.0.25-beta.3", "interface.wall_cell",
         {"A red cell under the mouse where one cannot walk", "Червона клітинка під мишею, де не пройти",
          "Красная клетка под мышью, где не пройти"},
         {"Turn on Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Red cell where you can't walk». Hold the "
          "mouse over a wall, a house, deep water or a cliff: the cell under it is a soft red square; over ground one "
          "can walk on - nothing (or the white «Cell under the mouse» if that is on). While an item is dragged or a "
          "skill aimed - no red. A click there still walks to the nearest place one can reach, as the game always "
          "did. uaro-graphics.log: «wall cell: X, Y - the character cannot walk there (the .gat's type N): red».",
          "Увімкніть Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Червона клітинка, де не пройти». Наведіть "
          "мишу на стіну, будинок, глибоку воду чи урвище: клітинка під нею - м'який червоний квадрат; над землею, "
          "якою можна йти, - нічого (або біла «Клітинка під мишею», якщо вона ввімкнена). Поки тягнете річ чи цілите "
          "вміння - червоної немає. Клік туди, як і завжди в грі, веде до найближчого місця, куди можна пройти. У "
          "uaro-graphics.log: «wall cell: X, Y - the character cannot walk there (the .gat's type N): red».",
          "Включите Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Красная клетка, где не пройти». Наведите мышь "
          "на стену, дом, глубокую воду или обрыв: клетка под ней - мягкий красный квадрат; над землёй, по которой "
          "можно идти, - ничего (или белая «Клетка под мышью», если она включена). Пока тащите вещь или целитесь "
          "умением - красной нет. Клик туда, как и всегда в игре, ведёт к ближайшему месту, куда можно пройти. В "
          "uaro-graphics.log: «wall cell: X, Y - the character cannot walk there (the .gat's type N): red»."}},
        // 3.0.25-beta.3 (Reddit 9.12: a remake's colours «eye-searing», its materials «too realistic»; the owner
        // «бери все»): the grade from 100 %, the materials' glint in the surface's own colour
        {"colours_as_game_25b3", "3.0.25-beta.3", "effects.grade",
         {"Colours as the game's: saturation and contrast from 100 %",
          "Кольори як у грі: насиченість і контраст від 100 %", "Цвета как в игре: насыщенность и контраст от 100 %"},
         {"Alt+O → «Picture» → «Whole screen» → «Colour» → «In detail · N ›»: «Saturation» and «Contrast» stand at "
          "100 % (were 115 and 108) if you never moved them; your own values stay. With «Colour» on, the world's "
          "colours are the game's, not richer. With «Materials: stone, brick, bark» on («Ground and walls»), the "
          "glints on roofs and walls are their own colour: a red roof glints reddish, not white.",
          "Alt+O → «Картинка» → «Весь екран» → «Колір» → «Детально · N ›»: «Насиченість» і «Контраст» стоять на "
          "100 % (були 115 і 108), якщо ви їх не рухали; ваші власні значення лишаються. З увімкненим «Колір» "
          "кольори світу як у грі, не яскравіші. З «Матеріали: камінь, цегла, кора» («Земля і стіни») відблиски на "
          "дахах і стінах - їхнього власного кольору: червоний дах блищить червонуватим, не білим.",
          "Alt+O → «Картинка» → «Весь экран» → «Цветокоррекция» → «Подробно · N ›»: «Насыщенность» и «Контраст» "
          "стоят на 100 % (были 115 и 108), если вы их не двигали; ваши собственные значения остаются. С включённой "
          "«Цветокоррекцией» цвета мира как в игре, не ярче. С «Материалы: камень, кирпич, кора» («Земля и стены») "
          "блики на крышах и стенах - их собственного цвета: красная крыша блестит красноватым, не белым."}},
        // 3.0.25-beta.2 (R-GX33QA, a tester: «випустив пета через інкубатор і персонаж не може двигатись»): a
        // purchase or a sale by the shop's own packet ends the NPC's deal as the game's own OK does (the game mode's
        // 0x2B) - before, the game stayed «talking to an NPC» and took no click on the ground for a walk till another
        // map; the deal's answer is no longer kept for the next shop opened (it closed that shop at once)
        {"shop_deal_end_25b2", "3.0.25-beta.2", "interface.shop_packets",
         {"After buying or selling at an NPC's shop the character walks by a click on the ground",
          "Після купівлі чи продажу в NPC персонаж ходить кліком по землі",
          "После покупки или продажи у NPC персонаж ходит кликом по земле"},
         {"Buy anything at an NPC's shop (a pet incubator, a potion) with the shop's button - then click on the "
          "ground: the character walks at once, no new map or relog needed. Sell something the same way and click "
          "again. Talk to the same NPC once more: its «Buy / Sell» choice stays open. uaro-graphics.log: «shop: ... "
          "by the driver's own packet: sent, the deal ended as the game's own OK ends it (the game mode's 0x2B)».",
          "Купіть будь-що в магазині NPC (інкубатор для пета, зілля) кнопкою магазину - тоді клацніть по землі: "
          "персонаж одразу йде, без нової карти чи перезаходу. Так само продайте щось і клацніть знову. Заговоріть із "
          "тим самим NPC ще раз: його вибір «Купити / Продати» лишається відкритим. У uaro-graphics.log: «shop: ... "
          "by the driver's own packet: sent, the deal ended as the game's own OK ends it (the game mode's 0x2B)».",
          "Купите что-нибудь в магазине NPC (инкубатор для питомца, зелье) кнопкой магазина - затем кликните по "
          "земле: персонаж сразу идёт, без новой карты или перезахода. Так же продайте что-нибудь и кликните снова. "
          "Заговорите с тем же NPC ещё раз: его выбор «Купить / Продать» остаётся открытым. В uaro-graphics.log: "
          "«shop: ... by the driver's own packet: sent, the deal ended as the game's own OK ends it (the game mode's "
          "0x2B)»."}},
        // 3.0.24-beta.159 (a player: «doing @ automaticly switches client window»): AltGr is Ctrl+Alt to Windows - a
        // key the keyboard's layout types a character with so is typing, not the window switch
        {"altgr_typing_159", "3.0.24-beta.159", "",
         {"Ctrl+Alt+digit still switches the game windows; AltGr+2 «@» on a Spanish or Swiss layout does not",
          "Ctrl+Alt+цифра й далі перемикає вікна гри; AltGr+2 «@» на іспанській чи швейцарській розкладці - ні",
          "Ctrl+Alt+цифра по-прежнему переключает окна игры; AltGr+2 «@» на испанской или швейцарской раскладке - нет"},
         {"With two game windows open, on your usual layout (English, Ukrainian, Russian) Ctrl+Alt+2 goes to window 2 "
          "as before. With a layout where AltGr+2 types «@» (Spanish, Swiss; French AltGr+0) typing @ in the chat "
          "stays in this window, and uaro-graphics.log has once: «windows: Ctrl+Alt (AltGr) with the key 32 types the "
          "letter U+0040 ... - typing, not the window switch».",
          "З двома відкритими вікнами гри на вашій звичній розкладці (англійська, українська, російська) Ctrl+Alt+2 "
          "переходить у вікно 2, як і раніше. На розкладці, де AltGr+2 друкує «@» (іспанська, швейцарська; французька "
          "AltGr+0), набір @ у чаті лишається в цьому вікні, а в uaro-graphics.log один раз: «windows: Ctrl+Alt "
          "(AltGr) with the key 32 types the letter U+0040 ... - typing, not the window switch».",
          "С двумя открытыми окнами игры на вашей обычной раскладке (английская, украинская, русская) Ctrl+Alt+2 "
          "переходит в окно 2, как и раньше. На раскладке, где AltGr+2 печатает «@» (испанская, швейцарская; "
          "французская AltGr+0), набор @ в чате остаётся в этом окне, а в uaro-graphics.log один раз: «windows: "
          "Ctrl+Alt (AltGr) with the key 32 types the letter U+0040 ... - typing, not the window switch»."}},
        // 3.0.24-beta.157 (the owner 6.12, entering malangdo's house: «ResourceError : Can't find file
        // 유저인터페이스\map\mal_in02.bmp»): the game's box for a minimap's missing picture not shown - 131 of the
        // client's maps have none; the game takes a blank one, our minimap its «Scheme»
        {"minimap_box_157", "3.0.24-beta.157", "",
         {"No «Can't find file ...\\map\\....bmp» box on a map with no minimap picture",
          "Без вікна «Can't find file ...\\map\\....bmp» на карті без картинки мінікарти",
          "Без окна «Can't find file ...\\map\\....bmp» на карте без картинки миникарты"},
         {"Walk into a house on malangdo (or @warp mal_in02 100 100) - no «ResourceError : Can't find file» box over "
          "the game; the minimap shows the map as its Scheme. uaro-graphics.log at the start: «files: the game's "
          "«Can't find file» box for a minimap's picture not shown (caught)»; on the map: «files: «Can't find file "
          "유저인터페이스\\map\\mal_in02.bmp» - a minimap's picture the client lacks ...». The same on ra_in01 and "
          "spl_in01.",
          "Зайдіть у будинок на malangdo (або @warp mal_in02 100 100) - без вікна «ResourceError : Can't find file» "
          "поверх гри; мінікарта показує карту як Scheme. uaro-graphics.log на початку: «files: the game's «Can't "
          "find file» box for a minimap's picture not shown (caught)»; на карті: «files: «Can't find file "
          "유저인터페이스\\map\\mal_in02.bmp» - a minimap's picture the client lacks ...». Те саме на ra_in01 і "
          "spl_in01.",
          "Зайдите в дом на malangdo (или @warp mal_in02 100 100) - без окна «ResourceError : Can't find file» "
          "поверх игры; миникарта показывает карту как Scheme. uaro-graphics.log в начале: «files: the game's «Can't "
          "find file» box for a minimap's picture not shown (caught)»; на карте: «files: «Can't find file "
          "유저인터페이스\\map\\mal_in02.bmp» - a minimap's picture the client lacks ...». То же на ra_in01 и "
          "spl_in01."}},
        // 3.0.24-beta.156 (R-GHNBP2, malangdo: «горизонт чтото не такой как надо. возможно если там океан то имеет
        // смысл рисовать воду»): the climate strip marched to its land (1024 steps); the open ocean round a map whose
        // outline lies under its water
        {"horizon_ocean_156", "3.0.24-beta.156", "view3d.panorama",
         {"3D view: malangdo's horizon the open ocean, no mountains floating in the sky",
          "3D-режим: обрій malangdo - відкритий океан, без гір у повітрі",
          "3D-режим: горизонт malangdo - открытый океан, без гор в воздухе"},
         {"On malangdo (then jawaii) in the 3D view look at the horizon all round: the open sea with a few islands far "
          "off, no green plain past the sea, no mountains or green patches floating over a band of sky. "
          "uaro-graphics.log: «horizon: malangdo - the Ocean climate on the CPU (N ms, 2048x192)», the next time «... "
          "from the cache». On a map of the world sheet (prt_fild08) its horizon as before. To compare: Alt+O, 3D "
          "view, Sky and horizon, Horizon panorama.",
          "На malangdo (потім jawaii) у 3D-режимі гляньте на обрій довкола: відкрите море з кількома островами "
          "вдалині, без зеленої рівнини за морем, без гір і зелених плям, що висять над смугою неба. "
          "uaro-graphics.log: «horizon: malangdo - the Ocean climate on the CPU (N ms, 2048x192)», наступного разу "
          "«... from the cache». На карті листа світу (prt_fild08) обрій як раніше. Щоб порівняти: Alt+O, 3D-режим, "
          "«Небо й обрій», «Панорама обрію».",
          "На malangdo (затем jawaii) в 3D-режиме посмотрите на горизонт вокруг: открытое море с несколькими "
          "островами вдали, без зелёной равнины за морем, без гор и зелёных пятен, висящих над полосой неба. "
          "uaro-graphics.log: «horizon: malangdo - the Ocean climate on the CPU (N ms, 2048x192)», в следующий раз "
          "«... from the cache». На карте листа мира (prt_fild08) горизонт как раньше. Чтобы сравнить: Alt+O, "
          "3D-режим, «Небо и горизонт», «Панорама горизонта»."}},
        // 3.0.24-beta.156 (R-GHNBP2: «какая то проблема с дальностью прорисовки»): a map with no near ring reaches
        // out as a ring would (own_ground::loneReach) - its water not cut at the sight's 1250, the world's bend on
        {"lone_reach_156", "3.0.24-beta.156", "view3d.near_maps",
         {"3D view: malangdo seen far - the sea whole to the horizon, no white band",
          "3D-режим: malangdo видно далеко - море суцільне до обрію, без білої смуги",
          "3D-режим: malangdo видно далеко - море сплошное до горизонта, без белой полосы"},
         {"On malangdo in the 3D view look across the sea away from the island and over it: the water goes on with no "
          "white band between the near water and the sea past the map's edge; the island's far side and its ships "
          "seen from afar, the sea curving away under the horizon as on maps with neighbours (alberta). The frame "
          "rate as on alberta. Needs Alt+O, 3D view, Sky and horizon, Neighbouring maps up close on (off: as before, "
          "the view ends at the sight).",
          "На malangdo у 3D-режимі гляньте через море від острова і над ним: вода тягнеться далі без білої смуги між "
          "ближньою водою і морем за краєм карти; дальній бік острова і кораблі видно здалеку, море йде під обрій, "
          "як на картах із сусідами (alberta). Частота кадрів як на alberta. Потрібно Alt+O, 3D-режим, «Небо й "
          "обрій», «Сусідні карти поруч» увімкнено (вимкнено - як раніше, вид закінчується на дальності огляду).",
          "На malangdo в 3D-режиме посмотрите через море от острова и над ним: вода тянется дальше без белой полосы "
          "между ближней водой и морем за краем карты; дальнюю сторону острова и корабли видно издалека, море уходит "
          "под горизонт, как на картах с соседями (alberta). Частота кадров как на alberta. Нужно Alt+O, 3D-режим, "
          "«Небо и горизонт», «Соседние карты рядом» включено (выключено - как раньше, вид заканчивается на дальности "
          "обзора)."}},
        // 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»; the owner's «делать»): the next
        // maps' land past the near ring in their own textures, small - each chunk's own picture (core/far_tiles)
        {"far_textures_155", "3.0.24-beta.155", "view3d.far_textures",
         {"3D view: hills and mountains far off in the next maps' own textures",
          "3D-режим: пагорби й гори вдалині в текстурах наступних карт",
          "3D-режим: холмы и горы вдали в текстурах следующих карт"},
         {"On cmd_fild02 (then prontera, morocc) raise the 3D camera high and look past the neighbouring maps: the "
          "land and mountains far off wear the next maps' own textures (grass, sand, rock, roads, the sea's floor), "
          "not plain colours; no lines or seams between their squares or along the maps' edges. uaro-graphics.log: "
          "«far textures: <map> - N chunks over the next maps in their own pictures (K KB), baked in T ms ...». To "
          "compare: Alt+O, 3D view, Sky and horizon, The next maps' textures (off: their plain colours as before).",
          "На cmd_fild02 (потім prontera, morocc) підніміть 3D-камеру високо й гляньте за сусідні карти: земля й "
          "гори вдалині в текстурах наступних карт (трава, пісок, камінь, дороги, морське дно), а не однотонні; "
          "немає ліній і швів між їхніми квадратами чи вздовж країв карт. uaro-graphics.log: «far textures: <map> - "
          "N chunks over the next maps in their own pictures (K KB), baked in T ms ...». Щоб порівняти: Alt+O, "
          "3D-режим, «Небо й обрій», «Текстури наступних карт» (вимкнено - їхні однотонні кольори, як раніше).",
          "На cmd_fild02 (затем prontera, morocc) поднимите 3D-камеру высоко и посмотрите за соседние карты: земля "
          "и горы вдали в текстурах следующих карт (трава, песок, камень, дороги, морское дно), а не однотонные; "
          "нет линий и швов между их квадратами или вдоль краёв карт. uaro-graphics.log: «far textures: <map> - N "
          "chunks over the next maps in their own pictures (K KB), baked in T ms ...». Чтобы сравнить: Alt+O, "
          "3D-режим, «Небо и горизонт», «Текстуры следующих карт» (выключено - их однотонные цвета, как раньше)."}},
        // 3.0.24-beta.155 (R-P2WMJ4: uaRO.exe 0x48587E after our «a choice pressed»): while a party is made the game
        // makes no experience row - our card pressed its two pointers' heap garbage
        {"party_setup_155", "3.0.24-beta.155", "",
         {"Making a party: the «Party settings» card without a crash",
          "Створення групи: картка «Налаштування групи» без вильоту",
          "Создание группы: карточка «Настройки группы» без вылета"},
         {"Make a new party from the party window (Alt+Z): the «Party settings» card shows two rows - «Things picked "
          "up» and its sharing - with no «Experience» (the game has none while a party is made). Press their choices "
          "and Done: no crash, the game asks the party's name. In a party's settings later all three rows as before.",
          "Створіть нову групу з вікна групи (Alt+Z): картка «Налаштування групи» показує два рядки - «Підбір речей» "
          "і його розподіл - без «Досвід» (поки групу створюють, у грі його немає). Натисніть їхні варіанти й "
          "«Готово»: вильоту немає, гра питає назву групи. У налаштуваннях наявної групи - всі три рядки, як раніше.",
          "Создайте новую группу из окна группы (Alt+Z): карточка «Настройки группы» показывает две строки - «Подбор "
          "вещей» и его распределение - без «Опыт» (пока группу создают, в игре его нет). Нажмите их варианты и "
          "«Готово»: вылета нет, игра спрашивает название группы. В настройках существующей группы - все три "
          "строки, как раньше."}},
        // 3.0.24-beta.153 (6.12, the reports' round - the owner's «берись»): the game's own tooltip over its windows
        // (R-G24V3K: the old inventory's item names under it); the item windows' icons' first reads told (R-WVP27C)
        {"item_tooltip_153", "3.0.24-beta.153", "",
         {"The old inventory's item names over the window; the icons' reads told",
          "Назви речей старого інвентаря поверх вікна; читання значків у журналі",
          "Названия вещей старого инвентаря поверх окна; чтение значков в журнале"},
         {"Alt+O -> «Interface» -> «Windows in the new look» -> «Show each window»: «Items» off, then Alt+E - the "
          "game's own inventory. Hover a thing and press on it: its name's box over the window, whole. In "
          "uaro-graphics.log once: «windows draw: the game's tooltip (its mode's + 0x1C, the words' class) drawn with "
          "its windows ...». Then «Items» on again and open a storage with many things: 2 s after its icons are all "
          "in, «client tables: N icons read over S s on the game's thread ...» - send a report if they came slowly.",
          "Alt+O -> «Інтерфейс» -> «Вікна в новому вигляді» -> «Показати кожне вікно»: «Речі» вимкнути, потім Alt+E - "
          "власний інвентар гри. Наведіть на річ і натисніть на неї: рамка з назвою поверх вікна, ціла. У "
          "uaro-graphics.log один раз: «windows draw: the game's tooltip (its mode's + 0x1C, the words' class) drawn "
          "with its windows ...». Потім «Речі» знову ввімкнути й відкрити склад, де багато речей: через 2 с після "
          "того, як з'являться всі значки, - «client tables: N icons read over S s on the game's thread ...»; якщо "
          "вони з'являлися повільно - надішліть звіт.",
          "Alt+O -> «Интерфейс» -> «Окна в новом виде» -> «Показать каждое окно»: «Вещи» выключить, затем Alt+E - "
          "собственный инвентарь игры. Наведите на вещь и нажмите на неё: рамка с названием поверх окна, целая. В "
          "uaro-graphics.log один раз: «windows draw: the game's tooltip (its mode's + 0x1C, the words' class) drawn "
          "with its windows ...». Затем «Вещи» снова включить и открыть склад, где много вещей: через 2 с после "
          "того, как появятся все значки, - «client tables: N icons read over S s on the game's thread ...»; если "
          "они появлялись медленно - отправьте отчёт."}},
        // 3.0.24-beta.150 (5.12, the owner: «давай» - the exit crashes R-2UHBNM, R-SES5EP first; the builder's task 3):
        // no runtime teardown when the game ends, the heaps told; the crash handler before the game's; the phrases
        {"exit_crash_150", "3.0.24-beta.150", "",
         {"The game ends without a crash; the newer client's words in the new items' descriptions",
          "Гра закривається без вильоту; слова новішого клієнта в описах нових предметів",
          "Игра закрывается без вылета; слова более нового клиента в описаниях новых предметов"},
         {"Leave the game the usual way 5 times (Exit in the game's menu) - no crash report at the next start. The end "
          "of uaro-graphics.log: «heap check (DirectDraw released): ... heaps whole», «heap check (the process ends): "
          "... heaps whole», «exit: the process ends - the driver's static objects left to Windows». A line «heaps "
          "BROKEN» - send the report. Its start: «crash: the driver's crash handler first again ... (0x004E8890, the "
          "game's) after it». @item 6096 (Fish With Blue Back): its right click starts «A blue freshwater fish. This "
          "is considered food for Leaf Cat pets.», then «Weight: 1».",
          "Вийдіть з гри звичайно 5 разів (Exit у меню гри) - наступний запуск без звіту про виліт. Кінець "
          "uaro-graphics.log: «heap check (DirectDraw released): ... heaps whole», «heap check (the process ends): "
          "... heaps whole», «exit: the process ends - the driver's static objects left to Windows». Рядок «heaps "
          "BROKEN» - надішліть звіт. Його початок: «crash: the driver's crash handler first again ... (0x004E8890, the "
          "game's) after it». @item 6096 (Fish With Blue Back): правий клік починається «A blue freshwater fish. This "
          "is considered food for Leaf Cat pets.», далі «Weight: 1».",
          "Выйдите из игры обычным способом 5 раз (Exit в меню игры) - следующий запуск без отчёта о вылете. Конец "
          "uaro-graphics.log: «heap check (DirectDraw released): ... heaps whole», «heap check (the process ends): "
          "... heaps whole», «exit: the process ends - the driver's static objects left to Windows». Строка «heaps "
          "BROKEN» - отправьте отчёт. Его начало: «crash: the driver's crash handler first again ... (0x004E8890, the "
          "game's) after it». @item 6096 (Fish With Blue Back): правый клик начинается «A blue freshwater fish. This "
          "is considered food for Leaf Cat pets.», затем «Weight: 1»."}},
        // 3.0.24-beta.149 (5.12, the owner: «а можно еще описание предметов в клиенте вытащить?», «новых», «Сервер +
        // фраза из клиента»): the server's items' descriptions from its item list, the unidentified ones, the slots
        {"item_descriptions_149", "3.0.24-beta.149", "",
         {"The server's new items have descriptions, their slots and the unidentified text",
          "Нові предмети сервера мають опис, слоти й текст неопізнаного предмета",
          "У новых предметов сервера есть описание, слоты и текст неопознанного предмета"},
         {"@item 1320 (Diva Axe): the bag names it «Diva Axe [1]»; its right click shows «Weapon Class: One-handed "
          "Axe», «Attack Strength: 180», «Weight: 180», «Weapon Level: 4», «Required Level: 99», «Slot: 1», the jobs. "
          "@item 11621 (Red Syrup): «Restores 325 HP.»; @item 4514 (Pom Spider Card): «Increase damage on Undead "
          "monsters by 20%.»; @item 12999 (Dead Branch Box): «Contains 3 Dead Branch.». @item2 1320 1 0 0 0 0 0 0 0 "
          "(an unidentified one): «Unknown item requiring Appraisal...». The new bag's card shows the same in rows. "
          "uaro-graphics.log: «item descriptions: ...idnum2itemdesctable.txt - 2776 ... added», «item descriptions: "
          "...num2itemdesctable.txt - 882 ... added», «item slots: ...itemSlotCountTable.txt - 529 ... added».",
          "@item 1320 (Diva Axe): у сумці «Diva Axe [1]»; правий клік показує «Weapon Class: One-handed Axe», "
          "«Attack Strength: 180», «Weight: 180», «Weapon Level: 4», «Required Level: 99», «Slot: 1» і професії. "
          "@item 11621 (Red Syrup): «Restores 325 HP.»; @item 4514 (Pom Spider Card): «Increase damage on Undead "
          "monsters by 20%.»; @item 12999 (Dead Branch Box): «Contains 3 Dead Branch.». @item2 1320 1 0 0 0 0 0 0 0 "
          "(неопізнана): «Unknown item requiring Appraisal...». Картка нової сумки показує те саме рядками. "
          "uaro-graphics.log: «item descriptions: ...idnum2itemdesctable.txt - 2776 ... added», «item descriptions: "
          "...num2itemdesctable.txt - 882 ... added», «item slots: ...itemSlotCountTable.txt - 529 ... added».",
          "@item 1320 (Diva Axe): в сумке «Diva Axe [1]»; правый клик показывает «Weapon Class: One-handed Axe», "
          "«Attack Strength: 180», «Weight: 180», «Weapon Level: 4», «Required Level: 99», «Slot: 1» и профессии. "
          "@item 11621 (Red Syrup): «Restores 325 HP.»; @item 4514 (Pom Spider Card): «Increase damage on Undead "
          "monsters by 20%.»; @item 12999 (Dead Branch Box): «Contains 3 Dead Branch.». @item2 1320 1 0 0 0 0 0 0 0 "
          "(неопознанная): «Unknown item requiring Appraisal...». Карточка новой сумки показывает то же строками. "
          "uaro-graphics.log: «item descriptions: ...idnum2itemdesctable.txt - 2776 ... added», «item descriptions: "
          "...num2itemdesctable.txt - 882 ... added», «item slots: ...itemSlotCountTable.txt - 529 ... added»."}},
        // 3.0.24-beta.148 (5.12, the owner: «по дефолту были новые интерфейсы», «Да, с пакетами», «Включить всем
        // один раз»): the windows of things on with the new interface, their own packets on, for everyone once
        {"item_windows_on_148", "3.0.24-beta.148", "",
         {"The new interface's windows of things on by default, with their own packets",
          "Вікна речей нового інтерфейсу ввімкнені за замовчуванням, зі своїми пакетами",
          "Окна вещей нового интерфейса включены по умолчанию, со своими пакетами"},
         {"Start the game once: uaro-graphics.log says «settings: the windows of things on once with their own "
          "packets». Alt+E opens the bag in the new look, Alt+Q the equipment; the Kafra's storage, an NPC's shop, a "
          "trade, the cart and another player's shop open in the new look too, and a thing moves at one press. "
          "Alt+O → «Full» → «Interface» → «Windows in the new look»: these windows and their «(beta)» rows are on. "
          "Turn one off and restart the game: it stays off. With «New interface» off nothing changes.",
          "Запустіть гру один раз: в uaro-graphics.log рядок «settings: the windows of things on once with their own "
          "packets». Alt+E відкриває сумку в новому вигляді, Alt+Q — спорядження; склад Кафри, крамниця NPC, обмін, "
          "візок і лавка іншого гравця теж у новому вигляді, річ переходить за одне натискання. Alt+O → «Повністю» "
          "→ «Інтерфейс» → «Вікна в новому вигляді»: ці вікна та їхні рядки «(бета)» ввімкнені. Вимкніть одне й "
          "перезапустіть гру: воно лишається вимкненим. З вимкненим «Новий інтерфейс» нічого не змінюється.",
          "Запустите игру один раз: в uaro-graphics.log строка «settings: the windows of things on once with their "
          "own packets». Alt+E открывает сумку в новом виде, Alt+Q — снаряжение; склад Кафры, магазин NPC, обмен, "
          "тележка и лавка другого игрока тоже в новом виде, вещь переходит за одно нажатие. Alt+O → «Полностью» → "
          "«Интерфейс» → «Окна в новом виде»: эти окна и их строки «(бета)» включены. Выключите одно и перезапустите "
          "игру: оно остаётся выключенным. С выключенным «Новый интерфейс» ничего не меняется."}},
        // 3.0.24-beta.146 (5.12, the testers' «опять квадрат / до теперь його вообще не було»; R-QVKRKE, R-X5KV3X,
        // R-BFWDKF): Assumptio's glow on a pooled face that kept a skill effect's texture preset (core/effect_exe)
        {"glow_square_146", "3.0.24-beta.146", "",
         {"Assumptio's glow has the character's shape, no square", "Сяйво Assumptio має форму персонажа, без квадрата",
          "Свечение Assumptio повторяет форму персонажа, без квадрата"},
         {"Cast skills with big effects (Wind Walk, Magnificat, Gloria), then Assumptio on yourself, walk and "
          "@warp prt_in 219 36: the glow pulses round the body and the head, no pale square behind the character. "
          "uaro-graphics.log: «a sprite frame added as light (Assumptio's glow) on a face that kept a skill effect's "
          "texture preset N ... drawn with preset 0». Alt+O, Effects, Game fixes: «No square around Assumptio's "
          "glow» off - the square may come back.",
          "Скастуйте вміння з великими ефектами (Wind Walk, Magnificat, Gloria), потім Assumptio на себе, пройдіться "
          "і @warp prt_in 219 36: сяйво пульсує навколо тіла й голови, блідого квадрата за персонажем немає. "
          "uaro-graphics.log: «a sprite frame added as light (Assumptio's glow) on a face that kept a skill effect's "
          "texture preset N ... drawn with preset 0». Alt+O, Effects, Game fixes: «No square around Assumptio's "
          "glow» вимкнено - квадрат може повернутися.",
          "Скастуйте умения с большими эффектами (Wind Walk, Magnificat, Gloria), потом Assumptio на себя, пройдитесь "
          "и @warp prt_in 219 36: свечение пульсирует вокруг тела и головы, бледного квадрата за персонажем нет. "
          "uaro-graphics.log: «a sprite frame added as light (Assumptio's glow) on a face that kept a skill effect's "
          "texture preset N ... drawn with preset 0». Alt+O, Effects, Game fixes: «No square around Assumptio's "
          "glow» выключено - квадрат может вернуться."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // game_sound_place_138, sound_slider_50, settings_reset_all, remaster_rows_41, near_maps_why_68
        {"settings_138", "3.0.24-beta.138", "",
         {"Settings: the game's music and sounds, their sliders, the remaster rows, all to defaults",
          "Налаштування: музика й звуки гри, їхні повзунки, рядки «Ремастеру», усе за замовчуванням",
          "Настройки: музыка и звуки игры, их ползунки, строки «Ремастера», всё по умолчанию"},
         {"Alt+O, «Sound and notifications»: «The game's music and sounds» first - «Music» and «Sounds» with their "
          "volumes. Move «Music» to 0: its switch turns off by itself; up - on again; the switch turned on at 0 puts "
          "the slider half way and the music plays; the same for «Sounds». «Picture» → «Mode» «Classic+ (any card)»: "
          "«Shadows from torches and lamps» and «World reflections in water» greyed, «Remaster mode only» under them. "
          "«3D view» → «Sky and horizon» on Direct3D 11: «Neighbouring maps up close» says what it needs. At the "
          "bottom «All to defaults», then once more within 4 s: every row back as shipped, «Changed» empty.",
          "Alt+O, «Звук і сповіщення»: першою «Музика і звуки гри» - «Музика» і «Звуки» з гучністю. Посуньте «Музика» "
          "до 0: її перемикач вимкнеться сам; угору - увімкнеться знову; перемикач, увімкнений на 0, ставить повзунок "
          "на середину, і музика грає; так само «Звуки». «Картинка» → «Режим» «Класика+ (будь-яка відеокарта)»: «Тіні "
          "від факелів і ламп» і «Відображення світу у воді» сірі, під ними «Лише в режимі «Ремастер»». «3D-режим» → "
          "«Небо й обрій» на Direct3D 11: «Сусідні карти поруч» каже, чого бракує. Унизу «Усе за замовчуванням», потім "
          "ще раз за 4 с: усі рядки як після встановлення, «Змінені» порожні.",
          "Alt+O, «Звук и уведомления»: первой «Музыка и звуки игры» - «Музыка» и «Звуки» с громкостью. Передвиньте "
          "«Музыка» на 0: её переключатель выключится сам; вверх - включится снова; переключатель, включённый на 0, "
          "ставит ползунок на середину, и музыка играет; так же «Звуки». «Картинка» → «Режим» «Классика+ (любая "
          "видеокарта)»: «Тени от факелов и ламп» и «Отражения мира в воде» серые, под ними «Только в режиме "
          "«Ремастер»». «3D-режим» → «Небо и горизонт» на Direct3D 11: «Соседние карты рядом» говорит, чего не "
          "хватает. Внизу «Всё по умолчанию», затем ещё раз за 4 с: все строки как после установки, «Изменённые» "
          "пусты."}},
        // 3.0.24-beta.137 (the owner 5.12 on the uAthena update: «надо делать» - items with no name, monsters sent
        // as look-alikes)
        {"server_names_137", "3.0.24-beta.137", "",
         {"Server items' names; monsters' cards of the real monster",
          "Назви речей сервера; картки справжніх монстрів",
          "Названия вещей сервера; карточки настоящих монстров"},
         {"Items the client had no name for show their server name (the Dead Branch Box from an old box, the "
          "Enchanter's stones with their words) - no more «You got (1).». On the Dewata fields or in the Juno "
          "dungeon point at a monster: its card and «Довідник» show the monster the server named, not a Priest or "
          "another look-alike.",
          "Речі, яких клієнт не знав за назвою, мають назву з сервера (Dead Branch Box зі старої скриньки, камені "
          "Чародея з описом) - більше ніякого «You got (1).». На полях Dewata чи в підземеллі Juno наведіть на "
          "монстра: його картка й «Довідник» показують того, кого назвав сервер, а не Priest чи іншого схожого.",
          "Вещи, которых клиент не знал по названию, имеют название с сервера (Dead Branch Box из старой "
          "шкатулки, камни Чародея с описанием) - больше никакого «You got (1).». На полях Dewata или в подземелье "
          "Juno наведите на монстра: его карточка и «Довідник» показывают того, кого назвал сервер, а не Priest "
          "или другого похожего."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // storage_packets, count_limit, storage_buttons_51, storage_names_136, cart_packets, cart_open_shop
        {"storage_cart_136", "3.0.24-beta.136", "interface.storage_packets",
         {"Storage and cart: one press one move, «How many», the storage's buttons, a big guild storage",
          "Склад і візок: одне натискання - одна передача, «Скільки штук», кнопки складу, великий склад гільдії",
          "Склад и тележка: одно нажатие - одна передача, «Сколько штук», кнопки склада, большой склад гильдии"},
         {"Kafra storage: drag a stack in, double-click to take - «How many» asks with 1 / 10 / half / all and «N fit "
          "in the bag», Enter for all; Alt+RMB moves it whole; a fast click on one cell - one move. Under the grid: "
          "«Sort» (by kind and name; again - the server's order), «Put all of «Misc»» (the starred stay), «Take all of "
          "the tab». A guild storage of over 1000 things: clothes and weapons under «Equipment», a right click on any "
          "thing - its card, no crash. Cart (Alt+W): a stack bag -> cart, a double click takes it back, cart <-> "
          "storage asks how many; a merchant with Vending has «Open a shop» at the bottom.",
          "Склад Кафри: перетягніть пачку, двічі клацніть - забрати: «Скільки штук» із 1 / 10 / половина / усе й «у "
          "сумку влізе N», Enter - усе; Alt+ПКМ - цілою; швидкий клік по одній клітинці - одна передача. Під сіткою: "
          "«Упорядкувати» (за видом і назвою; ще раз - порядок сервера), «Покласти все з «Різне»» (обране лишається), "
          "«Забрати все з вкладки». Склад гільдії понад 1000 речей: одяг і зброя у «Спорядження», ПКМ на будь-якій "
          "речі - її картка, без вильоту. Візок (Alt+W): пачка із сумки у візок, подвійний клік - назад, візок <-> "
          "склад питає скільки; у торговця з Vending унизу «Відкрити лавку».",
          "Склад Кафры: перетащите пачку, дважды щёлкните - забрать: «Сколько штук» с 1 / 10 / половина / всё и «в "
          "сумку влезет N», Enter - всё; Alt+ПКМ - целой; быстрый клик по одной ячейке - одна передача. Под сеткой: "
          "«Упорядочить» (по виду и названию; ещё раз - порядок сервера), «Положить всё из «Разное»» (избранное "
          "остаётся), «Забрать всё со вкладки». Склад гильдии больше 1000 вещей: одежда и оружие в «Снаряжение», ПКМ "
          "на любой вещи - её карточка, без вылета. Тележка (Alt+W): пачка из сумки в тележку, двойной клик - обратно, "
          "тележка <-> склад спрашивает сколько; у торговца с Vending внизу «Открыть лавку»."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // water_one_sea_129, reflection_steady_105, mirror_plane_107
        {"water_3d_135", "3.0.24-beta.135", "view3d.one_sea",
         {"3D view water: one sea with no dashes; the reflections hold still",
          "Вода в 3D-режимі: одне море без рисок; відображення не блимають",
          "Вода в 3D-режиме: одно море без чёрточек; отражения не мигают"},
         {"On cmd_fild02 by the beach look over the sea: no dark dashes along the map's edge, no striped band under "
          "the horizon, no picture repeating in a grid; the sky and its clouds in the water (Alt+O, 3D view, Sky and "
          "horizon, One sea - to compare). On payon by the south bridge (122, 31) and on gef_fild07 by the lake move "
          "the camera, then stand still: the bridge, the shore's trees and rocks stay in the water, the water under "
          "the bridge never turns light for a frame.",
          "На cmd_fild02 біля пляжу подивіться на море: без темних рисок уздовж краю карти, без смугастої смуги під "
          "обрієм, без картинки, що повторюється сіткою; небо й хмари у воді (Alt+O, 3D-режим, Небо й обрій, Одне море "
          "- для порівняння). На payon біля південного мосту (122, 31) і на gef_fild07 біля озера рухайте камеру, "
          "потім постійте: міст, дерева й скелі берега у воді на місці, вода під мостом не світлішає на кадр.",
          "На cmd_fild02 у пляжа посмотрите на море: без тёмных чёрточек вдоль края карты, без полосатой полосы под "
          "горизонтом, без картинки, повторяющейся сеткой; небо и облака в воде (Alt+O, 3D-режим, Небо и горизонт, "
          "Одно море - для сравнения). На payon у южного моста (122, 31) и на gef_fild07 у озера двигайте камеру, "
          "потом постойте: мост, деревья и скалы берега в воде на месте, вода под мостом не светлеет на кадр."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // combat_targets_115, combat_skills_117, combat_fan_118, crosshair_small_119
        {"combat_3d_121", "3.0.24-beta.121", "view3d.crosshair",
         {"3D view combat: the crosshair, the lock's marks, the targets, the skills, the fan",
          "Бій у 3D-режимі: приціл, позначки захопленого, цілі, уміння, віяло",
          "Бой в 3D-режиме: прицел, отметки захваченного, цели, умения, веер"},
         {"Among monsters on a field in the 3D view. The crosshair is as small as the cursor and smooth: four thin "
          "corners or a ring about a dot (Alt+O, 3D view, Camera and aim, Crosshair) - pale over nothing, warm over a "
          "monster, red over the locked one. Space or 1-9 with nothing locked: the character hits the one hitting it, "
          "else the nearest, never a far one. Tab locks those hitting you first; a left click on a monster by the "
          "crosshair locks it. The locked one: a thin red ring on the ground, a small red chevron over its head; "
          "turned away - an arrow at the screen's edge. An attack skill's F-key goes to the locked one, Heal to the "
          "ally at the crosshair, else to you; Ctrl with the F-key - place it by hand (left click), a right click "
          "cancels. Let a few chase you into one cell: they stand apart in a fan, each its own target (Monsters in one "
          "cell - fanned).",
          "Серед монстрів на полі в 3D-режимі. Приціл завбільшки з курсор і плавний: чотири тонкі кути або кільце "
          "довкола крапки (Alt+O, 3D-режим, Камера й приціл, Приціл) - блідий над порожнім місцем, теплий над "
          "монстром, червоний над захопленим. Пробіл або 1-9, коли нікого не захоплено: персонаж б'є того, хто б'є "
          "його, інакше найближчого, ніколи не далекого. Tab захоплює спершу тих, хто б'є вас; лівий клік по монстру "
          "біля прицілу захоплює його. Захоплений: тонке червоне кільце на землі й маленька червона стрілка над "
          "головою; відвернулися - стрілка біля краю екрана. F-клавіша атакувального вміння - у захопленого, Heal - "
          "союзнику під прицілом, інакше вам; Ctrl з F-клавішею - поставити вручну (лівий клік), правий клік скасовує. "
          "Дайте кільком загнати вас в одну клітинку: вони стоять віялом, кожен своя ціль (Монстри в одній клітинці - "
          "віялом).",
          "Среди монстров на поле в 3D-режиме. Прицел размером с курсор и плавный: четыре тонких угла или кольцо "
          "вокруг точки (Alt+O, 3D-режим, Камера и прицел, Прицел) - бледный над пустым местом, тёплый над монстром, "
          "красный над захваченным. Пробел или 1-9, когда никто не захвачен: персонаж бьёт того, кто бьёт его, иначе "
          "ближайшего, никогда не дальнего. Tab захватывает сначала тех, кто бьёт вас; левый клик по монстру у прицела "
          "захватывает его. Захваченный: тонкое красное кольцо на земле и маленькая красная стрелка над головой; "
          "отвернулись - стрелка у края экрана. F-клавиша атакующего умения - в захваченного, Heal - союзнику под "
          "прицелом, иначе вам; Ctrl с F-клавишей - поставить вручную (левый клик), правый клик отменяет. Дайте "
          "нескольким загнать вас в одну клетку: они стоят веером, каждый своя цель (Монстры в одной клетке - "
          "веером)."}},
        // 3.0.24-beta.120 (the owner: «трава когда ходишь блымает. надо починить», «кружек под мобом смотрится плохо»)
        {"grass_on_the_map_120", "3.0.24-beta.120", "view3d.grass",
         {"3D view: the grass stands still while you walk; the lock's ring on the ground",
          "3D-режим: трава не блимає, коли ви йдете; кільце закріпленого на землі",
          "3D-режим: трава не мигает, когда вы идёте; кольцо закреплённого на земле"},
         {"Walk and turn the camera sharply over a meadow in the 3D view (.124: quick turns; .127: by a mossy "
          "rock - the grass round the character stays whole as the camera swings, the turn even; Alt+O, 3D view, "
          "Camera and aim, Smooth mouse turn to compare; .128: no grass on steep rock faces, none blinking along the "
          "ground, no plates of leaves over bushes): the tufts keep their height and do not blink. Lock a "
          "monster with Tab: a thin red ring lies on the ground under it, a small red chevron over its head (.121).",
          "Пройдіться й різко покрутіть камеру над лугом у 3D-режимі (.124: різкі повороти; .127: біля замшілої "
          "скелі - трава навколо персонажа лишається цілою, поворот рівний; порівняти: Alt+O, 3D-режим, «Камера й "
          "приціл», «Плавний поворот мишею»; .128: без трави на крутих скелях, без мигання по поверхні, без пластин "
          "листя над кущами): пучки тримають висоту й не блимають. Закріпіть Tab: під ним на землі "
          "тонке червоне кільце, над головою малий червоний шеврон (.121).",
          "Пройдитесь и резко покрутите камеру над лугом в 3D-режиме (.124: резкие повороты; .127: у замшелой "
          "скалы - трава вокруг персонажа остаётся целой, поворот ровный; сравнить: Alt+O, 3D-режим, «Камера и "
          "прицел», «Плавный поворот мышью»; .128: без травы на крутых скалах, без мигания по поверхности, без "
          "пластин листвы над кустами): пучки держат высоту и не мигают. Закрепите Tab: под ним на земле "
          "тонкое красное кольцо, над головой маленький красный шеврон (.121)."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for near_ring_61,
        // near_ring_62, near_ring_63, sea_holes_69, seam_wall_71, seam_trees_72, seams_water_73, gaps_filled_76,
        // portal_band_78, seams_eased_79, heights_81, edges_85, band_86, rivers_87, fin_88, ring_edge_93, ring_gaps_97,
        // river_seam_99, bridge_leaves_103
        {"world_seams_103", "3.0.24-beta.103", "view3d.near_maps",
         {"3D view: the neighbouring maps join ours - roads, bridges, rivers, seams",
          "3D-режим: сусідні карти з'єднані з нашою - дороги, мости, річки, шви",
          "3D-режим: соседние карты соединены с нашей - дороги, мосты, реки, швы"},
         {"With «Neighbouring maps up close» on (Direct3D 12) raise the camera a little and look past the map's edge: "
          "payon's south bridge (122, 35) goes on into the next field's bridge, one deck, the river one water at one "
          "height, no dashed line, no dark fin; prt_fild08 north - the road runs into Prontera's south gate; "
          "gef_fild07's east portal - no black band; morocc south and alberta - slopes, not walls or raised tables; "
          "izlude - one sea, no strip of land between two seas. Nowhere a black strip along an edge, a light slit, a "
          "second town wall or made-up land between two maps. Falling leaves look like leaves.",
          "З увімкненими «Сусідні карти поруч» (Direct3D 12) трохи підніміть камеру й подивіться за край карти: "
          "південний міст payon (122, 35) переходить у міст сусіднього поля, один настил, річка - одна вода на одній "
          "висоті, без пунктиру й темного плавника; prt_fild08 на північ - дорога входить у південну браму Пронтери; "
          "східний портал gef_fild07 - без чорної смуги; morocc на південь і alberta - схили, а не стіни чи підняті "
          "столи; izlude - одне море, без смужки землі між двома морями. Ніде немає чорної смуги вздовж краю, світлої "
          "щілини, другої міської стіни чи вигаданої землі між двома картами. Листя, що падає, схоже на листя.",
          "С включёнными «Соседние карты рядом» (Direct3D 12) немного поднимите камеру и посмотрите за край карты: "
          "южный мост payon (122, 35) переходит в мост соседнего поля, один настил, река - одна вода на одной высоте, "
          "без пунктира и тёмного плавника; prt_fild08 на север - дорога входит в южные ворота Пронтеры; восточный "
          "портал gef_fild07 - без чёрной полосы; morocc на юг и alberta - склоны, а не стены или поднятые столы; "
          "izlude - одно море, без полоски земли между двумя морями. Нигде нет чёрной полосы вдоль края, светлой щели, "
          "второй городской стены или выдуманной земли между двумя картами. Падающие листья похожи на листья."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // real_horizon_58, real_horizon_59, real_horizon_60, far_sea_70, airships_74, far_world_card_77, far_view_78,
        // far_maps_80, far_landmarks_82, sea_83, far_sea_84, sea_beds_91, far_colours_92, sea_corner_94, coast_95,
        // view3d_switches_96, sea_edge_100, landmark_key_102
        {"world_far_102", "3.0.24-beta.102", "view3d.panorama",
         {"3D view far off: the horizon, the far land and sea, the airships",
          "3D-режим удалині: обрій, далека земля й море, дирижаблі",
          "3D-режим вдали: горизонт, дальняя земля и море, дирижабли"},
         {"Raise the camera high and look round on gef_fild07 (Geffen and its tower east), prt_fild08 (Prontera's "
          "walls north, Izlude east), izlude, alberta, hugel, morocc and prontera: the neighbouring towns on the "
          "horizon; the far land in its own colours, going down behind the horizon - no white haze, no edge of the "
          "world, no stepped slabs; the far sea as dark as the near one, alberta's dark all round, hugel's sea on past "
          "the town with no dark line; the far landmarks with no black slab, magenta square, line in the sky or gap "
          "under them. Within a minute or two an airship crosses the sky; two never meet. The frames in Prontera and "
          "over gef_fild07's lake no lower than before. Alt+O, 3D view, Sky and horizon: «Horizon panorama», «Far "
          "landmarks», «Land beyond the horizon», «The next maps far off», «The sea of the world map», «Airships in "
          "the sky» - each works on Direct3D 12.",
          "Підніміть камеру високо й подивіться довкола на gef_fild07 (на сході Geffen і його вежа), prt_fild08 (на "
          "півночі мури Пронтери, на сході izlude), izlude, alberta, hugel, morocc і prontera: сусідні міста на обрії; "
          "далека земля у своїх кольорах, сходить за обрій - без білого серпанку, без краю світу, без плит-сходинок; "
          "далеке море таке ж темне, як близьке, в alberta темне довкола, море hugel іде далі за місто без темної "
          "лінії; далекі орієнтири без чорної плити, пурпурового квадрата, лінії в небі чи щілини під ними. За "
          "хвилину-дві небо перетинає дирижабль; два ніколи не зустрічаються. Кадрів у Пронтері й над озером "
          "gef_fild07 не менше, ніж було. Alt+O, 3D-режим, Небо й обрій: «Панорама обрію», «Далекі орієнтири», «Земля "
          "за обрій», «Наступні карти вдалині», «Море з карти світу», «Дирижаблі в небі» - кожен діє на Direct3D 12.",
          "Поднимите камеру высоко и посмотрите вокруг на gef_fild07 (на востоке Geffen и его башня), prt_fild08 (на "
          "севере стены Пронтеры, на востоке izlude), izlude, alberta, hugel, morocc и prontera: соседние города на "
          "горизонте; дальняя земля в своих цветах, уходит за горизонт - без белой дымки, без края мира, без "
          "плит-ступенек; дальнее море такое же тёмное, как ближнее, в alberta тёмное вокруг, море hugel идёт дальше "
          "за город без тёмной линии; дальние ориентиры без чёрной плиты, пурпурного квадрата, линии в небе или щели "
          "под ними. За минуту-две небо пересекает дирижабль; два никогда не встречаются. Кадров в Пронтере и над "
          "озером gef_fild07 не меньше, чем было. Alt+O, 3D-режим, Небо и горизонт: «Панорама горизонта», «Дальние "
          "ориентиры», «Земля за горизонт», «Следующие карты вдали», «Море с карты мира», «Дирижабли в небе» - каждый "
          "действует на Direct3D 12."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // social_inside_65, party_create_51, party_invite_name, party_invite
        {"party_65", "3.0.24-beta.65", "interface.party_invite",
         {"Friends and party: make a party with a name, invite a friend or by name; inside a small window",
          "Друзі й група: створити групу з назвою, запросити друга чи за ім'ям; усередині малого вікна",
          "Друзья и группа: создать группу с названием, пригласить друга или по имени; внутри малого окна"},
         {"With no party: Alt+H, the party's tab - a name field and «Create a party»: type a name, press it - the "
          "party is made. In a party: a friend in the game, not of it, has «Invite to the party» - they are asked as "
          "by the game's own invite; under the list a player's name and «Invite» - the same, a name not in the game - "
          "«… is not in the game now» in the chat. In a game window smaller than the screen: Alt+Z, then Alt+H - "
          "«Friends and party» and «Whispers» stand whole inside the game's picture.",
          "Без групи: Alt+H, вкладка групи - поле назви й «Створити групу»: введіть назву, натисніть - група створена. "
          "У групі: друг у грі, не з неї, має «Запросити в групу» - йому прийде запрошення, як від самої гри; під "
          "списком ім'я гравця і «Запросити» - так само, ім'я, якого немає в грі, - у чаті «… зараз не в грі». У вікні "
          "гри, меншому за екран: Alt+Z, потім Alt+H - «Друзі й група» і «Шепіт» цілі всередині картинки гри.",
          "Без группы: Alt+H, вкладка группы - поле названия и «Создать группу»: введите название, нажмите - группа "
          "создана. В группе: друг в игре, не из неё, имеет «Пригласить в группу» - ему придёт приглашение, как от "
          "самой игры; под списком имя игрока и «Пригласить» - так же, имя, которого нет в игре, - в чате «… сейчас не "
          "в игре». В окне игры меньше экрана: Alt+Z, потом Alt+H - «Друзья и группа» и «Шёпот» целые внутри картинки "
          "игры."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // keys_named_56, keys_rebind_55
        {"keys_56", "3.0.24-beta.56", "interface.walk_mode",
         {"Keys: the walk mode's keys your own and named in the hints; Alt+` the next window",
          "Клавіші: свої клавіші режиму ходьби, названі в підказках; Alt+` - наступне вікно",
          "Клавиши: свои клавиши режима ходьбы, названные в подсказках; Alt+` - следующее окно"},
         {"Settings (Alt+O), «Controls», «The walk mode's keys»: give the toggle, attack, pick up, talk, sit, target "
          "and the camera other keys (Q E R F C G T Z X V B, Space, Tab, `); a key another action has - the two swap. "
          "Applied at once: turn the walk mode on by its new key and try them; «Keys» in the Esc menu, the chat line's "
          "walk hint and the settings app's «Main» keys list name your keys. Open two or three windows, press Alt+`: "
          "the bottom one comes on top each time. In Prontera no list of monsters under the minimap (the city "
          "cleaners), in a field it shows.",
          "Налаштування (Alt+O), «Керування», «Клавіші режиму ходьби»: дайте увімкненню, атаці, підбиранню, NPC, "
          "сиданню, цілі й камері інші клавіші (Q E R F C G T Z X V B, пробіл, Tab, `); клавіша іншої дії - вони "
          "міняються. Діє одразу: увімкніть режим новою клавішею, спробуйте; «Клавіші» в меню Esc, підказка ходьби в "
          "рядку чату й список клавіш на «Головне» в програмі налаштувань називають ваші. Відкрийте два-три вікна, "
          "натисніть Alt+`: щоразу наверх виходить нижнє. У Пронтері списку монстрів під мінікартою немає "
          "(прибиральники), у полі - є.",
          "Настройки (Alt+O), «Управление», «Клавиши режима ходьбы»: дайте включению, атаке, подбору, NPC, сидению, "
          "цели и камере другие клавиши (Q E R F C G T Z X V B, пробел, Tab, `); клавиша другого действия - они "
          "меняются. Действует сразу: включите режим новой клавишей, попробуйте; «Клавиши» в меню Esc, подсказка "
          "ходьбы в строке чата и список клавиш на «Главное» в программе настроек называют ваши. Откройте два-три "
          "окна, нажмите Alt+`: каждый раз наверх выходит нижнее. В Пронтере списка монстров под мини-картой нет "
          "(уборщики), в поле - есть."}},
        {"pad_wheel_chars_56", "3.0.24-beta.56", "",
         {"Pad: LB the skill wheel; the shelf's characters by the pad",
          "Пад: LB — колесо вмінь; персонажі на полиці падом",
          "Пад: LB — колесо умений; персонажи на полке падом"},
         {"A new pad layout (or «Reset» in the pad's menu): hold LB - the wheel of the bar's second row, the right "
          "stick picks, let go uses it. On the login's shelf (signed in to the site) D-pad up opens «Characters»: the "
          "D-pad walks the characters (the last of a row - a new one), A plays, B back to the cards (not «Exit»).",
          "Нова розкладка пада (чи «Скинути» в меню пада): тримайте LB — колесо другого ряду панелі, правий стик "
          "вибирає, відпустіть — уміння. На полиці входу (увійшовши на сайт) D-pad ↑ відкриває «Персонажі»: "
          "хрестовина веде по персонажах (останній у ряду — новий), A — грати, B — назад до карток (не «Вийти»).",
          "Новая раскладка пада (или «Сбросить» в меню пада): держите LB — колесо второго ряда панели, правый стик "
          "выбирает, отпустите — умение. На полке входа (войдя на сайт) D-pad ↑ открывает «Персонажи»: крестовина "
          "ведёт по персонажам (последний в ряду — новый), A — играть, B — назад к карточкам (не «Выйти»)."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // windows_rest_55, minimap_thin_55, list_rows_52, npc_talk_51, skills_height_50, stats_points_50
        {"windows_55", "3.0.24-beta.55", "",
         {"Windows: Alt+H, macros, the reference, the minimap, «Skills», «Status», NPC talk",
          "Вікна: Alt+H, макроси, довідник, мінікарта, «Навички», «Характеристики», розмова з NPC",
          "Окна: Alt+H, макросы, справочник, мини-карта, «Навыки», «Характеристики», разговор с NPC"},
         {"Alt+H opens the friends' window, Alt+H again closes it. Chat macros (Alt+M): type a line, close the card, "
          "open it again - the line is kept. The reference (Ctrl+F) opens smaller. In Prontera zoom the minimap out: "
          "no heap of NPC dots under a warp or a Kafra. «Skills» (Alt+S): as tall as its biggest tab, no empty "
          "squares; pull its lower right corner down - more rows (an NPC shop too), kept for the next start. With free "
          "points click the gold «+4 points» under the name: «Status» opens; a grey «+» says «needs 8, you have 4». "
          "Talk to a Kafra: «Save», «Use Storage» with no dash, the talk window's top stays put, the menu at the "
          "talk's left, not under the picture.",
          "Alt+H відкриває вікно друзів, ще раз Alt+H - закриває. Макроси чату (Alt+M): введіть рядок, закрийте "
          "картку, відкрийте знову - рядок на місці. Довідник (Ctrl+F) відкривається меншим. У Пронтері віддаліть "
          "мінікарту: точки NPC під порталом чи Кафрою не купою. «Навички» (Alt+S): заввишки як найбільша вкладка, без "
          "порожніх квадратів; потягніть нижній правий кут донизу - більше рядків (і в крамниці NPC), "
          "запам'ятовується. Маючи вільні очки, клацніть золоту «+4 очки» під іменем: відкриються «Характеристики»; "
          "сірий «+» пише «потрібно 8, є 4». Поговоріть із Кафрою: «Save», «Use Storage» без дефіса, верх вікна "
          "розмови на місці, меню ліворуч від розмови, а не під картинкою.",
          "Alt+H открывает окно друзей, ещё раз Alt+H - закрывает. Макросы чата (Alt+M): введите строку, закройте "
          "карточку, откройте снова - строка на месте. Справочник (Ctrl+F) открывается меньше. В Пронтере отдалите "
          "мини-карту: точки NPC под порталом или Кафрой не кучей. «Навыки» (Alt+S): высотой как самая большая "
          "вкладка, без пустых квадратов; потяните нижний правый угол вниз - больше строк (и в магазине NPC), "
          "запоминается. Имея свободные очки, нажмите золотую «+4 очки» под именем: откроются «Характеристики»; серый "
          "«+» пишет «нужно 8, есть 4». Поговорите с Кафрой: «Save», «Use Storage» без дефиса, верх окна разговора на "
          "месте, меню слева от разговора, а не под картинкой."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for ui_themes,
        // theme_switch_33, small_fixes_30, light_rest_55
        {"light_theme_55", "3.0.24-beta.55", "interface.theme",
         {"The light theme: every window at once and readable; the login and the main screen",
          "Світла тема: усі вікна одразу й читаються; вхід і основний екран",
          "Светлая тема: все окна сразу и читаются; вход и основной экран"},
         {"Open the bag, the chat and the character's block; Alt+O → «Interface» → «Interface theme» → «Light»: every "
          "window turns light at once, no restart (the chat, the bag, the shops, the main screen); the game's coloured "
          "lines readable. Look at: the skill bar's empty cells over light ground, «Emotions» on grey cells, the "
          "minimap's sides light, the character block's buttons and the minimap's «+» and «−» seen, the words on red "
          "and green buttons light, the windows' shadows dark. The login, the character's making and the character "
          "select read well. «Dark» again - as it was. The launcher: «Interface: Dark | Light».",
          "Відкрийте «Речі», чат і блок персонажа; Alt+O → «Інтерфейс» → «Тема інтерфейсу» → «Світла»: усі вікна "
          "одразу світлі, без перезапуску (чат, речі, крамниці, основний екран); кольорові рядки гри читаються. "
          "Подивіться: порожні клітинки панелі вмінь над світлою бруківкою, «Емоції» на сірих клітинках, боки "
          "мінікарти світлі, кнопки блоку персонажа й «+» та «−» мінікарти видно, написи на червоних і зелених кнопках "
          "світлі, тіні вікон темні. Вхід, створення персонажа й вибір персонажа читаються. Знову «Темна» - як було. У "
          "лаунчері: «Інтерфейс: Темний | Світлий».",
          "Откройте «Вещи», чат и блок персонажа; Alt+O → «Интерфейс» → «Тема интерфейса» → «Светлая»: все окна сразу "
          "светлые, без перезапуска (чат, вещи, магазины, основной экран); цветные строки игры читаются. Посмотрите: "
          "пустые ячейки панели умений над светлой брусчаткой, «Эмоции» на серых ячейках, бока мини-карты светлые, "
          "кнопки блока персонажа и «+» и «−» мини-карты видно, надписи на красных и зелёных кнопках светлые, тени "
          "окон тёмные. Вход, создание персонажа и выбор персонажа читаются. Снова «Тёмная» - как было. В лаунчере: "
          "«Интерфейс: Тёмный | Светлый»."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // water_lean_53, weak_card_lean_43, water_cost_42, keep_fps_msaa_38
        {"weak_card_53", "3.0.24-beta.53", "frames.keep_fps",
         {"A weak card (the laptop): the water and the torches lighter; what «Keep the frame rate» lowers first",
          "Слабка відеокарта (ноутбук): вода й факели легші; що «Тримати частоту кадрів» знижує першим",
          "Слабая видеокарта (ноутбук): вода и факелы легче; что «Держать частоту кадров» снижает первым"},
         {"On the laptop in a port (alberta 167 162): more frames than before with «Modern water», no fine noise "
          "ripples (the swells and the reflections stay); in moc_pryd01 89 80 the far torches burn but light nothing "
          "round them. «Keep the frame rate» on: where the frames fall under it, the smoothing goes first (MSAA 4× → "
          "2× → off), then «Modern water» - not the colour or the shadows - and the frames come back. A card of 4 GB "
          "and more: as before.",
          "На ноутбуці в порту (alberta 167 162): кадрів більше, ніж було, із «Сучасною водою», без дрібної шумової "
          "ряби (хвилі й відображення лишаються); у moc_pryd01 89 80 дальні факели горять, але не освітлюють довкола. "
          "«Тримати частоту кадрів» увімкнено: де кадрів менше, першим іде згладжування (MSAA 4× → 2× → вимкнено), "
          "потім «Сучасна вода», а не колір чи тіні, - і кадри повертаються. Відеокарта від 4 ГБ - як було.",
          "На ноутбуке в порту (alberta 167 162): кадров больше, чем было, с «Современной водой», без мелкой шумовой "
          "ряби (волны и отражения остаются); в moc_pryd01 89 80 дальние факелы горят, но не освещают вокруг. «Держать "
          "частоту кадров» включено: где кадров меньше, первым уходит сглаживание (MSAA 4× → 2× → выключено), потом "
          "«Современная вода», а не цвет или тени, - и кадры возвращаются. Видеокарта от 4 ГБ - как было."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for
        // items_packets, items_layout, bag_tabs_34, items_tabs_icons_50, card_effects, card_effects_fixed,
        // market_average, pick_search
        {"bag_cards_50", "3.0.24-beta.50", "interface.items_packets",
         {"«Items» and the item card: use, wear, drop; the tabs; the cards' effects; the market; the search",
          "«Речі» й картка речі: використати, вдягнути, викинути; вкладки; дія карт; ринок; пошук",
          "«Вещи» и карточка вещи: использовать, надеть, выбросить; вкладки; действие карт; рынок; поиск"},
         {"Alt+E: the six tabs at the left as pictures, the chosen one framed in gold, its name when pointed at. "
          "Double-click a potion, then a weapon; drag a thing onto the ground (a stack asks how many); take a thing "
          "off in «Equipment»: each happens once, the cell waits for the server. Right-click a thing with cards: under "
          "each card's name only what it gives, at the end «An NPC pays: X z». A thing sold on the site's market three "
          "times or more: «average Y z · M deals» after «Market: from X z». A long list to choose from (the magnifier "
          "with many unknown things): «Search by the name» over it keeps the matching rows.",
          "Alt+E: шість вкладок ліворуч картинками, вибрана в золотій рамці, назва під курсором. Подвійний клік на "
          "зілля, потім на зброю; перетягніть річ на землю (пачка спитає скільки); зніміть річ у «Спорядженні»: кожне "
          "- один раз, клітинка чекає сервера. ПКМ на річ із картами: під назвою кожної карти лише те, що вона дає, "
          "наприкінці «NPC заплатить: X z». Річ, яку на ринку сайту продали тричі й більше: «середня Y z · угод M» "
          "після «Ринок: від X z». Довгий список для вибору (лупа з багатьма неопізнаними речами): «Пошук за назвою» "
          "над ним лишає потрібні рядки.",
          "Alt+E: шесть вкладок слева картинками, выбранная в золотой рамке, название под курсором. Двойной клик на "
          "зелье, потом на оружие; перетащите вещь на землю (пачка спросит сколько); снимите вещь в «Снаряжении»: "
          "каждое - один раз, ячейка ждёт сервера. ПКМ на вещь с картами: под названием каждой карты только то, что "
          "она даёт, в конце «NPC заплатит: X z». Вещь, которую на рынке сайта продали трижды и больше: «средняя Y z · "
          "сделок M» после «Рынок: от X z». Длинный список для выбора (лупа со многими неопознанными вещами): «Поиск "
          "по названию» над ним оставляет нужные строки."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for shop_packets,
        // shop_sell_guard, vend_packets, vend_weight, vend_card_right, vend_open_packets, vend_prices, my_shop_sales,
        // shop_paid_32, trade_packets, trade_late
        {"shops_trade_32", "3.0.24-beta.32", "interface.shop_packets",
         {"Shops and trade: an NPC's shop, a player's shop, opening yours and selling, trade",
          "Крамниці й обмін: крамниця NPC, лавка гравця, своя лавка й продаж, обмін",
          "Магазины и обмен: магазин NPC, лавка игрока, своя лавка и продажа, обмен"},
         {"An NPC: buy a few things, then sell some - the window closes when done, with too little zeny it says why; "
          "selling, the starred things are not listed, a thing with a card or of +5 asks a second click, «All of "
          "«Misc»» puts the misc in. A player's shop: a right click on a ware - its card; «Weight after buying X / Y» "
          "under the sum, too heavy - red and «Buy» off; buy - the shop closes when the things come. Your shop "
          "(Vending): put things in, «Open a shop» - it opens, with no name or price a line says why; next time the "
          "same things take their prices; selling: «2 of 5 sold», «Last buyer», two quiet notes, «Earned» what the "
          "server paid (2 % kept). Trade a friend: «Ready» with zeny, «Trade», «Cancel» as before; a thing put in 5 s "
          "before your «Ready» is framed red.",
          "NPC: купіть кілька речей, потім продайте - вікно закривається, коли готово, без зені каже чому; при продажі "
          "речей з «Обране» немає, річ із картою чи від +5 просить другого кліку, «Усе з «Різне»» кладе все різне. "
          "Лавка гравця: ПКМ на товарі - його картка; «Вага після покупки X / Y» під сумою, заважко - червона, і "
          "«Купити» вимкнена; купіть - лавка закривається, коли речі прийшли. Своя лавка (Vending): покладіть речі, "
          "«Відкрити лавку» - відкривається, без назви чи ціни написано чому; наступного разу ті самі речі самі беруть "
          "ціни; продаж: «продано 2 з 5», «Останній покупець», дві тихі ноти, «Зароблено» - скільки заплатив сервер (2 "
          "% утримано). Обмін із другом: «Готово» із зені, «Обмін», «Скасувати» як раніше; річ, покладену за 5 с до "
          "вашого «Готово», обведено червоним.",
          "NPC: купите несколько вещей, потом продайте - окно закрывается, когда готово, без зени говорит почему; при "
          "продаже вещей из «Избранное» нет, вещь с картой или от +5 просит второго клика, «Всё из «Разное»» кладёт "
          "всё разное. Лавка игрока: ПКМ на товаре - его карточка; «Вес после покупки X / Y» под суммой, тяжело - "
          "красный, и «Купить» выключена; купите - лавка закрывается, когда вещи пришли. Своя лавка (Vending): "
          "положите вещи, «Открыть лавку» - открывается, без названия или цены написано почему; в следующий раз те же "
          "вещи сами берут цены; продажа: «продано 2 из 5», «Последний покупатель», две тихие ноты, «Заработано» - "
          "сколько заплатил сервер (2 % удержано). Обмен с другом: «Готово» с зени, «Обмен», «Отменить» как раньше; "
          "вещь, положенная за 5 с до вашего «Готово», обведена красным."}},
        // 3.0.24-beta.31 (R-F4GZ3T): the game's ground's light map stage set whole - no white ground after wings
        {"ground_not_white_31", "3.0.24-beta.31", "",
         {"Fields: the ground not white after fly wings", "Поля: земля не біліє після крил",
          "Поля: земля не белеет после крыльев"},
         {"On a field (gef_fild07, prt_fild08) teleport by wings several times and walk about: the ground keeps its "
          "colour. If it goes white - «A problem - report» at once, while it is white.",
          "На полі (gef_fild07, prt_fild08) кілька разів телепортуйтеся крилами й пройдіться: земля лишається "
          "свого кольору. Побіліла — одразу «Є проблема — звіт», поки вона біла.",
          "На поле (gef_fild07, prt_fild08) несколько раз телепортируйтесь крыльями и пройдитесь: земля остаётся "
          "своего цвета. Побелела — сразу «Есть проблема — отчёт», пока она белая."}},
        // 3.0.24-beta.31 (R-MWNRVM and four more): the server's daily play-time limit in the player's words
        {"play_limit_31", "3.0.24-beta.31", "",
         {"Daily play limit: in your words, no drop report", "Денний ліміт гри: зрозуміло, без звіту про розрив",
          "Дневной лимит игры: понятно, без отчёта о разрыве"},
         {"When the server says the daily play-time limit is reached: the chat's line in your language (the hours, "
          "when it resets, how to buy time); after the disconnect the same in the game's box, and no drop report "
          "goes.",
          "Коли сервер скаже, що денний ліміт гри вичерпано: рядок у чаті вашою мовою (скільки годин, коли "
          "скинеться, як докупити час); після від'єднання те саме у вікні гри, і звіт про розрив не надсилається.",
          "Когда сервер скажет, что дневной лимит игры исчерпан: строка в чате на вашем языке (сколько часов, когда "
          "сбросится, как докупить время); после отключения то же в окне игры, и отчёт о разрыве не отправляется."}},
        // 3.0.24-beta.158 (6.12, the owner's «давай» to the list cut to what is still open): one card for comodo_cave,
        // comodo_rift, comodo_caves
        {"comodo_17", "3.0.24-beta.17", "view3d.cave_rift",
         {"Comodo in the 3D view: the cave over the town, the rift with fireworks, the caves' vault",
          "Комодо у 3D-режимі: печера над містом, розлом із феєрверками, склепіння печер",
          "Комодо в 3D-режиме: пещера над городом, разлом с фейерверками, свод пещер"},
         {"Comodo, Ctrl+Shift+V: a rock vault over the town in the rock of its walls, no sun, no horizon (the fields "
          "round it keep the sky). Look up over the bay: the night sky in the rift by the clock, bright fireworks seen "
          "from the town, crystals and the water's light on the vault, no spike down to a lamp post. beach_dun, "
          "beach_dun2, beach_dun3: folds of rock in each cave's own light, stalactites in clusters, a few crystals, no "
          "rift.",
          "Комодо, Ctrl+Shift+V: над містом кам'яне склепіння з тієї ж скелі, що й стіни, без сонця й обрію (на полях "
          "довкола небо як було). Погляньте вгору над затокою: у розломі нічне небо за годинником, яскраві феєрверки "
          "видно з міста, на склепінні кристали й відблиски води, жодного «шипа» до ліхтаря. beach_dun, beach_dun2, "
          "beach_dun3: складки скелі у власному світлі кожної печери, сталактити гронами, кілька кристалів, без "
          "розлому.",
          "Комодо, Ctrl+Shift+V: над городом каменный свод из той же скалы, что и стены, без солнца и горизонта (на "
          "полях вокруг небо как было). Посмотрите вверх над заливом: в разломе ночное небо по часам, яркие фейерверки "
          "видно из города, на своде кристаллы и блики воды, никакого «шипа» к фонарю. beach_dun, beach_dun2, "
          "beach_dun3: складки скалы в собственном свете каждой пещеры, сталактиты гроздьями, несколько кристаллов, "
          "без разлома."}},
    };
    return list;
}

namespace {

// «3.0.24-beta.48» -> 3, 0, 24, 48 (compared as numbers)
std::vector<int> versionKey(const std::string& v) {
    std::vector<int> n;
    int x = -1;
    for (const char c : v + ".") {
        if (c >= '0' && c <= '9') x = (x < 0 ? 0 : x * 10) + (c - '0');
        else if (x >= 0) n.push_back(x), x = -1;
    }
    return n;
}

}  // namespace

std::vector<const Check*> open(const std::string& done, int betas) {
    std::vector<std::string> ids;
    std::stringstream in(done);
    for (std::string id; std::getline(in, id, ',');)
        if (!id.empty()) ids.push_back(id);
    std::vector<const Check*> out;
    for (const Check& c : all())
        if (std::find(ids.begin(), ids.end(), c.id) == ids.end()) out.push_back(&c);
    if (betas <= 0) return out;
    std::vector<std::vector<int>> newest;  // the open ones' betas, newest first
    for (const Check* c : out) {
        const std::vector<int> k = versionKey(c->since);
        if (std::find(newest.begin(), newest.end(), k) == newest.end()) newest.push_back(k);
    }
    std::sort(newest.begin(), newest.end(), std::greater<>());
    if (newest.size() > size_t(betas)) newest.resize(size_t(betas));
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const Check* c) {
                                 return std::find(newest.begin(), newest.end(), versionKey(c->since)) == newest.end();
                             }),
              out.end());
    return out;
}

std::string markDone(const std::string& done, const std::string& id) {
    if (id.empty() || id.find(',') != std::string::npos) return done;
    if (("," + done + ",").find("," + id + ",") != std::string::npos) return done;
    return done.empty() ? id : done + "," + id;
}

bool shown(const std::string& version) { return version.find("-beta") != std::string::npos; }

const char* words(const char* const texts[3], settings::Lang l) {
    return l == settings::Lang::Uk ? texts[1] : l == settings::Lang::Ru ? texts[2] : texts[0];
}

std::string workedNote(const Check& c, const std::string& version) {
    return std::string("Перевірка «") + c.title[1] + "» (" + c.id + ", з " + c.since + "): працює ✓ - " + version;
}

std::string problemNote(const Check& c, settings::Lang l) {
    return std::string(words(c.title, l)) + " (" + c.id + "): ";
}

}  // namespace uagfx::checksnow
