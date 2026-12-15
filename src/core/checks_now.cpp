#include "core/checks_now.hpp"

#include <algorithm>
#include <functional>
#include <sstream>

namespace uagfx::checksnow {

const std::vector<Check>& all() {
    static const std::vector<Check> list = {
        // 3.0.26-beta.31 (the owner 15.12: «ок, делай» - Enter in the whisper's name field as Tab)
        {"chat_name_enter_26b31", "3.0.26-beta.31", "interface.walk_mode",
         {"Walk mode: Enter after a whisper's name - the words next",
          "Режим ходьби: Enter після імені для шепоту — далі слова",
          "Режим ходьбы: Enter после имени для шёпота — дальше слова"},
         {"With «Walk mode (` key)» on, click the channel chip at the chat's line until it says «Whisper», type a "
          "name and press Enter: the caret in the words, the line white, the letters type them (W A S D too - the "
          "character stays); Enter again sends the whisper. Words typed already - Enter in the name field sends "
          "them, as before; no name - Enter leaves the line, as before. Before, Enter after the name left the line "
          "grey and a second Enter was needed.",
          "З увімкненим «Режим ходьби (клавіша `)» клацайте чип каналу біля рядка, доки не стане «Шепіт», наберіть "
          "ім'я й натисніть Enter: курсор у словах, рядок білий, літери пишуть їх (і W A S D — персонаж стоїть); ще "
          "один Enter надсилає шепіт. Слова вже набрані — Enter у полі імені надсилає їх, як і раніше; без імені "
          "Enter виходить із рядка, як і раніше. Раніше Enter після імені робив рядок сірим, і потрібен був другий "
          "Enter.",
          "С включённым «Режим ходьбы (клавиша `)» щёлкайте чип канала у строки, пока не станет «Шёпот», наберите "
          "имя и нажмите Enter: курсор в словах, строка белая, буквы пишут их (и W A S D — персонаж стоит); ещё один "
          "Enter отправляет шёпот. Слова уже набраны — Enter в поле имени отправляет их, как и раньше; без имени "
          "Enter выходит из строки, как и раньше. Раньше Enter после имени делал строку серой, и нужен был второй "
          "Enter."}},
        // 3.0.26-beta.31 (the owner 15.12: «ок» on the trials' verdicts - 1-3 settings, 4 gone, 5 kept, 6-13 built in)
        {"trials_3d_26b31", "3.0.26-beta.31", "",
         {"3D view: shadows, fuller crowns, crowns with a body - now rows of Alt+O",
          "3D-режим: тіні, густіші й об'ємні крони — тепер рядки Alt+O",
          "3D-режим: тени, более густые и объёмные кроны — теперь строки Alt+O"},
         {"Alt+O → «3D view» → «Grass and trees» → «In detail · N ›»: «Shadows of houses and trees», «Fuller tree "
          "crowns», «Crowns with a body» - off by default; one you had on in the console's «Trials» stays on. In the "
          "3D view among the trees of prt_fild08 switch each on and off: the change at once. The console's «Trials» "
          "keeps RTX Remix alone; «Light and shade in the crowns» is gone. «Items», the shops, the storage, the "
          "trade, the cart, opening your shop and a friend's invite work as before - their «beta» switches are gone, "
          "always on.",
          "Alt+O → «3D-режим» → «Трава й дерева» → «Детально · N ›»: «Тіні від будинків і дерев», «Густіші крони "
          "дерев», «Об'ємні крони» — типово вимкнені; та, що була ввімкнена в «Пробах» консолі, лишається "
          "ввімкненою. У 3D-режимі серед дерев prt_fild08 вмикайте й вимикайте кожну: зміна одразу. У «Пробах» "
          "консолі лишився тільки RTX Remix; «Світло й тінь у кронах» прибрано. «Речі», крамниці, склад, обмін, "
          "візок, відкриття своєї лавки й запрошення друга працюють як раніше — їхні перемикачі «бета» прибрано, "
          "завжди ввімкнено.",
          "Alt+O → «3D-режим» → «Трава и деревья» → «Подробно · N ›»: «Тени от домов и деревьев», «Кроны деревьев "
          "гуще», «Объёмные кроны» — по умолчанию выключены; та, что была включена в «Пробах» консоли, остаётся "
          "включённой. В 3D-режиме среди деревьев prt_fild08 включайте и выключайте каждую: изменение сразу. В "
          "«Пробах» консоли остался только RTX Remix; «Свет и тень в кронах» убраны. «Вещи», магазины, склад, обмен, "
          "тележка, открытие своей лавки и приглашение друга работают как раньше — их переключатели «бета» убраны, "
          "всегда включено."}},
        // 3.0.26-beta.31 (the owner 15.12: «ок» - the 3D view's eleven old cards of 3.0.24-3.0.25 as one round)
        {"view3d_round_26b31", "3.0.26-beta.31", "",
         {"3D view, one round: the far world, the next maps, the water, the grass, the aim, Comodo, Malangdo",
          "3D-режим, один обхід: далекий світ, сусідні карти, вода, трава, приціл, Комодо, Малангдо",
          "3D-режим, один обход: дальний мир, соседние карты, вода, трава, прицел, Комодо, Малангдо"},
         {"In the 3D view (Ctrl+Shift+V) with the camera raised: prt_fild08, gef_fild07, izlude, alberta, hugel, "
          "morocc - the next towns on the horizon, the far land in the next maps' own textures, no white haze, black "
          "slabs or seams along the maps' edges; payon's south bridge goes on into the next field's, one river. "
          "cmd_fild02 by the beach: one sea, no dark dashes along the map's edge. payon's south bridge: the bridge "
          "and the shore's trees stay in the water as the camera stops. malangdo: the open sea to the horizon, no "
          "white band, nothing in the air over the ship's deck. comodo: a rock vault over the town, fireworks in the "
          "rift. A meadow: the grass keeps its height and does not blink as you walk and turn. Among monsters: the "
          "small crosshair, Tab locks, a red ring under the locked one. Back to 2D: the camera as it was. Anything "
          "wrong - a report with a screenshot and the place.",
          "У 3D-режимі (Ctrl+Shift+V) з піднятою камерою: prt_fild08, gef_fild07, izlude, alberta, hugel, morocc — "
          "сусідні міста на обрії, далека земля в текстурах сусідніх карт, без білого серпанку, чорних плит і швів "
          "уздовж країв карт; південний міст payon переходить у міст сусіднього поля, річка одна. cmd_fild02 біля "
          "пляжу: одне море, без темних рисок уздовж краю карти. Південний міст payon: міст і дерева берега "
          "лишаються у воді, коли камера зупиняється. malangdo: відкрите море до обрію, без білої смуги, над палубою "
          "корабля нічого не висить. comodo: скельне склепіння над містом, феєрверки в розломі. Галявина: трава "
          "тримає висоту й не блимає, коли йдете й повертаєте камеру. Серед монстрів: малий приціл, Tab захоплює "
          "ціль, червоне кільце під захопленим. Назад у 2D: камера як була. Щось не так — звіт зі знімком і місцем.",
          "В 3D-режиме (Ctrl+Shift+V) с поднятой камерой: prt_fild08, gef_fild07, izlude, alberta, hugel, morocc — "
          "соседние города на горизонте, дальняя земля в текстурах соседних карт, без белой дымки, чёрных плит и "
          "швов вдоль краёв карт; южный мост payon переходит в мост соседнего поля, река одна. cmd_fild02 у пляжа: "
          "одно море, без тёмных чёрточек вдоль края карты. Южный мост payon: мост и деревья берега остаются в воде, "
          "когда камера останавливается. malangdo: открытое море до горизонта, без белой полосы, над палубой корабля "
          "ничего не висит. comodo: скальный свод над городом, фейерверки в разломе. Поляна: трава держит высоту и "
          "не мигает, когда идёте и поворачиваете камеру. Среди монстров: маленький прицел, Tab захватывает цель, "
          "красное кольцо под захваченным. Назад в 2D: камера как была. Что-то не так — отчёт со снимком и местом."}},
        // 3.0.26-beta.31 (the owner 15.12: «ок» - RO Classic+'s nine old cards of 3.0.25 as one round)
        {"rcp_round_26b31", "3.0.26-beta.31", "",
         {"Picks from RO Classic+, each its own row, as before by default: one round",
          "Ідеї з RO Classic+, кожна — свій рядок, типово як раніше: один обхід",
          "Идеи из RO Classic+, каждая — своя строка, по умолчанию как раньше: один обход"},
         {"Each is its own row of Alt+O and by default works as before (off, «All», «As the game»): switch one on, "
          "try it, put it back. «Interface» → «Fight» → «In detail · N ›»: «Skills on what is under the cursor» (a "
          "skill's key on the monster or player under the cursor, no click), «Taming chance on the target card», "
          "«Kills for all time». «Interface» → «Main»: «Refine chance in tips», «Map change without the loading "
          "screen». «Interface» → «Panels on the screen»: «Collection: cards, pets, kills» (Ctrl+L), «Buffs on the "
          "party panel» → «Mine, with seconds». «Windows in the new look»: «Pharmacy chance in the making list». "
          "«Speed and screen» → «Screen»: «Damage numbers' look» → «Outlined» or «Gold».",
          "Кожна — окремий рядок Alt+O і типово працює як раніше (вимкнено, «Усі», «Як у грі»): увімкніть одну, "
          "спробуйте, поверніть. «Інтерфейс» → «Бій» → «Детально · N ›»: «Уміння на те, що під курсором» (клавіша "
          "вміння — на монстра чи гравця під курсором, без кліку), «Шанс приручення на картці цілі», «Вбито за весь "
          "час». «Інтерфейс» → «Головне»: «Шанс заточки в підказках», «Зміна карти без екрана завантаження». "
          "«Інтерфейс» → «Панелі на екрані»: «Колекція: карти, улюбленці, вбиті» (Ctrl+L), «Бафи на панелі групи» → "
          "«Мої, із секундами». «Вікна в новому вигляді»: «Шанс фармації у списку виготовлення». «Швидкість і екран» "
          "→ «Екран»: «Вигляд цифр урону» → «З обвідкою» чи «Золоті».",
          "Каждая — отдельная строка Alt+O и по умолчанию работает как раньше (выключено, «Все», «Как в игре»): "
          "включите одну, попробуйте, верните. «Интерфейс» → «Бой» → «Подробно · N ›»: «Умения на то, что под "
          "курсором» (клавиша умения — на монстра или игрока под курсором, без клика), «Шанс приручения на карточке "
          "цели», «Убито за всё время». «Интерфейс» → «Главное»: «Шанс заточки в подсказках», «Смена карты без "
          "экрана загрузки». «Интерфейс» → «Панели на экране»: «Коллекция: карты, питомцы, убитые» (Ctrl+L), «Бафы "
          "на панели группы» → «Мои, с секундами». «Окна в новом виде»: «Шанс фармации в списке изготовления». "
          "«Скорость и экран» → «Экран»: «Вид цифр урона» → «С обводкой» или «Золотые»."}},
        // 3.0.26-beta.31 (the owner 15.12: «ок» - the light theme and the weak card's old cards of 3.0.24 as one,
        // laptop)
        {"laptop_round_26b31", "3.0.26-beta.31", "",
         {"On the laptop: the light theme and a weak card's frames",
          "На ноутбуці: світла тема й кадри на слабкій картці",
          "На ноутбуке: светлая тема и кадры на слабой карте"},
         {"Alt+O → «Interface» → «Interface theme» → «Light»: every window light at once (the chat, «Items», the "
          "shops, the main screen), the game's coloured lines readable, the login and the character select too; "
          "«Dark» - as it was. In a port (alberta 167 162) with «Modern water»: more frames than before, no fine "
          "ripples; in moc_pryd01 89 80 the far torches burn but light nothing round them. «Keep the frame rate» on: "
          "where the frames fall, the smoothing goes first (MSAA 4× → 2× → off), then «Modern water», and the frames "
          "come back.",
          "Alt+O → «Інтерфейс» → «Тема інтерфейсу» → «Світла»: усі вікна одразу світлі (чат, «Речі», крамниці, "
          "основний екран), кольорові рядки гри читаються, вхід і вибір персонажа теж; «Темна» — як було. У порту "
          "(alberta 167 162) із «Сучасною водою»: кадрів більше, ніж було, без дрібної ряби; у moc_pryd01 89 80 "
          "дальні факели горять, але не освітлюють довкола. «Тримати частоту кадрів» увімкнено: де кадрів менше, "
          "спершу йде згладжування (MSAA 4× → 2× → вимк.), потім «Сучасна вода», і кадри повертаються.",
          "Alt+O → «Интерфейс» → «Тема интерфейса» → «Светлая»: все окна сразу светлые (чат, «Вещи», магазины, "
          "основной экран), цветные строки игры читаются, вход и выбор персонажа тоже; «Тёмная» — как было. В порту "
          "(alberta 167 162) с «Современной водой»: кадров больше, чем было, без мелкой ряби; в moc_pryd01 89 80 "
          "дальние факелы горят, но не освещают вокруг. «Держать частоту кадров» включено: где кадров меньше, "
          "сначала уходит сглаживание (MSAA 4× → 2× → выкл.), потом «Современная вода», и кадры возвращаются."}},
        // 3.0.26-beta.27 (the MCP check 15.12: the server's «Night Mode is already active» made a «Server» tab at each
        // entry)
        {"server_whisper_26b27", "3.0.26-beta.27", "interface.chat_person_tabs",
         {"The server's own whisper at the entry: no «Server» tab",
          "Власний шепіт сервера під час входу: без вкладки «Server»",
          "Собственный шёпот сервера при входе: без вкладки «Server»"},
         {"Enter the game at night (the server says «Night Mode is already active» by a whisper from «Server»): no "
          "«Server» tab after «Whisper» and no number on «Whisper»; the line in «All» as one dim row with the game's "
          "short ones, and in «Events». Before, each entry made a «Server 1» tab that pushed the own tabs and «+» "
          "out of the row.",
          "Увійдіть у гру вночі (сервер каже «Night Mode is already active» шепотом від «Server»): після «Шепіт» "
          "немає вкладки «Server», на «Шепіт» немає числа; рядок в «Усі» — одним тьмяним рядком із короткими рядками "
          "гри, і в «Події». Раніше кожен вхід давав вкладку «Server 1», що витісняла свої вкладки й «+» з ряду.",
          "Войдите в игру ночью (сервер говорит «Night Mode is already active» шёпотом от «Server»): после «Шёпот» "
          "нет вкладки «Server», на «Шёпот» нет числа; строка во «Все» — одной тусклой строкой с короткими строками "
          "игры, и в «События». Раньше каждый вход давал вкладку «Server 1», которая вытесняла свои вкладки и «+» из "
          "ряда."}},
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
