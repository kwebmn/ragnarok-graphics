#include "core/checks_now.hpp"

#include <algorithm>
#include <functional>
#include <sstream>

namespace uagfx::checksnow {

const std::vector<Check>& all() {
    static const std::vector<Check> list = {
        // 3.0.29-beta.43 (core/put_up comesSoon)
        {"teleport_jerks_29b43", "3.0.29-beta.43", "view3d.near_maps",
         {"No jerks after a teleport", "Без ривків після телепорту", "Без рывков после телепорта"},
         {"The 3D view: teleport to a town and turn the camera at once - the picture goes evenly. A problem - a series "
          "of jerks in the first seconds, or the ground blinking when it is changed for the driver's own.",
          "3D-режим: телепортуйтеся в місто й одразу покрутіть камеру - картинка йде рівно. Проблема - низка ривків у "
          "перші секунди або земля блимає, коли її змінює власна земля драйвера.",
          "3D-режим: телепортируйтесь в город и сразу покрутите камеру - картинка идёт ровно. Проблема - череда рывков "
          "в первые секунды или земля мигает, когда её сменяет своя земля драйвера."}},
        // 3.0.29-beta.36-.39 (core/town_windows)
        {"town_windows_29b42", "3.0.29-beta.42", "effects.night_windows",
         {"Burning windows of every town", "Вогні у вікнах усіх міст", "Горящие окна всех городов"},
         {"Any town at night, in the usual and in the anime look: about two windows of three burn, the frames and "
          "curtains can be seen. A problem - light on a wall, a door or past the frame, a town left dark.",
          "Будь-яке місто вночі, у звичайному вигляді й в аніме: горять приблизно два вікна з трьох, видно рами й "
          "фіранки. Проблема - світло на стіні, дверях чи поза рамою, місто без вогнів.",
          "Любой город ночью, в обычном виде и в аниме: горят примерно два окна из трёх, видны рамы и занавески. "
          "Проблема - свет на стене, двери или за рамой, город без огней."}},
        // 3.0.29-beta.34 (shaders.cpp paneAt)
        {"night_panes_29b34", "3.0.29-beta.34", "effects.night_windows",
         {"Lit windows at night", "Вікна світяться вночі", "Окна светятся ночью"},
         {"A town at night: only the openings of walls glow, whole. A problem - light patches on flags, planks, roofs "
          "or bricks, or a town with hardly a lit window.",
          "Місто вночі: світяться лише отвори в стінах, цілком. Проблема - світлі плями на прапорах, дошках, дахах "
          "чи цеглі, або в місті майже немає вогників.",
          "Город ночью: светятся только проёмы в стенах, целиком. Проблема - светлые пятна на флагах, досках, крышах "
          "или кирпиче, или в городе почти нет огней."}},
        // 3.0.29-beta.27 (own_world11.cpp: the world past the map's edges by Direct3D 11)
        {"edge_world_29b27", "3.0.29-beta.27", "view3d.near_maps",
         {"Direct3D 11: the world past the map's edge", "Direct3D 11: світ за краєм карти",
          "Direct3D 11: мир за краем карты"},
         {"With Direct3D 11 in the 3D view the next maps, the land and the sea go on past the edge. A problem - a dark "
          "strip or a hole at the edge, houses hanging in the air, the game short of memory.",
          "З Direct3D 11 у 3D-режимі за краєм видно сусідні карти, землю й море. Проблема - темна смуга чи діра на "
          "краю, будинки в повітрі, грі бракує пам'яті.",
          "С Direct3D 11 в 3D-режиме за краем видны соседние карты, земля и море. Проблема - тёмная полоса или дыра "
          "на краю, дома в воздухе, игре не хватает памяти."}},
        // 3.0.29-beta.22 (the survey 30.12, 18-26: handSoil, animeWaterBody, foliage::animeLeaves)
        {"anime_survey_29b22", "3.0.29-beta.22", "effects.anime",
         {"Anime world: shores, meadows, cloth", "Аніме-світ: береги, луки, тканини", "Аниме-мир: берега, луга, ткани"},
         {"Grass goes over into earth without squares, foam lies by the shore alone, Rachel's awnings keep their "
          "colours. A problem - a canal all white, no foam by a sea, a large leaf in patches.",
          "Трава переходить у землю без квадратів, піна лише біля берега, навіси Рахеля мають свій колір. Проблема - "
          "канал увесь білий, біля моря немає піни, великий листок у клаптях.",
          "Трава переходит в землю без квадратов, пена только у берега, навесы Рахеля своего цвета. Проблема - "
          "канал весь белый, у моря нет пены, крупный лист в лоскутах."}},
        // 3.0.29-beta.19 (the survey 30.12, 11-18: foliage::crownPicture, animepaving)
        {"anime_survey_29b19", "3.0.29-beta.19", "effects.anime",
         {"Anime world: trees and paving", "Аніме-світ: дерева й бруківка", "Аниме-мир: деревья и мостовая"},
         {"Morroc's palms, Prontera's cherries, Yuno's autumn trees - drawn, not photographed; each town has a paving "
          "of its own. A problem - a fence or a garland sways like leaves, sand or grass is laid with stones, the "
          "paving blinks as you walk.",
          "Пальми Морроку, вишні Пронтери, осінні дерева Юно - намальовані, не фото; у кожного міста своя бруківка. "
          "Проблема - паркан чи гірлянда гойдається, як листя, пісок або трава вкриті камінням, бруківка блимає "
          "під час ходьби.",
          "Пальмы Моррока, вишни Пронтеры, осенние деревья Юно - нарисованы, не фото; у каждого города своя мостовая. "
          "Проблема - забор или гирлянда качается, как листва, песок или трава выложены камнем, мостовая мигает "
          "при ходьбе."}},
        // 3.0.29-beta.18 (the survey 30.12: view3d::overcastPart, gameFogShare, night_look::shownAmount)
        {"survey_fixes_29b18", "3.0.29-beta.18", "effects.overcast",
         {"Rain, night and dungeons after the survey", "Дощ, ніч і підземелля після огляду",
          "Дождь, ночь и подземелья после осмотра"},
         {"3D view: Einbroch or Niflheim in the rain - grey clouds, no blue sky. A dungeon from above - the floor is "
          "seen through its fog. A town at night - dark as its sky. A problem - the sky blinks, lines cut the clouds, "
          "a dungeon's edge shows, or the night is too dark to play.",
          "3D-режим: Айнброк або Ніфльхейм у дощ - сірі хмари, без синього неба. Підземелля згори - підлогу видно "
          "крізь туман. Місто вночі - темне, як і небо. Проблема - небо блимає, лінії ріжуть хмари, видно край "
          "підземелля або вночі надто темно грати.",
          "3D-режим: Айнброк или Нифльхейм в дождь - серые тучи, без синего неба. Подземелье сверху - пол виден "
          "сквозь туман. Город ночью - тёмный, как и небо. Проблема - небо мигает, линии режут облака, виден край "
          "подземелья или ночью слишком темно играть."}},
        // 3.0.29-beta.13 (shaders.cpp handAt, handDrawn, handPaving; the water, the crowns since .10)
        {"anime_world_29b15", "3.0.29-beta.15", "effects.anime",
         {"The anime world drawn by hand", "Аніме-світ, намальований від руки", "Аниме-мир, нарисованный от руки"},
         {"Turn it on and walk a town and a field, from above and in the 3D view: houses with a pen's lines, light "
          "paving that never repeats, tufted crowns, stone cliffs. A problem - lines flicker or crawl as you walk, a "
          "wall is a mess of strokes, a sign cannot be read, a floor became stones, or the frame rate drops.",
          "Увімкніть і пройдіться містом та полем, згори й у 3D-режимі: будинки з лініями пера, світла бруківка без "
          "повторів, крони пучками, кам'яні скелі. Проблема - лінії миготять чи повзуть під час ходьби, стіна суцільно "
          "в рисках, вивіску не прочитати, підлога стала камінням або падає частота кадрів.",
          "Включите и пройдитесь по городу и полю, сверху и в 3D-режиме: дома с линиями пера, светлая мостовая без "
          "повторов, кроны пучками, скалы из камня. Проблема - линии мигают или ползут при ходьбе, стена вся в "
          "чёрточках, вывеску не прочитать, пол стал камнями или падает частота кадров."}},
        // 3.0.29-beta.1 (core/buff_timers used, win/buff_column)
        {"food_buffs_29b1", "3.0.29-beta.1", "buffs.eaten",
         {"Food eaten shown among the buffs", "З'їдена їжа серед баффів", "Съеденная еда среди баффов"},
         {"Eat a stat food and a Halohalo or drink a resist potion: each stands among the buffs with its time, "
          "point at it for what it gives. A problem - nothing appears, a wrong time, or it stays after death.",
          "З'їжте страву на характеристику й Halohalo або випийте зілля опору: кожне стоїть серед баффів зі своїм "
          "часом, наведіть курсор - видно, що воно дає. Проблема - нічого не з'явилося, час не той або значок "
          "лишився після смерті.",
          "Съешьте блюдо на характеристику и Halohalo или выпейте зелье сопротивления: каждое стоит среди баффов со "
          "своим временем, наведите курсор - видно, что оно даёт. Проблема - ничего не появилось, время не то или "
          "значок остался после смерти."}},
        // 3.0.28-beta.34 (uikit/hits Places)
        {"window_places_28b34", "3.0.28-beta.34", "interface.guild",
         {"Buttons in the windows after the speeding up", "Кнопки у вікнах після прискорення",
          "Кнопки в окнах после ускорения"},
         {"Open the guild's window and go through its tabs, then the bag, the equipment, the skills and the status: "
          "press buttons, scroll lists, drag an item. A problem - a button does not answer or another one answers.",
          "Відкрийте вікно гільдії та пройдіться вкладками, потім сумку, спорядження, навички й характеристики: "
          "натискайте кнопки, гортайте списки, перетягніть річ. Проблема - кнопка не відповідає або спрацьовує інша.",
          "Откройте окно гильдии и пройдитесь по вкладкам, затем сумку, снаряжение, навыки и характеристики: "
          "нажимайте кнопки, листайте списки, перетащите вещь. Проблема - кнопка не отвечает или срабатывает другая."}},
        // 3.0.28-beta.32 (core/light_mode, win/gpu/draw.cpp)
        {"super_light_28b32", "3.0.28-beta.33", "quality.super_light",
         {"Super-light mode lighter with Direct3D 12", "Супер-легкий режим ще легший на Direct3D 12",
          "Супер-лёгкий режим ещё легче на Direct3D 12"},
         {"Turn the mode on and walk through a town. The ground and houses get softer, the characters and the "
          "interface stay as sharp as ever. A problem - black or missing houses, trees as solid squares, characters "
          "blurred, or the picture not back after the mode is off.",
          "Увімкніть режим і пройдіться містом. Земля й будинки стають м'якшими, "
          "персонажі та інтерфейс чіткі, як завжди. Проблема - чорні чи зниклі будинки, дерева суцільними "
          "квадратами, розмиті персонажі або картинка не повертається після вимкнення.",
          "Включите режим и пройдитесь по городу. Земля и дома становятся мягче, "
          "персонажи и интерфейс чёткие, как всегда. Проблема - чёрные или пропавшие дома, деревья сплошными "
          "квадратами, размытые персонажи или картинка не возвращается после выключения."}},
        // 3.0.28-beta.27 (core/game_models_card leafFaces)
        {"leaf_copies_28b27", "3.0.28-beta.27", "view3d.dense_crowns",
         {"The trees' crowns drawn at once", "Крони дерев малюються за один раз",
          "Кроны деревьев рисуются за один раз"},
         {"In the 3D view walk among trees and look at them from near and far: the crowns are as full as before and "
          "sway in the wind. A problem - thin or torn crowns, leaves flying apart or blinking.",
          "У 3D-режимі походіть серед дерев, подивіться на них зблизька та здалеку: крони такі ж густі, як були, й "
          "гойдаються на вітрі. Проблема - крони рідкі чи рвані, листя розлітається або блимає.",
          "В 3D-режиме походите среди деревьев, посмотрите на них вблизи и издалека: кроны такие же густые, как были, "
          "и качаются на ветру. Проблема - кроны редкие или рваные, листья разлетаются или мигают."}},
        // 3.0.28-beta.31 (core/item_words)
        {"item_words_28b31", "3.0.28-beta.31", "interface.item_words",
         {"Item descriptions in Russian and Ukrainian", "Описи предметів українською", "Описания предметов по-русски"},
         {"With the interface in Russian or Ukrainian right-click items in the bag and open an item in the reference. "
          "A problem - the description is in the wrong language, cut or says what the item does not do.",
          "Натисніть правою кнопкою на речі в сумці та відкрийте предмет у довіднику. Проблема - опис не тією "
          "мовою, обрізаний або каже те, чого предмет не робить.",
          "Нажмите правой кнопкой на вещи в сумке и откройте предмет в справочнике. Проблема - описание не на том "
          "языке, обрезано или говорит то, чего предмет не делает."}},
        // 3.0.28-beta.29 (core/snow_light turfOf, weather's leaf)
        {"turf_leaves_28b30", "3.0.28-beta.30", "effects.season_snow",
         {"Snow on turfed banks, leaves shaped as leaves", "Сніг на трав'яних схилах, листя у формі листя",
          "Снег на травяных откосах, листья в форме листьев"},
         {"In Payon in the winter look at the edge of the ground the houses stand on; in another season at the leaves "
          "in the air. A problem - bare green banks in the snow, white walls or bushes that were not white before, "
          "round spots in place of leaves.",
          "У Пайоні взимку подивіться на край землі, на якій стоять хати, а в іншу пору року - на листя в повітрі. "
          "Проблема - голі зелені схили серед снігу, білі стіни чи кущі, що раніше білими не були, "
          "круглі плями замість листя.",
          "В Пайоне зимой посмотрите на край земли, на которой стоят дома, а в другое время года - на листья в "
          "воздухе. Проблема - голые зелёные откосы среди снега, белые стены или кусты, что раньше белыми не были, "
          "круглые пятна вместо листьев."}},
        // 3.0.28-beta.28 (win/gpu/airships, core/holiday_sprites)
        {"airships_28b28", "3.0.28-beta.28", "view3d.airships",
         {"Airships and holiday lights worked out by less", "Дирижаблі й гірлянди рахуються ощадливіше",
          "Дирижабли и гирлянды считаются экономнее"},
         {"In the 3D view look at the sky and turn the camera, then look at the garlands and icicles of Payon or "
          "Alberta. A problem - an airship vanishes at the picture's edge or is torn, lights or icicles missing.",
          "У 3D-режимі подивіться на небо й покрутіть камеру, а потім на гірлянди та бурульки Пайона чи Альберти. "
          "Проблема - дирижабль зникає біля краю картинки або порваний, бракує вогників чи бурульок.",
          "В 3D-режиме посмотрите на небо и покрутите камеру, затем на гирлянды и сосульки Пайона или Альберты. "
          "Проблема - дирижабль пропадает у края картинки или рваный, не хватает огоньков или сосулек."}},
        // 3.0.28-beta.25, .26 (core/mirror_need)
        {"mirror_need_28b26", "3.0.28-beta.26", "effects.world_reflections",
         {"The reflections in the water worked out by less", "Відображення у воді рахуються ощадливіше",
          "Отражения в воде считаются экономнее"},
         {"Walk by the water and turn the camera, from above and in the 3D view: the houses, trees and rocks are "
          "reflected as before. A problem - a reflection cut off, blinking, or coming up late as the camera turns.",
          "Походіть біля води й покрутіть камеру, згори та у 3D-режимі: будинки, дерева й скелі відображаються, як "
          "раніше. Проблема - відображення обрізане, блимає або з'являється із запізненням, коли камера повертається.",
          "Походите у воды и покрутите камеру, сверху и в 3D-режиме: дома, деревья и скалы отражаются, как раньше. "
          "Проблема - отражение обрезано, мигает или появляется с запозданием при повороте камеры."}},
        // 3.0.28-beta.18 (core/reflex_pace)
        {"reflex_yield_28b18", "3.0.28-beta.18", "frames.reflex_yield",
         {"Reflex: more frames when they fall short", "Reflex: більше кадрів, коли їх бракує",
          "Reflex: больше кадров, когда их не хватает"},
         {"An NVIDIA card where the game does not reach your FPS limit: walk through a busy town with the switch on "
          "and off, a few seconds each. On, there should be more frames. A problem - the mouse is clearly late, or the "
          "frames jump up and down.",
          "Для карти NVIDIA, де гра не досягає вашого обмеження FPS: пройдіться людним містом з увімкненим і вимкненим "
          "перемикачем, по кілька секунд. З увімкненим кадрів має бути більше. Проблема — миша помітно запізнюється "
          "або частота стрибає.",
          "Для карты NVIDIA, где игра не достигает вашего ограничения FPS: пройдитесь по людному городу с включённым и "
          "выключенным переключателем, по несколько секунд. С включённым кадров должно быть больше. Проблема — мышь "
          "заметно запаздывает или частота скачет."}},
        // 3.0.28-beta.7 (win/bridge/channel waitPresented)
        {"portrait_28b7", "3.0.28-beta.7", "",
         {"A Kafra's portrait without a stop", "Портрет Кафри без зупинки", "Портрет Кафры без остановки"},
         {"Talk to a Kafra right after you enter the game: her large portrait comes at once. A problem - the picture "
          "stands for a second or two as the talk opens.",
          "Одразу після входу в гру поговоріть із Кафрою: великий портрет з'являється відразу. Проблема — на початку "
          "розмови картинка завмирає на секунду-дві.",
          "Сразу после входа в игру поговорите с Кафрой: большой портрет появляется сразу. Проблема — в начале "
          "разговора картинка замирает на секунду-две."}},
        // 3.0.28-beta.6 (core/smooth_camera)
        {"camera_even_28b6", "3.0.28-beta.6", "camera.even",
         {"The camera goes evenly", "Камера рухається рівно", "Камера движется ровно"},
         {"Walk across a town and turn the camera: the ground goes by evenly, without small jerks. "
          "A problem - the camera falling behind your character, or jumping.",
          "Пройдіться містом, поверніть камеру: земля пливе рівно, без дрібних ривків. "
          "Проблема — камера відстає від персонажа або стрибає.",
          "Пройдитесь по городу, поверните камеру: земля плывёт ровно, без мелких рывков. "
          "Проблема — камера отстаёт от персонажа или прыгает."}},
        // 3.0.28-beta.3 (core/screen_rate)
        {"by_screen_28b3", "3.0.28-beta.3", "frames.by_screen",
         {"More frames on a fast monitor", "Більше кадрів на швидкому моніторі", "Больше кадров на быстром мониторе"},
         {"On a monitor of more than 60 Hz switch it on: some ten seconds later the frames go up to the monitor's and "
          "the walk is smoother. A problem - the frames jump up and down, or the card gets loud.",
          "На моніторі понад 60 Гц увімкніть: секунд за десять кадрів стане стільки, скільки показує монітор, і ходьба "
          "буде плавнішою. Проблема — частота стрибає вгору-вниз або відеокарта шумить.",
          "На мониторе больше 60 Гц включите: секунд через десять кадров станет столько, сколько показывает монитор, и "
          "ходьба будет плавнее. Проблема — частота скачет вверх-вниз или видеокарта шумит."}},
        // 3.0.28-beta.3 (core/finer)
        {"finer_28b4", "3.0.28-beta.4", "quality.finer",
         {"A finer picture on a strong card", "Чіткіша картинка на потужній карті",
          "Более чёткая картинка на мощной карте"},
         {"Switch it on and stand still for some ten seconds: the edges and the roofs' lines get finer, the text stays "
          "sharp. A problem - a black blink, blurred text, or fewer frames.",
          "Увімкніть і постійте секунд десять: краї й лінії дахів тоншають, текст лишається чітким. Проблема — чорний "
          "спалах, розмитий текст або менше кадрів.",
          "Включите и постойте секунд десять: края и линии крыш становятся тоньше, текст остаётся чётким. Проблема — "
          "чёрная вспышка, размытый текст или меньше кадров."}},
        // 3.0.28-beta.1 (the look at the top view 27.12): the snow's light, the leaves' tips, the roofs' edges
        {"snow_light_28b1", "3.0.28-beta.1", "effects.season_snow",
         {"Winter: even snow on roofs and leaves", "Зима: рівний сніг на дахах і листі",
          "Зима: ровный снег на крышах и листве"},
         {"With «Winter» on, in Prontera and by Alberta's palms: the snow in a roof's shade is even, without a cloth's "
          "weave, it ends on a roof in a ragged edge, and the palms' leaf tips are frosted. A problem - a grid, "
          "straight cuts, bright green tips, or the snow flickering as you walk.",
          "З увімкненою «Зимою» у Пронтері й біля пальм Альберти: сніг у тіні даху рівний, без візерунка тканини, на "
          "даху він закінчується нерівним краєм, а кінчики пальмового листя вкриті інеєм. Проблема — сітка, рівні "
          "зрізи, яскраво-зелені кінчики або мерехтіння снігу, коли йдете.",
          "С включённой «Зимой» в Пронтере и у пальм Альберты: снег в тени крыши ровный, без узора ткани, на крыше он "
          "заканчивается неровным краем, а кончики пальмовых листьев в инее. Проблема — сетка, ровные срезы, "
          "ярко-зелёные кончики или мерцание снега, когда вы идёте."}},
        // 3.0.28-beta.1 (core/small_world): the slider on Direct3D 12, keep_fps's last step
        {"small_world_28b1", "3.0.28-beta.1", "quality.world_scale",
         {"A weak card: «World resolution» with Direct3D 12 too", "Слабка карта: «Роздільність світу» і з Direct3D 12",
          "Слабая карта: «Разрешение мира» и с Direct3D 12"},
         {"On a weak computer without DLSS and MSAA set «World resolution» to 75 %: the ground and the houses are a "
          "little softer, the characters, the monsters and the text sharp as before, the frames smoother. A problem - "
          "a line round houses or trees, holes, or characters standing in the ground.",
          "На слабкому комп'ютері без DLSS і MSAA поставте «Роздільність світу» 75 %: земля й будинки трохи м'якші, "
          "персонажі, монстри й текст чіткі, як і були, кадри плавніші. Проблема — лінія довкола будинків чи дерев, "
          "дірки або персонажі, що стоять у землі.",
          "На слабом компьютере без DLSS и MSAA поставьте «Разрешение мира» 75 %: земля и дома чуть мягче, персонажи, "
          "монстры и текст чёткие, как и были, кадры плавнее. Проблема — линия вокруг домов или деревьев, дыры или "
          "персонажи, стоящие в земле."}},
        // 3.0.27-beta.99 (F223)
        {"edge_land_27b96", "3.0.27-beta.99", "view3d.edge_land",
         {"No black past the map's edge in the super-light mode",
          "Без чорноти за краєм карти в супер-легкому режимі",
          "Без черноты за краем карты в супер-лёгком режиме"},
         {"In the super-light mode with the 3D view on, look past the map's edge: plain land or the sea goes on there. "
          "A problem - a black strip, a hole or no land at all.",
          "У супер-легкому режимі з увімкненим 3D-режимом гляньте за край карти: далі лежить проста земля "
          "або море. Проблема — чорна смуга, дірка або землі немає зовсім.",
          "В супер-лёгком режиме со включённым 3D-режимом посмотрите за край карты: дальше лежит простая "
          "земля или море. Проблема — чёрная полоса, дыра или земли нет совсем."}},
        // 3.0.27-beta.95 (F174, the owner 27.12): the first map no longer waits for DLSS's start
        {"dlss_no_wait_27b95", "3.0.27-beta.95", "quality.dlss_wait",
         {"The first map comes without waiting for DLSS",
          "Перша карта з'являється, не чекаючи на DLSS",
          "Первая карта появляется, не дожидаясь DLSS"},
         {"With NVIDIA DLSS on: start the game and enter quickly. The map should come at once, and DLSS a few seconds "
          "later. A problem - when the picture stops for more than about a second then, blinks black or stays blurred.",
          "З увімкненим NVIDIA DLSS: запустіть гру й швидко увійдіть. Карта має з'явитися одразу, а DLSS — за кілька "
          "секунд. Проблема — коли картинка тоді завмирає більш ніж на секунду, блимає чорним або лишається розмитою.",
          "Со включённым NVIDIA DLSS: запустите игру и быстро войдите. Карта должна появиться сразу, а DLSS — через "
          "несколько секунд. Проблема — когда картинка тогда замирает больше чем на секунду, мигает чёрным или "
          "остаётся размытой."}},
        // 3.0.27-beta.95 (F175, the owner 27.12)
        {"super_light_near_27b95", "3.0.27-beta.95", "view3d.near_maps_light",
         {"The 3D view in the super-light mode is smoother",
          "3D-режим у супер-легкому режимі плавніший",
          "3D-режим в супер-лёгком режиме плавнее"},
         {"On a weak computer in the super-light mode: turn the 3D view on and look past the map's edge - no "
          "neighbouring maps there, the frames smoother. A problem - holes or torn pieces of land at the edge.",
          "На слабкому комп'ютері в супер-легкому режимі: увімкніть 3D-режим і гляньте за край карти — сусідніх карт "
          "там немає, кадри плавніші. Проблема — дірки або шматки землі на краю.",
          "На слабом компьютере в супер-лёгком режиме: включите 3D-режим и посмотрите за край карты — соседних карт "
          "там нет, кадры плавнее. Проблема — дыры или куски земли на краю."}},
        // 3.0.27-beta.93 (the owner 27.12): two hundred quests by towns, the search
        {"quests_27b93", "3.0.27-beta.94", "interface.quests",
         {"«Quests»: the not started ones by towns, a search",
          "«Квести»: нерозпочаті за містами, пошук",
          "«Квесты»: неначатые по городам, поиск"},
         {"Press Ctrl+U and open «Not started»: the quests stand by towns, yours first; a click on a town unfolds it. "
          "Type a part of a quest's name, a town or an NPC over the list. A problem - when a quest stands under the "
          "wrong town, or the letters go to the game's chat.",
          "Натисніть Ctrl+U і відкрийте «Не розпочато»: квести стоять за містами, ваше — перше; клацніть місто, щоб "
          "розгорнути. Над списком введіть частину назви квесту, міста або імені NPC. Проблема — коли квест стоїть "
          "не під своїм містом або літери йдуть у чат гри.",
          "Нажмите Ctrl+U и откройте «Не начато»: квесты стоят по городам, ваш — первый; щёлкните город, чтобы "
          "развернуть. Над списком введите часть названия квеста, города или имени NPC. Проблема — когда квест "
          "стоит не под своим городом или буквы уходят в чат игры."}},
        // 3.0.27-beta.92 (the owner 27.12, R-ANHT38): «Квесты»
        {"quests_27b92", "3.0.27-beta.92", "interface.quests",
         {"The «Quests» window",
          "Вікно «Квести»",
          "Окно «Квесты»"},
         {"Press Ctrl+U (or the button on the character block). Signed in to the site, you should see your quests in "
          "three lists and, for the chosen one, what to do now and whom to go to; «On the map» draws the way there. "
          "A problem - when the step is not the one you are at (a new one shows within about five minutes) or the way "
          "leads elsewhere.",
          "Натисніть Ctrl+U (або кнопку на блоці персонажа). Якщо ви ввійшли на сайт, видно ваші квести у трьох "
          "списках, а для обраного — що робити зараз і до кого йти; «На карті» прокладає шлях. Проблема — коли крок "
          "не той, на якому ви зараз (новий з'являється десь за п'ять хвилин), або шлях веде не туди.",
          "Нажмите Ctrl+U (или кнопку на блоке персонажа). Если вы вошли на сайт, видны ваши квесты в трёх списках, "
          "а для выбранного — что делать сейчас и к кому идти; «На карте» прокладывает путь. Проблема — когда шаг не "
          "тот, на котором вы сейчас (новый появляется примерно за пять минут), или путь ведёт не туда."}},
        // 3.0.27-beta.91 (F221): what lies on the ground was placed for the desktop's size, the game being in a window
        {"ground_marks_27b91", "3.0.27-beta.91", "interface.minimap_way",
         {"Footprints of your way are seen on the ground",
          "Сліди вашого шляху видно на землі",
          "Следы вашего пути видны на земле"},
         {"With the game in a window: press Shift and click a place on the minimap - blue footprints should lead to it "
          "over the ground, from under the character. A problem - when only the line on the minimap is there, or the "
          "footprints lie aside.",
          "Коли гра у вікні: натисніть Shift і клацніть місце на мінікарті — до нього по землі, від самого персонажа, "
          "мають вести блакитні сліди. Проблема — коли є тільки лінія на мінікарті або сліди лежать осторонь.",
          "Когда игра в окне: нажмите Shift и щёлкните место на миникарте — к нему по земле, от самого персонажа, "
          "должны вести голубые следы. Проблема — когда есть только линия на миникарте или следы лежат в стороне."}},
        // 3.0.27-beta.89 (F218, the owner 27.12): «Что дальше», the newcomer's card; .90: its way kept over the maps
        {"next_step_27b90", "3.0.27-beta.90", "interface.next_step",
         {"A new character is told what to do next",
          "Новому персонажу підказують, що робити далі",
          "Новому персонажу подсказывают, что делать дальше"},
         {"Enter the game with a new character (a Novice below level 10): the game should ask once whether you have "
          "played before. For a newcomer a card stays under the minimap - one step at a time, up to a first job - and "
          "«Show the way» should draw the way on the minimap and keep it when you pass to another map. A problem - "
          "when a step does not count itself or the way leads elsewhere.",
          "Увійдіть у гру новим персонажем (Novice до 10 рівня): гра має один раз запитати, чи грали ви раніше. "
          "Новачкові під мінікартою лишається картка — по одному кроку аж до першої професії, а «Показати шлях» має "
          "малювати шлях на мінікарті й не губити його після переходу на іншу мапу. Проблема — коли крок не "
          "зараховується сам або шлях веде не туди.",
          "Войдите в игру новым персонажем (Novice до 10 уровня): игра должна один раз спросить, играли ли вы раньше. "
          "Новичку под миникартой остаётся карточка — по одному шагу вплоть до первой профессии, а «Показать путь» "
          "должен рисовать путь на миникарте и не терять его после перехода на другую карту. Проблема — когда шаг не "
          "засчитывается сам или путь ведёт не туда."}},
        // 3.0.27-beta.87 and .88 (F213, F214): the pad's A pressed what lay under the resting mouse, not what its gold
        // ring stands on, and the walk passed «Settings»' switches by for the window's foot
        {"ring_press_27b88", "3.0.27-beta.88", "pad.enabled",
         {"A gamepad presses what the gold frame stands on",
          "Геймпад натискає те, на чому стоїть золота рамка",
          "Геймпад нажимает то, на чём стоит золотая рамка"},
         {"Open «Settings» (Alt+O) with a controller in hand, go down with the D-pad and press A on a switch: it "
          "should turn over, and the frame should visit every row before the buttons at the bottom of the window. The "
          "mouse should press a framed row as well. A problem - when A does nothing or a row is passed by.",
          "Відкрийте «Налаштування» (Alt+O) з геймпадом у руках, спускайтеся хрестовиною і натисніть A на перемикачі: "
          "він має перемкнутися, а рамка — обійти всі рядки, перш ніж дійти до кнопок унизу вікна. Миша теж має "
          "натискати рядок у рамці. Проблема — коли A нічого не робить або рядок пропущено.",
          "Откройте «Настройки» (Alt+O) с геймпадом в руках, спускайтесь крестовиной и нажмите A на переключателе: он "
          "должен переключиться, а рамка — обойти все строки, прежде чем дойти до кнопок внизу окна. Мышь тоже должна "
          "нажимать строку в рамке. Проблема — когда A ничего не делает или строка пропущена."}},
        // 3.0.27-beta.86 (F208): a new level's button beside the block's small views, in place of the game's «UP»
        // windows 0x15 and 0x31
        {"level_marks_27b86", "3.0.27-beta.86", "interface.level_marks",
         {"A new level is marked beside the character block",
          "Новий рівень позначено біля блока персонажа",
          "Новый уровень отмечен у блока персонажа"},
         {"Fold the character block (Alt+V) and gain a level: a small golden button with the free points should come "
          "up beside it, and there should be no blue «UP» picture of the game in the bottom corner. A click on the "
          "button opens «Status» or «Skills», and it goes away; Alt+A and Alt+S take it away as well. A problem - "
          "when the button stays or opens nothing.",
          "Згорніть блок персонажа (Alt+V) і отримайте рівень: поруч має з'явитися невелика золота кнопка з вільними "
          "очками, а синьої картинки гри «UP» у нижньому кутку бути не повинно. Клік по кнопці відкриває "
          "«Характеристики» або «Навички», і вона зникає; Alt+A та Alt+S теж її прибирають. Проблема — коли кнопка "
          "лишається або нічого не відкриває.",
          "Сверните блок персонажа (Alt+V) и получите уровень: рядом должна появиться небольшая золотая кнопка со "
          "свободными очками, а синей картинки игры «UP» в нижнем углу быть не должно. Щелчок по кнопке открывает "
          "«Характеристики» или «Навыки», и она исчезает; Alt+A и Alt+S тоже её убирают. Проблема — когда кнопка "
          "остаётся или ничего не открывает."}},
        // 3.0.27-beta.86 (F211): the panels one arranges took a press from any window over them but six
        {"windows_over_panels_27b86", "3.0.27-beta.86", "",
         {"The window moves, not the panel under it",
          "Рухається вікно, а не панель під ним",
          "Двигается окно, а не панель под ним"},
         {"Put a window over the chat, the minimap or the skill bar and drag it by its title; pull a whisper window "
          "that lies over the chat by its corner. The window should move or change its size, and the panel under it "
          "stay where it is. The panels themselves are still dragged as before. A problem - when a panel goes along "
          "with the window.",
          "Поставте вікно над чатом, мінікартою чи панеллю навичок і перетягніть його за заголовок; вікно шепоту над "
          "чатом потягніть за кут. Має рухатися чи змінювати розмір вікно, а панель під ним — лишатися на місці. Самі "
          "панелі перетягуються, як і раніше. Проблема — коли панель їде разом із вікном.",
          "Поставьте окно над чатом, миникартой или панелью навыков и перетащите его за заголовок; окно шёпота над "
          "чатом потяните за угол. Двигаться или менять размер должно окно, а панель под ним — оставаться на месте. "
          "Сами панели перетаскиваются, как раньше. Проблема — когда панель едет вместе с окном."}},
        // 3.0.27-beta.86 (F209): the walk by one, not by the two columns of an older list; the list and a long page
        // follow it
        {"npc_walk_27b86", "3.0.27-beta.86", "interface.npc_talk",
         {"An NPC's answers one press at a time",
          "Відповіді NPC — по одній за натискання",
          "Ответы NPC — по одному за нажатие"},
         {"Talk to an NPC with a long list of answers - for example, the guide in Prontera (154, 187) - by the arrows "
          "or a controller's D-pad: each press should move by one answer, and the list should scroll after it. PgUp "
          "and PgDn jump by eight, and a page longer than the window is turned by the same keys. A problem - when an "
          "answer is skipped or the chosen one is out of sight.",
          "Поговоріть з NPC, у якого довгий список відповідей, — наприклад, з гідом у Пронтері (154, 187) — стрілками "
          "або хрестовиною геймпада: кожне натискання має зсувати вибір на одну відповідь, а список — прокручуватися "
          "за ним. PgUp і PgDn перестрибують через вісім, і ними ж гортається сторінка, довша за вікно. Проблема — "
          "коли відповідь пропущено або вибраної не видно.",
          "Поговорите с NPC, у которого длинный список ответов, — например, с гидом в Пронтере (154, 187) — стрелками "
          "или крестовиной геймпада: каждое нажатие должно сдвигать выбор на один ответ, а список — прокручиваться за "
          "ним. PgUp и PgDn перепрыгивают через восемь, и ими же листается страница длиннее окна. Проблема — когда "
          "ответ пропущен или выбранного не видно."}},
        // 3.0.27-beta.86 (F209, F212): the windows' walk - the rows out of sight, the ring kept by the thing itself,
        // the shops' rows framed again
        {"windows_walk_27b86", "3.0.27-beta.86", "pad.enabled",
         {"The windows by a gamepad or the arrows",
          "Вікна геймпадом або стрілками",
          "Окна геймпадом или стрелками"},
         {"Go through a window by the arrows or a controller's D-pad: a merchant's shop, the friends, «Settings» "
          "(Alt+O). The chosen row should have a gold frame, and the list should scroll after it; in «Settings» the "
          "frame stays in its place after a switch is pressed. A problem - when the frame is lost or stands outside "
          "the list.",
          "Пройдіться вікном стрілками або хрестовиною геймпада: лавка торговця, друзі, «Налаштування» (Alt+O). "
          "Вибраний рядок має бути в золотій рамці, а список — прокручуватися за ним; у «Налаштуваннях» рамка "
          "лишається на місці після натискання перемикача. Проблема — коли рамка зникає або стоїть поза списком.",
          "Пройдитесь по окну стрелками или крестовиной геймпада: лавка торговца, друзья, «Настройки» (Alt+O). "
          "Выбранная строка должна быть в золотой рамке, а список — прокручиваться за ней; в «Настройках» рамка "
          "остаётся на месте после нажатия переключателя. Проблема — когда рамка исчезает или стоит вне списка."}},
        // 3.0.27-beta.85 (F204, F205): the whole talk of a whisper's window, read back by the wheel, in colours made
        // for our ground - before, its last eight rows in those of the game's white window
        {"whisper_talk_27b85", "3.0.27-beta.85", "interface.whispers",
         {"A whisper window keeps the whole talk",
          "Вікно шепоту зберігає всю розмову",
          "Окно шёпота хранит весь разговор"},
         {"Open a whisper window (a right click on a player, «Open 1:1 Chat») and write more than eight lines to each "
          "other: the mouse wheel or the bar on the right should read the talk back. New lines do not move what you "
          "read; a mark in the corner counts them, and a click on it leads to the end. The other's words should be "
          "light, your own green. A problem - when a line is missing or hard to read.",
          "Відкрийте вікно шепоту (права кнопка на гравці, «Open 1:1 Chat») і напишіть одне одному понад вісім "
          "рядків: коліщатко миші або смужка праворуч мають гортати розмову назад. Нові рядки не зсувають те, що ви "
          "читаєте; позначка в кутку їх рахує, а клік по ній веде до кінця. Слова співрозмовника мають бути світлими, "
          "ваші — зеленими. Проблема — коли рядка бракує або його важко прочитати.",
          "Откройте окно шёпота (правая кнопка на игроке, «Open 1:1 Chat») и напишите друг другу больше восьми строк: "
          "колесо мыши или полоска справа должны листать разговор назад. Новые строки не сдвигают то, что вы читаете; "
          "метка в углу их считает, а щелчок по ней ведёт в конец. Слова собеседника должны быть светлыми, ваши — "
          "зелёными. Проблема — когда строки не хватает или её трудно прочитать."}},
        // 3.0.27-beta.85 (F204, F205): a chat room's talk the same way - before, its last fourteen rows
        {"room_talk_27b85", "3.0.27-beta.85", "interface.chat_rooms",
         {"A chat room keeps the whole talk too",
          "Чат-кімната теж зберігає всю розмову",
          "Чат-комната тоже хранит весь разговор"},
         {"Enter a chat room (Alt+C makes your own) and talk: the mouse wheel over the lines should read them back, "
          "further than the last fourteen. Who came and who left stands in its own colour, and every word can be read "
          "on the dark window. A problem - when you see only the last lines or a line is too dark.",
          "Зайдіть у чат-кімнату (свою відкриває Alt+C) і поговоріть: коліщатко миші над рядками має гортати їх "
          "назад, далі, ніж останні чотирнадцять. Хто прийшов і хто вийшов — окремим кольором, і кожне слово "
          "читається на темному вікні. Проблема — коли видно лише останні рядки або рядок надто темний.",
          "Зайдите в чат-комнату (свою открывает Alt+C) и поговорите: колесо мыши над строками должно листать их "
          "назад, дальше, чем последние четырнадцать. Кто пришёл и кто вышел — отдельным цветом, и каждое слово "
          "читается на тёмном окне. Проблема — когда видны только последние строки или строка слишком тёмная."}},
        // 3.0.27-beta.85 (F205): the scripts' blue words (^3355FF alone 5721 times in 94 files) lit till they are
        // read, their hue kept
        {"npc_blue_27b85", "3.0.27-beta.85", "interface.npc_talk",
         {"Blue words of NPCs can be read",
          "Сині слова NPC легко прочитати",
          "Синие слова NPC легко прочитать"},
         {"In Prontera talk to the card exchanger (136, 178): the words «Old Card Album» should be blue and easy to "
          "read on the dark window, and the number before them red. The coloured words of item descriptions follow "
          "the same rule. A problem - when a coloured word is darker than the rest or has lost its colour.",
          "У Пронтері поговоріть з обмінником карт (136, 178): слова «Old Card Album» мають бути синіми й легко "
          "читатися на темному вікні, а число перед ними — червоним. За тим самим правилом показано кольорові слова в "
          "описах предметів. Проблема — коли кольорове слово темніше за решту або втратило свій колір.",
          "В Пронтере поговорите с обменщиком карт (136, 178): слова «Old Card Album» должны быть синими и легко "
          "читаться на тёмном окне, а число перед ними — красным. По тому же правилу показаны цветные слова в "
          "описаниях предметов. Проблема — когда цветное слово темнее остальных или потеряло свой цвет."}},
        // 3.0.27-beta.85 (F206): the friends' tab had lost its «Setup» in 3.0.18-beta.141
        {"whisper_setup_27b85", "3.0.27-beta.85", "interface.whisper_setup",
         {"Whose whispers open a window",
          "Чий шепіт відкриває вікно",
          "Чей шёпот открывает окно"},
         {"Open the friends' window (Alt+H), the tab «Friends»: «Settings» stands on the right over the list. It "
          "opens three switches of the game itself: a window for strangers' whispers, a window for friends' whispers "
          "and their sound. A problem - when «Settings» is missing or a switch does nothing.",
          "Відкрийте вікно друзів (Alt+H), вкладку «Друзі»: праворуч над списком є «Налаштування». Там три перемикачі "
          "самої гри: окреме вікно для шепоту незнайомих, окреме вікно для шепоту друзів і звук. Проблема — коли "
          "«Налаштування» немає або перемикач не діє.",
          "Откройте окно друзей (Alt+H), вкладку «Друзья»: справа над списком есть «Настройки». Там три переключателя "
          "самой игры: отдельное окно для шёпота незнакомых, отдельное окно для шёпота друзей и звук. Проблема — "
          "когда «Настройки» нет или переключатель не действует."}},
        // 3.0.27-beta.84 (F202): <ua-field> - the end of what is typed in sight, the caret and the choice the game's
        {"typed_27b84", "3.0.27-beta.84", "interface.whispers",
         {"What you type stays in sight",
          "Набраний текст видно до кінця",
          "Набранный текст виден до конца"},
         {"In a whisper window or in a chat room type a line longer than its field: the end of it and the cursor "
          "should stay in sight, and the letters keep their size. Now click a field that has words in it, such as a "
          "chat macro (Alt+M): its whole text should be marked, for the first letter you type replaces it. A problem "
          "- when you do not see what you type.",
          "У вікні шепоту або в чат-кімнаті наберіть рядок, довший за поле: його кінець і курсор мають лишатися на "
          "видноті, а літери — свого розміру. Тепер клацніть поле, де вже є слова, наприклад макрос чату (Alt+M): "
          "весь його текст має бути позначений, бо перша ж набрана літера його замінить. Проблема — коли ви не "
          "бачите, що набираєте.",
          "В окне шёпота или в чат-комнате наберите строку длиннее поля: её конец и курсор должны оставаться на виду, "
          "а буквы — своего размера. Теперь щёлкните поле, где уже есть слова, например макрос чата (Alt+M): весь его "
          "текст должен быть отмечен, потому что первая же набранная буква его заменит. Проблема — когда вы не "
          "видите, что набираете."}},
        // 3.0.27-beta.84 (F203): the weapon from the hands, not guessed by the ASPD
        {"status_weapon_27b84", "3.0.27-beta.84", "",
         {"«Status» knows the weapon in your hands",
          "«Характеристики» знають зброю у ваших руках",
          "«Характеристики» знают оружие в ваших руках"},
         {"Open «Status» (Alt+A), the tab «Reference»: in the table «ASPD by weapon» the weapon you wear should be "
          "marked. The window used to guess it by the attack speed and took, for one, a two-handed axe for a "
          "one-handed sword. The plan now counts the speed your things and skills give, too. A problem - when another "
          "weapon is marked.",
          "Відкрийте характеристики (Alt+A), вкладку «Довідка»: у таблиці «ASPD за зброєю» має бути позначена зброя, "
          "яку ви носите. Раніше вікно вгадувало її за швидкістю атаки і приймало, наприклад, дворучну сокиру за "
          "одноручний меч. План тепер теж враховує швидкість від ваших речей і вмінь. Проблема — коли позначено іншу "
          "зброю.",
          "Откройте характеристики (Alt+A), вкладку «Справка»: в таблице «ASPD по оружию» должно быть отмечено "
          "оружие, которое вы носите. Раньше окно угадывало его по скорости атаки и принимало, например, двуручный "
          "топор за одноручный меч. План теперь тоже учитывает скорость от ваших вещей и умений. Проблема — когда "
          "отмечено другое оружие."}},
        // 3.0.27-beta.84 (F201): the item windows' cross took every window's `right: 10dp; top: 10dp` inside their head
        {"bag_cross_27b84", "3.0.27-beta.84", "interface.item_windows",
         {"The bag's cross stands level with its title",
          "Хрестик сумки стоїть на рівні її заголовка",
          "Крестик сумки стоит на уровне её заголовка"},
         {"Open the bag (Alt+E), the cart (Alt+W) or the storage: the cross should stand in the corner, level with "
          "the title. It used to stand lower and further from the edge. A problem - when it still stands lower than "
          "the title or does not close the window.",
          "Відкрийте сумку (Alt+E), візок (Alt+W) або склад: хрестик має стояти в кутку, на рівні заголовка. Раніше "
          "він стояв нижче і далі від краю. Проблема — коли він і далі нижчий за заголовок або не закриває вікно.",
          "Откройте сумку (Alt+E), тележку (Alt+W) или склад: крестик должен стоять в углу, на уровне заголовка. "
          "Раньше он стоял ниже и дальше от края. Проблема — когда он всё ещё ниже заголовка или не закрывает окно."}},
        // 3.0.27-beta.83 (F199): a label over a field gave its room to the labels beside a number
        {"rows_level_27b83", "3.0.27-beta.83", "",
         {"Words stand level with their numbers",
          "Слова стоять на одному рядку зі своїми числами",
          "Слова стоят на одной строке со своими числами"},
         {"Open another player's shop: «Total», «Your zeny» and «Weight after buying» should stand level with their "
          "numbers, they used to stand lower. The same goes for the pet's card (Alt+J) and the top of the party's "
          "window (Alt+Z). A problem - when a word still stands above or below its number.",
          "Відкрийте чужу лавку: «Разом», «Ваші зені» і «Вага після покупки» мають стояти на одному рядку зі своїми "
          "числами, раніше вони стояли нижче. Те саме стосується картки улюбленця (Alt+J) і верху вікна групи "
          "(Alt+Z). Проблема — коли слово й далі стоїть вище або нижче свого числа.",
          "Откройте чужую лавку: «Итого», «Ваши зени» и «Вес после покупки» должны стоять на одной строке со своими "
          "числами, раньше они стояли ниже. То же касается карточки питомца (Alt+J) и верха окна группы (Alt+Z). "
          "Проблема — когда слово всё ещё стоит выше или ниже своего числа."}},
        // 3.0.27-beta.83 (F199): a field's height written with its padding, laid out without it
        {"fields_27b83", "3.0.27-beta.83", "interface.macros",
         {"Words stand in the middle of a field",
          "Слова стоять посередині поля",
          "Слова стоят посередине поля"},
         {"Open the chat macros (Alt+M) or a new chat room (Alt+C) and type something: the words should stand in the "
          "middle of the field, they used to be pressed to its top. The fields are lower now, and so are the windows. "
          "A problem - when the words are cut or stand to one side.",
          "Відкрийте макроси чату (Alt+M) або нову чат-кімнату (Alt+C) і наберіть щось: слова мають стояти посередині "
          "поля, раніше вони були притиснуті до його верху. Поля тепер нижчі, а з ними й вікна. Проблема — коли слова "
          "обрізані або стоять не посередині.",
          "Откройте макросы чата (Alt+M) или новую чат-комнату (Alt+C) и наберите что-нибудь: слова должны стоять "
          "посередине поля, раньше они были прижаты к его верху. Поля теперь ниже, а с ними и окна. Проблема — когда "
          "слова обрезаны или стоят не посередине."}},
        // 3.0.27-beta.83 (F200): the forms of a counted word, {N|one|few|many}
        {"counted_27b83", "3.0.27-beta.83", "",
         {"A number and its word agree",
          "Число і слово при ньому узгоджені",
          "Число и слово при нём согласованы"},
         {"Point at a thing in your bag (Alt+E) that is sold in the shops: the line «Market» should read «1 lot» or "
          "«3 lots», it used to read «1 lots». The same goes for the cards of monsters and the plan in «Status» "
          "(Alt+A). A problem - when a word does not go with its number.",
          "Наведіть курсор на річ у сумці (Alt+E), яку продають у лавках: рядок «Ринок» має казати «1 лот», «3 лоти» "
          "або «5 лотів». Те саме стосується карток монстрів і плану в характеристиках (Alt+A). Проблема — коли слово "
          "не пасує до свого числа.",
          "Наведите курсор на вещь в сумке (Alt+E), которую продают в лавках: строка «Рынок» должна говорить «1 лот», "
          "«3 лота» или «5 лотов». То же касается карточек монстров и плана в характеристиках (Alt+A). Проблема — "
          "когда слово не подходит к своему числу."}},
        // 3.0.27-beta.82 (F197): the windows placed by their own size, not by the old edition's worked-out one
        {"windows_middle_27b82", "3.0.27-beta.82", "",
         {"Windows stand in the middle",
          "Вікна стоять посередині",
          "Окна стоят посередине"},
         {"Open the command list (Alt+Y), the chat macros (Alt+M), a new chat room (Alt+C) and this window (Alt+O): "
          "each should stand in the middle of the screen, they used to stand to the right of it. In the command list "
          "go through the tabs: its top stays where it is. A problem - when a window still stands aside or steps up "
          "and down.",
          "Відкрийте список команд (Alt+Y), макроси чату (Alt+M), нову чат-кімнату (Alt+C) і це вікно (Alt+O): кожне "
          "має стояти посередині екрана, раніше вони стояли правіше. У списку команд перейдіть по вкладках: верх "
          "вікна лишається на місці. Проблема — коли вікно й далі стоїть збоку або підстрибує.",
          "Откройте список команд (Alt+Y), макросы чата (Alt+M), новую чат-комнату (Alt+C) и это окно (Alt+O): каждое "
          "должно стоять посередине экрана, раньше они стояли правее. В списке команд пройдите по вкладкам: верх окна "
          "остаётся на месте. Проблема — когда окно всё ещё стоит сбоку или подпрыгивает."}},
        // 3.0.27-beta.82 (F197): 514 wide where 420 was thought - its right side past the screen's edge
        {"own_shop_27b82", "3.0.27-beta.82", "interface.my_shop",
         {"The card of your own shop is on the screen whole",
          "Картка своєї лавки вся на екрані",
          "Карточка своей лавки вся на экране"},
         {"If you sell from a shop of your own: the card with your goods could go past the right edge of the screen, "
          "and the cross in its corner with it. Open a shop: the whole card should be on the screen, with the prices "
          "and the cross. A problem - when a part of it is still past the edge.",
          "Якщо ви продаєте зі своєї лавки: картка з вашими товарами могла виходити за правий край екрана, а з нею й "
          "хрестик у її кутку. Відкрийте лавку: на екрані має бути вся картка, з цінами й хрестиком. Проблема — коли "
          "її частина й далі за краєм.",
          "Если вы продаёте из своей лавки: карточка с вашими товарами могла выходить за правый край экрана, а с ней "
          "и крестик в её углу. Откройте лавку: на экране должна быть вся карточка, с ценами и крестиком. Проблема — "
          "когда её часть всё ещё за краем."}},
        // 3.0.27-beta.82 (F198): a window in the middle by its own size, sized by its corner
        {"window_corner_27b82", "3.0.27-beta.82", "",
         {"A window pulled by its corner grows after the pointer",
          "Вікно, яке тягнуть за кут, росте за курсором",
          "Окно, которое тянут за угол, растёт за курсором"},
         {"Pull this window by its bottom right corner: the corner should follow the pointer and the left top corner "
          "should stay where it is, the window used to grow both ways. The same goes for the talk with an NPC, the "
          "command list and the chat macros. A problem - when the corner lags behind the pointer or the window jumps "
          "as you let it go.",
          "Потягніть це вікно за нижній правий кут: кут має йти за курсором, а лівий верхній — лишатися на місці, "
          "раніше вікно росло в обидва боки. Те саме стосується розмови з NPC, списку команд і макросів чату. "
          "Проблема — коли кут відстає від курсора або вікно перестрибує, коли ви його відпускаєте.",
          "Потяните это окно за нижний правый угол: угол должен идти за курсором, а левый верхний — оставаться на "
          "месте, раньше окно росло в обе стороны. То же касается разговора с NPC, списка команд и макросов чата. "
          "Проблема — когда угол отстаёт от курсора или окно перескакивает, когда вы его отпускаете."}},
        // 3.0.27-beta.81 (F195): the talk by its own width - it stood by the longest line's
        {"npc_middle_27b81", "3.0.27-beta.81", "interface.npc_talk",
         {"The NPC's window stays in the middle",
          "Вікно розмови з NPC стоїть посередині",
          "Окно разговора с NPC стоит посередине"},
         {"Talk to a Kafra: choose something in her menu and go through the answers. The window with her words should "
          "stay in the middle of the screen and not step sideways from one answer to the next, and the list of "
          "choices should open beside it, at its place at once. A problem - when the window still moves sideways or "
          "the list jumps.",
          "Поговоріть із Кафрою: виберіть щось у її меню й пройдіть відповіді. Вікно з її словами має стояти "
          "посередині екрана й не зсуватися вбік від відповіді до відповіді, а список вибору — відкриватися поруч, "
          "одразу на своєму місці. Проблема — коли вікно й далі зсувається вбік або список перестрибує.",
          "Поговорите с Кафрой: выберите что-нибудь в её меню и пройдите ответы. Окно с её словами должно стоять "
          "посередине экрана и не сдвигаться вбок от ответа к ответу, а список выбора — открываться рядом, сразу на "
          "своём месте. Проблема — когда окно всё ещё сдвигается вбок или список перескакивает."}},
        // 3.0.27-beta.81 (F195): a window placed by its own size - laid out before its place is worked out
        {"place_at_once_27b81", "3.0.27-beta.81", "interface.messages",
         {"Windows open at their place at once",
          "Вікна відкриваються одразу на своєму місці",
          "Окна открываются сразу на своём месте"},
         {"Go through a portal: the «Please wait» card should stand at its place from the first moment, without a "
          "jump. The same goes for the requests for a number or a text, the choice of a thing, the tip of the day and "
          "this window. Then drag this window to the left edge of the screen, close it and open it again with Alt+O: "
          "it should be where you left it. A problem - when a window jumps as it opens or comes back at another "
          "place.",
          "Пройдіть крізь портал: картка «Please wait» має одразу стояти на своєму місці й не перестрибувати. Те саме "
          "стосується запитів числа чи тексту, вибору речі, поради дня й цього вікна. Потім перетягніть це вікно до "
          "лівого краю екрана, закрийте його й знову відкрийте через Alt+O: воно має бути там, де ви його лишили. "
          "Проблема — коли вікно під час відкриття перестрибує або з'являється в іншому місці.",
          "Пройдите через портал: карточка «Please wait» должна сразу стоять на своём месте и не перескакивать. То же "
          "касается запросов числа или текста, выбора вещи, совета дня и этого окна. Затем перетащите это окно к "
          "левому краю экрана, закройте его и снова откройте по Alt+O: оно должно быть там, где вы его оставили. "
          "Проблема — когда окно при открытии перескакивает или появляется в другом месте."}},
        // 3.0.27-beta.80 (F194): a flower's head of its own size, a layer over the cards' blades
        {"flowers_27b80", "3.0.27-beta.80", "effects.flowers",
         {"Flowers can be seen in the 3D view's grass again",
          "У 3D-режимі в траві знову видно квіти",
          "В 3D-режиме в траве снова видны цветы"},
         {"In the 3D view look round a meadow, for example by Prontera or Payon. Small flowers should stand in the "
          "grass in patches, seen from the usual camera too: yellow, white and violet by Prontera, red and orange by "
          "Payon, pink in Amatsu; none in winter. Since the end of November they were too small to be seen. A problem "
          "- when they are too big, too many or blink as you walk.",
          "У 3D-режимі огляньте луку, наприклад біля Пронтери чи Пайона. У траві острівцями мають стояти невеликі "
          "квіти, помітні й зі звичайної камери: біля Пронтери жовті, білі й фіолетові, біля Пайона червоні й "
          "помаранчеві, в Амацу рожеві; взимку їх немає. З кінця листопада вони були такі дрібні, що їх не було "
          "видно. Проблема — коли квіти завеликі, їх забагато або вони блимають під час ходи.",
          "В 3D-режиме осмотрите луг, например у Пронтеры или Пайона. В траве островками должны стоять небольшие "
          "цветы, заметные и с обычной камеры: у Пронтеры жёлтые, белые и фиолетовые, у Пайона красные и оранжевые, в "
          "Аматсу розовые; зимой их нет. С конца ноября они были так мелки, что их не было видно. Проблема — когда "
          "цветы слишком крупные, их слишком много или они мигают при ходьбе."}},
        // 3.0.27-beta.80 (F191, F192): the game's second «Please wait» and the size corner over the loading picture
        {"way_in_27b80", "3.0.27-beta.80", "interface.messages",
         {"Nothing extra on the way into the game and on the loading picture",
          "Нічого зайвого під час входу в гру та на екрані завантаження",
          "Ничего лишнего при входе в игру и на экране загрузки"},
         {"Choose a character and enter: the screen should darken with one «Please wait» in the new look, without the "
          "game's old white window beside it. Then click a portal and, while the character walks there, rest the "
          "pointer on a panel, for example the character's: the loading picture should come without the little corner "
          "one sizes the panel by. A problem - when either is seen.",
          "Виберіть персонажа й увійдіть: екран має темніти з одним «Please wait» у новому вигляді, без старого "
          "білого вікна гри поруч. Потім клацніть портал і, поки персонаж іде, наведіть вказівник на якусь панель, "
          "наприклад персонажа: на екрані завантаження не має лишатися кутик, за який змінюють розмір панелі. "
          "Проблема — коли видно одне чи друге.",
          "Выберите персонажа и войдите: экран должен темнеть с одним «Please wait» в новом виде, без старого белого "
          "окна игры рядом. Затем щёлкните по порталу и, пока персонаж идёт, наведите указатель на какую-нибудь "
          "панель, например персонажа: на экране загрузки не должен оставаться уголок, за который меняют размер "
          "панели. Проблема — когда видно одно или другое."}},
        // 3.0.27-beta.79 (F189): the loading picture under the last map's interface
        {"loading_alone_27b79", "3.0.27-beta.79", "interface.loading_bar",
         {"The loading picture comes without the last map's windows",
          "Екран завантаження без вікон попередньої карти",
          "Экран загрузки без окон прошлой карты"},
         {"Walk through a portal or two, or let a Kafra carry you. The loading picture should come alone, with its "
          "bar at the bottom: no minimap, chat or «Please wait» of the last map over it, and no black flash with «0%» "
          "or a hint after it. A problem - when anything of the interface but the bar is seen on the loading picture.",
          "Пройдіть крізь портал-другий або перенесіться за допомогою Кафри. Екран завантаження має з'являтися сам, "
          "лише зі своєю смужкою внизу: без мінікарти, чату й «Please wait» попередньої карти, а після нього не має "
          "блимати чорний кадр із «0%» чи підказкою. Проблема — коли на екрані завантаження видно щось з інтерфейсу, "
          "крім смужки.",
          "Пройдите через портал-другой или перенеситесь с помощью Кафры. Экран загрузки должен появляться один, "
          "только со своей полоской внизу: без миникарты, чата и «Please wait» прошлой карты, а после него не должен "
          "мелькать чёрный кадр с «0%» или подсказкой. Проблема — когда на экране загрузки видно что-то из "
          "интерфейса, кроме полоски."}},
        // 3.0.27-beta.79 (F188): the last map's heights under the new map's grass
        {"grass_new_map_27b79", "3.0.27-beta.79", "view3d.grass",
         {"In the 3D view no grass hangs in the air after a change of map",
          "У 3D-режимі трава не висить у повітрі після зміни карти",
          "В 3D-режиме трава не висит в воздухе после смены карты"},
         {"In the 3D view go from one town to another, for example from Alberta to Aldebaran, and look round. Grass "
          "should stand only on its own ground. Until now a part of it kept the last map's heights: tufts hung in the "
          "air, strips lay over the paving and stayed there. A problem - when you see such grass.",
          "У 3D-режимі перейдіть з одного міста в інше, наприклад з Альберти до Альдебарана, й роззирніться. Трава "
          "має стояти лише на своїй землі. Досі частина її лишалася на висотах попередньої карти: кущики висіли в "
          "повітрі, смуги лежали поверх бруківки й не зникали. Проблема — коли бачите таку траву.",
          "В 3D-режиме перейдите из одного города в другой, например из Альберты в Альдебаран, и осмотритесь. Трава "
          "должна стоять только на своей земле. До сих пор часть её оставалась на высотах прошлой карты: кустики "
          "висели в воздухе, полосы лежали поверх мостовой и не исчезали. Проблема — когда видите такую траву."}},
        // 3.0.27-beta.78 (F183, F184): the shadows' parts and the loading picture made ready ahead
        {"map_change_27b78", "3.0.27-beta.78", "view3d.shadows",
         {"A new map comes without a jerk, its shadows at once",
          "Нова карта з'являється без ривка, тіні одразу",
          "Новая карта появляется без рывка, тени сразу"},
         {"By day, in the 3D view, walk through a town's gate and back a few times. The loading picture should come "
          "right after the step into the portal, the map after it without a jerk, with the shadows of houses and "
          "trees from the first moments: they and the next loading picture are made ready ahead now. A problem - when "
          "a new map has no shadows or they come clearly later than the map.",
          "Удень, у 3D-режимі, пройдіть крізь міську браму туди й назад кілька разів. Екран завантаження має "
          "з'являтися одразу після кроку в портал, карта за ним — без ривка, з тінями від будинків і дерев із перших "
          "митей: тепер і вони, і наступна картинка екрана завантаження готуються заздалегідь. Проблема — коли на "
          "новій карті тіней немає або вони з'являються помітно пізніше за саму карту.",
          "Днём, в 3D-режиме, пройдите через городские ворота туда и обратно несколько раз. Экран загрузки должен "
          "появляться сразу после шага в портал, карта за ним — без рывка, с тенями от домов и деревьев с первых "
          "мгновений: теперь и они, и следующая картинка экрана загрузки готовятся заранее. Проблема — когда на новой "
          "карте теней нет или они появляются заметно позже самой карты."}},
        // 3.0.27-beta.78: the settings of the game's next start that only the simple page had
        {"pad_in_search_27b78", "3.0.27-beta.78", "",
         {"The settings' search finds the gamepad's switch",
          "Пошук у налаштуваннях знаходить перемикач геймпада",
          "Поиск по настройкам находит переключатель геймпада"},
         {"Alt+O → «Full», type «uaRO Pad» in the search: the row «Gamepad (uaRO Pad)» is there. It used to be only a "
          "card at the end of the «Simple» mode. It stands under «Controls» → «Controller» now, «Surround sound» "
          "under «Sound and notifications». Both act from the game's next start: a row that was switched says so.",
          "Alt+O → «Повністю», наберіть у пошуку «uaRO Pad»: рядок «Геймпад (uaRO Pad)» на місці. Раніше він був лише "
          "карткою наприкінці режиму «Просто». Тепер він стоїть і в «Керування» → «Контролер», а «Об'ємний звук» — у "
          "«Звук і сповіщення». Обидва діють із наступного запуску гри: перемкнутий рядок так і скаже.",
          "Alt+O → «Полностью», наберите в поиске «uaRO Pad»: строка «Геймпад (uaRO Pad)» на месте. Раньше она была "
          "только карточкой в конце режима «Просто». Теперь она стоит и в «Управление» → «Контроллер», а «Объёмный "
          "звук» — в «Звук и уведомления». Оба действуют со следующего запуска игры: переключённая строка так и "
          "скажет."}},
        // 3.0.27-beta.77 (F186): the figure of the game's sprites in place of a part of a screenshot
        {"char_figures_27b77", "3.0.27-beta.77", "interface.portraits",
         {"The characters' window shows each character whole",
          "У виборі персонажа кожного видно повністю",
          "В выборе персонажа каждый виден целиком"},
         {"Esc, «Character select». Each card has its character standing whole, as it is now: its class, hair, "
          "headgear, the colour of its clothes, its Peco, falcon or cart - also one never played on this computer. "
          "Until now there was a piece of a screenshot taken while you played, and in the 3D view it could show an "
          "empty place. Turn the cards with the wheel. Compare with Alt+Q, «Equipment»: the same figure. Off - the "
          "head alone.",
          "Esc, «Вибір персонажа». На кожній картці персонаж стоїть повністю, яким він є зараз: клас, зачіска, шапки, "
          "колір одягу, Пеко, сокіл чи візок — і той, за якого на цьому комп'ютері ще не грали. Досі там був шматок "
          "знімка екрана, зробленого під час гри, і в 3D-режимі на ньому могло бути порожнє місце. Погортайте картки "
          "коліщатком. Порівняйте з Alt+Q, «Спорядження»: фігура та сама. Вимкнено — лише голова.",
          "Esc, «Выбор персонажа». На каждой карточке персонаж стоит целиком, каким он есть сейчас: класс, причёска, "
          "шапки, цвет одежды, Пеко, сокол или тележка — и тот, за кого на этом компьютере ещё не играли. До сих пор "
          "там был кусок снимка экрана, сделанного во время игры, и в 3D-режиме на нём могло быть пустое место. "
          "Полистайте карточки колесом. Сравните с Alt+Q, «Снаряжение»: фигура та же. Выключено — только голова."}},
        // 3.0.27-beta.77 (F185): one rule of what the ground needs read again (core/map_wishes)
        {"switches_now_27b77", "3.0.27-beta.77", "view3d.near_maps",
         {"The neighbouring maps go and come at once with their switch",
          "Сусідні карти зникають і з'являються одразу за перемикачем",
          "Соседние карты исчезают и появляются сразу за переключателем"},
         {"The 3D view by the edge of a field, looking over it. Alt+O → «3D view» → «Sky and horizon»: switch "
          "«Neighbouring maps up close» off, and in a second or two the next map goes away; on, and it is there "
          "again. The other switches of the ground, the walls and the far lands («In detail») work at once now too; "
          "they used to wait for the next map.",
          "3D-режим на краю поля, погляд за його межу. Alt+O → «3D-режим» → «Небо й обрій»: вимкніть «Сусідні карти "
          "поруч», і за секунду-дві сусідня карта зникне; увімкніть — вона знову на місці. Решта перемикачів землі, "
          "стін і далеких країв («Детально») тепер теж діє одразу, а раніше чекала на наступну карту.",
          "3D-режим на краю поля, взгляд за его границу. Alt+O → «3D-режим» → «Небо и горизонт»: выключите «Соседние "
          "карты рядом», и через секунду-две соседняя карта исчезнет; включите — она снова на месте. Остальные "
          "переключатели земли, стен и далёких земель («Подробно») теперь тоже действуют сразу, а раньше ждали "
          "следующей карты."}},
        // 3.0.27-beta.77 (F182): the shaders come ready with the update (core/shader_cache)
        {"ready_shaders_27b77", "3.0.27-beta.77", "",
         {"The first start after an update without «Compiling shaders»",
          "Перший запуск після оновлення без «Збираємо шейдери»",
          "Первый запуск после обновления без «Собираем шейдеры»"},
         {"After an update the first start used to stand at «Compiling shaders: 1 of 89» - for half of the players "
          "about a minute or more. Now the shaders come ready with the update. Look at the next update: its first "
          "start should be as quick as any other.",
          "Після оновлення перший запуск стояв на «Збираємо шейдери: 1 з 89» — у половини гравців близько хвилини й "
          "довше. Тепер шейдери приходять готовими разом з оновленням. Погляньте під час наступного оновлення: його "
          "перший запуск має бути таким самим швидким, як звичайний.",
          "После обновления первый запуск стоял на «Собираем шейдеры: 1 из 89» — у половины игроков около минуты и "
          "дольше. Теперь шейдеры приходят готовыми вместе с обновлением. Посмотрите при следующем обновлении: его "
          "первый запуск должен быть таким же быстрым, как обычный."}},
        // 3.0.27-beta.76 (F181): from map to map only the changed skill levels go into the registry
        {"skill_levels_27b76", "3.0.27-beta.76", "",
         {"The level chosen for a skill stays: another map, another login",
          "Вибраний рівень уміння лишається: інша карта, новий вхід",
          "Выбранный уровень умения остаётся: другая карта, новый вход"},
         {"Alt+S, the look «List»: with the arrows of a skill choose a lower level for it and go to another map. Then "
          "leave to the characters' window and enter again: the skill is still at that level. The game wrote the "
          "levels of all the skills, over a thousand, anew at every change of the map; now only the changed ones, and "
          "the loading picture comes sooner.",
          "Alt+S, вигляд «Список»: стрілками біля вміння виберіть йому нижчий рівень і перейдіть на іншу карту. "
          "Потім вийдіть до вікна персонажів і зайдіть знову: уміння й далі на цьому рівні. Гра на кожній зміні "
          "карти заново записувала рівні всіх умінь, понад тисячу; тепер лише змінені, і екран завантаження "
          "з'являється раніше.",
          "Alt+S, вид «Список»: стрелками у умения выберите ему уровень ниже и перейдите на другую карту. Потом "
          "выйдите к окну персонажей и войдите снова: умение по-прежнему на этом уровне. Игра при каждой смене карты "
          "заново записывала уровни всех умений, больше тысячи; теперь только изменённые, и экран загрузки "
          "появляется раньше."}},
        // 3.0.27-beta.75 (F180): the game draws its loading picture ten times a second, not for each per cent
        {"loading_bar_27b75", "3.0.27-beta.75", "",
         {"A map loads: its bar goes on in short steps",
          "Завантаження карти: смужка йде короткими кроками",
          "Загрузка карты: полоска идёт короткими ступеньками"},
         {"Go through a portal, then teleport to another town. The loading picture comes at once, its bar goes on in "
          "short steps (ten a second; the game drew it anew for each per cent before, and most of those pictures no "
          "one saw), then the map is there. Look whether the bar ever stands still for long, or the loading picture "
          "stays or blinks when the map is ready.",
          "Пройдіть крізь портал, потім телепортуйтеся до іншого міста. Екран завантаження з'являється одразу, смужка "
          "йде короткими кроками (десять на секунду; раніше гра малювала його заново на кожен відсоток, і більшості "
          "тих кадрів ніхто не бачив), а тоді з'являється карта. Подивіться, чи не стоїть смужка надовго на місці й чи "
          "не лишається або не блимає екран завантаження, коли карта вже готова.",
          "Пройдите через портал, потом телепортируйтесь в другой город. Экран загрузки появляется сразу, полоска "
          "идёт короткими ступеньками (десять в секунду; раньше игра рисовала его заново на каждый процент, и "
          "большинства этих кадров никто не видел), потом появляется карта. Посмотрите, не стоит ли полоска подолгу "
          "на месте и не остаётся ли и не мигает ли экран загрузки, когда карта уже готова."}},
        // 3.0.27-beta.74 (F179): the sun shadows' map, the own water, the ground's colours: not made anew each picture
        {"town_3d_27b74", "3.0.27-beta.74", "view3d.shadows",
         {"A town in the 3D view: the houses' shadows lie still, the water moves",
          "Місто в 3D-режимі: тіні будинків лежать нерухомо, вода рухається",
          "Город в 3D-режиме: тени домов лежат неподвижно, вода движется"},
         {"The 3D view, a town by day, «Shadows of houses and trees» on. Walk down a street and turn the camera round: "
          "the shadows lie still on the ground, nothing jumps or blinks at their far end. Then stand still by the sea "
          "in Alberta: the waves go on, and when the weather or the hour changes, the water and the ground change with "
          "them (while nothing moves they are not worked out anew for every picture now, so the processor has less to "
          "do).",
          "3D-режим, місто вдень, «Тіні від будинків і дерев» увімкнено. Пройдіться вулицею й поверніть камеру: тіні "
          "лежать на землі нерухомо, ніщо не стрибає й не блимає на їхньому дальньому краю. Потім постійте біля моря "
          "в Альберті: хвилі йдуть, а коли змінюється погода чи година, вода й земля змінюються разом із ними (поки "
          "ніщо не рухається, їх тепер не рахують заново для кожного кадру, тож процесору менше роботи).",
          "3D-режим, город днём, «Тени от домов и деревьев» включены. Пройдитесь по улице и поверните камеру вокруг: "
          "тени лежат на земле неподвижно, ничто не прыгает и не мигает на их дальнем краю. Потом постойте у моря в "
          "Альберте: волны идут, а когда меняется погода или час, вода и земля меняются вместе с ними (пока ничто не "
          "движется, их теперь не считают заново для каждого кадра, и процессору меньше работы)."}},
        // 3.0.27-beta.73 (F176): the game's pictures in shared pieces of the card's memory
        {"own_pictures_27b73", "3.0.27-beta.73", "",
         {"After many map changes every picture is still its own",
          "Після багатьох змін карти кожна картинка на своєму місці",
          "После многих смен карты каждая картинка на своём месте"},
         {"Walk out of Prontera's south gate and back in a few times, then teleport over four or five towns. The maps "
          "change a little sooner. Look at the characters, the monsters, the houses, the items in the bag and the "
          "skills' icons: nothing black, striped or in another thing's picture (the game's pictures lie side by side "
          "in the card's memory now, in the places of the map before).",
          "Вийдіть крізь південні ворота Пронтери й поверніться кілька разів, потім телепортуйтеся чотирма-п'ятьма "
          "містами. Карти змінюються трохи швидше. Погляньте на персонажів, монстрів, будинки, речі в сумці й іконки "
          "вмінь: нічого чорного, смугастого чи з чужою картинкою (картинки гри тепер лежать у пам'яті відеокарти "
          "поруч, на місцях попередньої карти).",
          "Выйдите через южные ворота Пронтеры и вернитесь несколько раз, потом телепортируйтесь по четырём-пяти "
          "городам. Карты меняются чуть быстрее. Посмотрите на персонажей, монстров, дома, вещи в сумке и иконки "
          "умений: ничего чёрного, полосатого или с чужой картинкой (картинки игры теперь лежат в памяти видеокарты "
          "рядом, на местах прежней карты)."}},
        // 3.0.27-beta.73 (F178): put back in the same game it was not written, and the card showed the old value
        {"next_start_27b73", "3.0.27-beta.73", "sound.engine",
         {"A setting for the next start can be put back in the same game",
          "Налаштування «з наступного запуску» можна повернути в тій самій грі",
          "Настройку «со следующего запуска» можно вернуть в той же игре"},
         {"Alt+O, the first page, «Sound» - «Surround sound»: switch it over. The card shows the new choice, and under "
          "its name it says «Changed - the game takes it at its next start». Switch it back: the words are gone, and "
          "after the next start all is as it was. «Gamepad (uaRO Pad)» works the same.",
          "Alt+O, перша сторінка, «Звук» - «Об'ємний звук»: перемкніть. Картка показує новий вибір, а під назвою "
          "написано «Змінено — діє з наступного запуску гри». Перемкніть назад: напис зник, і після наступного "
          "запуску все як було. Так само працює «Геймпад (uaRO Pad)».",
          "Alt+O, первая страница, «Звук» - «Объёмный звук»: переключите. Карточка показывает новый выбор, а под "
          "названием написано «Изменено — действует со следующего запуска игры». Переключите обратно: надпись исчезла, "
          "и после следующего запуска всё как было. Так же работает «Геймпад (uaRO Pad)»."}},
        // 3.0.27-beta.72 (F175; R-KRM9B4, R-K52RGH): the half-size world was Direct3D 11's alone
        {"small_world_27b72", "3.0.27-beta.72", "quality.super_light",
         {"The super-light mode: the ground and the houses softer, the characters sharp",
          "Супер-легкий режим: земля й будинки м'якші, персонажі чіткі",
          "Супер-лёгкий режим: земля и дома мягче, персонажи чёткие"},
         {"For weak graphics cards; with DLSS off. Turn «Super-light mode» on in a town: the ground and the houses are "
          "drawn at half the size and look softer, your character, the monsters and the windows are as sharp as "
          "before, the frames come faster (the whole map was drawn at its full size there). Stand at a house's corner "
          "and by a tree: no gaps, no light line along the roofs or round you.",
          "Для слабких відеокарт; з вимкненим DLSS. Увімкніть «Супер-легкий режим» у місті: земля й будинки малюються "
          "в половину розміру й виглядають м'якше, ваш персонаж, монстри й вікна такі ж чіткі, як були, кадрів "
          "більше (досі вся карта малювалася там у повному розмірі). Станьте на розі будинку й біля дерева: жодних "
          "щілин, жодної світлої лінії вздовж дахів чи навколо вас.",
          "Для слабых видеокарт; с выключенным DLSS. Включите «Супер-лёгкий режим» в городе: земля и дома рисуются в "
          "половину размера и выглядят мягче, ваш персонаж, монстры и окна такие же чёткие, как были, кадров больше "
          "(до сих пор вся карта рисовалась там в полном размере). Встаньте у угла дома и у дерева: никаких щелей, "
          "никакой светлой линии вдоль крыш или вокруг вас."}},
        // 3.0.27-beta.71 (F177): the read-ahead town was taken with the field's wishes, without garlands or icicles
        {"town_once_27b71", "3.0.27-beta.71", "effects.holiday",
         {"A town in garlands comes once as you walk in through its gate",
          "Місто в гірляндах з'являється один раз, коли ви входите крізь ворота",
          "Город в гирляндах появляется один раз, когда вы входите через ворота"},
         {"The 3D view, December 15 to January 15 (or «Always»). @warp prt_fild08 170 365 and walk north through the "
          "gate into Prontera: the garlands and the land past the walls are there at once and stay (all of it was "
          "gathered anew some two seconds later).",
          "3D-режим, з 15 грудня до 15 січня (або «Завжди»). @warp prt_fild08 170 365 і пройдіть на північ крізь "
          "ворота до Пронтери: гірлянди й земля за мурами на місці одразу і лишаються (раніше приблизно за дві "
          "секунди все це збиралося заново).",
          "3D-режим, с 15 декабря по 15 января (или «Всегда»). @warp prt_fild08 170 365 и пройдите на север через "
          "ворота в Пронтеру: гирлянды и земля за стенами на месте сразу и остаются (раньше примерно через две "
          "секунды всё это собиралось заново)."}},
        // 3.0.27-beta.70 (F173): the field's painted copy of the town was hidden before the town itself was drawn
        {"gate_stays_27b70", "3.0.27-beta.70", "view3d.near_maps",
         {"The town's gate stays behind you as you walk out",
          "Ворота міста лишаються за спиною, коли ви з них виходите",
          "Ворота города остаются за спиной, когда вы из них выходите"},
         {"The 3D view, «Neighbouring maps up close» on. @warp prontera 156 100, walk south out of the gate to "
          "prt_fild08 and turn the camera back to the north at once: the gate and the towers stand there all the time "
          "(they were gone for a second).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp prontera 156 100, вийдіть пішки через південні ворота на "
          "prt_fild08 і одразу поверніть камеру назад, на північ: ворота й вежі стоять там увесь час (раніше вони на "
          "секунду зникали).",
          "3D-режим, «Соседние карты рядом» включены. @warp prontera 156 100, выйдите пешком через южные ворота на "
          "prt_fild08 и сразу поверните камеру назад, на север: ворота и башни стоят там всё время (раньше они на "
          "секунду пропадали)."}},
        // 3.0.27-beta.70 (F167): read by one thread before
        {"teleport_world_27b70", "3.0.27-beta.70", "view3d.near_maps",
         {"The world past the edge comes sooner after a teleport",
          "Світ за краєм карти з'являється швидше після телепорту",
          "Мир за краем карты появляется быстрее после телепорта"},
         {"The 3D view, «Neighbouring maps up close» on. @warp gef_fild14 38 99, then @warp mjolnir_04 200 200: the "
          "mountains and the meadows past the edge are there sooner than before, and the picture does not stutter as "
          "they come.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp gef_fild14 38 99, потім @warp mjolnir_04 200 200: гори й "
          "луки за краєм карти з'являються швидше, ніж раніше, і картинка при цьому не смикається.",
          "3D-режим, «Соседние карты рядом» включены. @warp gef_fild14 38 99, потом @warp mjolnir_04 200 200: горы и "
          "луга за краем карты появляются быстрее, чем раньше, и картинка при этом не дёргается."}},
        // 3.0.27-beta.69 (F168, F169): the neighbours, the sea and the far land came 3-6 seconds after the map
        {"next_map_ahead_27b69", "3.0.27-beta.69", "view3d.next_map_ahead",
         {"The world past the map's edge is there as you leave a portal",
          "Світ за краєм карти стоїть на місці, щойно ви вийшли з порталу",
          "Мир за краем карты стоит на месте, как только вы вышли из портала"},
         {"The 3D view, «Neighbouring maps up close» on. @warp prontera 156 100, walk south out of the gate to "
          "prt_fild08: the meadows, the trees and the hills past the field's edge are there at once (they came 3-6 "
          "seconds later). Walk on through the next portal: the same there.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp prontera 156 100, вийдіть пішки через південні ворота на "
          "prt_fild08: луки, дерева й пагорби за краєм поля на місці одразу (раніше вони з'являлися через 3-6 секунд). "
          "Пройдіть далі крізь наступний портал: там так само.",
          "3D-режим, «Соседние карты рядом» включены. @warp prontera 156 100, выйдите пешком через южные ворота на "
          "prt_fild08: луга, деревья и холмы за краем поля на месте сразу (раньше они появлялись через 3-6 секунд). "
          "Пройдите дальше через следующий портал: там так же."}},
        // 3.0.27-beta.69 (F170): they waited for the first model the game itself draws on the map
        {"models_at_once_27b69", "3.0.27-beta.69", "view3d.near_maps",
         {"The next map's trees and bridges are there at the first look",
          "Дерева й мости сусідньої карти видно з першого погляду",
          "Деревья и мосты соседней карты видны с первого взгляда"},
         {"The 3D view, «Neighbouring maps up close» on. Turn the camera to the north, then @warp mjolnir_07 215 370 "
          "and touch nothing: the mountain past the edge has its trees and its bridge (it stood bare till the camera "
          "was turned).",
          "3D-режим, «Сусідні карти поруч» увімкнено. Поверніть камеру на північ, потім @warp mjolnir_07 215 370 і "
          "нічого не чіпайте: на горі за краєм карти стоять дерева й міст (раніше вона була гола, доки не повернути "
          "камеру).",
          "3D-режим, «Соседние карты рядом» включены. Поверните камеру на север, потом @warp mjolnir_07 215 370 и "
          "ничего не трогайте: на горе за краем карты стоят деревья и мост (раньше она была голой, пока не повернёшь "
          "камеру)."}},
        // 3.0.27-beta.69 (F171): each of the some 101 loading pictures was held for a window not in front
        {"load_behind_27b69", "3.0.27-beta.69", "",
         {"A map loads as fast with the game minimised",
          "Карта завантажується так само швидко, коли гру згорнуто",
          "Карта загружается так же быстро, когда игра свёрнута"},
         {"@warp payon 160 60 and minimise the game at once. Bring it back in two or three seconds: Payon is there (it "
          "took much longer minimised, and a second longer behind another window).",
          "@warp payon 160 60 і одразу згорніть гру. Розгорніть її за дві-три секунди: Пайон уже завантажено (у "
          "згорнутій грі це тривало набагато довше, а за іншим вікном на секунду довше).",
          "@warp payon 160 60 и сразу сверните игру. Разверните её через две-три секунды: Пайон уже загружен (в "
          "свёрнутой игре это длилось намного дольше, а за другим окном на секунду дольше)."}},
        // 3.0.27-beta.68 (F165): the far half of a bridge over the seam hung in the sky, as high as its own map had it
        {"bridge_ends_27b68", "3.0.27-beta.68", "view3d.near_maps",
         {"Bridges to the next map come down to the ground there",
          "Мости на сусідню карту спускаються там на землю",
          "Мосты на соседнюю карту спускаются там на землю"},
         {"The 3D view, «Neighbouring maps up close» on. @warp mjolnir_04 384 174, look east: the footbridge goes on "
          "over the gorge to the other side (its far half hung in the sky). Then @warp mjolnir_02 30 258, look west: "
          "the bridge comes down over the lake to the meadow.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp mjolnir_04 384 174, подивіться на схід: місток веде через "
          "ущелину на той бік (раніше його друга половина висіла в небі). Потім @warp mjolnir_02 30 258, погляд на "
          "захід: міст спускається над озером на галявину.",
          "3D-режим, «Соседние карты рядом» включены. @warp mjolnir_04 384 174, посмотрите на восток: мостик ведёт "
          "через ущелье на ту сторону (раньше его вторая половина висела в небе). Потом @warp mjolnir_02 30 258, "
          "взгляд на запад: мост спускается над озером на поляну."}},
        // 3.0.27-beta.68 (F164): leaves and vines left hanging where their tree stood across the seam
        {"leaves_go_with_trees_27b68", "3.0.27-beta.68", "view3d.near_maps",
         {"No leaves or vines hang in the sky by a map's edge",
          "Біля краю карти листя й ліани не висять у небі",
          "У края карты листва и лианы не висят в небе"},
         {"The 3D view, «Neighbouring maps up close» on. @warp moc_fild02 301 265 and look north, then @warp "
          "prt_fild06 68 237 and look north: every leaf and vine is on a tree, nothing hangs in the sky.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp moc_fild02 301 265 і подивіться на північ, потім @warp "
          "prt_fild06 68 237 і знову на північ: усе листя й усі ліани тримаються дерев, у небі нічого не висить.",
          "3D-режим, «Соседние карты рядом» включены. @warp moc_fild02 301 265 и посмотрите на север, потом @warp "
          "prt_fild06 68 237 и снова на север: вся листва и все лианы держатся деревьев, в небе ничего не висит."}},
        // 3.0.27-beta.68: the driver's line of a thing's element and the description's own, one under the other
        {"element_once_27b68", "3.0.27-beta.68", "",
         {"A thing's element stands once in its card",
          "Стихія речі написана в картці один раз",
          "Стихия вещи написана в карточке один раз"},
         {"Alt+E, a right click on an Arrow of Wind or another thing with an element: its card says «Property: Wind» "
          "once (it stood there twice, on a line of its own and in the description).",
          "Alt+E, правий клік на Arrow of Wind чи іншій речі зі стихією: у картці один раз написано «Стихія: Вітер» "
          "(раніше стихія стояла двічі, окремим рядком і в описі).",
          "Alt+E, правый щелчок по Arrow of Wind или другой вещи со стихией: в карточке один раз написано «Стихия: "
          "Ветер» (раньше стихия стояла дважды, отдельной строкой и в описании)."}},
        // 3.0.27-beta.67 (F161): past the neighbouring maps one picture over and over in even rows to the horizon
        {"land_patches_27b67", "3.0.27-beta.67", "view3d.near_maps",
         {"The land past the maps lies in patches, not in rows",
          "Земля за картами лежить плямами, а не рядами",
          "Земля за картами лежит пятнами, а не рядами"},
         {"The 3D view, «Neighbouring maps up close» on. @warp gef_fild14 38 99, look west and south: the lawn goes on "
          "to the horizon with no even rows and squares. Then @warp pay_arche 40 130, look west.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp gef_fild14 38 99, подивіться на захід і на південь: газон "
          "тягнеться до обрію без рівних рядів і квадратів. Потім @warp pay_arche 40 130, погляд на захід.",
          "3D-режим, «Соседние карты рядом» включены. @warp gef_fild14 38 99, посмотрите на запад и на юг: газон "
          "тянется к горизонту без ровных рядов и квадратов. Потом @warp pay_arche 40 130, взгляд на запад."}},
        // 3.0.27-beta.67: a block picture had no width in a box as wide as its contents (the library's own fault)
        {"pictures_width_27b67", "3.0.27-beta.67", "",
         {"The world map's buttons and the gear sets' pictures are whole",
          "Кнопки карти світу й картинки комплектів цілі",
          "Кнопки карты мира и картинки комплектов целые"},
         {"Ctrl+F (the reference), «World map»: over the map there are three square buttons - smaller, whole map, "
          "bigger (they were narrow strips). Alt+Q (the equipment), «Sets» at the bottom: a kept set shows its things "
          "side by side (they lay in one pile).",
          "Ctrl+F (довідник), «Карта світу»: над картою три квадратні кнопки — менше, уся карта, більше (були вузькі "
          "смужки). Alt+Q (спорядження), унизу «Комплекти»: збережений комплект показує свої речі поруч (раніше вони "
          "лежали однією купою).",
          "Ctrl+F (справочник), «Карта мира»: над картой три квадратные кнопки — меньше, вся карта, больше (были узкие "
          "полоски). Alt+Q (снаряжение), внизу «Комплекты»: сохранённый комплект показывает свои вещи рядом (раньше "
          "они лежали одной кучей)."}},
        // 3.0.27-beta.67: the parts under a window were pointed at through it; a tip stayed under its own card
        {"hints_covered_27b67", "3.0.27-beta.67", "",
         {"Hints are silent where a window covers them",
          "Підказки мовчать там, де їх закриває вікно",
          "Подсказки молчат там, где их закрывает окно"},
         {"Open the reference (Ctrl+F) so that it lies over the chat and move the mouse over it there: no line about "
          "the chat at the bottom. Alt+E, a right click on a thing: its card opens, and the thing's tip is gone.",
          "Відкрийте довідник (Ctrl+F) так, щоб він лежав над чатом, і поводьте там мишею: унизу немає рядка про чат. "
          "Alt+E, правий клік на речі: відкривається картка, а підказка речі зникає.",
          "Откройте справочник (Ctrl+F) так, чтобы он лежал над чатом, и поводите там мышью: внизу нет строки про чат. "
          "Alt+E, правый щелчок по вещи: открывается карточка, а подсказка вещи исчезает."}},
        // 3.0.27-beta.66: the labels' words lay bare in a flex box, at no width; an unidentified thing's link told all
        {"reference_labels_27b66", "3.0.27-beta.66", "",
         {"The reference's labels have their words again",
          "Мітки в довіднику знову з написами",
          "Метки в справочнике снова с надписями"},
         {"Ctrl+F (the reference), type Poring and open the monster: beside its picture there is its level and its "
          "element (they were empty ovals); an item has its kind there, the world map its tabs. The card of an item "
          "not identified has no «In the reference ›» link any more.",
          "Ctrl+F (довідник), наберіть Poring і відкрийте монстра: поруч із картинкою написано рівень і стихію (були "
          "порожні овали); у предмета там його вид, а над картою світу підписані вкладки. На картці неопізнаного "
          "предмета більше немає посилання «У довіднику ›».",
          "Ctrl+F (справочник), наберите Poring и откройте монстра: рядом с картинкой написаны уровень и стихия (были "
          "пустые овалы); у предмета там его вид, а над картой мира подписаны вкладки. На карточке неопознанного "
          "предмета больше нет ссылки «В справочнике ›»."}},
        // 3.0.27-beta.66 (F160): the sky through the ground under the towers of Morocc's wall
        {"ground_holes_27b66", "3.0.27-beta.66", "view3d.near_maps",
         {"The corner towers of Morocc's wall stand on the ground",
          "Кутові вежі моррокської стіни стоять на землі",
          "Угловые башни моррокской стены стоят на земле"},
         {"In the 3D view on the field moc_fild07 (by Morocc's north gate) come to the wall from the north and look at "
          "the foot of its corner towers: there is sand under them (the sky was seen there through the ground). Then "
          "on moc_ruins, by its east edge (187, 47), look east: the tower stands there, it was missing.",
          "У 3D-режимі на полі moc_fild07 (біля північної брами Моррока) підійдіть до стіни з півночі й подивіться на "
          "підніжжя кутових веж: під ними пісок (там крізь землю було видно небо). Потім на moc_ruins, біля східного "
          "краю (187, 47), подивіться на схід: вежа на місці, раніше її там не було.",
          "В 3D-режиме на поле moc_fild07 (у северных ворот Моррока) подойдите к стене с севера и посмотрите на "
          "подножие угловых башен: под ними песок (там сквозь землю было видно небо). Потом на moc_ruins, у "
          "восточного края (187, 47), посмотрите на восток: башня на месте, раньше её там не было."}},
        // 3.0.27-beta.65 (F159, R-PSGMNH): the items' descriptions were of 2007-2010, 1218 not so on the server
        {"item_words_27b65", "3.0.27-beta.65", "",
         {"Item descriptions say what the server does",
          "Описи предметів такі, як на сервері",
          "Описания предметов такие, как на сервере"},
         {"Ctrl+F (the reference), type Sleipnir and open the item: Max HP/SP +20%, weight 35 (it said +10% and 350). "
          "Look at the things you wear too: a right click on one opens its card.",
          "Ctrl+F (довідник), наберіть Sleipnir і відкрийте предмет: Max HP/SP +20%, вага 35 (було +10% і 350). "
          "Перегляньте й свої речі: права кнопка миші на речі відкриває її картку.",
          "Ctrl+F (справочник), наберите Sleipnir и откройте предмет: Max HP/SP +20%, вес 35 (было +10% и 350). "
          "Посмотрите и свои вещи: правая кнопка мыши на вещи открывает её карточку."}},
        // 3.0.27-beta.65 (R-39V6J2): the making's list cancelled - the game read what lay past its one empty thing
        {"making_cancel_27b65", "3.0.27-beta.65", "",
         {"«Cancel» in the making's list is safe",
          "«Скасувати» у списку виготовлення безпечне",
          "«Отмена» в списке изготовления безопасна"},
         {"With an alchemist or a blacksmith: use a potion's or a forging skill and press Esc or «Cancel» in the list "
          "of things to make, several times over. The list closes and the game goes on (it could close with an "
          "error).",
          "Алхіміком або ковалем: застосуйте вміння варити зілля чи кувати й у списку речей натисніть Esc або "
          "«Скасувати», кілька разів поспіль. Список закривається, гра йде далі (вона могла закритися з помилкою).",
          "Алхимиком или кузнецом: примените умение варить зелья или ковать и в списке вещей нажмите Esc или "
          "«Отмена», несколько раз подряд. Список закрывается, игра идёт дальше (она могла закрыться с ошибкой)."}},
        // 3.0.27-beta.64 (F157): past a map's edge its last cells over again in rows, squares of another ground
        {"ground_as_laid_27b64", "3.0.27-beta.64", "view3d.near_maps",
         {"The ground past your map's edge lies naturally",
          "Земля за краєм карти лежить природно",
          "Земля за краем карты лежит естественно"},
         {"The 3D view, «Neighbouring maps up close» on. @warp hugel 40 147, Ctrl+Shift+C (the free camera), Space to "
          "fly up, look west: the green meadow passes softly into the yellow grass (they met in a hard line, and the "
          "grass lay in rows). @warp moc_fild20 186 14, up, look south: even sand (stripes and a dark red rectangle "
          "lay across it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp hugel 40 147, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на захід: зелений луг м'яко переходить у жовту траву (вони сходилися різкою лінією, а "
          "трава лежала рядами). @warp moc_fild20 186 14, угору, подивіться на південь: рівний пісок (упоперек "
          "лежали смуги й темно-червоний прямокутник).",
          "3D-режим, «Соседние карты рядом» включены. @warp hugel 40 147, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на запад: зелёный луг мягко переходит в жёлтую траву (они сходились резкой линией, а "
          "трава лежала рядами). @warp moc_fild20 186 14, вверх, посмотрите на юг: ровный песок (поперёк лежали "
          "полосы и тёмно-красный прямоугольник)."}},
        // 3.0.27-beta.64 (F157): a cliff's rock ended with the map, its slope went on under the lawn
        {"cliffs_go_on_27b64", "3.0.27-beta.64", "view3d.near_maps",
         {"Cliffs no longer break off at the map's edge",
          "Скелі не обриваються на краю карти",
          "Скалы не обрываются на краю карты"},
         {"The 3D view, «Neighbouring maps up close» on. @warp cmd_fild01 220 23, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look south: rock on the slopes along the path (past the map's edge nothing but grass in "
          "rows lay on them). @warp louyang 22 275, up, look west: rock on the slopes on the left and on the right "
          "(yellow squares lay on it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp cmd_fild01 220 23, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на південь: на схилах уздовж стежки скеля (за краєм карти на них лежала сама "
          "трава рядами). @warp louyang 22 275, угору, подивіться на захід: на схилах ліворуч і праворуч скеля (на "
          "ній лежали жовті квадрати).",
          "3D-режим, «Соседние карты рядом» включены. @warp cmd_fild01 220 23, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на юг: на склонах вдоль тропы скала (за краем карты на них лежала одна трава "
          "рядами). @warp louyang 22 275, вверх, посмотрите на запад: на склонах слева и справа скала (на ней "
          "лежали жёлтые квадраты)."}},
        // 3.0.27-beta.63 (F155): the coasts of the land past the maps ran dead straight along the maps' edges
        {"coasts_wind_27b63", "3.0.27-beta.63", "view3d.near_maps",
         {"Coasts past the maps in capes and bays",
          "Береги за картами з мисами й бухтами",
          "Берега за картами с мысами и бухтами"},
         {"The 3D view, «Neighbouring maps up close» on. @warp amatsu 120 230, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look north: the shore on the right winds (it ran dead straight, with an even wall of a "
          "slope over it). @warp alberta 28 239, up, look north: a cape and bays on the right (two shores as if "
          "drawn by a ruler met there at an angle).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp amatsu 120 230, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на північ: берег праворуч звивистий (він тягнувся рівною лінією, а над ним стояла "
          "рівна стіна схилу). @warp alberta 28 239, угору, подивіться на північ: праворуч мис і бухти (там кутом "
          "сходилися два береги, наче проведені лінійкою).",
          "3D-режим, «Соседние карты рядом» включены. @warp amatsu 120 230, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на север: берег справа извилистый (он тянулся ровной линией, а над ним стояла "
          "ровная стена склона). @warp alberta 28 239, вверх, посмотрите на север: справа мыс и бухты (там углом "
          "сходились два берега, как по линейке)."}},
        // 3.0.27-beta.63 (F154): comodo's outer row wears the black quarter of a dungeon's picture
        {"no_black_comodo_27b63", "3.0.27-beta.63", "view3d.near_maps",
         {"Comodo from afar with no black wall",
          "Комодо здалеку без чорної стіни",
          "Комодо издали без чёрной стены"},
         {"The 3D view, «Neighbouring maps up close» on. @warp um_fild01 169 51, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look south-east: a green shore far off (a long black wall stood over it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp um_fild01 169 51, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на південний схід: удалині зелений берег (над ним стояла довга чорна стіна).",
          "3D-режим, «Соседние карты рядом» включены. @warp um_fild01 169 51, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на юго-восток: вдали зелёный берег (над ним стояла длинная чёрная стена)."}},
        // 3.0.27-beta.62 (F150, F152): the land past the maps in the light, the colour and the picture of the ground
        // beside it
        {"land_goes_on_27b62", "3.0.27-beta.62", "view3d.near_maps",
         {"The land past the next maps goes on from theirs",
          "Земля за сусідніми картами продовжує їхню",
          "Земля за соседними картами продолжает их землю"},
         {"The 3D view, «Neighbouring maps up close» on. @warp hu_fild05 332 311, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look north-east: the snow of the far mountain on the left ends softly (a straight line "
          "cut it off, with yellow grass behind). @warp prt_fild11 207 64, up, look south: sand as far as the dunes "
          "(a green band with straight edges lay across it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp hu_fild05 332 311, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на північний схід: сніг на далекій горі ліворуч сходить м'яко (його обривала "
          "пряма лінія, а за нею лежала жовта трава). @warp prt_fild11 207 64, угору, подивіться на південь: пісок "
          "до самих дюн (упоперек лежала зелена смуга з прямими краями).",
          "3D-режим, «Соседние карты рядом» включены. @warp hu_fild05 332 311, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на северо-восток: снег на дальней горе слева сходит мягко (его обрывала "
          "прямая линия, а за ней лежала жёлтая трава). @warp prt_fild11 207 64, вверх, посмотрите на юг: песок до "
          "самых дюн (поперёк лежала зелёная полоса с прямыми краями)."}},
        // 3.0.27-beta.62 (F151): our own map's last corners the game lights by the slope of the makers' black border
        {"no_edge_line_27b62", "3.0.27-beta.62", "view3d.near_maps",
         {"No dark line along your own map's edge",
          "Без темної лінії вздовж краю своєї карти",
          "Без тёмной линии вдоль края своей карты"},
         {"The 3D view, «Neighbouring maps up close» on. @warp cmd_fild05 345 374, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look north-east: the ground goes on past the map's corner without a break (a thin dark "
          "line ran along the edge like a frame).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp cmd_fild05 345 374, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на північний схід: земля за рогом карти тягнеться без розриву (уздовж краю, "
          "наче рамка, йшла тонка темна лінія).",
          "3D-режим, «Соседние карты рядом» включены. @warp cmd_fild05 345 374, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на северо-восток: земля за углом карты идёт без разрыва (вдоль края, как "
          "рамка, шла тонкая тёмная линия)."}},
        // 3.0.27-beta.61 (F148, gef_fild04 on TestHD 24.12): the makers' black of a gorge on the ring's raised ground
        {"no_soot_on_slopes_27b61", "3.0.27-beta.61", "view3d.near_maps",
         {"No black patches on the slopes between the maps",
          "Без чорних плям на схилах між картами",
          "Без чёрных пятен на склонах между картами"},
         {"The 3D view, «Neighbouring maps up close» on. @warp gef_fild04 339 340, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look east: the slope to the left of the lake is plain rock in a light shade (black "
          "patches like soot lay on it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp gef_fild04 339 340, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на схід: схил ліворуч від озера — звичайна скеля з легкою тінню (на ньому "
          "лежали чорні плями, наче сажа).",
          "3D-режим, «Соседние карты рядом» включены. @warp gef_fild04 339 340, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на восток: склон слева от озера — обычная скала с лёгкой тенью (на нём "
          "лежали чёрные пятна, будто сажа)."}},
        // 3.0.27-beta.61 (F149): the makers' dark lines and bands along the ends of their maps
        {"no_dark_edges_27b61", "3.0.27-beta.61", "view3d.near_maps",
         {"No dark strips along the maps' edges",
          "Без темних смуг уздовж країв карт",
          "Без тёмных полос вдоль краёв карт"},
         {"The 3D view, «Neighbouring maps up close» on. @warp ein_fild05 107 152, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look west: the hills go on without a break (a dark strip lay over them like a rope). "
          "@warp mjolnir_04 59 359, up, look north-west: one lawn (a dark green strip with straight edges lay "
          "across it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp ein_fild05 107 152, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на захід: пагорби тягнуться без розриву (на них, наче канат, лежала темна "
          "смуга). @warp mjolnir_04 59 359, угору, подивіться на північний захід: суцільна галявина (упоперек "
          "лежала темно-зелена смуга з прямими краями).",
          "3D-режим, «Соседние карты рядом» включены. @warp ein_fild05 107 152, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на запад: холмы идут без разрыва (на них, как канат, лежала тёмная "
          "полоса). @warp mjolnir_04 59 359, вверх, посмотрите на северо-запад: сплошная лужайка (поперёк лежала "
          "тёмно-зелёная полоса с прямыми краями)."}},
        // 3.0.27-beta.60 (F147, gef_fild12 on TestHD 24.12): the ground's own shadows by its slopes, not by its facets
        {"soft_slope_shadows_27b60", "3.0.27-beta.60", "view3d.shadows",
         {"Soft shadows at the foot of cliffs",
          "М'які тіні біля підніжжя скель",
          "Мягкие тени у подножия скал"},
         {"The 3D view, «Shadows of houses and trees» on. @warp gef_fild12 218 58, Ctrl+Shift+C (the free camera), "
          "Space to fly up a little, look south-west: the shadow at the cliff's foot is soft (it was cut into sharp "
          "facets with thin dark lines). Look round from higher up on any map: the far hills have their shadows too "
          "(there were none).",
          "3D-режим, «Тіні від будинків і дерев» увімкнено. @warp gef_fild12 218 58, Ctrl+Shift+C (вільна камера), "
          "пробілом трохи вгору, подивіться на південний захід: тінь біля підніжжя скелі м'яка (вона була порізана на "
          "гострі грані з тонкими темними лініями). Роздивіться з висоти будь-яку карту: на далеких пагорбах теж є "
          "тіні (раніше їх там не було).",
          "3D-режим, «Тени от домов и деревьев» включены. @warp gef_fild12 218 58, Ctrl+Shift+C (свободная камера), "
          "пробелом немного вверх, посмотрите на юго-запад: тень у подножия скалы мягкая (она была изрезана на острые "
          "грани с тонкими тёмными линиями). Осмотрите с высоты любую карту: на дальних холмах тоже есть тени (раньше "
          "их там не было)."}},
        // 3.0.27-beta.60 (F146): the land kept by a sea neighbour's laid backdrop goes down to the water by a slope
        {"banks_by_a_slope_27b60", "3.0.27-beta.60", "view3d.near_maps",
         {"The next maps' banks go down to the water by themselves",
          "Береги сусідніх карт самі спускаються до води",
          "Берега соседних карт сами спускаются к воде"},
         {"The 3D view, «Neighbouring maps up close» on. @warp cmd_fild07 102 378, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look north-west: a rocky bank between the beach and the cliff (a smooth upright wall like "
          "concrete stood there in the water).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp cmd_fild07 102 378, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на північний захід: між пляжем і скелею кам'янистий берег (там просто у воді "
          "стояла рівна стіна, наче бетонна).",
          "3D-режим, «Соседние карты рядом» включены. @warp cmd_fild07 102 378, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на северо-запад: между пляжем и скалой каменистый берег (там прямо в воде "
          "стояла ровная стена, будто бетонная)."}},
        // 3.0.27-beta.59 (F128, TestHD 23.12: the castle's bridge by yuno_fild07 like a slide): the neighbours lie by
        // the heights at the portals between them and at their seams
        {"heights_by_roads_27b59", "3.0.27-beta.59", "view3d.seams_by_portals",
         {"The neighbouring maps lie at the height of the roads between them",
          "Сусідні карти лежать на висоті доріг між ними",
          "Соседние карты лежат на высоте дорог между ними"},
         {"The 3D view, «Neighbouring maps up close» and «Map seams at the portals» on. @warp yuno_fild07 346 75, "
          "Ctrl+Shift+C (the free camera), Space to fly up a little, look south-east: the castle's bridge leans much "
          "less (it stood like a slide). Walk between the fields you know: there are fewer steps and steep slopes "
          "along the maps' edges.",
          "3D-режим, «Сусідні карти поруч» і «Стики карт по порталах» увімкнено. @warp yuno_fild07 346 75, "
          "Ctrl+Shift+C (вільна камера), пробілом трохи вгору, подивіться на південний схід: міст замку став значно "
          "пологішим (він стояв, як гірка). Пройдіться знайомими полями: сходинок і крутих схилів на краях карт "
          "поменшало.",
          "3D-режим, «Соседние карты рядом» и «Стыки карт по порталам» включены. @warp yuno_fild07 346 75, "
          "Ctrl+Shift+C (свободная камера), пробелом немного вверх, посмотрите на юго-восток: мост замка стал заметно "
          "положе (он стоял, как горка). Пройдитесь по знакомым полям: ступенек и крутых склонов на краях карт стало "
          "меньше."}},
        // 3.0.27-beta.59 (F132): the makers' forgotten row of ground along a sea map's edge lies on the sea's bed
        {"no_sand_bars_27b59", "3.0.27-beta.59", "view3d.near_maps",
         {"No straight bars of sand across the sea",
          "Без прямих смуг піску впоперек моря",
          "Без прямых полос песка поперёк моря"},
         {"The 3D view, «Neighbouring maps up close» on. @warp hu_fild06 328 213, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look east: open sea up to the horizon (a yellow bar as straight as a ruler crossed it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp hu_fild06 328 213, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на схід: чисте море до самого обрію (його перетинала жовта смуга, рівна, як лінійка).",
          "3D-режим, «Соседние карты рядом» включены. @warp hu_fild06 328 213, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на восток: чистое море до самого горизонта (его пересекала жёлтая полоса, "
          "ровная, как линейка)."}},
        // 3.0.27-beta.59 (F134, F141, F144): the land past the edges comes out of the water by itself
        {"natural_shores_27b59", "3.0.27-beta.59", "view3d.near_maps",
         {"Shores past the map's edge without stairs",
          "Береги за краєм карти без сходинок",
          "Берега за краем карты без ступенек"},
         {"The 3D view, «Neighbouring maps up close» on. @warp ve_fild07 210 51, Ctrl+Shift+C (the free camera), Space "
          "to fly up, look south: the sand goes down into the sea in a smooth line (it was cut in right-angled steps). "
          "@warp mjolnir_01 49 200, up, look west: whole grass (black dashes ran along the map's edge).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp ve_fild07 210 51, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на південь: пісок сходить у море плавною лінією (його було зрізано прямими сходинками). "
          "@warp mjolnir_01 49 200, угору, подивіться на захід: суцільна трава (уздовж краю карти тягнулися чорні "
          "рисочки).",
          "3D-режим, «Соседние карты рядом» включены. @warp ve_fild07 210 51, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на юг: песок сходит в море плавной линией (он был срезан прямыми ступеньками). "
          "@warp mjolnir_01 49 200, вверх, посмотрите на запад: сплошная трава (вдоль края карты тянулись чёрные "
          "чёрточки)."}},
        // 3.0.27-beta.59 (F133, TestHD 23.12): the wet ground's darkness past the game's far plane too
        {"rain_to_horizon_27b59", "3.0.27-beta.59", "effects.wet_ground",
         {"Rain: the far land and sea as dark as the near ones",
          "Дощ: далека земля й море такі ж темні, як близькі",
          "Дождь: далёкие земля и море такие же тёмные, как близкие"},
         {"The 3D view. @warp ein_fild07 359 40, Alt+O, «Weather» - «Rain», Ctrl+Shift+C (the free camera), Space to "
          "fly up, look south-east and east: the wet land and the sea go on to the horizon in one tone (a straight "
          "border crossed them, everything past it light and dry).",
          "3D-режим. @warp ein_fild07 359 40, Alt+O, «Погода» - «Дощ», Ctrl+Shift+C (вільна камера), пробілом угору, "
          "подивіться на південний схід і схід: мокра земля й море тягнуться до обрію одним тоном (їх перетинала пряма "
          "межа, за нею все було світле й сухе).",
          "3D-режим. @warp ein_fild07 359 40, Alt+O, «Погода» - «Дождь», Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на юго-восток и восток: мокрая земля и море тянутся до горизонта одним тоном (их "
          "пересекала прямая граница, за ней всё было светлым и сухим)."}},
        // 3.0.27-beta.59 (F135, F142): the painted sea in the drawn one's light, no upright edges under the horizon
        {"sea_one_tone_27b59", "3.0.27-beta.59", "view3d.panorama",
         {"The sea on the horizon in one tone with the near one",
          "Море на обрії в один тон із близьким",
          "Море на горизонте в один тон с близким"},
         {"The 3D view, «Horizon panorama» on. @warp alberta 34 35, Alt+O, «Clock» - «Morning 9:00», Ctrl+Shift+C "
          "(the free camera), Space to fly up, look south: the sea brightens evenly up to the sky (a darker band lay "
          "along the horizon).",
          "3D-режим, «Панораму обрію» увімкнено. @warp alberta 34 35, Alt+O, «Годинник» - «Ранок 9:00», Ctrl+Shift+C "
          "(вільна камера), пробілом угору, подивіться на південь: море рівно світлішає до самого неба (уздовж обрію "
          "лежала темніша смуга).",
          "3D-режим, «Панорама горизонта» включена. @warp alberta 34 35, Alt+O, «Часы» - «Утро 9:00», Ctrl+Shift+C "
          "(свободная камера), пробелом вверх, посмотрите на юг: море равномерно светлеет до самого неба (вдоль "
          "горизонта лежала полоса темнее)."}},
        // 3.0.27-beta.58 (F119, TestHD 23.12: a black wall in the sea by ayothaya): the sea past the edges goes over
        // from the level of each river, lake and sea it meets to the next one's
        {"sea_meets_rivers_27b58", "3.0.27-beta.58", "view3d.near_maps",
         {"The sea past the map's edge meets the next maps' rivers without walls",
          "Море за краєм карти сходиться з річками сусідніх карт без стін",
          "Море за краем карты сходится с реками соседних карт без стен"},
         {"The 3D view, «Neighbouring maps up close» on. @warp ayothaya 210 110, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look south-east: a grassy bank by the far shore (a black wall stood in the sea there). "
          "@warp alb2trea 86 45, up, look west: Alberta's docks stand over the water (they were under it, only "
          "crates and cranes stuck out).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp ayothaya 210 110, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на південний схід: біля далекого берега трав'яний схил (там у морі стояла чорна стіна). "
          "@warp alb2trea 86 45, угору, подивіться на захід: причали Альберти стоять над водою (вони були під нею, "
          "стирчали самі ящики й крани).",
          "3D-режим, «Соседние карты рядом» включены. @warp ayothaya 210 110, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на юго-восток: у дальнего берега травяной склон (там в море стояла чёрная "
          "стена). @warp alb2trea 86 45, вверх, посмотрите на запад: причалы Альберты стоят над водой (они были под "
          "ней, торчали одни ящики и краны)."}},
        // 3.0.27-beta.58 (F120, TestHD 23.12): a town in the sky covers nothing of the sea under it, no far map's
        // water is drawn over the sky
        {"sky_towns_27b58", "3.0.27-beta.58", "view3d.near_maps",
         {"The towns in the sky: the sea goes on under them",
          "Міста в небі: море тягнеться й під ними",
          "Города в небе: море продолжается и под ними"},
         {"The 3D view, «Neighbouring maps up close» on. @warp ama_fild01 325 234, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look east: the sea lies under Gonryun's islands (a pale rectangle was cut out of it). "
          "@warp yuno 160 300, up, look north-east: no thin plate of water in the sky over the tower.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp ama_fild01 325 234, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на схід: під островами Гонрюна лежить море (з нього було вирізано блідий "
          "прямокутник). @warp yuno 160 300, угору, подивіться на північний схід: у небі над вежею немає тонкої "
          "пластини води.",
          "3D-режим, «Соседние карты рядом» включены. @warp ama_fild01 325 234, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на восток: под островами Гонрюна лежит море (из него был вырезан бледный "
          "прямоугольник). @warp yuno 160 300, вверх, посмотрите на северо-восток: в небе над башней нет тонкой "
          "пластины воды."}},
        // 3.0.27-beta.58 (F122, TestHD 23.12): a gap between placed maps is a sea's where no land's map comes near it
        {"no_odd_sea_27b58", "3.0.27-beta.58", "view3d.near_maps",
         {"No piece of sea in the desert, no square hill in the sea",
          "Без шматка моря в пустелі й квадратного пагорба в морі",
          "Без куска моря в пустыне и квадратного холма в море"},
         {"The 3D view, «Neighbouring maps up close» on. @warp rachel 35 255, Ctrl+Shift+C (the free camera), Space "
          "to fly up, look west: sand alone (a square piece of sea lay on it). @warp ein_fild07 338 77, up, look "
          "south-east: open water (a square hill stood in it).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp rachel 35 255, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на захід: самий пісок (на ньому лежав квадратний шматок моря). @warp ein_fild07 338 77, "
          "угору, подивіться на південний схід: чиста вода (посеред неї стояв квадратний пагорб).",
          "3D-режим, «Соседние карты рядом» включены. @warp rachel 35 255, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на запад: один песок (на нём лежал квадратный кусок моря). @warp ein_fild07 338 77, "
          "вверх, посмотрите на юго-восток: чистая вода (посреди неё стоял квадратный холм)."}},
        // 3.0.27-beta.58 (F126): the painted horizon goes on from what the drawn world shows where it ends
        {"sea_to_horizon_27b58", "3.0.27-beta.58", "view3d.panorama",
         {"The far sea goes over into the horizon without a band",
          "Далеке море переходить в обрій без смуги",
          "Далёкое море переходит в горизонт без полосы"},
         {"The 3D view, «Horizon panorama» and «Neighbouring maps up close» on. @warp moc_fild12 210 32, "
          "Ctrl+Shift+C (the free camera), Space to fly up, look south: the sea goes on to the sky (a brown band lay "
          "across it). @warp alberta 34 35, up, look south: no dark band on the horizon and no straight green dam in "
          "the sea.",
          "3D-режим, «Панорама обрію» та «Сусідні карти поруч» увімкнено. @warp moc_fild12 210 32, Ctrl+Shift+C "
          "(вільна камера), пробілом угору, подивіться на південь: море тягнеться до неба (впоперек лежала бура "
          "смуга). @warp alberta 34 35, угору, подивіться на південь: немає темної смуги на обрії та прямої зеленої "
          "греблі в морі.",
          "3D-режим, «Панорама горизонта» и «Соседние карты рядом» включены. @warp moc_fild12 210 32, Ctrl+Shift+C "
          "(свободная камера), пробелом вверх, посмотрите на юг: море идёт до неба (поперёк лежала бурая полоса). "
          "@warp alberta 34 35, вверх, посмотрите на юг: нет тёмной полосы на горизонте и прямой зелёной плотины в "
          "море."}},
        // 3.0.27-beta.58 (F125): each neighbour's snow ends at its own water, not at our map's
        {"winter_low_fields_27b58", "3.0.27-beta.58", "effects.season",
         {"Winter: snow on the next maps' low fields too",
          "Зима: сніг лежить і на низьких полях сусідніх карт",
          "Зима: снег лежит и на низких полях соседних карт"},
         {"The 3D view, «Neighbouring maps up close» on. Alt+O → «Picture» → «Day, night and seasons» → «Season» → "
          "«Winter». @warp prontera 45 46, Ctrl+Shift+C (the free camera), Space to fly up, look south-west: the "
          "field past the wall is white (it was green). The same at @warp rachel 45 45: the desert under the snow. "
          "Then put the season back.",
          "3D-режим, «Сусідні карти поруч» увімкнено. Alt+O → «Картинка» → «День, ніч і пори року» → «Пора року» → "
          "«Зима». @warp prontera 45 46, Ctrl+Shift+C (вільна камера), пробілом угору, подивіться на південний "
          "захід: поле за стіною біле (воно було зелене). Те саме на @warp rachel 45 45: пустеля під снігом. Потім "
          "поверніть пору року.",
          "3D-режим, «Соседние карты рядом» включены. Alt+O → «Картинка» → «День, ночь и времена года» → «Время "
          "года» → «Зима». @warp prontera 45 46, Ctrl+Shift+C (свободная камера), пробелом вверх, посмотрите на "
          "юго-запад: поле за стеной белое (оно было зелёным). То же на @warp rachel 45 45: пустыня под снегом. "
          "Потом верните время года."}},
        // 3.0.27-beta.58 (F121): a step of the ground whose wall the makers left out (no camera of theirs sees it)
        // has one in the 3D view
        {"ledges_closed_27b58", "3.0.27-beta.58", "view3d.near_maps",
         {"No holes in the ledges of the ground", "Без дірок в уступах землі", "Без дыр в уступах земли"},
         {"The 3D view, «Neighbouring maps up close» on. @warp alberta 34 35, Ctrl+Shift+C (the free camera), Space "
          "to fly up, fly south over the town's wall and look back to the north: every house by the wall has its "
          "walls (one saw the sea through the white house in the corner). Look at ledges, stairs and roofs of other "
          "maps the same way.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp alberta 34 35, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, пролетіть на південь над міською стіною й озирніться на північ: у кожного будинку біля стіни є "
          "стіни (крізь білий будинок у кутку було видно море). Так само подивіться на уступи, сходи й дахи інших "
          "карт.",
          "3D-режим, «Соседние карты рядом» включены. @warp alberta 34 35, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, пролетите на юг над городской стеной и оглянитесь на север: у каждого дома у стены есть стены "
          "(сквозь белый дом в углу было видно море). Так же посмотрите на уступы, лестницы и крыши других карт."}},
        // 3.0.27-beta.57 (R-YEHSBF): the monsters' and the party's bars drawn by one element (uikit/fills)
        {"crowd_bars_light_27b57", "3.0.27-beta.57", "interface.mob_hp",
         {"The bars over monsters look as before and hardly load the processor",
          "Смужки над монстрами такі самі, а процесор майже не навантажують",
          "Полоски над монстрами такие же, а процессор почти не нагружают"},
         {"«Monsters' HP bars» - «All». Go where there are many monsters and hit a few of them: the bars stand over "
          "their monsters, their length follows the HP, the ones that hit you have a red frame. In a crowd the game "
          "runs smoother than before, most of all on a laptop.",
          "«Смужки HP монстрів» — «Усі». Підіть туди, де багато монстрів, і вдарте кількох: смужки стоять над своїми "
          "монстрами, довжина йде за HP, у тих, хто вас б'є, червона рамка. У натовпі гра йде плавніше, ніж раніше, "
          "найбільше на ноутбуці.",
          "«Полоски HP монстров» — «Все». Пойдите туда, где много монстров, и ударьте нескольких: полоски стоят над "
          "своими монстрами, длина идёт за HP, у тех, кто вас бьёт, красная рамка. В толпе игра идёт плавнее, чем "
          "раньше, больше всего на ноутбуке."}},
        // 3.0.27-beta.57 (R-YEHSBF): the theme's style sheet read once a group of windows (uikit/restyle)
        {"theme_quick_27b57", "3.0.27-beta.57", "interface.theme",
         {"A change of the interface's theme does not stop the game",
          "Зміна теми інтерфейсу не зупиняє гру",
          "Смена темы интерфейса не останавливает игру"},
         {"On a map open Alt+O and change «Interface theme» to another and back: the new look comes at once (the "
          "game stood still for up to two seconds each time, and also when the winter's frost came on the windows or "
          "went).",
          "На карті відкрийте Alt+O і змініть «Тему інтерфейсу» на іншу й назад: новий вигляд з'являється одразу "
          "(гра щоразу завмирала до двох секунд, а також коли на вікнах з'являвся чи зникав зимовий іній).",
          "На карте откройте Alt+O и смените «Тему интерфейса» на другую и обратно: новый вид появляется сразу (игра "
          "каждый раз замирала до двух секунд, а также когда на окнах появлялся или исчезал зимний иней)."}},
        // 3.0.27-beta.57 (F106, TestHD 22.12: yuno_fild07's ring, a wave of water 200 high between two maps' lakes)
        {"lake_bank_27b57", "3.0.27-beta.57", "view3d.near_maps",
         {"Two lakes at different heights are parted by a bank, not joined by a wall of water",
          "Озера на різній висоті розділяє берег, а не з'єднує стіна води",
          "Озёра на разной высоте разделяет берег, а не соединяет стена воды"},
         {"The 3D view, «Neighbouring maps up close» on. @warp yuno_fild07 100 27, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look south: the upper lake ends at a bank, the lower water lies at its foot (the water "
          "went down there in a blue wall).",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp yuno_fild07 100 27, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на південь: верхнє озеро закінчується берегом, нижня вода лежить біля його "
          "підніжжя (вода спускалася там синьою стіною).",
          "3D-режим, «Соседние карты рядом» включены. @warp yuno_fild07 100 27, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на юг: верхнее озеро кончается берегом, нижняя вода лежит у его подножия (вода "
          "спускалась там синей стеной)."}},
        // 3.0.27-beta.56 (F116, F117, TestHD 23.12): a wall's pieces each moved as a whole with their ground - in steps
        {"walls_on_slopes_27b56", "3.0.27-beta.56", "view3d.near_maps",
         {"The next maps' walls, fences and wooden walks go along a slope without steps",
          "Стіни, огорожі й дерев'яні містки сусідніх карт ідуть схилом без сходинок",
          "Стены, ограды и деревянные мостки соседних карт идут по склону без ступеней"},
         {"The 3D view, «Neighbouring maps up close» on; each time Ctrl+Shift+C (the free camera) and Space to fly up. "
          "@warp ra_fild08 60 34, look south-west: Rachel's wall goes along the slope in one piece. @warp pay_fild07 "
          "60 349, look north: Payon's fence goes on without steps.",
          "3D-режим, «Сусідні карти поруч» увімкнено; щоразу Ctrl+Shift+C (вільна камера) і пробілом угору. @warp "
          "ra_fild08 60 34, подивіться на південний захід: стіна Рахелі йде схилом цілою. @warp pay_fild07 60 349, "
          "подивіться на північ: огорожа Пайона тягнеться без сходинок.",
          "3D-режим, «Соседние карты рядом» включены; каждый раз Ctrl+Shift+C (свободная камера) и пробелом вверх. "
          "@warp ra_fild08 60 34, посмотрите на юго-запад: стена Рахели идёт по склону целой. @warp pay_fild07 60 "
          "349, посмотрите на север: ограда Пайона тянется без ступеней."}},
        // 3.0.27-beta.55 (F114, TestHD 23.12: a neighbour's models moved with the ground under their middle)
        {"town_walls_whole_27b55", "3.0.27-beta.55", "view3d.near_maps",
         {"The next town's walls and houses are not sunk into the ground",
          "Стіни й будинки сусіднього міста не втоплені в землю",
          "Стены и дома соседнего города не утоплены в землю"},
         {"The 3D view, «Neighbouring maps up close» on. @warp gef_fild07 339 190, Ctrl+Shift+C (the free camera), fly "
          "east into Geffen and look back: the town wall stands at its full height (only its battlements showed over "
          "the town's floor). @warp ve_fild07 178 362, up, look north: no corners of roofs out of the slope.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp gef_fild07 339 190, Ctrl+Shift+C (вільна камера), "
          "пролетіть на схід у Геффен і озирніться: міська стіна стоїть на повен зріст (над міською підлогою було "
          "видно самі зубці). @warp ve_fild07 178 362, угору, подивіться на північ: зі схилу не стирчать кути дахів.",
          "3D-режим, «Соседние карты рядом» включены. @warp gef_fild07 339 190, Ctrl+Shift+C (свободная камера), "
          "пролетите на восток в Геффен и оглянитесь: городская стена стоит во весь рост (над полом города были "
          "видны одни зубцы). @warp ve_fild07 178 362, вверх, посмотрите на север: из склона не торчат углы крыш."}},
        // 3.0.27-beta.55 (F115): each piece moved by the ground under itself, a gorge's bottom or a lake's bed
        {"bridges_whole_27b55", "3.0.27-beta.55", "view3d.near_maps",
         {"The next maps' bridges, piers and treetops hold together",
          "Мости, причали та крони дерев сусідніх карт тримаються разом",
          "Мосты, причалы и кроны деревьев соседних карт держатся вместе"},
         {"The 3D view, «Neighbouring maps up close» on. @warp um_fild03 27 252, Ctrl+Shift+C (the free camera), Space "
          "to fly up, look west: the wooden walks go from tree to tree without breaks. @warp ayo_fild01 43 223, look "
          "south-west: the pier goes down to the water evenly, its legs under its deck.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp um_fild03 27 252, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на захід: дерев'яні містки йдуть від дерева до дерева без розривів. @warp ayo_fild01 "
          "43 223, подивіться на південний захід: причал рівно спускається до води, опори стоять під настилом.",
          "3D-режим, «Соседние карты рядом» включены. @warp um_fild03 27 252, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на запад: деревянные мостки идут от дерева к дереву без разрывов. @warp "
          "ayo_fild01 43 223, посмотрите на юго-запад: причал ровно спускается к воде, опоры стоят под настилом."}},
        // 3.0.27-beta.54 (F113, TestHD 22.12: the world map's painted sea taken cell by cell of its picture)
        {"sea_coast_soft_27b54", "3.0.27-beta.54", "effects.own_ground",
         {"The sea's coast past the map's edge is a natural shore",
          "Морський берег за краєм карти схожий на справжній",
          "Морской берег за краем карты похож на настоящий"},
         {"The 3D view, «Own ground» on. @warp umbala 109 285, Ctrl+Shift+C (the free camera), Space to fly up, look "
          "north; @warp niflheim 357 235, look east; @warp nif_fild01 213 47, look south: the land goes down to the "
          "sea by a slope, the shore runs smoothly (it broke off in upright walls, by large squares).",
          "3D-режим, «Своя земля» увімкнено. @warp umbala 109 285, Ctrl+Shift+C (вільна камера), пробілом угору, "
          "подивіться на північ; @warp niflheim 357 235, подивіться на схід; @warp nif_fild01 213 47, подивіться на "
          "південь: земля спускається до моря схилом, берег іде плавно (обривався прямовисними стінами, великими "
          "квадратами).",
          "3D-режим, «Своя земля» включена. @warp umbala 109 285, Ctrl+Shift+C (свободная камера), пробелом вверх, "
          "посмотрите на север; @warp niflheim 357 235, посмотрите на восток; @warp nif_fild01 213 47, посмотрите на "
          "юг: земля спускается к морю склоном, берег идёт плавно (обрывался отвесными стенами, крупными "
          "квадратами)."}},
        // 3.0.27-beta.54 (F112, TestHD 22.12: a green wall by Geffen's west gate where the makers have a flat plateau)
        {"no_walls_of_ours_27b54", "3.0.27-beta.54", "view3d.near_maps",
         {"Where two maps meet, no false walls; the houses there stand on even ground",
          "Де сходяться дві карти, немає хибних стін, а будинки стоять на рівній землі",
          "Где сходятся две карты, нет ложных стен, а дома стоят на ровной земле"},
         {"The 3D view, «Neighbouring maps up close» on. @warp geffen 30 120, the free camera up, look north-west: "
          "behind the wall the ground rises gently (a green wall stood there, bare of snow in winter). @warp ve_fild07 "
          "178 362, the free camera up, look north: the houses of Veins stand on even ground.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp geffen 30 120, вільною камерою вгору, подивіться на "
          "північний захід: за міською стіною земля піднімається полого (там стояла зелена стіна, взимку без снігу). "
          "@warp ve_fild07 178 362, вільною камерою вгору, подивіться на північ: будинки Вейнса стоять на рівній "
          "землі.",
          "3D-режим, «Соседние карты рядом» включены. @warp geffen 30 120, свободной камерой вверх, посмотрите на "
          "северо-запад: за городской стеной земля поднимается полого (там стояла зелёная стена, зимой без снега). "
          "@warp ve_fild07 178 362, свободной камерой вверх, посмотрите на север: дома Вейнса стоят на ровной "
          "земле."}},
        // 3.0.27-beta.54 (F111, TestHD 22.12: the mountains of Mjolnir taken for towns; each piece of a building
        // stretched up from its own foot)
        {"horizon_towns_whole_27b54", "3.0.27-beta.54", "view3d.panorama",
         {"The towns on the horizon stand whole, nothing hangs in the sky",
          "Міста на обрії цілі, у небі нічого не висить", "Города на горизонте целые, в небе ничего не висит"},
         {"The 3D view, «Horizon panorama» on. @warp geffen 120 60, Ctrl+Shift+C (the free camera), Space to fly up, "
          "look north: no pieces of a tower and of bridges over the woods. @warp prt_fild09 200 300, up, look "
          "north-east: the airship by the tower of Izlude is of its own shape (it stood upright, like an egg).",
          "3D-режим, «Панорама обрію» увімкнено. @warp geffen 120 60, Ctrl+Shift+C (вільна камера), пробілом угору, "
          "подивіться на північ: над лісом немає шматків вежі та мостів. @warp prt_fild09 200 300, угору, подивіться "
          "на північний схід: дирижабль біля вежі Ізлуда своєї форми (стояв сторчма, мов яйце).",
          "3D-режим, «Панорама горизонта» включена. @warp geffen 120 60, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на север: над лесом нет кусков башни и мостов. @warp prt_fild09 200 300, вверх, "
          "посмотрите на северо-восток: дирижабль у башни Излуда своей формы (стоял торчком, как яйцо)."}},
        // 3.0.27-beta.54 (F110, TestHD 22.12: the smooth side of a cell of ours apart from the straight one by it)
        {"no_light_slits_27b54", "3.0.27-beta.54", "effects.own_ground",
         {"No light slits in the ground by the cliffs", "Біля скель у землі немає світлих щілин",
          "У скал в земле нет светлых щелей"},
         {"The 3D view, «Own ground» on. @warp prt_fild08 187 35, the free camera down to the cliff at the map's "
          "south edge: between the rock and the ground past it no thin light slit (the sky showed through). Look at "
          "the foot of cliffs on other maps too.",
          "3D-режим, «Своя земля» увімкнено. @warp prt_fild08 187 35, вільною камерою вниз до скелі біля південного "
          "краю карти: між скелею й землею за нею немає тонкої світлої щілини (крізь неї просвічувало небо). "
          "Подивіться й на підніжжя скель на інших картах.",
          "3D-режим, «Своя земля» включена. @warp prt_fild08 187 35, свободной камерой вниз к скале у южного края "
          "карты: между скалой и землёй за ней нет тонкой светлой щели (сквозь неё просвечивало небо). Посмотрите и "
          "на подножия скал на других картах."}},
        // 3.0.27-beta.53 (R-XMMV74): the server answers in the player's language since 02.12
        {"mob_search_language_27b53", "3.0.27-beta.53", "interface.minimap",
         {"@mobsearch marks the monsters on the minimap whatever language the server speaks",
          "@mobsearch позначає монстрів на мінікарті, якою б мовою не говорив сервер",
          "@mobsearch отмечает монстров на мини-карте, на каком бы языке ни говорил сервер"},
         {"On prt_fild08 type @mobsearch Poring in the chat: the found ones are dots on the minimap, under it the line "
          "«Poring · their number» with a cross that takes the marks away. The same with the server's language "
          "Ukrainian or Russian. In the chat the server's lines about autoloot and shown experience are short in those "
          "languages too.",
          "На prt_fild08 напишіть у чаті @mobsearch Poring: знайдені стоять крапками на мінікарті, під нею рядок "
          "«Poring · скільки їх» із хрестиком, який прибирає позначки. Те саме, якщо мова сервера українська або "
          "російська. Рядки сервера про автолут і показ досвіду в чаті теж короткі цими мовами.",
          "На prt_fild08 напишите в чате @mobsearch Poring: найденные стоят точками на мини-карте, под ней строка "
          "«Poring · сколько их» с крестиком, который убирает отметки. То же самое, если язык сервера украинский или "
          "русский. Строки сервера об автолуте и показе опыта в чате тоже короткие на этих языках."}},
        // 3.0.27-beta.53 (F108, TestHD 22.12): each map's makers painted it up to its own edge alone
        {"map_seams_soft_27b53", "3.0.27-beta.53", "view3d.near_maps",
         {"Between two maps, no straight line where one ground ends and the other begins",
          "Між двома картами немає прямої лінії, де закінчується одна земля й починається інша",
          "Между двумя картами нет прямой линии, где кончается одна земля и начинается другая"},
         {"The 3D view, «Neighbouring maps up close» on. @warp prt_fild08 187 35, look south: the grass goes over into "
          "the desert's sand raggedly, a few steps wide (it ended by a straight line). Look along the edges of other "
          "fields too.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp prt_fild08 187 35, подивіться на південь: трава переходить "
          "у пісок пустелі нерівно, на кілька кроків завширшки (закінчувалася по прямій). Подивіться і вздовж країв "
          "інших полів.",
          "3D-режим, «Соседние карты рядом» включены. @warp prt_fild08 187 35, посмотрите на юг: трава переходит в "
          "песок пустыни неровно, шириной в несколько шагов (кончалась по прямой). Посмотрите и вдоль краёв "
          "других полей."}},
        // 3.0.27-beta.53 (F107): the same where the land past the edge begins, in its pictures and the painted shadows
        {"land_edge_soft_27b53", "3.0.27-beta.53", "effects.own_ground",
         {"The land past the map's edge begins softly", "Земля за краєм карти починається м'яко",
          "Земля за краем карты начинается мягко"},
         {"The 3D view, «Own ground» on. @warp hu_fild01 200 160, Ctrl+Shift+C (the free camera), Space to fly up, "
          "look north: the rock at the map's edge goes over into the grass past it without a straight line. @warp "
          "ayo_fild02 200 20, look south; @warp xmas 149 300, look north: the painted shadows at the edge die out on "
          "the land past it, not cut off.",
          "3D-режим, «Своя земля» увімкнено. @warp hu_fild01 200 160, Ctrl+Shift+C (вільна камера), пробілом угору, "
          "подивіться на північ: скеля біля краю карти переходить у траву за ним без прямої лінії. @warp ayo_fild02 "
          "200 20, подивіться на південь; @warp xmas 149 300, подивіться на північ: намальовані тіні біля краю карти "
          "сходять нанівець на землі за ним, а не обрізані.",
          "3D-режим, «Своя земля» включена. @warp hu_fild01 200 160, Ctrl+Shift+C (свободная камера), пробелом вверх, "
          "посмотрите на север: скала у края карты переходит в траву за ним без прямой линии. @warp ayo_fild02 200 "
          "20, посмотрите на юг; @warp xmas 149 300, посмотрите на север: нарисованные тени у края карты сходят на "
          "нет на земле за ним, а не обрезаны."}},
        // 3.0.27-beta.53 (F109): the makers' black frame and rim taken for the ground's edge
        {"land_edge_level_27b53", "3.0.27-beta.53", "view3d.near_maps",
         {"The land past the map's edge goes on at its height", "Земля за краєм карти йде на тій самій висоті",
          "Земля за краем карты идёт на той же высоте"},
         {"The 3D view, «Neighbouring maps up close» and «Own ground» on. @warp cmd_fild05 345 374, look north; @warp "
          "cmd_fild03 226 382, look north; @warp um_fild04 370 316, look east (the free camera shows it best): right "
          "past the edge no ditch and no bank along it. @warp ve_fild06 87 265, the free camera to the north edge: "
          "no dark slit and no sea.",
          "3D-режим, «Сусідні карти поруч» і «Своя земля» увімкнено. @warp cmd_fild05 345 374, подивіться на північ; "
          "@warp cmd_fild03 226 382, подивіться на північ; @warp um_fild04 370 316, подивіться на схід (найкраще видно "
          "вільною камерою): одразу за краєм немає ні рову, ні валу вздовж нього. @warp ve_fild06 87 265, вільною "
          "камерою до північного краю: немає ні темної щілини, ні моря.",
          "3D-режим, «Соседние карты рядом» и «Своя земля» включены. @warp cmd_fild05 345 374, посмотрите на север; "
          "@warp cmd_fild03 226 382, посмотрите на север; @warp um_fild04 370 316, посмотрите на восток (лучше всего "
          "видно свободной камерой): сразу за краем нет ни рва, ни вала вдоль него. @warp ve_fild06 87 265, "
          "свободной камерой к северному краю: нет ни тёмной щели, ни моря."}},
        // 3.0.27-beta.53 (F104, F105, TestHD 22.12 in the winter on .52)
        {"winter_edge_27b53", "3.0.27-beta.53", "effects.season",
         {"Winter: the snow goes over the map's edge evenly", "Зима: сніг рівно переходить через край карти",
          "Зима: снег ровно переходит через край карты"},
         {"The 3D view, Alt+O → «Picture» → «Day, night and seasons» → «Season» → «Winter». @warp hu_fild01 200 160, "
          "Ctrl+Shift+C (the free camera), Space to fly up, look north: no thin blue line along the map's edge, no "
          "rectangular steps of snow on the slopes past it. The same at the edges of towns. Then put the season back.",
          "3D-режим, Alt+O → «Картинка» → «День, ніч і пори року» → «Пора року» → «Зима». @warp hu_fild01 200 160, "
          "Ctrl+Shift+C (вільна камера), пробілом угору, подивіться на північ: немає тонкої синьої лінії вздовж краю "
          "карти й прямокутних сходинок снігу на схилах за ним. Те саме на краях міст. Потім поверніть пору року.",
          "3D-режим, Alt+O → «Картинка» → «День, ночь и времена года» → «Время года» → «Зима». @warp hu_fild01 200 "
          "160, Ctrl+Shift+C (свободная камера), пробелом вверх, посмотрите на север: нет тонкой синей линии вдоль "
          "края карты и прямоугольных ступенек снега на склонах за ним. То же самое у краёв городов. Потом верните "
          "время года."}},
        // 3.0.27-beta.52 (F97, F98, F99, TestHD 22.12 on .51: a line across the sea with a darker strip under it, olive
        // strips of land over it): one light and one colour on the sea with a bed under it and without
        {"sea_line_27b52", "3.0.27-beta.52", "view3d.panorama",
         {"No line across the far sea", "Без лінії впоперек далекого моря", "Без линии поперёк далёкого моря"},
         {"The 3D view, «Horizon panorama» on. @warp alb2trea 86 45, Ctrl+Shift+C (the free camera), Space to fly up, "
          "look south: the sea goes on to the sky evenly (a straight line with a darker strip lay across it). @warp "
          "nameless_n 160 166, look north: no thin olive strip over the sea. @warp tur_dun01 159 40, look south: "
          "the far sea is of the same colour as the near one.",
          "3D-режим, «Панорама обрію» увімкнено. @warp alb2trea 86 45, Ctrl+Shift+C (вільна камера), пробілом угору, "
          "подивіться на південь: море рівно тягнеться до неба (впоперек лежала пряма лінія з темнішою смугою). "
          "@warp nameless_n 160 166, подивіться на північ: над морем немає тонкої оливкової смуги. @warp tur_dun01 "
          "159 40, подивіться на південь: далеке море того самого кольору, що й близьке.",
          "3D-режим, «Панорама горизонта» включена. @warp alb2trea 86 45, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на юг: море ровно идёт до неба (поперёк лежала прямая линия с более тёмной полосой). "
          "@warp nameless_n 160 166, посмотрите на север: над морем нет тонкой оливковой полосы. @warp tur_dun01 "
          "159 40, посмотрите на юг: далёкое море того же цвета, что и близкое."}},
        // 3.0.27-beta.52 (F96, TestHD 22.12: the painted land paler than the drawn land it goes on from, by night most)
        {"far_land_hours_27b52", "3.0.27-beta.52", "view3d.panorama",
         {"The land on the horizon in the same light as the land near by, at every hour",
          "Земля на обрії в тому самому світлі, що й поруч, у будь-яку годину",
          "Земля на горизонте в том же свете, что и рядом, в любой час"},
         {"The 3D view, «Horizon panorama» on. @warp ra_fild02 130 236, the free camera up, look west. Alt+O → "
          "«Picture» → «Day, night and seasons»: «Clock» → «Day 13:00», «Sunset 18:30», «Night 0:00», «Deep night "
          "3:00» in turn: the sand on the horizon goes on from the sand before it, without a pale band between "
          "them. Then put «Clock» back.",
          "3D-режим, «Панорама обрію» увімкнено. @warp ra_fild02 130 236, вільною камерою вгору, подивіться на захід. "
          "Alt+O → «Картинка» → «День, ніч і пори року»: «Годинник» → по черзі «День 13:00», «Захід 18:30», «Ніч "
          "0:00», «Глибока ніч 3:00»: пісок на обрії продовжує пісок перед ним, без блідої смуги між ними. "
          "Потім поверніть «Годинник».",
          "3D-режим, «Панорама горизонта» включена. @warp ra_fild02 130 236, свободной камерой вверх, посмотрите на "
          "запад. Alt+O → «Картинка» → «День, ночь и времена года»: «Часы» → по очереди «День 13:00», "
          "«Закат 18:30», «Ночь 0:00», «Глубокая ночь 3:00»: песок на горизонте продолжает песок перед "
          "ним, без бледной полосы между ними. Потом верните «Часы»."}},
        // 3.0.27-beta.52 (F101, F102, TestHD 22.12: the light on a pond's shallow bed a grid of dots, the moon's beams
        // a lattice of light tiles out to the horizon)
        {"light_no_grid_27b52", "3.0.27-beta.52", "effects.water",
         {"No regular grid in the light on the water and by the moon",
          "Світло на воді та місячні плями без рівної сітки",
          "Свет на воде и лунные пятна без ровной сетки"},
         {"The 3D view. @warp yuno_fild11 63 76 by day, look at the pond's shallows: the sun's light on the bed is a "
          "living net of lines, not rows of the same dots. Then «Clock» → «Night 0:00», the free camera up over @warp "
          "alb2trea 86 45: the moonlight lies on the sea and the land in patches no two alike, thinning out far off "
          "(rows of light tiles went to the horizon). Then put «Clock» back.",
          "3D-режим. Удень @warp yuno_fild11 63 76, подивіться на мілину ставка: сонячне світло на дні — жива сітка "
          "ліній, а не ряди однакових крапок. Потім «Годинник» → «Ніч 0:00», вільною камерою вгору над @warp alb2trea "
          "86 45: місячне світло лежить на морі й землі неоднаковими плямами, що вдалині зникають (до обрію йшли ряди "
          "світлих плиток). Потім поверніть «Годинник».",
          "3D-режим. Днём @warp yuno_fild11 63 76, посмотрите на мелководье пруда: солнечный свет на дне — живая сеть "
          "линий, а не ряды одинаковых точек. Потом «Часы» → «Ночь 0:00», свободной камерой вверх над @warp alb2trea "
          "86 45: лунный свет лежит на море и земле неодинаковыми пятнами, которые вдали пропадают (до горизонта шли "
          "ряды светлых плиток). Потом верните «Часы»."}},
        // 3.0.27-beta.52 (F100, TestHD 22.12 in the winter: the neighbours' cliffs taken for roofs, snowed facet by
        // facet in hard triangles)
        {"winter_far_cliffs_27b52", "3.0.27-beta.52", "effects.season_roofs",
         {"Winter: the neighbouring maps' cliffs under soft snow too",
          "Зима: скелі сусідніх карт теж під м'яким снігом", "Зима: скалы соседних карт тоже под мягким снегом"},
         {"Alt+O → «Picture» → «Day, night and seasons»: «Season» → «Winter», «White roofs» on. The 3D view. @warp "
          "yuno_fild04 352 231, the free camera up, look north-east at the cliffs past the map's edge: ragged snow on "
          "the ledges and bare rock between, no hard-edged white triangles. The roofs and the trees' crowns of the "
          "neighbouring maps stay white. Then put «Season» back.",
          "Alt+O → «Картинка» → «День, ніч і пори року»: «Пора року» → «Зима», «Білі дахи» увімкнено. 3D-режим. @warp "
          "yuno_fild04 352 231, вільною камерою вгору, подивіться на північний схід, на скелі за краєм карти: "
          "нерівний сніг на уступах і голий камінь між ними, без різких білих трикутників. Дахи й крони дерев "
          "сусідніх карт лишаються білими. Потім поверніть «Пору року».",
          "Alt+O → «Картинка» → «День, ночь и времена года»: «Время года» → «Зима», «Белые крыши» включены. 3D-режим. "
          "@warp yuno_fild04 352 231, свободной камерой вверх, посмотрите на северо-восток, на скалы за краем карты: "
          "неровный снег на уступах и голый камень между ними, без резких белых треугольников. Крыши и кроны "
          "деревьев соседних карт остаются белыми. Потом верните «Время года»."}},
        // 3.0.27-beta.52 (F103, TestHD 22.12: a tilted plate of hu_fild02's pool, of ice in the winter, over the
        // chasm's end)
        {"no_water_plate_27b52", "3.0.27-beta.52", "view3d.near_maps",
         {"No plate of water in the air by Thanatos Tower", "Без плити води в повітрі біля вежі Танатоса",
          "Без плиты воды в воздухе у башни Танатоса"},
         {"«Neighbouring maps up close» on, the 3D view. @warp hu_fild01 200 160, the free camera up, fly north to the "
          "end of the black chasm and look along it: its side is bare rock and grass (a tilted blue plate of the next "
          "map's stream hung there).",
          "«Сусідні карти поруч» увімкнено, 3D-режим. @warp hu_fild01 200 160, вільною камерою вгору, летіть на "
          "північ до кінця чорного провалля й подивіться вздовж нього: його схил — камінь і трава (там висіла "
          "похила блакитна плита струмка сусідньої карти).",
          "«Соседние карты рядом» включены, 3D-режим. @warp hu_fild01 200 160, свободной камерой вверх, летите на "
          "север до конца чёрной пропасти и посмотрите вдоль неё: её склон — камень и трава (там висела наклонная "
          "голубая плита ручья соседней карты)."}},
        // 3.0.27-beta.51 (F85, TestHD 22.12: a bright teal line under the sky, a darker strip and an olive one before
        // it over the sea; a pale band over Rachel's sand): the painted horizon in the maps' own water, light, ground
        {"sea_horizon_27b51", "3.0.27-beta.51", "view3d.panorama",
         {"The sea in one colour to the very sky",
          "Море одного кольору аж до неба",
          "Море одного цвета до самого неба"},
         {"The 3D view, «Horizon panorama» on. @warp nameless_n 160 166, then @warp alb2trea 86 45, Ctrl+Shift+C "
          "(the free camera), Space to fly up, look round: the sea goes on to the sky in its own colour, with no "
          "bright teal line under the sky and no darker or olive strip before it. @warp ra_fild02 130 236, look "
          "west: the land on the horizon is sand too (a pale band lay there). The first time on each map its "
          "horizon is drawn anew, this takes a moment.",
          "3D-режим, «Панорама обрію» увімкнено. @warp nameless_n 160 166, потім @warp alb2trea 86 45, "
          "Ctrl+Shift+C (вільна камера), пробілом угору, роззирніться: море тягнеться до неба одним своїм "
          "кольором, без яскравої бірюзової лінії під небом і без темнішої чи оливкової смуги перед нею. @warp "
          "ra_fild02 130 236, подивіться на захід: земля на обрії теж піщана (там лежала бліда смуга). Першого "
          "разу на кожній карті обрій малюється наново, це забирає мить.",
          "3D-режим, «Панорама горизонта» включена. @warp nameless_n 160 166, потом @warp alb2trea 86 45, "
          "Ctrl+Shift+C (свободная камера), пробелом вверх, осмотритесь: море идёт до неба одним своим цветом, "
          "без яркой бирюзовой линии под небом и без более тёмной или оливковой полосы перед ней. @warp ra_fild02 "
          "130 236, посмотрите на запад: земля на горизонте тоже песчаная (там лежала бледная полоса). В первый "
          "раз на каждой карте горизонт рисуется заново, это занимает мгновение."}},
        // 3.0.27-beta.51 (F87, F95, TestHD 22.12 in the winter: the snow on cliffs in hard-edged triangles, stripes far
        // off, a grey «road» snow over the whole of stony lands, cut straight along the map's edge)
        {"winter_rocks_27b51", "3.0.27-beta.51", "effects.season",
         {"Winter: soft snow on the rocks, the black chasms stay black",
          "Зима: м'який сніг на скелях, чорні провалля лишаються чорними",
          "Зима: мягкий снег на скалах, чёрные пропасти остаются чёрными"},
         {"Alt+O → «Picture» → «Day, night and seasons»: «Season» → «Winter». The 3D view, the free camera up. "
          "@warp mjolnir_09 365 347, look south-west at the river's cliffs: the snow lies on the ledges in soft "
          "patches, without hard triangles. @warp yuno_fild04 352 231, look east: the chasm is black to its "
          "bottom, the stony ground is white, with no grey all over it and no straight line along the map's edge; "
          "the far slopes have no fine stripes. Then put «Season» back.",
          "Alt+O → «Картинка» → «День, ніч і пори року»: «Пора року» → «Зима». 3D-режим, вільною камерою вгору. "
          "@warp mjolnir_09 365 347, подивіться на південний захід, на скелі біля річки: сніг лежить на уступах "
          "м'якими плямами, без різких трикутників. @warp yuno_fild04 352 231, подивіться на схід: провалля чорне "
          "до дна, кам'яниста земля біла, без сірого нальоту по всьому полю й без прямої лінії вздовж краю карти; "
          "на далеких схилах немає дрібних смуг. Потім поверніть «Пору року».",
          "Alt+O → «Картинка» → «День, ночь и времена года»: «Время года» → «Зима». 3D-режим, свободной камерой "
          "вверх. @warp mjolnir_09 365 347, посмотрите на юго-запад, на скалы у реки: снег лежит на уступах "
          "мягкими пятнами, без резких треугольников. @warp yuno_fild04 352 231, посмотрите на восток: пропасть "
          "чёрная до дна, каменистая земля белая, без серого налёта по всему полю и без прямой линии вдоль края "
          "карты; на дальних склонах нет мелких полос. Потом верните «Время года»."}},
        // 3.0.27-beta.51 (F93, F94, both from .50: the crowns of the neighbours' trees without their trunks; a hard
        // black edge between two neighbours by a chasm opened at its end)
        {"neighbours_whole_27b51", "3.0.27-beta.51", "view3d.near_maps",
         {"The neighbouring maps: trees on their trunks, no hard black edge between two of them",
          "Сусідні карти: дерева на стовбурах, без різкої чорної межі між двома з них",
          "Соседние карты: деревья на стволах, без резкой чёрной границы между двумя из них"},
         {"«Neighbouring maps up close» on, the 3D view. @warp yuno_fild11 63 76, the free camera up, look west "
          "and south over the sea: the trees of the Einbroch field stand on their trunks (in 3.0.27-beta.50 the "
          "crowns hung in the air). Then look north: where two neighbouring maps meet by the gorge, their ground "
          "fades into its black softly (a hard black edge stood there).",
          "«Сусідні карти поруч» увімкнено, 3D-режим. @warp yuno_fild11 63 76, вільною камерою вгору, подивіться "
          "над морем на захід і південь: дерева поля Ейнброха стоять на стовбурах (у 3.0.27-beta.50 крони висіли "
          "в повітрі). Потім подивіться на північ: там, де дві сусідні карти сходяться біля ущелини, їхня земля "
          "плавно переходить у чорноту (стояла різка чорна межа).",
          "«Соседние карты рядом» включены, 3D-режим. @warp yuno_fild11 63 76, свободной камерой вверх, "
          "посмотрите над морем на запад и юг: деревья поля Эйнброха стоят на стволах (в 3.0.27-beta.50 кроны "
          "висели в воздухе). Потом посмотрите на север: там, где две соседние карты сходятся у ущелья, их земля "
          "плавно переходит в черноту (стояла резкая чёрная граница)."}},
        // 3.0.27-beta.51 (F92, TestHD 22.12: the top of the morning mist a level line across the mountains by
        // hu_fild01)
        {"mist_top_27b51", "3.0.27-beta.51", "effects.morning_fog",
         {"The morning fog fades upwards, no straight line across the mountains",
          "Ранковий туман угорі тане, без рівної лінії впоперек гір",
          "Утренний туман вверху тает, без ровной линии поперёк гор"},
         {"Alt+O → «Picture» → «Day, night and seasons»: «Clock» → «Dawn 6:30». The 3D view. @warp hu_fild01 200 "
          "160, the free camera up, look north at the mountains round Thanatos Tower: the fog lies below and "
          "thins out upwards, with no level line across the slopes. Then put «Clock» back.",
          "Alt+O → «Картинка» → «День, ніч і пори року»: «Годинник» → «Світанок 6:30». 3D-режим. @warp hu_fild01 "
          "200 160, вільною камерою вгору, подивіться на північ, на гори довкола вежі Танатоса: туман лежить "
          "унизу й плавно тане догори, без рівної лінії впоперек схилів. Потім поверніть «Годинник».",
          "Alt+O → «Картинка» → «День, ночь и времена года»: «Часы» → «Рассвет 6:30». 3D-режим. @warp hu_fild01 "
          "200 160, свободной камерой вверх, посмотрите на север, на горы вокруг башни Танатоса: туман лежит "
          "внизу и плавно тает кверху, без ровной линии поперёк склонов. Потом верните «Часы»."}},
        // 3.0.27-beta.50 (F88, F90, TestHD 22.12 on .49: a black slab across the end of the chasms by the map's edge -
        // the makers' frame a cell or two wide at its own height; El Mes Gorge to be lidded over by F82's pictures)
        {"chasm_ends_27b50", "3.0.27-beta.50", "effects.own_ground",
         {"The chasms open to the map's edge, no black slab across their end",
          "Провалля відкриті до краю карти, без чорної плити впоперек",
          "Пропасти открыты до края карты, без чёрной плиты поперёк"},
         {"The 3D view. @warp lhz_fild03 98 105, Ctrl+Shift+C (the free camera), Space to fly up, look south: the "
          "chasm's floor goes on to the map's very edge (a black wall with streaks stood across it). The same from "
          "@warp hu_fild01 200 160 to the north. @warp yuno_fild07 230 180, fly up: the gorge round the island is "
          "black to its bottom, as in the game's own view.",
          "3D-режим. @warp lhz_fild03 98 105, Ctrl+Shift+C (вільна камера), пробілом угору, подивіться на південь: "
          "дно провалля тягнеться до самого краю карти (там упоперек стояла чорна стіна з патьоками). Так само з "
          "@warp hu_fild01 200 160 на північ. @warp yuno_fild07 230 180, злетіть угору: ущелина довкола острова чорна "
          "до дна, як у звичайному вигляді гри.",
          "3D-режим. @warp lhz_fild03 98 105, Ctrl+Shift+C (свободная камера), пробелом вверх, посмотрите на юг: дно "
          "пропасти идёт до самого края карты (там поперёк стояла чёрная стена с потёками). Так же с @warp hu_fild01 "
          "200 160 на север. @warp yuno_fild07 230 180, взлетите: ущелье вокруг острова чёрное до дна, как в обычном "
          "виде игры."}},
        // 3.0.27-beta.50 (F82, TestHD 22.12: a stone grid along ein_fild01's north edge - the lids over the makers'
        // filler in a cliff's crest picture laid side by side)
        {"no_stone_grid_27b50", "3.0.27-beta.50", "effects.own_ground",
         {"No stone grid along the maps' edges", "Без кам'яної сітки вздовж країв карт",
          "Без каменной сетки вдоль краёв карт"},
         {"The 3D view. @warp ein_fild01 124 322, the free camera up, look north along the map's edge: plain sand or "
          "grass there, not one row of the same stone squares after another. The same to the south from @warp "
          "lhz_fild03 98 105.",
          "3D-режим. @warp ein_fild01 124 322, вільною камерою вгору, подивіться на північ уздовж краю карти: там "
          "рівний пісок або трава, а не ряди однакових кам'яних квадратів. Так само на південь з @warp lhz_fild03 98 "
          "105.",
          "3D-режим. @warp ein_fild01 124 322, свободной камерой вверх, посмотрите на север вдоль края карты: там "
          "ровный песок или трава, а не ряды одинаковых каменных квадратов. Так же на юг с @warp lhz_fild03 98 105."}},
        // 3.0.27-beta.50 (F89, TestHD 22.12: dark squares over the sea by Juno - the pillars of ein_fild10's pier, its
        // deck of small models drawn one in eight)
        {"far_pier_whole_27b50", "3.0.27-beta.50", "view3d.near_maps",
         {"The neighbouring map's pier whole, its trees with their crowns",
          "Пірс сусідньої карти цілий, дерева з кронами", "Пирс соседней карты целый, деревья с кронами"},
         {"«Neighbouring maps up close» on, the 3D view. @warp yuno_fild11 63 76, the free camera up, look west and "
          "south over the sea: the steel pier of the Einbroch field stands there with its deck and rails (only some "
          "of its pillars were drawn). The trees of the neighbouring maps have their crowns.",
          "«Сусідні карти поруч» увімкнено, 3D-режим. @warp yuno_fild11 63 76, вільною камерою вгору, подивіться над "
          "морем на захід і південь: там стоїть сталевий пірс поля Ейнброха з настилом і поручнями (малювалися лише "
          "деякі його опори). Дерева сусідніх карт мають крони.",
          "«Соседние карты рядом» включены, 3D-режим. @warp yuno_fild11 63 76, свободной камерой вверх, посмотрите "
          "над морем на запад и юг: там стоит стальной пирс поля Эйнброха с настилом и поручнями (рисовались только "
          "некоторые его опоры). У деревьев соседних карт есть кроны."}},
        // 3.0.27-beta.50 (R-B3ECCR: the homunculus, the pet, the broken gear, the spheres of the character before on
        // the next one of the account)
        {"another_character_27b50", "3.0.27-beta.50", "",
         {"Another character of the account starts with nothing of the last one",
          "Інший персонаж акаунта не бачить нічого від попереднього",
          "Другой персонаж аккаунта не видит ничего от предыдущего"},
         {"Enter with a character that has a homunculus, a pet, a party or broken gear. Then Esc, «Character Select» "
          "and enter with another one: none of it stays on the screen - no homunculus, pet, broken gear, spirit "
          "spheres, the times of buffs, the party's list, the hunt's numbers.",
          "Увійдіть персонажем, у якого є гомункул, улюбленець, група або зламане спорядження. Потім Esc, «Character "
          "Select» і вхід іншим персонажем: на екрані не лишається нічого від першого — ні гомункула, ні улюбленця, "
          "ні зламаних речей, ні сфер духу, ні часу бафів, ні списку групи, ні лічильників полювання.",
          "Войдите персонажем, у которого есть гомункул, питомец, группа или сломанное снаряжение. Потом Esc, "
          "«Character Select» и вход другим персонажем: на экране не остаётся ничего от первого — ни гомункула, ни "
          "питомца, ни сломанных вещей, ни сфер духа, ни времени баффов, ни списка группы, ни счётчиков охоты."}},
        // 3.0.27-beta.49 (F83, TestHD 22.12 on .48: the neighbours' part of the black canyon by Juno in a stone tile,
        // an orange floor by ra_fild07 and ra_fild11 - 30 surroundings, 217 thousand cells: an old rule for a river's
        // bed dressed the chasms)
        {"chasms_black_27b49", "3.0.27-beta.49", "effects.own_ground",
         {"The chasms black again on the neighbouring maps too", "Провалля знову чорні й на сусідніх картах",
          "Пропасти снова чёрные и на соседних картах"},
         {"The 3D view, «Neighbouring maps up close» on. @warp yuno_fild04 352 231, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look east: the canyon is black on past the edge (3.0.27-beta.48 laid stone and sand over "
          "it). The same from @warp ra_fild07 146 100 to the west and from @warp hu_fild01 200 160 to the north. From "
          "@warp yuno_fild04 237 289 to the north: the paving fades into the black, no straight line across.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp yuno_fild04 352 231, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на схід: каньйон чорний і за краєм карти (у 3.0.27-beta.48 на ньому лежали "
          "камінь і пісок). Так само з @warp ra_fild07 146 100 на захід і з @warp hu_fild01 200 160 на північ. З "
          "@warp yuno_fild04 237 289 на північ: бруківка плавно зникає в чорноті, без прямої лінії впоперек.",
          "3D-режим, «Соседние карты рядом» включены. @warp yuno_fild04 352 231, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на восток: каньон чёрный и за краем карты (в 3.0.27-beta.48 на нём лежали "
          "камень и песок). Так же с @warp ra_fild07 146 100 на запад и с @warp hu_fild01 200 160 на север. С "
          "@warp yuno_fild04 237 289 на север: мостовая плавно исчезает в черноте, без прямой линии поперёк."}},
        // 3.0.27-beta.49 (F81, F86: a light strip across the mouths of the chasms painted black by their surfaces'
        // colours, the land past the edge a quarter darker than the field's sand by that paint)
        {"od_canyon_27b49", "3.0.27-beta.49", "effects.own_ground",
         {"Od Canyon: one chasm to the map's edge, the land past it as bright as the field",
          "Каньйон Од: одне провалля до краю карти, земля за ним така ж світла, як поле",
          "Каньон Од: одна пропасть до края карты, земля за ним такая же светлая, как поле"},
         {"The 3D view. @warp ra_fild02 130 236, the free camera up, look west and north: the black goes on to the "
          "map's edge and fades into the land past it (a light strip lay across it there), and that land has the "
          "colour of the field's own sand (it was a quarter darker). The same to the north from @warp ein_fild01 124 "
          "322 and to the north-west from @warp ra_fild11 27 314.",
          "3D-режим. @warp ra_fild02 130 236, вільною камерою вгору, подивіться на захід і північ: чорнота тягнеться "
          "до краю карти й плавно переходить у землю за ним (там упоперек лежала світла смуга), а сама земля має "
          "колір піску цього поля (була на чверть темніша). Так само на північ з @warp ein_fild01 124 322 і на "
          "північний захід з @warp ra_fild11 27 314.",
          "3D-режим. @warp ra_fild02 130 236, свободной камерой вверх, посмотрите на запад и север: чернота идёт до "
          "края карты и плавно переходит в землю за ним (там поперёк лежала светлая полоса), а сама земля цвета "
          "песка этого поля (была на четверть темнее). Так же на север с @warp ein_fild01 124 322 и на северо-запад с "
          "@warp ra_fild11 27 314."}},
        // 3.0.27-beta.49 (F84, TestHD 22.12: a thin black line in the air over the sea round nameless_n - the walls of
        // its makers' frame)
        {"no_black_line_27b49", "3.0.27-beta.49", "effects.own_ground",
         {"No thin black line over the sea round a lone island", "Без тонкої чорної лінії над морем довкола острова",
          "Без тонкой чёрной линии над морем вокруг острова"},
         {"The 3D view. @warp nameless_n 160 166, the free camera up over the island, look round: nothing but the sea "
          "out to the horizon, no thin black line over it where the map ends. The same on @warp odin_tem03 225 175.",
          "3D-режим. @warp nameless_n 160 166, вільною камерою вгору над островом, роззирніться: лише море до обрію, "
          "без тонкої чорної лінії над ним там, де закінчується карта. Так само на @warp odin_tem03 225 175.",
          "3D-режим. @warp nameless_n 160 166, свободной камерой вверх над островом, осмотритесь: только море до "
          "горизонта, без тонкой чёрной линии над ним там, где кончается карта. Так же на @warp odin_tem03 225 175."}},
        // 3.0.27-beta.48 (F70, F73-F75, F79, TestHD 22.12: a light floor of land in the middle of nif_fild02's black
        // chasms, a straight cut at the map's edge; the canyon by Juno black on yuno_fild04 alone, lidded on the three
        // maps it goes on over)
        {"chasms_whole_27b48", "3.0.27-beta.48", "effects.own_ground",
         {"The black chasms whole, on over the maps' edges", "Чорні провалля цілі й тягнуться через край карти",
          "Чёрные пропасти целые и идут через край карты"},
         {"The 3D view, «Neighbouring maps up close» on. @warp yuno_fild04 352 231, Ctrl+Shift+C (the free camera), "
          "Space to fly up, look north-east: the black canyon goes on over the edges in one piece, with no light "
          "patches of ground in it. @warp nif_fild02 277 210, then @warp ra_fild10 198 213, fly up: the chasms are "
          "black to the bottom, and where one comes to the map's edge its black fades into the land past it.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp yuno_fild04 352 231, Ctrl+Shift+C (вільна камера), "
          "пробілом угору, подивіться на північний схід: чорний каньйон тягнеться через краї карт одним цілим, без "
          "світлих клаптів землі в ньому. @warp nif_fild02 277 210, потім @warp ra_fild10 198 213, злетіть угору: "
          "провалля чорні до дна, а біля краю карти чорнота плавно переходить у землю за ним.",
          "3D-режим, «Соседние карты рядом» включены. @warp yuno_fild04 352 231, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх, посмотрите на северо-восток: чёрный каньон идёт через края карт одним целым, без светлых "
          "клочков земли в нём. @warp nif_fild02 277 210, потом @warp ra_fild10 198 213, взлетите: пропасти чёрные "
          "до дна, а у края карты чернота плавно переходит в землю за ним."}},
        // 3.0.27-beta.48 (F77, TestHD 22.12: a black sky over ra_temple's garden, no neighbours round it)
        {"open_sky_maps_27b48", "3.0.27-beta.48", "view3d.near_maps",
         {"The sky and the surroundings where there was only black", "Небо й околиці там, де була сама чорнота",
          "Небо и окрестности там, где была одна чернота"},
         {"The 3D view. @warp ra_temple 197 37 (the temple's garden), @warp moc_ruins 80 160, @warp tur_dun01 159 40, "
          "@warp aru_gld 160 160, @warp nameless_n 160 164: each has the sky (it was black) and the land or the sea "
          "round it, and the sounds have no echo of a cave.",
          "3D-режим. @warp ra_temple 197 37 (сад храму), @warp moc_ruins 80 160, @warp tur_dun01 159 40, @warp aru_gld "
          "160 160, @warp nameless_n 160 164: скрізь є небо (було чорне), довкола земля або море, а звуки без відлуння "
          "печери.",
          "3D-режим. @warp ra_temple 197 37 (сад храма), @warp moc_ruins 80 160, @warp tur_dun01 159 40, @warp aru_gld "
          "160 160, @warp nameless_n 160 164: везде есть небо (было чёрное), вокруг земля или море, а звуки без эха "
          "пещеры."}},
        // 3.0.27-beta.48 (F76, TestHD 22.12: an olive strip of land on the horizon over the open sea by alb2trea)
        {"sea_horizon_27b48", "3.0.27-beta.48", "view3d.panorama",
         {"The horizon by the sea: water, no brown strip of land", "Обрій біля моря: вода, без бурої смуги землі",
          "Горизонт у моря: вода, без бурой полосы земли"},
         {"The 3D view, «Horizon panorama» on. @warp alb2trea 86 45, then @warp izlude 128 114, look round over the "
          "open sea: the water goes to the horizon, with no brown or olive strip of land where the world map has the "
          "sea. The first time on each map its horizon is drawn anew, this takes a moment.",
          "3D-режим, «Панорама обрію» увімкнено. @warp alb2trea 86 45, потім @warp izlude 128 114, роззирніться над "
          "відкритим морем: вода йде до обрію, без бурої чи оливкової смуги землі там, де на карті світу море. Першого "
          "разу на кожній карті обрій малюється наново, це забирає мить.",
          "3D-режим, «Панорама горизонта» включена. @warp alb2trea 86 45, потом @warp izlude 128 114, осмотритесь над "
          "открытым морем: вода идёт до горизонта, без бурой или оливковой полосы земли там, где на карте мира море. "
          "В первый раз на каждой карте горизонт рисуется заново, это занимает мгновение."}},
        // 3.0.27-beta.48 (F78, the log of 22.12: a town's neighbours read twice in winter - the garlands are wanted
        // from the town's own objects on -, the first map of a run twice too)
        {"surroundings_sooner_27b48", "3.0.27-beta.48", "view3d.near_maps",
         {"A town's surroundings come some seconds sooner", "Околиці міста з'являються на кілька секунд раніше",
          "Окрестности города появляются на несколько секунд раньше"},
         {"The 3D view. @warp rachel 134 225, then @warp izlude 128 114, look past the town's edge: the neighbouring "
          "maps come in once and stay (they came in, then were read again). After entering the game the first map's "
          "surroundings come sooner too.",
          "3D-режим. @warp rachel 134 225, потім @warp izlude 128 114, подивіться за край міста: сусідні карти "
          "з'являються один раз і лишаються (вони з'являлися, а потім читалися вдруге). Після входу в гру околиці "
          "першої карти теж з'являються раніше.",
          "3D-режим. @warp rachel 134 225, потом @warp izlude 128 114, посмотрите за край города: соседние карты "
          "появляются один раз и остаются (они появлялись, а потом читались второй раз). После входа в игру "
          "окрестности первой карты тоже появляются раньше."}},
        // 3.0.27-beta.47 (F60-F64, F67, TestHD 22.12: the neighbours' ground each cell flat in one light, without its
        // makers' own colours, light bands along the grid by the seams; a dark pit past cmd_fild08's north edge)
        {"near_ground_light_27b47", "3.0.27-beta.47", "view3d.near_maps",
         {"The neighbouring maps' ground in its own colours, lit as in the game",
          "Земля сусідніх карт у власних кольорах, освітлена як у грі",
          "Земля соседних карт в своих цветах, освещена как в игре"},
         {"«Neighbouring maps up close» on, the 3D view. @warp gef_fild01 20 105 (its west edge), then @warp "
          "gef_fild10 26 207: the slopes past the edge go on in the same light, without light or dark bands along the "
          "grid. @warp prt_fild02 370 203, look east, then walk over to that map: its ground has the same colours "
          "seen from either side. @warp cmd_fild08 271 353, look north: no dark pit by the cliff past the edge.",
          "«Сусідні карти поруч» увімкнено, 3D-режим. @warp gef_fild01 20 105 (західний край), потім @warp gef_fild10 "
          "26 207: схили за краєм освітлені так само, без світлих чи темних смуг уздовж клітинок. @warp prt_fild02 "
          "370 203, подивіться на схід, потім перейдіть на ту карту: її земля має ті самі кольори з обох боків. @warp "
          "cmd_fild08 271 353, подивіться на північ: біля скелі за краєм немає темної ями.",
          "«Соседние карты рядом» включены, 3D-режим. @warp gef_fild01 20 105 (западный край), потом @warp gef_fild10 "
          "26 207: склоны за краем освещены так же, без светлых и тёмных полос вдоль клеток. @warp prt_fild02 370 "
          "203, посмотрите на восток, потом перейдите на ту карту: у её земли те же цвета с обеих сторон. @warp "
          "cmd_fild08 271 353, посмотрите на север: у скалы за краем нет тёмной ямы."}},
        // 3.0.27-beta.47 (F66, F68, F69: a black slit a cell wide along the outer edge of 58 rings' neighbours; the
        // makers' black rim along their filler; cmd_fild08's gorge ended in a black rectangle)
        {"no_black_edges_27b47", "3.0.27-beta.47", "effects.own_ground",
         {"No black slits or bands along the maps' edges",
          "Без чорних щілин і смуг уздовж країв карт",
          "Без чёрных щелей и полос вдоль краёв карт"},
         {"The 3D view. @warp mjolnir_09 365 347, look north-east, Ctrl+Shift+C (the free camera), Space to fly up: no "
          "black slit a cell wide along the far edge of the neighbouring maps; the same from @warp mjolnir_09 87 47 to "
          "the south-west. @warp cmd_fild08 194 27, look south and fly up: the bed of the gorge goes on over the edge "
          "(it ended in a black rectangle).",
          "3D-режим. @warp mjolnir_09 365 347, подивіться на північний схід, Ctrl+Shift+C (вільна камера), пробілом "
          "угору: уздовж дальнього краю сусідніх карт немає чорної щілини в клітинку завширшки; так само з @warp "
          "mjolnir_09 87 47 на південний захід. @warp cmd_fild08 194 27, подивіться на південь і злетіть угору: дно "
          "ущелини йде далі за край (воно обривалося чорним прямокутником).",
          "3D-режим. @warp mjolnir_09 365 347, посмотрите на северо-восток, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх: вдоль дальнего края соседних карт нет чёрной щели в клетку шириной; то же с @warp mjolnir_09 87 47 "
          "на юго-запад. @warp cmd_fild08 194 27, посмотрите на юг и взлетите: дно ущелья идёт дальше за край (оно "
          "обрывалось чёрным прямоугольником)."}},
        // 3.0.27-beta.47 (F53, TestHD 22.12: over the horizon west of ein_fild04 and north of Rachel slabs of rock hung
        // in the air; on the sea's maps the eye of the painted horizon stood under the water)
        {"horizon_on_the_ground_27b47", "3.0.27-beta.47", "view3d.panorama",
         {"The horizon: no mountains hanging in the air, the sea under it",
          "Обрій: гори не висять у повітрі, море лежить під ним",
          "Горизонт: горы не висят в воздухе, море лежит под ним"},
         {"The 3D view, «Horizon panorama» on. @warp ein_fild04 15 205, look west, then @warp rachel 150 249, look "
          "north: the far mountains stand on the ground (slabs of rock hung in the air there). @warp alb2trea 86 45, "
          "look round: the sea goes to the horizon and the mainland stands on its shore (the sea stood over the "
          "horizon as a band). The first time on each map its horizon is drawn anew, this takes a moment.",
          "3D-режим, «Панорама обрію» увімкнено. @warp ein_fild04 15 205, подивіться на захід, потім @warp rachel 150 "
          "249, подивіться на північ: далекі гори стоять на землі (там у повітрі висіли брили скель). @warp alb2trea "
          "86 45, роззирніться: море йде до обрію, материк стоїть на березі (море стояло смугою над обрієм). Першого "
          "разу на кожній карті обрій малюється наново, це забирає мить.",
          "3D-режим, «Панорама горизонта» включена. @warp ein_fild04 15 205, посмотрите на запад, потом @warp rachel "
          "150 249, посмотрите на север: дальние горы стоят на земле (там в воздухе висели глыбы скал). @warp "
          "alb2trea 86 45, осмотритесь: море идёт до горизонта, материк стоит на берегу (море стояло полосой над "
          "горизонтом). В первый раз на каждой карте горизонт рисуется заново, это занимает мгновение."}},
        // 3.0.27-beta.40 (R-K26PHC: several game windows - a sniper back from the character selection came in with the
        // priest's skills of the other window): the character's own bar put again at every entry
        {"hotbar_own_bar_again_27b40", "3.0.27-beta.40", "",
         {"F-row: back from the character selection with its own skills (two windows)",
          "F-ряд: після вибору персонажа — зі своїми навичками (два вікна)",
          "F-ряд: после выбора персонажа — со своими навыками (два окна)"},
         {"Two game windows, two characters with different skills on the F-row: A in the first window, B in the "
          "second. In the first window Esc → «Character select», enter with A again: the F-row has A's own skills, not "
          "B's. The same with B in the second window.",
          "Два вікна гри, два персонажі з різними навичками на F-ряду: A в першому вікні, B у другому. У першому вікні "
          "Esc → «Вибір персонажа», зайдіть знову за A: на F-ряду навички A, не B. Так само з B у другому вікні.",
          "Два окна игры, два персонажа с разными навыками на F-ряду: A в первом окне, B во втором. В первом окне "
          "Esc → «Выбор персонажа», зайдите снова за A: на F-ряду навыки A, не B. То же с B во втором окне."}},
        // 3.0.27-beta.40 (R-UBKY32: the computer asleep 13 min 24 s before the drop): no report of a drop after a sleep
        {"net_no_report_after_sleep_27b40", "3.0.27-beta.40", "report.disconnects",
         {"The computer slept: the dropped connection sends no report", "Комп'ютер спав: обрив без звіту",
          "Компьютер спал: обрыв без отчёта"},
         {"In the game, put the computer to sleep for two minutes or longer, then wake it: the game says the connection "
          "was lost - and no new «disconnect» report from this computer comes to the site.",
          "У грі переведіть комп'ютер у сплячий режим на дві хвилини чи довше, потім розбудіть: гра скаже, що "
          "з'єднання втрачено, — і нового звіту «обрив» з цього комп'ютера на сайт не приходить.",
          "В игре переведите компьютер в спящий режим на две минуты или дольше, потом разбудите: игра скажет, что "
          "соединение потеряно, — и нового отчёта «обрыв» с этого компьютера на сайт не приходит."}},
        // 3.0.27-beta.32 (TestHD 18.12 on .31: from gef_fild13 a straight black line along gef_fild09's north edge east
        // of Geffen - the next map gef_fild00's lake 20.6 over gef_fild09's): a next map's water meeting the ring's at
        // its level
        {"near_ring_far_water_27b32", "3.0.27-beta.32", "view3d.near_maps",
         {"3D: no black line where a far map's lake meets a near one",
          "3D: без чорної лінії там, де озеро дальньої карти сходиться з ближнім",
          "3D: без чёрной линии там, где озеро дальней карты сходится с ближним"},
         {"3D view, «Neighbouring maps up close» on. @warp gef_fild13 309 317, Ctrl+Shift+C (the free camera), Space "
          "to fly up and fly north-east past the corner to the lake south of Geffen: east of the town the lake goes on "
          "as one water, with no straight black line or step along it.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp gef_fild13 309 317, Ctrl+Shift+C (вільна камера), пробілом "
          "угору й летіть на північний схід за кут до озера під Геффеном: на схід від міста озеро тягнеться однією "
          "водою, без прямої чорної лінії чи сходинки вздовж нього.",
          "3D-режим, «Соседние карты рядом» включены. @warp gef_fild13 309 317, Ctrl+Shift+C (свободная камера), "
          "пробелом вверх и летите на северо-восток за угол к озеру под Геффеном: к востоку от города озеро тянется "
          "одной водой, без прямой чёрной линии или ступеньки вдоль него."}},
        // 3.0.27-beta.31 (TestHD 17.12 on .30: a step at the west end of the land filled under Geffen's south wall; the
        // census: dry dips under gef_fild09's lake by it in gef_fild07's and gef_fild13's rings): the filled land meets
        // the land beside it, a lake beside it runs into its dips
        {"near_ring_gap_edges_27b31", "3.0.27-beta.31", "view3d.near_maps",
         {"3D: the land laid between maps meets the land beside it, a lake runs on into its dip",
          "3D: земля між картами сходиться з землею поруч, озеро заходить у її западину",
          "3D: земля между картами сходится с землёй рядом, озеро заходит в её впадину"},
         {"3D view, «Neighbouring maps up close» on. @warp geffen 68 32, Ctrl+Shift+C (the free camera), Space to fly "
          "up, look down over the town's south wall: the slope past it meets the land at both its ends without a step. "
          "@warp gef_fild13 309 317, the free camera up, look north-east: the lake past the corner ends at a shore, not "
          "in a straight edge over dry land lower than the water.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp geffen 68 32, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться вниз за південну стіну міста: схил за нею сходиться з землею на обох кінцях без сходинки. "
          "@warp gef_fild13 309 317, вільна камера вгору, подивіться на північний схід: озеро за кутом закінчується "
          "берегом, а не прямим краєм над сухою землею, нижчою за воду.",
          "3D-режим, «Соседние карты рядом» включены. @warp geffen 68 32, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите вниз за южную стену города: склон за ней сходится с землёй на обоих концах без ступеньки. "
          "@warp gef_fild13 309 317, свободная камера вверх, посмотрите на северо-восток: озеро за углом кончается "
          "берегом, а не прямым краем над сухой землёй ниже воды."}},
        // 3.0.27-beta.30 (TestHD 17.12: under Geffen's south wall nine rows of nothing between it and the lake maps -
        // the outskirts a flat shelf with a straight drop; west of Hugel a trench of 14): gaps up to 16 filled
        {"near_ring_gaps_27b30", "3.0.27-beta.30", "view3d.near_maps",
         {"3D: no flat shelf or deep trench between a town and the next maps",
          "3D: без пласкої полиці чи глибокої траншеї між містом і сусідніми картами",
          "3D: без плоской полки или глубокой траншеи между городом и соседними картами"},
         {"3D view, «Neighbouring maps up close» on. @warp geffen 68 32, Ctrl+Shift+C (the free camera), Space to fly "
          "up, look down over the town's south wall: the land past it runs down to the lake in a slope - no flat shelf "
          "along the wall ending in a straight drop or a staircase. @warp hugel 65 74, look west: no long trench with "
          "sheer dark walls along the town's west side.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp geffen 68 32, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться вниз за південну стіну міста: земля за нею схилом сходить до озера - без пласкої полиці "
          "вздовж стіни з прямим обривом чи сходинками на кінці. @warp hugel 65 74, подивіться на захід: без довгої "
          "траншеї з прямовисними темними стінами вздовж західного боку міста.",
          "3D-режим, «Соседние карты рядом» включены. @warp geffen 68 32, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите вниз за южную стену города: земля за ней склоном сходит к озеру - без плоской полки "
          "вдоль стены с прямым обрывом или ступеньками на конце. @warp hugel 65 74, посмотрите на запад: без "
          "длинной траншеи с отвесными тёмными стенами вдоль западной стороны города."}},
        // 3.0.27-beta.29 (the census 17.12: 2066 cells of the rings' land pulled 20 apart or more inside a neighbour -
        // a straight cliff halfway between two of its borders; 213 cracks; gef_fild13's land 25 over gef_fild09's lake
        // along their border): the change blended from both borders, two waters a little apart meet halfway between
        {"near_ring_creases_27b29", "3.0.27-beta.29", "view3d.near_maps",
         {"3D: no straight cliffs across a neighbouring map's land and no straight bank by its lake",
          "3D: без прямих урвищ навскіс через землю сусідньої карти і без прямого берега біля її озера",
          "3D: без прямых обрывов наискосок через землю соседней карты и без прямого берега у её озера"},
         {"3D view, «Neighbouring maps up close» on. @warp geffen 68 32, Ctrl+Shift+C (the free camera), Space to fly "
          "up, look south-west: the land there slopes down into the lake south of Geffen - no straight bank along the "
          "maps' border, no steps or teeth at the water, no straight diagonal cliff across the land where two borders "
          "meet. Elsewhere too: the neighbours' land by their borders without straight cliffs or cracks.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp geffen 68 32, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на південний захід: земля там похило сходить в озеро на південь від Геффена - без "
          "прямого берега вздовж межі карт, без сходинок і зубців біля води, без прямого урвища навскіс через землю "
          "там, де сходяться дві межі. І деінде: земля сусідів біля їхніх меж без прямих урвищ і тріщин.",
          "3D-режим, «Соседние карты рядом» включены. @warp geffen 68 32, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на юго-запад: земля там полого сходит в озеро к югу от Геффена - без прямого берега "
          "вдоль границы карт, без ступенек и зубцов у воды, без прямого обрыва наискосок через землю там, где "
          "сходятся две границы. И в других местах: земля соседей у их границ без прямых обрывов и трещин."}},
        // 3.0.27-beta.28 (TestHD 17.12 on .27: south of Geffen a straight wall ~50 high where gef_fild09's lake meets
        // gef_fild07's land; the census: 1884 steps over 20 between the neighbours, 335 left): two waters far apart
        // meet at the dry side's shore, the lake's bed up to it; pay_arche no longer hung in the sky (its open bands)
        {"near_ring_lake_walls_27b28", "3.0.27-beta.28", "view3d.near_maps",
         {"3D: no tall straight walls where a neighbouring map's lake or sea meets another's land",
          "3D: без високих прямих стін там, де озеро чи море однієї сусідньої карти сходиться з суходолом іншої",
          "3D: без высоких прямых стен там, где озеро или море одной соседней карты сходится с сушей другой"},
         {"3D view, «Neighbouring maps up close» on. @warp geffen 120 40, Ctrl+Shift+C (the free camera), Space to "
          "fly up, look south: the lake south of Geffen meets the land west of it with a sloping shore - no straight "
          "wall about five cells high along the maps' border. The same by Payon's Archer Village: its land meets "
          "Payon's without a cliff.",
          "3D-режим, «Сусідні карти поруч» увімкнено. @warp geffen 120 40, Ctrl+Shift+C (вільна камера), пробілом "
          "угору, подивіться на південь: озеро на південь від Геффена сходиться з суходолом на захід від нього "
          "похилим берегом - без прямої стіни заввишки клітин у п'ять уздовж межі карт. Так само біля Села лучників "
          "у Пайона: його земля сходиться з пайонською без урвища.",
          "3D-режим, «Соседние карты рядом» включены. @warp geffen 120 40, Ctrl+Shift+C (свободная камера), пробелом "
          "вверх, посмотрите на юг: озеро к югу от Геффена сходится с сушей к западу от него пологим берегом - без "
          "прямой стены высотой клеток в пять вдоль границы карт. Так же у Деревни лучников возле Пайона: её земля "
          "сходится с пайонской без обрыва."}},
        // 3.0.27-beta.27 (TestHD 17.12 on .26: thin dark lines along the neighbours' water and across the sea from
        // their corners, gone with [view3d] world_bend 0): the waters' corners on the same places (the bend's slits)
        {"near_ring_sea_lines_27b27", "3.0.27-beta.27", "view3d.near_maps",
         {"3D: no thin dark lines in the sea where the waters of two maps meet",
          "3D: без тонких темних ліній у морі там, де сходиться вода двох карт",
          "3D: без тонких тёмных линий в море там, где сходится вода двух карт"},
         {"3D view (Direct3D 12), «Neighbouring maps up close» and «Land beyond the horizon» on. @warp alb2trea 86 45, "
          "Ctrl+Shift+C (the free camera), Space to fly high up, look south-east at Turtle Island: the sea round it "
          "even - no thin dark lines along its square of water or off its corners across the sea. The same at sea "
          "from moc_fild12 240 52 (look south) and over Alberta.",
          "3D-режим (Direct3D 12), «Сусідні карти поруч» і «Земля за обрій» увімкнено. @warp alb2trea 86 45, "
          "Ctrl+Shift+C (вільна камера), пробілом високо вгору, подивіться на південний схід на Черепаший острів: "
          "море довкола рівне - без тонких темних ліній уздовж його квадрата води чи від його кутів через море. Так "
          "само в морі з moc_fild12 240 52 (на південь) і над Альбертою.",
          "3D-режим (Direct3D 12), «Соседние карты рядом» и «Земля за горизонт» включены. @warp alb2trea 86 45, "
          "Ctrl+Shift+C (свободная камера), пробелом высоко вверх, посмотрите на юго-восток на Черепаший остров: "
          "море вокруг ровное - без тонких тёмных линий вдоль его квадрата воды или от его углов через море. Так же "
          "в море с moc_fild12 240 52 (на юг) и над Альбертой."}},
        // 3.0.27-beta.26 (the check of .25 on TestHD 17.12: moc_fild12's crest without the slit; from alb2trea round
        // Turtle Island a square wall over the sea - tur_dun01's frame, past it no map): the sea's maps' frame laid
        // under the sea where the sheet's sea lies past it
        {"near_ring_edges_27b26", "3.0.27-beta.26", "view3d.near_maps",
         {"3D: no black slits, square walls or light strips where the neighbouring maps meet the sea",
          "3D: без чорних щілин, квадратних стін і світлих смуг там, де сусідні карти сходяться з морем",
          "3D: без чёрных щелей, квадратных стен и светлых полос там, где соседние карты сходятся с морем"},
         {"3D view (Direct3D 12), «Neighbouring maps up close» on. @warp alb2trea 86 45, Ctrl+Shift+C (the free "
          "camera), Space to fly up, look south-east: Turtle Island in the open sea, no square wall round it. @warp "
          "moc_fild12 240 52, fly up, look south: along the high edge of the map no black slit on the crest; out at "
          "sea no thin straight light strips. @warp alberta, then @warp geffen, fly up, look round: the "
          "neighbouring maps' water at the town's, no sheet of water higher along their edges. Any other map by the "
          "sea: no black or light lines where the maps meet.",
          "3D-режим (Direct3D 12), «Сусідні карти поруч» увімкнено. @warp alb2trea 86 45, Ctrl+Shift+C (вільна "
          "камера), пробілом угору, подивіться на південний схід: Черепаший острів у відкритому морі, довкола нього "
          "без квадратної стіни. @warp moc_fild12 240 52, угору, подивіться на південь: уздовж високого краю карти на "
          "гребені без чорної щілини, далі в морі без тонких прямих світлих смуг. @warp alberta, потім @warp geffen, "
          "угору, подивіться довкола: вода сусідніх карт на рівні міської, уздовж їхніх країв без вищого шару води. "
          "Будь-яка інша карта біля моря: без чорних і світлих ліній там, де сходяться карти.",
          "3D-режим (Direct3D 12), «Соседние карты рядом» включено. @warp alb2trea 86 45, Ctrl+Shift+C (свободная "
          "камера), пробелом вверх, посмотрите на юго-восток: Черепаший остров в открытом море, вокруг него нет "
          "квадратной стены. @warp moc_fild12 240 52, вверх, посмотрите на юг: вдоль высокого края карты на гребне "
          "нет чёрной щели, дальше в море нет тонких прямых светлых полос. @warp alberta, затем @warp geffen, вверх, "
          "посмотрите вокруг: вода соседних карт на уровне городской, вдоль их краёв нет более высокого слоя воды. "
          "Любая другая карта у моря: нет чёрных и светлых линий там, где сходятся карты."}},
        // 3.0.27-beta.19 (the owner 17.12: «проблема с высотами и склейкой»): towns onto the fields' copies of them,
        // the seams between two neighbours and the far maps' edge eased, a town's models over a field on its ground
        {"near_ring_seams_27b19", "3.0.27-beta.19", "view3d.near_maps",
         {"3D: no cliffs between the neighbours", "3D: без урвищ між сусідами", "3D: без обрывов между соседями"},
         {"3D view (Direct3D 12), «Neighbouring maps up close» on. @warp gef_fild07 321 187 and look round: where "
          "two neighbouring maps meet past the edge, no long straight cliff between them; the far maps go on from "
          "the near ones at their height. By Payon (pay_fild08) its houses stand on the ground.",
          "3D-режим (Direct3D 12), «Сусідні карти поруч» увімкнено. @warp gef_fild07 321 187 і огляньтеся: де за "
          "краєм сходяться дві сусідні карти, між ними немає довгого прямого урвища; дальні карти продовжують "
          "ближні на їхній висоті. Біля Пайона (pay_fild08) його будинки стоять на землі.",
          "3D-режим (Direct3D 12), «Соседние карты рядом» включено. @warp gef_fild07 321 187 и оглядитесь: где за "
          "краем сходятся две соседние карты, между ними нет длинного прямого обрыва; дальние карты продолжают "
          "ближние на их высоте. У Пайона (pay_fild08) его дома стоят на земле."}},
        // 3.0.27-beta.17/.18 (the owner's check 17.12): the makers' open margin covered, the lid's cracks gone
        {"near_ring_lid_27b18", "3.0.27-beta.18", "view3d.near_maps",
         {"3D: the seam by a map's edge, no gap or spikes", "3D: шов біля краю карти без щілини й шпичаків",
          "3D: шов у края карты без щели и шипов"},
         {"3D view (Direct3D 12), «Neighbouring maps up close» on. @warp moc_fild10 391 258, look east along the "
          "gully: it goes on into the next map - no black gap across it, no spikes along its rims at the seam. The "
          "same at Prontera's edges and Morocc's.",
          "3D-режим (Direct3D 12), «Сусідні карти поруч» увімкнено. @warp moc_fild10 391 258, подивіться на схід "
          "уздовж яру: він переходить у сусідню карту - без чорної щілини впоперек, без шпичаків уздовж його країв "
          "на шві. Те саме біля країв Пронтери й Морока.",
          "3D-режим (Direct3D 12), «Соседние карты рядом» включено. @warp moc_fild10 391 258, посмотрите на восток "
          "вдоль оврага: он переходит в соседнюю карту - без чёрной щели поперёк, без шипов вдоль его краёв на шве. "
          "То же у краёв Пронтеры и Морока."}},
        // 3.0.27-beta.16 (RO Classic+ idea 21): the near ring in the game's own view too; 3.0.27-beta.17: the switch
        // at once, the makers' open margin round a map covered (moc_fild10's east edge, the owner's check 17.12)
        {"near_maps_normal_27b17", "3.0.27-beta.17", "view3d.near_maps_normal",
         {"Neighbouring maps in the normal view", "Сусідні карти у звичайному виді", "Соседние карты в обычном виде"},
         {"Direct3D 12: Alt+O → «3D view» → «Sky and horizon» → «In detail · N ›»: tick «Neighbouring maps in the "
          "normal view too». Walk to a field's edge in the game's own view (not the 3D view), e.g. moc_fild10's east "
          "edge (@warp moc_fild10 391 258): past it the next map's land, trees and houses, not black; no black strip "
          "two cells wide where the two meet. Untick it and tick it again standing still: the land goes and comes "
          "back at once. uaro-graphics.log: «own ground: ...».",
          "Direct3D 12: Alt+O → «3D-режим» → «Небо й обрій» → «Детально · N ›»: позначте «Сусідні карти й у "
          "звичайному виді». Підійдіть до краю поля у звичайному виді гри (не в 3D-режимі), напр. до східного краю "
          "moc_fild10 (@warp moc_fild10 391 258): за краєм земля, дерева й будинки сусідньої карти, а не чорне; без "
          "чорної смуги на дві клітинки там, де вони сходяться. Зніміть позначку й поставте знову, стоячи на місці: "
          "земля зникає й вертається одразу. uaro-graphics.log: «own ground: ...».",
          "Direct3D 12: Alt+O → «3D-режим» → «Небо и горизонт» → «Подробно · N ›»: отметьте «Соседние карты и в "
          "обычном виде». Подойдите к краю поля в обычном виде игры (не в 3D-режиме), напр. к восточному краю "
          "moc_fild10 (@warp moc_fild10 391 258): за краем земля, деревья и дома соседней карты, а не чёрное; без "
          "чёрной полосы в две клетки там, где они сходятся. Снимите отметку и поставьте снова, стоя на месте: земля "
          "исчезает и возвращается сразу. uaro-graphics.log: «own ground: ...»."}},
        // 3.0.27-beta.16 (RO Classic+ idea 22): a click past the edge - to the exit, then on to the same spot
        {"edge_walk_27b17", "3.0.27-beta.17", "interface.edge_walk",
         {"A click past the map's edge", "Клік за краєм карти", "Щелчок за краем карты"},
         {"Alt+O → «Controls» → «Keys»: tick «Click past the map's edge: on to the next map». On gef_fild07 by its "
          "east exit click on Geffen drawn past it (or on a field past its edge, on the black): the chat says «To the "
          "exit to …», the character walks to the exit on that side, goes over it and walks on to that spot on the "
          "next map. A click on the rock right beside the path stays the game's; a click on the map stops the walk. "
          "uaro-graphics.log: «edge walk: ...».",
          "Alt+O → «Керування» → «Клавіші»: позначте «Клік за краєм карти: далі на сусідню карту». На gef_fild07 біля "
          "східного виходу клікніть по Геффену, намальованому за ним (чи на полі за його краєм, по чорному): чат "
          "скаже «До виходу на …», персонаж дійде до виходу з того боку, перейде й піде далі в те місце на сусідній "
          "карті. Клік по скелі просто біля стежки — як у грі; клік по карті зупиняє перехід. uaro-graphics.log: "
          "«edge walk: ...».",
          "Alt+O → «Управление» → «Клавиши»: отметьте «Щелчок за краем карты: дальше на соседнюю карту». На gef_fild07 "
          "у восточного выхода щёлкните по Геффену, нарисованному за ним (или на поле за его краем, по чёрному): чат "
          "скажет «К выходу на …», персонаж дойдёт до выхода с той стороны, перейдёт и пойдёт дальше в то место на "
          "соседней карте. Щелчок по скале прямо у тропы — как в игре; щелчок по карте останавливает переход. "
          "uaro-graphics.log: «edge walk: ...»."}},
        // 3.0.27-beta.15 (RO Classic+ idea 12): more skill bars - the next rows', 13 own cells, the gear sets' chips
        {"hotbar_more_27b15", "3.0.27-beta.15", "interface.hotbar_next",
         {"More skill bars, own cells, set buttons", "Більше панелей навичок, власні клітинки, кнопки комплектів",
          "Больше панелей навыков, свои ячейки, кнопки комплектов"},
         {"Alt+O → «Interface» → «Hotbar» → «In detail · N ›»: tick «Skill bar: a second one (the next row)», «Skill "
          "bar: a third one (the row after)» and «Skill bar: 13 own cells»: three bars stand over the hotbar, a click "
          "on a cell uses it as on the hotbar; after F12 the second and third show the rows after the new one. Drag a "
          "skill from Alt+S onto an own cell, log out and in: it is still there (uaro-graphics\\hotbar-own.txt). "
          "«Second bar: its shape» → «Column» or «Block»; «Arrange the interface» moves and sizes each bar. Tick "
          "«Skill bar: gear set buttons»: chips 1 2 3 right of the battle mode's button - a right click keeps what is "
          "worn, a click puts the set on with «Equipment» closed, the chat tells what came of it. uaro-graphics.log: "
          "«hotbar: ...», «equip: the hotbar's chip ...».",
          "Alt+O → «Інтерфейс» → «Панель навичок» → «Детально · N ›»: позначте «Панель навичок: друга (наступний "
          "ряд)», «Панель навичок: третя (ряд за ним)» і «Панель навичок: 13 власних клітинок»: над панеллю стануть "
          "три панелі, клік по клітинці застосовує її, як на основній; після F12 друга й третя показують ряди за "
          "новим. Перетягніть уміння з Alt+S на власну клітинку, вийдіть і зайдіть: воно там "
          "(uaro-graphics\\hotbar-own.txt). «Друга панель: форма» → «Стовпчик» або «Блок»; «Розмістити інтерфейс» "
          "пересуває й змінює розмір кожної панелі. Позначте «Панель навичок: кнопки комплектів»: праворуч від кнопки "
          "бойового режиму кнопки 1 2 3 — правий клік зберігає надіте, клік надягає комплект при закритому "
          "«Спорядженні», у чаті — що вийшло. uaro-graphics.log: «hotbar: ...», «equip: the hotbar's chip ...».",
          "Alt+O → «Интерфейс» → «Панель навыков» → «Подробно · N ›»: отметьте «Панель навыков: вторая (следующий "
          "ряд)», «Панель навыков: третья (ряд за ним)» и «Панель навыков: 13 своих ячеек»: над панелью встанут три "
          "панели, щелчок по ячейке применяет её, как на основной; после F12 вторая и третья показывают ряды за "
          "новым. Перетащите умение из Alt+S на свою ячейку, выйдите и зайдите: оно там "
          "(uaro-graphics\\hotbar-own.txt). «Вторая панель: форма» → «Столбец» или «Блок»; «Разместить интерфейс» "
          "двигает и меняет размер каждой панели. Отметьте «Панель навыков: кнопки комплектов»: справа от кнопки "
          "боевого режима кнопки 1 2 3 — правый щелчок сохраняет надетое, щелчок надевает комплект при закрытом "
          "«Снаряжении», в чате — что вышло. uaro-graphics.log: «hotbar: ...», «equip: the hotbar's chip ...»."}},
        // 3.0.27-beta.14 (RO Classic+ idea 11): the layouts - the grid, the parts not shown, the file, the controller's
        {"layouts_27b14", "3.0.27-beta.14", "interface.layout_grid",
         {"Layouts: grid, frames, files, the controller's", "Розміщення: сітка, рамки, файли, геймпад",
          "Размещение: сетка, рамки, файлы, геймпад"},
         {"Alt+O → «Interface» → «Main» → «In detail · N ›»: tick «Interface layout: a grid» and «Interface layout: "
          "frames of the parts not shown», then «Arrange the interface» at the bottom of Alt+O: a faint grid over the "
          "screen, a part let go stands on its lines; with no party the party's panel stands as a frame - drag it. "
          "«Layout in a file» → «Save to a file»: a file layout <date>.txt appears in uaro-graphics\\ui\\layouts; move "
          "a part and click the file: the parts come back. Tick «Controller: its own layout» and «Controller: "
          "everything a quarter larger», play 3 s with the controller: the interface 25 % larger; arranged then, it is "
          "the controller's own layout («Interface layout: the controller's» in the bar); 3 s of the mouse - back. "
          "uaro-graphics.log: «interface layout: ...».",
          "Alt+O → «Інтерфейс» → «Головне» → «Детально · N ›»: позначте «Розміщення інтерфейсу: сітка» й "
          "«Розміщення інтерфейсу: рамки прихованих частин», потім «Розмістити інтерфейс» унизу Alt+O: на екрані "
          "легка сітка, відпущена частина стає на її лінії; без групи панель групи стоїть рамкою — перетягніть її. "
          "«Розміщення у файлі» → «Зберегти у файл»: у uaro-graphics\\ui\\layouts з'явиться файл layout <дата>.txt; "
          "пересуньте частину й клацніть по файлу — частини повернуться. Позначте «Геймпад: власне розміщення» й "
          "«Геймпад: усе на чверть більше», пограйте 3 с геймпадом: інтерфейс на 25 % більший; розміщене тоді — "
          "власне розміщення геймпада («Розміщення інтерфейсу: геймпад» на панелі); 3 с миші — назад. "
          "uaro-graphics.log: «interface layout: ...».",
          "Alt+O → «Интерфейс» → «Главное» → «Подробно · N ›»: отметьте «Размещение интерфейса: сетка» и "
          "«Размещение интерфейса: рамки скрытых частей», потом «Разместить интерфейс» внизу Alt+O: на экране лёгкая "
          "сетка, отпущенная часть встаёт на её линии; без группы панель группы стоит рамкой — перетащите её. "
          "«Размещение в файле» → «Сохранить в файл»: в uaro-graphics\\ui\\layouts появится файл layout <дата>.txt; "
          "передвиньте часть и щёлкните по файлу — части вернутся. Отметьте «Геймпад: своё размещение» и «Геймпад: "
          "всё на четверть крупнее», поиграйте 3 с геймпадом: интерфейс на 25 % крупнее; размещённое тогда — "
          "собственное размещение геймпада («Размещение интерфейса: геймпад» на панели); 3 с мыши — назад. "
          "uaro-graphics.log: «interface layout: ...»."}},
        // 3.0.27-beta.14 (RO Classic+ idea 13): the theme's own colours by their parts, the theme in a file
        {"own_colours_27b14", "3.0.27-beta.14", "interface.own_colours",
         {"Own theme colours and a theme in a file", "Свої кольори теми й тема у файлі",
          "Свои цвета темы и тема в файле"},
         {"Alt+O → «Interface» → «Theme and colours» → «In detail · N ›»: tick «Own theme colours». In «What to "
          "paint» choose «Frames» and a red cell: every window's frames go red; «Ground» and a dark blue cell: the "
          "windows' grounds blue; «As the theme» gives a part its colour back. Then «Theme in a file» → «Save to a "
          "file»: a file theme <date>.txt appears in uaro-graphics\\ui\\themes and in the row. Change a colour and "
          "click the file: the saved colours come back. A friend's file put there works the same. uaro-graphics.log: "
          "«theme: saved to ...», «theme: ... taken».",
          "Alt+O → «Інтерфейс» → «Тема й кольори» → «Детально · N ›»: позначте «Свої кольори теми». У «Що "
          "фарбуємо» оберіть «Рамки» й червону клітинку — рамки всіх вікон стануть червоними; «Фон» і темно-синю "
          "клітинку — фон вікон синій; «Як у темі» повертає частині її колір. Потім «Тема у файлі» → «Зберегти у "
          "файл»: файл theme <дата>.txt з'явиться в uaro-graphics\\ui\\themes і в рядку. Змініть колір і клацніть "
          "по файлу — збережені кольори повернуться. Файл друга, покладений туди, працює так само. "
          "uaro-graphics.log: «theme: saved to ...», «theme: ... taken».",
          "Alt+O → «Интерфейс» → «Тема и цвета» → «Подробно · N ›»: отметьте «Свои цвета темы». В «Что красим» "
          "выберите «Рамки» и красную ячейку — рамки всех окон станут красными; «Фон» и тёмно-синюю ячейку — фон "
          "окон синий; «Как в теме» возвращает части её цвет. Потом «Тема в файле» → «Сохранить в файл»: файл "
          "theme <дата>.txt появится в uaro-graphics\\ui\\themes и в строке. Измените цвет и щёлкните по файлу — "
          "сохранённые цвета вернутся. Файл друга, положенный туда, работает так же. uaro-graphics.log: «theme: "
          "saved to ...», «theme: ... taken»."}},
        // 3.0.27-beta.13 (RO Classic+ idea 18): the gear's bonuses against the worn one's in its tip
        {"gear_bonuses_27b13", "3.0.27-beta.13", "interface.gear_bonuses",
         {"Gear tips: what gets better, what worse", "Підказки речей: що краще, що гірше",
          "Подсказки вещей: что лучше, что хуже"},
         {"Alt+O → «Interface» → «Main» → «In detail · N ›»: tick «Gear tips: bonuses against the worn». Wear a Ring, "
          "keep a Rosary in the bag, open the bag (Alt+E) and point at the Rosary: under the gold comparison line a "
          "green line of what gets better (LUK +2, MDEF +5) and a red one of what gets worse (STR −2). A thing's cards "
          "count, the worn one's too; bonuses under a condition do not. Untick - the lines go. uaro-graphics.log: "
          "«items: the gear's bonuses ...».",
          "Alt+O → «Інтерфейс» → «Головне» → «Детально · N ›»: позначте «Підказки речей: бонуси проти вдягнутої». "
          "Вдягніть Ring, покладіть Rosary в сумку, відкрийте сумку (Alt+E) і наведіть на Rosary: під золотим рядком "
          "порівняння — зелений рядок того, що покращиться (LUK +2, MDEF +5), і червоний того, що погіршиться (STR "
          "−2). Карти речі враховано, і вдягнутої теж; бонуси з умовою — ні. Зніміть позначку — рядки зникнуть. "
          "uaro-graphics.log: «items: the gear's bonuses ...».",
          "Alt+O → «Интерфейс» → «Главное» → «Подробно · N ›»: отметьте «Подсказки вещей: бонусы против надетой». "
          "Наденьте Ring, положите Rosary в сумку, откройте сумку (Alt+E) и наведите на Rosary: под золотой строкой "
          "сравнения — зелёная строка того, что станет лучше (LUK +2, MDEF +5), и красная того, что станет хуже (STR "
          "−2). Карты вещи учтены, и надетой тоже; бонусы с условием — нет. Снимите отметку — строки исчезнут. "
          "uaro-graphics.log: «items: the gear's bonuses ...»."}},
        // 3.0.27-beta.13 (RO Classic+ idea 16): the party members' own frames
        {"party_frames_27b13", "3.0.27-beta.13", "interface.party_frames",
         {"Party frames anywhere: right click on a member", "Рамки учасників будь-де: ПКМ по учаснику",
          "Рамки участников где угодно: ПКМ по участнику"},
         {"Alt+O → «Interface» → «Panels on the screen» → «In detail · N ›»: tick «Pop-out frames: right click on a "
          "member». In a party, point at a member's row on the party panel (a hint at the bottom names the right "
          "click) and right-click it: their own frame shows left of the screen's middle - the name, HP in numbers, the "
          "buffs with seconds. Drag it anywhere; a click on it is as on the row (a heal waiting for its target goes on "
          "them); a right click or its cross takes it back; up to 8. Close the panel by its cross - the frames stay. "
          "uaro-graphics.log: «party frames: ...».",
          "Alt+O → «Інтерфейс» → «Панелі на екрані» → «Детально · N ›»: позначте «Виносні рамки: ПКМ по учаснику». У "
          "групі наведіть на рядок учасника на панелі групи (підказка внизу називає ПКМ) і клацніть правою: його рамка "
          "з'явиться ліворуч від середини екрана — ім'я, HP числами, бафи із секундами. Перетягніть її будь-куди; клік "
          "по ній — як по рядку (лікування, що чекає на ціль, піде на нього); ПКМ або хрестик повертає її; до 8. "
          "Закрийте панель її хрестиком — рамки лишаються. uaro-graphics.log: «party frames: ...».",
          "Alt+O → «Интерфейс» → «Панели на экране» → «Подробно · N ›»: отметьте «Выносные рамки: ПКМ по участнику». В "
          "группе наведите на строку участника на панели группы (подсказка внизу называет ПКМ) и щёлкните правой: его "
          "рамка появится слева от середины экрана — имя, HP числами, бафы с секундами. Перетащите её куда угодно; "
          "клик по ней — как по строке (лечение, которое ждёт цель, пойдёт на него); ПКМ или крестик возвращает её; до "
          "8. Закройте панель её крестиком — рамки остаются. uaro-graphics.log: «party frames: ...»."}},
        // 3.0.27-beta.12 (RO Classic+ idea 15): the damage numbers' own ways
        {"damage_numbers_27b12", "3.0.27-beta.12", "interface.short_numbers",
         {"Damage numbers: 12K, no MISS, opacity, way", "Цифри урону: 12K, без MISS, непрозорість, рух",
          "Цифры урона: 12K, без MISS, непрозрачность, движение"},
         {"Alt+O → «Interface» → «Damage numbers»: «Big numbers short: 12K» - a hit of 10 000 or more shows as 12K "
          "in the game's own digits (a skill on a strong monster); «No MISS» - misses show nothing, untick it and "
          "MISS is back; «Opacity» at 50 % - the fight shows through the numbers; «How they move» - Up, To the side, "
          "Scatter one by one. uaro-graphics.log: «damage numbers: ...».",
          "Alt+O → «Інтерфейс» → «Цифри урону»: «Великі числа коротко: 12K» — удар від 10 000 показано як 12K "
          "цифрами самої гри (вміння по сильному монстру); «Без MISS» — промахи нічого не показують, зніміть "
          "позначку — MISS повернувся; «Непрозорість» 50 % — бій видно крізь цифри; «Як рухаються» — по черзі "
          "Вгору, Убік, Розлітаються. uaro-graphics.log: «damage numbers: ...».",
          "Alt+O → «Интерфейс» → «Цифры урона»: «Большие числа коротко: 12K» — удар от 10 000 показан как 12K "
          "цифрами самой игры (умение по сильному монстру); «Без MISS» — промахи ничего не показывают, снимите "
          "отметку — MISS вернулся; «Непрозрачность» 50 % — бой видно сквозь цифры; «Как двигаются» — по очереди "
          "Вверх, В сторону, Разлетаются. uaro-graphics.log: «damage numbers: ...»."}},
        // 3.0.27-beta.12 (RO Classic+ idea 17): whom the target hits, the boss's frame
        {"target_whom_27b12", "3.0.27-beta.12", "interface.boss_frame",
         {"Whom your target hits, the boss frame", "Кого б'є ціль, рамка боса", "Кого бьёт цель, рамка босса"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›»: «Whom your target hits» - fight a monster with someone: "
          "the card's line says hits you or hits the player's name; «Boss frame» - near an MVP or a boss with no "
          "target: the card shows it by itself, framed gold or violet, its distance in cells. uaro-graphics.log: "
          "«target: ... hits ...», «target: no target - the MVP ... shown».",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›»: «Кого б'є ваша ціль» — бийте монстра разом з кимось: у "
          "картці рядок б'є вас або б'є ім'я гравця; «Рамка боса» — біля MVP чи боса без цілі картка сама показує "
          "його в золотій чи фіолетовій рамці з відстанню в клітинках. uaro-graphics.log: «target: ... hits ...», "
          "«target: no target - the MVP ... shown».",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›»: «Кого бьёт ваша цель» — бейте монстра вместе с кем-то: в "
          "карточке строка бьёт вас или бьёт имя игрока; «Рамка босса» — возле MVP или босса без цели карточка сама "
          "показывает его в золотой или фиолетовой рамке с расстоянием в клетках. uaro-graphics.log: «target: ... "
          "hits ...», «target: no target - the MVP ... shown»."}},
        // 3.0.27-beta.12 (RO Classic+ idea 8): the bars over the heads
        {"head_bars_27b12", "3.0.27-beta.12", "interface.head_bar_self",
         {"Bars over the heads", "Смужки над головами", "Полоски над головами"},
         {"Alt+O → «Interface» → «Bars over the heads»: «Yours: HP and SP» - your bar over the head, the game's under "
          "the feet gone; «The party's: HP» - over each member near; then «The numbers on them», «A tick each 10 %», "
          "«Hidden at full HP» one by one. Sit to heal: the bar fills and hides at full. uaro-graphics.log: «head bars: "
          "...», «windows draw: the character's own HP/SP bar left out - the bar over the head ...».",
          "Alt+O → «Інтерфейс» → «Смужки над головами»: «Ваша: HP і SP» — ваша смужка над головою, смужки гри під "
          "ногами нема; «Групи: HP» — над кожним членом групи поруч; потім по одному «Цифри на них», «Поділка кожні "
          "10 %», «Ховати при повному HP». Сядьте відновитися: смужка заповнюється й ховається на повному. "
          "uaro-graphics.log: «head bars: ...», «windows draw: the character's own HP/SP bar left out - the bar over "
          "the head ...».",
          "Alt+O → «Интерфейс» → «Полоски над головами»: «Ваша: HP и SP» — ваша полоска над головой, полоски игры под "
          "ногами нет; «Группы: HP» — над каждым членом группы рядом; потом по одному «Цифры на них», «Деление каждые "
          "10 %», «Прятать при полном HP». Сядьте восстановиться: полоска заполняется и прячется на полном. "
          "uaro-graphics.log: «head bars: ...», «windows draw: the character's own HP/SP bar left out - the bar over "
          "the head ...»."}},
        // 3.0.27-beta.11 (RO Classic+ idea 10): more target rules, the walk mode's G
        {"target_friends_27b11", "3.0.27-beta.11", "interface.target_after_kill",
         {"Target rules: your side, peaceful, after a kill", "Правила цілі: свої, мирні, після вбивства",
          "Правила цели: свои, мирные, после убийства"},
         {"In the walk mode (`) press G: you, then the party, then the players near, then none - a green ring under "
          "the one chosen; a heal or a buff from 1-9 goes on them with no click. Alt+O → «Interface» → «Fight» → "
          "«In detail · N ›»: «Tab: skip the peaceful monsters» - Tab passes Porings by; «After a kill: the next "
          "target» - a kill chooses the nearest free monster, not attacked. uaro-graphics.log / uaro-pad.log: "
          "«key G: friend ...», «... killed - ... chosen».",
          "У режимі ходьби (`) натискайте G: ви, потім група, потім гравці поруч, потім нікого — під обраним зелене "
          "кільце; лікування чи баф з 1–9 іде на нього без кліку. Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›»: "
          "«Tab: пропускати мирних монстрів» — Tab оминає Poring; «Після вбивства — наступна ціль» — після вбивства "
          "обрано найближчого вільного монстра, без атаки. uaro-graphics.log / uaro-pad.log: «key G: friend ...», "
          "«... killed - ... chosen».",
          "В режиме ходьбы (`) нажимайте G: вы, потом группа, потом игроки рядом, потом никого — под выбранным "
          "зелёное кольцо; лечение или бафф с 1–9 идёт на него без клика. Alt+O → «Интерфейс» → «Бой» → «Подробно · "
          "N ›»: «Tab: пропускать мирных монстров» — Tab обходит Poring; «После убийства — следующая цель» — после "
          "убийства выбран ближайший свободный монстр, без атаки. uaro-graphics.log / uaro-pad.log: «key G: friend "
          "...», «... killed - ... chosen»."}},
        // 3.0.27-beta.11 (RO Classic+ idea 19): the smooth camera
        {"camera_smooth_27b11", "3.0.27-beta.11", "camera.smooth",
         {"Smooth camera", "Плавна камера", "Плавная камера"},
         {"Alt+O → «Controls» → «Camera» → «Smooth camera» on: turn the camera with the right button, tilt it, "
          "zoom with the wheel - it glides there softer, the same at 30 and at 144 frames. uaro-graphics.log: "
          "«smooth camera: ...».",
          "Alt+O → «Керування» → «Камера» → «Плавна камера» увімкнути: поверніть камеру правою кнопкою, нахиліть, "
          "наблизьте коліщатком — вона доходить м'якше, однаково за 30 і за 144 кадрів. uaro-graphics.log: "
          "«smooth camera: ...».",
          "Alt+O → «Управление» → «Камера» → «Плавная камера» включить: поверните камеру правой кнопкой, наклоните, "
          "приблизьте колесом — она доходит мягче, одинаково при 30 и при 144 кадрах. uaro-graphics.log: "
          "«smooth camera: ...»."}},
        // 3.0.27-beta.11 (RO Classic+ idea 20): where the server sees the character
        {"server_position_27b11", "3.0.27-beta.11", "interface.server_position",
         {"Where the server sees you", "Де вас бачить сервер", "Где вас видит сервер"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Where the server sees you» on. Walk and stand: no "
          "ring while all is well. When the character stands a cell or more away from the server's cell (a lag, a "
          "walk the server refused) a pale blue dashed ring marks that cell. uaro-graphics.log: «server position: "
          "...».",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Де вас бачить сервер» увімкнути. Ходіть і стійте: "
          "поки все гаразд, кільця немає. Коли персонаж стоїть на клітинку чи більше від клітинки сервера "
          "(затримка, хода, яку сервер не прийняв), її позначає блідо-блакитне пунктирне кільце. "
          "uaro-graphics.log: «server position: ...».",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Где вас видит сервер» включить. Ходите и стойте: "
          "пока всё в порядке, кольца нет. Когда персонаж стоит на клетку или больше от клетки сервера "
          "(задержка, ход, который сервер не принял), её отмечает бледно-голубое пунктирное кольцо. "
          "uaro-graphics.log: «server position: ...»."}},
        // 3.0.27-beta.11 (RO Classic+ idea 14): the clock under the minimap
        {"corner_clock_27b11", "3.0.27-beta.11", "interface.corner_clock",
         {"Clock under the minimap", "Годинник під мінікартою", "Часы под миникартой"},
         {"Alt+O → «Interface» → «Minimap» → «In detail · N ›» → «Clock under the minimap» on: under the ping's plate "
          "a small plate with the computer's time; a click on it - «Server 21:43» (Kyiv), a click again - yours. "
          "uaro-graphics.log: «minimap: the clock ...».",
          "Alt+O → «Інтерфейс» → «Мінікарта» → «Детально · N ›» → «Годинник під мінікартою» увімкнути: під плашкою "
          "пінгу — маленька плашка з часом комп'ютера; клік по ній — «Сервер 21:43» (Київ), ще клік — ваш. "
          "uaro-graphics.log: «minimap: the clock ...».",
          "Alt+O → «Интерфейс» → «Миникарта» → «Подробно · N ›» → «Часы под миникартой» включить: под плашкой "
          "пинга — маленькая плашка со временем компьютера; клик по ней — «Сервер 21:43» (Киев), ещё клик — ваше. "
          "uaro-graphics.log: «minimap: the clock ...»."}},
        // 3.0.27-beta.11 (RO Classic+ idea 9; the owner 16.12 «можно сделать все»): every actor's name on the screen
        {"actor_names_27b11", "3.0.27-beta.11", "interface.names_players",
         {"Names of everyone on the screen",
          "Імена всіх на екрані",
          "Имена всех на экране"},
         {"Alt+O → «Interface» → «Names on the screen»: turn on «Names of all monsters», «... NPCs», «... players», "
          "«Names of pets, homunculi and mercenaries». In Prontera: a name under every NPC (blue) and every player "
          "(your party's green), not only under the mouse; on a field: «Poring · Lv 1 · 100%» under each monster, an "
          "MVP's gold. The one under the mouse keeps the game's own name. uaro-graphics.log: «actor names: ...».",
          "Alt+O → «Інтерфейс» → «Імена на екрані»: увімкнути «Імена всіх монстрів», «… NPC», «… гравців», «Імена "
          "питомців, гомункулів і найманців». У Пронтері: ім'я під кожним NPC (синє) і гравцем (вашої групи — "
          "зелене), не лише під мишею; у полі — «Poring · Lv 1 · 100%» під кожним монстром, у MVP — золоте. Під тим, "
          "що під мишею, — ім'я від самої гри. uaro-graphics.log: «actor names: ...».",
          "Alt+O → «Интерфейс» → «Имена на экране»: включить «Имена всех монстров», «… NPC», «… игроков», «Имена "
          "питомцев, гомункулов и наёмников». В Пронтере: имя под каждым NPC (синее) и игроком (вашей группы — "
          "зелёное), не только под мышью; в поле — «Poring · Lv 1 · 100%» под каждым монстром, у MVP — золотое. Под "
          "тем, что под мышью, — имя от самой игры. uaro-graphics.log: «actor names: ...»."}},
        // 3.0.27-beta.10 (#292, RO Classic+'s party pings; the owner 16.12 «приступай»): the party's marks
        {"party_marks_27b10", "3.0.27-beta.10", "interface.party_marks",
         {"Marks for the party with the middle button",
          "Мітки групі середньою кнопкою",
          "Метки группе средней кнопкой"},
         {"Two characters in one party, both with uaRO HD: Alt+O → «Interface» → «Fight» → «In detail · N ›» → "
          "«Marks for the party with the middle button» on. The middle mouse button on the ground: the party's chat "
          "gets «Name : » Here: map x, y», both see a blue ring on that cell for 10 s and a blue spot on the "
          "minimap; on a monster: «» Target: Poring · map x, y», orange. Pressed fast: not more often than once in "
          "1.5 s. The party card (Alt+H, «Party») → a member's menu → «Don't show this player's marks»: theirs no "
          "more. uaro-graphics.log: «party marks: ...».",
          "Два персонажі в одній групі, в обох uaRO HD: Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Мітки "
          "групі середньою кнопкою» увімкнути. Середня кнопка миші на землі: у чаті групи «Ім'я : » Сюди: карта x, "
          "y», обидва бачать синє кільце на цій клітинці 10 с і синю точку на мінікарті; на монстрі — «» Ціль: "
          "Poring · карта x, y», помаранчеве. Швидко багато разів — не частіше разу на 1,5 с. Картка групи (Alt+H, "
          "«Група») → меню учасника → «Не показувати мітки цього гравця»: його міток більше нема. "
          "uaro-graphics.log: «party marks: ...».",
          "Два персонажа в одной группе, у обоих uaRO HD: Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Метки "
          "группе средней кнопкой» включить. Средняя кнопка мыши на земле: в чате группы «Имя : » Сюда: карта x, "
          "y», оба видят синее кольцо на этой клетке 10 с и синюю точку на миникарте; на монстре — «» Цель: "
          "Poring · карта x, y», оранжевое. Быстро много раз — не чаще раза в 1,5 с. Карточка группы (Alt+H, "
          "«Группа») → меню участника → «Не показывать метки этого игрока»: его меток больше нет. "
          "uaro-graphics.log: «party marks: ...»."}},
        // 3.0.27-beta.10 (#291, RO Classic+'s «which monster comes next»; the owner 16.12 «приступай»): Tab's rules
        {"target_rules_27b10", "3.0.27-beta.10", "interface.target_skip_plants",
         {"Tab's rules: others' monsters, plants, bosses",
          "Правила Tab: чужі монстри, рослини, боси",
          "Правила Tab: чужие монстры, растения, боссы"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → the three «Tab: ...» on. Plants (a Red Plant, a "
          "mushroom) by Porings: Tab (the walk mode, the 3D view or the pad) never stops on a plant. A monster another "
          "player (not of your party) fights: Tab passes it for 10 s after its last blow. An MVP or a boss on the "
          "screen: Tab takes it first. uaro-pad log: «targets: [interface] target_skip_taken = 1 ...». Off: as "
          "before.",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → три «Tab: …» увімкнути. Рослини (Red Plant, гриб) біля "
          "Порінгів: Tab (режим ходьби, 3D-режим чи геймпад) не зупиняється на рослині. Монстр, з яким б'ється інший "
          "гравець (не з вашої групи): Tab пропускає його 10 с після останнього удару. MVP чи бос на екрані: Tab "
          "бере його першим. Лог геймпада: «targets: [interface] target_skip_taken = 1 ...». Вимкнути — як раніше.",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → три «Tab: …» включить. Растения (Red Plant, гриб) возле "
          "Порингов: Tab (режим ходьбы, 3D-режим или геймпад) не останавливается на растении. Монстр, с которым "
          "дерётся другой игрок (не из вашей группы): Tab пропускает его 10 с после последнего удара. MVP или босс "
          "на экране: Tab берёт его первым. Лог геймпада: «targets: [interface] target_skip_taken = 1 ...». "
          "Выключить — как раньше."}},
        // 3.0.27-beta.10 (#291): the heal keys on the party's most hurt
        {"heal_lowest_27b10", "3.0.27-beta.10", "interface.heal_lowest",
         {"Heal the one with the least HP",
          "Лікувати того, в кого найменше HP",
          "Лечить того, у кого меньше всего HP"},
         {"In a party with someone hurt: Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Heal the one with the "
          "least HP» on. Heal's key (F1-F9) with the cursor on the ground: Heal at once on the member with the "
          "least HP within 9 cells (you too), no click; the cursor on a member's row or character: on that one if "
          "«Skills on what is under the cursor» is on, else a click as before. No one hurt: the game waits for a "
          "click. The pad's button: the same, no «whom?». uaro-graphics.log: «heal lowest: skill 28 ...».",
          "У групі, де хтось поранений: Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Лікувати того, в кого "
          "найменше HP» увімкнути. Клавіша Heal (F1-F9), курсор на землі: Heal одразу на того, в кого найменше HP в "
          "межах 9 клітинок (і на вас), без кліку; курсор на рядку чи персонажі учасника — на нього, якщо ввімкнено "
          "«Уміння на те, що під курсором», інакше клік, як раніше. Ніхто не поранений — гра чекає на клік. Кнопка "
          "геймпада — так само, без «кого?». uaro-graphics.log: «heal lowest: skill 28 ...».",
          "В группе, где кто-то ранен: Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Лечить того, у кого меньше "
          "всего HP» включить. Клавиша Heal (F1-F9), курсор на земле: Heal сразу на того, у кого меньше всего HP в "
          "пределах 9 клеток (и на вас), без клика; курсор на строке или персонаже участника — на него, если "
          "включено «Умения на то, что под курсором», иначе клик, как раньше. Никто не ранен — игра ждёт клика. "
          "Кнопка геймпада — так же, без «кого?». uaro-graphics.log: «heal lowest: skill 28 ...»."}},
        // 3.0.27-beta.9 (#289, RO Classic+'s tcpmaxrt.c; the owner 16.12 «приступай»): the map server's silence waited
        // up to 45 s before Windows drops the connection
        {"patient_link_27b9", "3.0.27-beta.9", "connection.patient_link",
         {"Connection: waits for the server up to 45 s",
          "З'єднання: чекає на сервер до 45 с",
          "Соединение: ждёт сервер до 45 с"},
         {"On a map: uaro-graphics.log has «net: the map server's socket waits for the server up to 45 s ... - set». "
          "The internet gone for 25-35 s (the router's internet cable out, the computer's own Wi-Fi or cable left "
          "as it is) while the character walks: the game goes on when it is back, no box about the lost connection "
          "(Windows dropped it after about 21 s). Off: Alt+O → «Game and network» → «Connection» → «Wait for the "
          "server up to 45 s».",
          "На карті: в uaro-graphics.log є «net: the map server's socket waits for the server up to 45 s ... - set». "
          "Інтернет зник на 25–35 с (вийняти інтернет-кабель із роутера, Wi-Fi чи кабель самого комп'ютера не "
          "чіпати), поки персонаж іде: коли інтернет повернувся, гра йде далі, без вікна про розрив (Windows рвав "
          "з'єднання десь за 21 с). Вимкнути: Alt+O → «Гра й мережа» → «З'єднання» → «Чекати на сервер до 45 с».",
          "На карте: в uaro-graphics.log есть «net: the map server's socket waits for the server up to 45 s ... - "
          "set». Интернет пропал на 25–35 с (вынуть интернет-кабель из роутера, Wi-Fi или кабель самого компьютера не "
          "трогать), пока персонаж идёт: когда интернет вернулся, игра идёт дальше, без окна о разрыве (Windows рвал "
          "соединение примерно через 21 с). Выключить: Alt+O → «Игра и сеть» → «Соединение» → «Ждать сервер до 45 "
          "с»."}},
        // 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all): the monsters' casts over them as the hero's
        {"monster_casts_27b9", "3.0.27-beta.9", "interface.monster_casts",
         {"Casts over monsters",
          "Касти над монстрами",
          "Касты над монстрами"},
         {"Alt+O → «Interface» → «Fight» → «In detail · N ›» → «Casts over monsters» on. A monster that casts: "
          "Mastering's «Follower Summons» (2 s, each time it is hit), a Condor's «Adrenaline Rush», a Marin's «Frost "
          "Diver». Over it: the skill's name, the seconds counting down and a gold bar, in the place of the game's "
          "small gauge (that one not seen); gone when the cast ends or breaks off. Several at once: each over its own. "
          "The hero's own cast as before. Off again: the game's gauge back.",
          "Alt+O → «Інтерфейс» → «Бій» → «Детально · N ›» → «Касти над монстрами» увімкнути. Монстр, що читає "
          "навичку: Mastering — «Follower Summons» (2 с, щоразу, як його б'ють), Condor — «Adrenaline Rush», Marin — "
          "«Frost Diver». Над ним: назва навички, секунди, що спливають, і золота смужка на місці маленької смужки "
          "гри (тієї не видно); зникає, коли каст закінчився чи збився. Кілька одразу — кожен над своїм. Каст героя — "
          "як і був. Знову вимкнути — смужка гри повертається.",
          "Alt+O → «Интерфейс» → «Бой» → «Подробно · N ›» → «Касты над монстрами» включить. Монстр, читающий навык: "
          "Mastering — «Follower Summons» (2 с, каждый раз, как его бьют), Condor — «Adrenaline Rush», Marin — "
          "«Frost Diver». Над ним: название навыка, убывающие секунды и золотая полоска на месте маленькой полоски "
          "игры (той не видно); исчезает, когда каст закончился или сбился. Несколько сразу — каждый над своим. Каст "
          "героя — как был. Снова выключить — полоска игры возвращается."}},
        // 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c): the 64-bit renderer first at the card while the game is in
        // front; off by default till measured with OBS
        {"gpu_priority_27b9", "3.0.27-beta.9", "renderer.gpu_priority",
         {"The game first at the graphics card (OBS)",
          "Гра першою до відеокарти (OBS)",
          "Игра первой к видеокарте (OBS)"},
         {"Direct3D 12 with the HD textures or DLSS, OBS recording the game. Alt+O → «Speed and screen» → «Renderer» "
          "→ «In detail · N ›» → «The game first at the graphics card» on: uaro-render64.log has «gpu priority: the "
          "renderer's process at the card HIGH» (or ABOVE_NORMAL), NORMAL when another window is in front. The "
          "frame counter's frame times with it on and off, a minute each: fewer jumps with it on? And the recording: "
          "smooth, or does it lose frames now?",
          "Direct3D 12 з HD-текстурами чи DLSS, OBS записує гру. Alt+O → «Швидкість і екран» → «Рендер» → «Детально "
          "· N ›» → «Гра першою до відеокарти» увімкнути: в uaro-render64.log є «gpu priority: the renderer's "
          "process at the card HIGH» (або ABOVE_NORMAL), NORMAL — коли попереду інше вікно. Час кадрів у лічильнику "
          "з увімкненим і вимкненим, по хвилині: з увімкненим менше стрибків? І запис: плавний чи тепер губить "
          "кадри?",
          "Direct3D 12 с HD-текстурами или DLSS, OBS записывает игру. Alt+O → «Скорость и экран» → «Рендер» → "
          "«Подробно · N ›» → «Игра первой к видеокарте» включить: в uaro-render64.log есть «gpu priority: the "
          "renderer's process at the card HIGH» (или ABOVE_NORMAL), NORMAL — когда впереди другое окно. Время "
          "кадров в счётчике с включённым и выключенным, по минуте: с включённым меньше скачков? И запись: плавная "
          "или теперь теряет кадры?"}},
        // 3.0.27-beta.8 (the owner 16.12 «а»: RO Classic+'s seam table - ours edges touching stood 20-102 cells too
        // far): the 3D view's neighbours placed by their portals (worldplace::Rule::Landing)
        {"seams_by_portals_27b8", "3.0.27-beta.8", "view3d.seams_by_portals",
         {"3D: neighbouring maps meet at the portals",
          "3D: сусідні карти стикуються по порталах",
          "3D: соседние карты стыкуются по порталам"},
         {"3D view (Direct3D 12). Prontera by its west and south gates: the road goes on past the gate into the field, "
          "no second painted wall or gate past the edge. pay_fild01 by Payon's south bridge: one bridge, its halves "
          "meet. To compare: Alt+O → «3D view» → «Map seams at the portals» off - the old way (the "
          "edges touching); the map is drawn again within seconds.",
          "3D-режим (Direct3D 12). Пронтера біля західних і південних воріт: дорога йде від воріт далі в поле, за "
          "краєм немає другої намальованої стіни чи воріт. pay_fild01 біля південного мосту Payon: міст один, його "
          "половини сходяться. Порівняти: Alt+O → «3D-режим» → «Стики карт по порталах» вимкнути — старий "
          "спосіб (краї впритул); карта перебудовується за кілька секунд.",
          "3D-режим (Direct3D 12). Пронтера у западных и южных ворот: дорога идёт от ворот дальше в поле, за краем нет "
          "второй нарисованной стены или ворот. pay_fild01 у южного моста Payon: мост один, его половины сходятся. "
          "Сравнить: Alt+O → «3D-режим» → «Стыки карт по порталам» выключить — старый способ (края "
          "вплотную); карта перестраивается за несколько секунд."}},
        // 3.0.27-beta.7 (the laptop 15.12: at 125 % the guild window covered the bar's F5-F9; the owner's «делай»
        // 16.12 to 17 members' rows)
        {"guild_lower_27b7", "3.0.27-beta.7", "interface.guild",
         {"Guild: the window lower, the hotbar in sight",
          "Гільдія: вікно нижче, панель F1–F9 видно",
          "Гильдия: окно ниже, панель F1–F9 видна"},
         {"Alt+G - «Members»: 17 rows a screen (the wheel scrolls). Windows at 125 % on a 1080 screen: the window "
          "ends above the hotbar, F1-F9 all seen. «Positions» unfolded shows all 20, «Skills» all 14 with their "
          "groups, «Expelled» 17 a screen - nothing cut at the window's bottom.",
          "Alt+G — «Учасники»: 17 рядків на екран (коліщатко гортає). Windows на 125 % і екран 1080: вікно "
          "закінчується над панеллю, F1–F9 видно всі. «Посади» розгорнуті показують усі 20, «Навички» — усі 14 з "
          "групами, «Вигнані» — 17 на екран; унизу вікна нічого не обрізано.",
          "Alt+G — «Участники»: 17 строк на экран (колёсико листает). Windows на 125 % и экран 1080: окно "
          "заканчивается над панелью, F1–F9 видны все. «Должности» развёрнутые показывают все 20, «Навыки» — все 14 "
          "с группами, «Изгнанные» — 17 на экран; внизу окна ничего не обрезано."}},
        // 3.0.27-beta.7 (R-D5SUK7; R-NVPVTJ, R-MVAQD7, R-4J8WS6; the owner's «делай» 16.12): no report of a drop in
        // the server's nightly restart, its words under the box; none through a relay on the player's computer
        {"drop_reports_27b7", "3.0.27-beta.7", "",
         {"Drop reports: the nightly restart and OpenKore",
          "Звіти про розриви: нічний перезапуск і OpenKore",
          "Отчёты о разрывах: ночной перезапуск и OpenKore"},
         {"In the game at 03:00 Kyiv time, when the server restarts every night: the box about the lost connection "
          "says «The server's nightly restart: ...», no countdown to logging in again, and no automatic report goes "
          "(uaro-graphics.log: «net trail: not sent - the server's nightly restart»). Through OpenKore's XKore "
          "(127.0.0.1) a drop sends no report either («not sent - the game's connection went to 127.0.0.1»).",
          "У грі о 03:00 за Києвом, коли сервер щоночі перезапускається: вікно про розрив каже «Нічний перезапуск "
          "сервера: …», без відліку до повторного входу, і автоматичний звіт не йде (uaro-graphics.log: «net "
          "trail: not sent - the server's nightly restart»). Через OpenKore в режимі XKore (127.0.0.1) розрив теж "
          "не шле звіту («not sent - the game's connection went to 127.0.0.1»).",
          "В игре в 03:00 по Киеву, когда сервер каждую ночь перезапускается: окно о разрыве говорит «Ночной "
          "перезапуск сервера: …», без отсчёта до повторного входа, и автоматический отчёт не уходит "
          "(uaro-graphics.log: «net trail: not sent - the server's nightly restart»). Через OpenKore в режиме XKore "
          "(127.0.0.1) разрыв тоже не шлёт отчёта («not sent - the game's connection went to 127.0.0.1»)."}},
        // 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»)
        // 3.0.27-beta.6 (the laptop 15.12, the owner's «ок»): one not in the game - no whisper, party or friend; the
        // window too tall for its place in the middle
        {"guild_member_card_27b6", "3.0.27-beta.6", "interface.guild",
         {"Guild: position and expelling on a member's card",
          "Гільдія: посада й вигнання в картці учасника",
          "Гильдия: должность и изгнание в карточке участника"},
         {"Alt+G - «Members», click a member's row. The master: under the name a box with the position - a click "
          "opens the positions with their rights and tax (a choice changes the position at once). Anyone whose "
          "position has «Expel»: «Expel from the guild…» on others' cards (never the master's); on your own card "
          "«Leave the guild…». Those ask at the window's foot, the reason optional - «Cancel» or Esc goes back. No "
          "old grey window of the game opens. A member not in the game: no «Write», «Invite to the party», «Add to "
          "friends» (the server answers each «not online»); «Expel from the guild…» and the box stay. At 125 % on a "
          "1080 screen the window stands in the middle, room over it and under it.",
          "Alt+G — «Учасники», клацніть рядок учасника. Майстер: під ім'ям поле з посадою — клік відкриває посади з "
          "їхніми правами й податком (вибір одразу змінює посаду). Кожен, чия посада має «Вигнання»: «Вигнати з "
          "гільдії…» в картках інших (ніколи — майстра); у своїй картці «Вийти з гільдії…». Вони питають унизу "
          "вікна, причина не обов'язкова — «Скасувати» чи Esc повертає. Старе сіре вікно гри не відкривається. "
          "Учасник не в грі: немає «Написати», «Запросити в групу», «У друзі» (сервер на кожну відповідає «не в "
          "грі»); «Вигнати з гільдії…» і поле лишаються. На 125 % і екрані 1080 вікно стоїть посередині, місце "
          "і над ним, і під ним.",
          "Alt+G — «Участники», щёлкните строку участника. Мастер: под именем поле с должностью — щелчок открывает "
          "должности с их правами и налогом (выбор сразу меняет должность). Каждый, чья должность имеет «Изгнание»: "
          "«Изгнать из гильдии…» в карточках других (никогда — мастера); в своей карточке «Покинуть гильдию…». Они "
          "спрашивают внизу окна, причина необязательна — «Отмена» или Esc возвращает. Старое серое окно игры не "
          "открывается. Участник не в игре: нет «Написать», «Пригласить в группу», «В друзья» (сервер на каждую "
          "отвечает «не в игре»); «Изгнать из гильдии…» и поле остаются. На 125 % и экране 1080 окно стоит "
          "посередине, место и над ним, и под ним."}},
        {"guild_positions_27b6", "3.0.27-beta.6", "interface.guild",
         {"Guild: the master's position editor",
          "Гільдія: редактор посад майстра",
          "Гильдия: редактор должностей мастера"},
         {"The master: Alt+G - «Positions», click a position, then «Change»: in the side its name, the «Invite» and "
          "«Expel» switches with their words, the tax with - and + (0-50 %), «Save» and «Cancel». The list's head "
          "has «Rights»; a long name ends with «…»; «no rights» reads on the picked row too. The master's own "
          "position: the name and the tax only. Esc or «Cancel» changes nothing.",
          "Майстер: Alt+G — «Посади», клацніть посаду, тоді «Змінити»: збоку її назва, перемикачі «Запрошення» й "
          "«Вигнання» зі своїми словами, податок з – і + (0–50 %), «Зберегти» й «Скасувати». У шапці списку є "
          "«Права»; довга назва закінчується «…»; «без прав» читається й у вибраному рядку. Посада самого майстра: "
          "лише назва й податок. Esc чи «Скасувати» нічого не змінюють.",
          "Мастер: Alt+G — «Должности», щёлкните должность, затем «Изменить»: сбоку её название, переключатели "
          "«Приглашение» и «Изгнание» со своими словами, налог с – и + (0–50 %), «Сохранить» и «Отмена». В шапке "
          "списка есть «Права»; длинное название заканчивается «…»; «без прав» читается и в выбранной строке. "
          "Должность самого мастера: только название и налог. Esc или «Отмена» ничего не меняют."}},
        // 3.0.27-beta.6 (the laptop's ui check 15.12: the white icons 2.81 on the blue at 0.86 over the white line)
        {"chat_round_buttons_27b6", "3.0.27-beta.6", "interface.chat_look",
         {"Chat «Classic»: solid blue round buttons",
          "Чат «Класичний»: суцільні сині круглі кнопки",
          "Чат «Классический»: сплошные синие круглые кнопки"},
         {"The chat's look «Classic»: the round buttons at the white line's right (the whispered list, the "
          "channels) solid blue, their white icons clear; under the mouse a deeper blue, open the deepest.",
          "Вигляд чату «Класичний»: круглі кнопки праворуч на білому рядку (з ким шепотілися, канали) суцільно "
          "сині, білі значки на них чіткі; під мишею синій глибший, відкрита — найглибший.",
          "Вид чата «Классический»: круглые кнопки справа на белой строке (с кем шептались, каналы) сплошные "
          "синие, белые значки на них чёткие; под мышью синий глубже, открытая — самый глубокий."}},
        {"interface_size_windows_27b5", "3.0.27-beta.5", "interface.size",
         {"Interface: «Auto» size by the Windows scale",
          "Інтерфейс: розмір «Авто» за масштабом Windows",
          "Интерфейс: размер «Авто» по масштабу Windows"},
         {"Windows at 125 % or 150 % (most laptops) and the game in full screen: the new interface's panels and "
          "windows as large as Windows makes everything, up to 130 %. Alt+O - «Interface» - «Main» - «Interface "
          "size» = «Auto»; «100 %» brings the old size back.",
          "Windows на 125 % чи 150 % (більшість ноутбуків) і гра на весь екран: панелі й вікна нового інтерфейсу "
          "такі великі, як Windows робить усе, до 130 %. Alt+O — «Інтерфейс» — «Головне» — «Розмір інтерфейсу» = "
          "«Авто»; «100 %» повертає старий розмір.",
          "Windows на 125 % или 150 % (большинство ноутбуков) и игра на весь экран: панели и окна нового интерфейса "
          "такие крупные, как Windows делает всё, до 130 %. Alt+O — «Интерфейс» — «Главное» — «Размер интерфейса» = "
          "«Авто»; «100 %» возвращает старый размер."}},
        {"guild_alliance_27b4", "3.0.27-beta.4", "interface.guild",
         {"Guild: alliances in our windows",
          "Гільдія: союзи в наших вікнах",
          "Гильдия: союзы в наших окнах"},
         {"When another guild's master offers your guild an alliance: our card «Guild alliance» with that guild's "
          "name, «Accept» and «Decline» (not the game's grey window). The master: on «Information» the allies and "
          "enemies are clickable, a hint under them; a click asks at the foot «End the alliance with …?» - «Cancel» "
          "goes back.",
          "Коли майстер іншої гільдії пропонує вашій гільдії союз: наша картка «Союз гільдій» з назвою тієї гільдії, "
          "«Прийняти» й «Відмовити» (не сіре вікно гри). Майстер: на «Інформація» союзників і ворогів можна "
          "клацнути, під ними підказка; клік питає внизу «Розірвати союз з «…»?» — «Скасувати» повертає.",
          "Когда мастер другой гильдии предлагает вашей гильдии союз: наша карточка «Союз гильдий» с названием той "
          "гильдии, «Принять» и «Отказать» (не серое окно игры). Мастер: на «Информация» союзников и врагов можно "
          "щёлкнуть, под ними подсказка; щелчок спрашивает внизу «Разорвать союз с «…»?» — «Отмена» возвращает."}},
        {"guild_emblem_27b4", "3.0.27-beta.4", "interface.guild",
         {"Guild: the emblem from the emblem folder",
          "Гільдія: емблема з теки emblem",
          "Гильдия: эмблема из папки emblem"},
         {"The master: Alt+G - «Information» - «Emblem…»: the pictures of the game's emblem folder with their sizes; "
          "the 24×24 ones clickable, the others grey with why; «Open the emblem folder» shows it in Explorer. A click "
          "on a picture asks at the foot «Set the emblem …?» - «Cancel» goes back.",
          "Майстер: Alt+G — «Інформація» — «Емблема…»: картинки з теки emblem гри з їхніми розмірами; 24×24 можна "
          "клацнути, інші сірі з поясненням; «Відкрити теку emblem» показує її в Провіднику. Клік по картинці питає "
          "внизу «Поставити емблему «…»?» — «Скасувати» повертає.",
          "Мастер: Alt+G — «Информация» — «Эмблема…»: картинки из папки emblem игры с их размерами; 24×24 можно "
          "щёлкнуть, остальные серые с пояснением; «Открыть папку emblem» показывает её в Проводнике. Щелчок по "
          "картинке спрашивает внизу «Поставить эмблему «…»?» — «Отмена» возвращает."}},
        // 3.0.27-beta.2 (found reading the card's actions 15.12: «У друзі» did nothing, the master's «Посада й
        // вигнання…» sent the friend request)
        {"guild_friend_27b2", "3.0.27-beta.2", "interface.guild",
         {"Guild: «Add to friends» sends the request",
          "Гільдія: «У друзі» надсилає запит",
          "Гильдия: «В друзья» отправляет запрос"},
         {"On a guildmate who agreed to it: in «Members» click their row, then «Add to friends» - the friend request "
          "goes.",
          "На учасникові, який погодився: в «Учасники» клацніть його рядок, тоді «У друзі» — запит у друзі йде.",
          "На участнике, который согласился: в «Участники» щёлкните его строку, затем «В друзья» — запрос в друзья "
          "идёт."}},
        // 3.0.27-beta.2 (two players' reports: the game's old «Інформація» during a map's «Please wait»)
        {"guild_map_load_27b2", "3.0.27-beta.2", "interface.guild",
         {"No old guild window while a map loads",
          "Без старого вікна гільдії під час завантаження карти",
          "Без старого окна гильдии во время загрузки карты"},
         {"In a guild, go through a few warps or teleports: during «Please wait» no old guild window («Information» in "
          "the game's grey look) shows, and Alt+G still opens the new one.",
          "У гільдії пройдіть кілька порталів чи телепортів: під час «Please wait» не з'являється старе вікно гільдії "
          "(«Інформація» в сірому вигляді гри), а Alt+G і далі відкриває нове.",
          "В гильдии пройдите несколько порталов или телепортов: во время «Please wait» не появляется старое окно "
          "гильдии («Информация» в сером виде игры), а Alt+G по-прежнему открывает новое."}},
        // 3.0.27-beta.1 (the owner 15.12: «гильдчат кажется не работает если нажать на вкладку гильдия» - his log: two
        // lines «to those near» right after he joined a guild; a fixed tab never turned the line's channel)
        {"guild_tab_channel_27b1", "3.0.27-beta.1", "interface.chat",
         {"Click «Party»: the words go to the party",
          "Клік по «Група»: слова йдуть у групу",
          "Щелчок по «Группа»: слова идут в группу"},
         {"Left to see («Guild» seen 15.12 over MCP: the chip «Guild», the line in «Guild» and «All»): in a party, "
          "click the chat's «Party» tab and type a line - the chip says «Party», Enter sends the words to the party.",
          "Лишилося побачити («Гільдія» бачили 15.12 через MCP: чип «Гільдія», рядок у «Гільдія» та «Усі»): у групі "
          "клацніть вкладку чату «Група» й наберіть рядок — чип каже «Група», Enter надсилає слова в групу.",
          "Осталось увидеть («Гильдия» видели 15.12 через MCP: чип «Гильдия», строка в «Гильдия» и «Все»): в группе "
          "щёлкните вкладку чата «Группа» и наберите строку — чип говорит «Группа», Enter отправляет слова в группу."}},
        // 3.0.26-beta.36 (the night login's MCP check 15.12 05:04: the server's line a full row in «Усі», none in
        // «Події»; no «Server» tab and no «Шепіт» number - the .27 card's rest seen)
        {"server_whisper_event_26b36", "3.0.26-beta.36", "interface.chat",
         {"The server's whisper at a night entry: in «Events»",
          "Шепіт сервера під час нічного входу: у «Події»",
          "Шёпот сервера при ночном входе: в «События»"},
         {"Enter the game at night (the server says «Night Mode is already active» by a whisper from «Server»): the "
          "line is in «Events» too; in «All» a whole row, as before (with «Events as one faint row each» on - one "
          "faint row, as the entry's other short lines). No «Server» tab and no number on «Whisper» - seen 15.12.",
          "Увійдіть у гру вночі (сервер каже «Night Mode is already active» шепотом від «Server»): рядок є й у "
          "«Події»; в «Усі» — цілий рядок, як і раніше (з «Події одним блідим рядком» — один блідий рядок, як інші "
          "короткі рядки входу). Вкладки «Server» і числа на «Шепіт» немає — бачили 15.12.",
          "Войдите в игру ночью (сервер говорит «Night Mode is already active» шёпотом от «Server»): строка есть и в "
          "«События»; во «Все» — целая строка, как и раньше (с «События одной бледной строкой» — одна бледная строка, "
          "как другие короткие строки входа). Вкладки «Server» и числа на «Шёпот» нет — видели 15.12."}},
        // 3.0.26-beta.35 (the MCP check 15.12 04:24: the experience strip's tip over the chat's whisper name field -
        // the tip's band reached the line's lowest 12 px)
        {"exp_tip_band_26b35", "3.0.26-beta.35", "interface.exp_bars",
         {"The experience strip's tip: not over a window",
          "Підказка смужки досвіду: не над вікном",
          "Подсказка полоски опыта: не над окном"},
         {"Left to see (the chat's line seen 15.12): move «Items» down to the experience strip and rest the mouse on "
          "the window's lowest edge, just over the strip: no tip («Base N % · …») over the window.",
          "Лишилося побачити (рядок чату бачили 15.12): посуньте «Речі» вниз до смужки досвіду й затримайте мишу на "
          "нижньому краї вікна, просто над смужкою: підказки («Base N % · …») над вікном немає.",
          "Осталось увидеть (строку чата видели 15.12): сдвиньте «Вещи» вниз к полоске опыта и задержите мышь на "
          "нижнем краю окна, прямо над полоской: подсказки («Base N % · …») над окном нет."}},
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
         {"The new chat on. Left to see (the rest seen 15.12): 1) ↑ ↓ in the line bring the lines sent before. 2) "
          "After a click on the world (or Esc) the arrows walk (with «Walking with the arrows», Alt+O → «Controls» → "
          "«Keys»). 3) The mouse chooses words in the line; Ctrl+C, Ctrl+X, Ctrl+V. 4) Over 70 letters (up to 255) "
          "the line goes as several, cut between words. 5) Ctrl+Enter - to the party, «/w Name words» and «/r» as "
          "before. 6) The game's battle mode: Enter opens and closes the typing as before. The pad's keyboard types "
          "into the same line. uaro-graphics.log: «chat: the own line sent». Off: Alt+O → «Interface» → «Chat» → "
          "«The chat's own input line» - the game's field as before.",
          "Новий чат увімкнено. Лишилося побачити (решту перевірено 15.12): 1) ↑ ↓ у рядку повертають надіслані "
          "рядки. 2) Після клацання по світу (або Esc) стрілки ведуть персонажа (з «Ходьба стрілками», Alt+O → "
          "«Керування» → «Клавіші»). 3) Миша виділяє слова в рядку; Ctrl+C, Ctrl+X, Ctrl+V. 4) Понад 70 літер (до "
          "255) рядок іде кількома, розрізаний між словами. 5) Ctrl+Enter — у групу, «/w Ім'я слова» і «/r» — як "
          "раніше. 6) Бойовий режим гри: Enter відкриває й закриває набір, як раніше. Клавіатура геймпада пише в той "
          "самий рядок. uaro-graphics.log: «chat: the own line sent». Вимкнути: Alt+O → «Інтерфейс» → «Чат» → "
          "«Власний рядок введення чату» — поле гри, як раніше.",
          "Новый чат включён. Осталось увидеть (остальное проверено 15.12): 1) ↑ ↓ в строке возвращают отправленные "
          "строки. 2) После щелчка по миру (или Esc) стрелки ведут персонажа (с «Ходьба стрелками», Alt+O → "
          "«Управление» → «Клавиши»). 3) Мышь выделяет слова в строке; Ctrl+C, Ctrl+X, Ctrl+V. 4) Больше 70 букв (до "
          "255) строка уходит несколькими, разрезанная между словами. 5) Ctrl+Enter — в группу, «/w Имя слова» и "
          "«/r» — как раньше. 6) Боевой режим игры: Enter открывает и закрывает набор, как раньше. Клавиатура "
          "геймпада пишет в ту же строку. uaro-graphics.log: «chat: the own line sent». Выключить: Alt+O → "
          "«Интерфейс» → «Чат» → «Собственная строка ввода чата» — поле игры, как раньше."}},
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
         {"The new chat on, the look «Classic». Left to see (the rest seen 15.12): 1) The rows' colours as the game "
          "writes them: «Name : words» white, your own green, the party's amber or pink with no «[Party]», the "
          "guild's light green, «( From Name ) : words» yellow. 2) After a whisper the left round button lists the "
          "ones you whispered with - a name clicked, the whisper goes to them. 3) The mouse choosing words in the "
          "line: lit blue. uaro-graphics.log: «chat: [interface] chat_look = classic».",
          "Новий чат увімкнено, вигляд «Класичний». Лишилося побачити (решту перевірено 15.12): 1) Кольори рядків "
          "так, як пише гра: «Ім'я : слова» білим, ваші — зеленим, групи — бурштиновим або рожевим без «[Група]», "
          "гільдії — світло-зеленим, «( From Ім'я ) : слова» — жовтим. 2) Після шепоту ліва кругла кнопка показує, з "
          "ким ви шепотілися: клік на ім'я — шепіт іде цій людині. 3) Миша виділяє слова в рядку: вони підсвічені "
          "синім. uaro-graphics.log: «chat: [interface] chat_look = classic».",
          "Новый чат включён, вид «Классический». Осталось увидеть (остальное проверено 15.12): 1) Цвета строк так, "
          "как пишет игра: «Имя : слова» белым, ваши — зелёным, группы — янтарным или розовым без «[Группа]», "
          "гильдии — светло-зелёным, «( From Имя ) : слова» — жёлтым. 2) После шёпота левая круглая кнопка "
          "показывает, с кем вы шептались: клик по имени — шёпот идёт этому человеку. 3) Мышь выделяет слова в "
          "строке: они подсвечены синим. uaro-graphics.log: «chat: [interface] chat_look = classic»."}},
        // 3.0.26-beta.4 (the chat's way B, stage 3; «Події» - the owner 13.12 «ок»; the events my call for his «делай
        // как лучше будет»): each line's kind from its packet; the events; the server's lines out of «Гільдія»
        {"chat_events_26b4", "3.0.26-beta.4", "interface.chat",
         {"The chat's «Events» and the lines' kinds by the server's packets",
          "«Події» чату і види рядків за пакетами сервера",
          "«События» чата и виды строк по пакетам сервера"},
         {"The new chat on. 1) The tab «Battle» is «Events» now: the hits, kills, things picked up, experience and "
          "the game's short lines. In «All» each of these is one dim row, «…» where it is cut. 2) Pick up a thing: "
          "one line «Picked up: NAME ×N», no «You got NAME (N).». 3) Print Screen: «Screenshot saved: screen….jpg» - "
          "no folder path. 4) Two or three buffs at once from a priest: one line «A · B». 5) «Experience Gained» "
          "with @showexp and NPC messages to you are no longer «[Guild] ...» and not in «Guild» (the welcome seen "
          "right 15.12); an experience of 0 and 0 is not shown. 6) A long whisper (two rows): under the person's own "
          "whisper tab both rows. uaro-graphics.log: «chat: a line's kind by its packet».",
          "Новий чат увімкнено. 1) Вкладка «Бій» тепер «Події»: удари, вбивства, підібране, досвід і короткі рядки "
          "гри. В «Усі» кожен такий — один тьмяний рядок, «…» там, де обрізано. 2) Підберіть річ: один рядок "
          "«Підібрано: НАЗВА ×N», без «You got НАЗВА (N).». 3) Print Screen: «Знімок збережено: screen….jpg» — без "
          "шляху до теки. 4) Два-три бафи від прієста разом: один рядок «A · B». 5) «Experience Gained» з @showexp і "
          "повідомлення NPC вам більше не «[Гільдія] ...» і не в «Гільдія» (привітання перевірено 15.12); досвід 0 і "
          "0 не показується. 6) Довгий шепіт (два рядки): у вкладці шепоту з цією людиною — обидва рядки. "
          "uaro-graphics.log: «chat: a line's kind by its packet».",
          "Новый чат включён. 1) Вкладка «Бой» теперь «События»: удары, убийства, подобранное, опыт и короткие "
          "строки игры. Во «Все» каждая такая — одна тусклая строка, «…» там, где обрезано. 2) Подберите вещь: одна "
          "строка «Подобрано: НАЗВАНИЕ ×N», без «You got НАЗВАНИЕ (N).». 3) Print Screen: «Снимок сохранён: "
          "screen….jpg» — без пути к папке. 4) Два-три бафа от приста сразу: одна строка «A · B». 5) «Experience "
          "Gained» с @showexp и сообщения NPC вам больше не «[Гильдия] ...» и не в «Гильдия» (приветствие проверено "
          "15.12); опыт 0 и 0 не показывается. 6) Длинный шёпот (две строки): во вкладке шёпота с этим человеком — "
          "обе строки. uaro-graphics.log: «chat: a line's kind by its packet»."}},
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
