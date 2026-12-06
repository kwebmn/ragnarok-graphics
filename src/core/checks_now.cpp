#include "core/checks_now.hpp"

#include <algorithm>
#include <functional>
#include <sstream>

namespace uagfx::checksnow {

const std::vector<Check>& all() {
    static const std::vector<Check> list = {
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
        // 3.0.24-beta.154 (6.12, R-9D2DCR - the .152 line's answer: the game's mode manager written over by projected
        // vertices): a model node's vertices into a room of ours - the game's own holds 3000 and malangdo's ship
        // (3431) wrote past it over its mode manager and its resources' tree; bif_fild01/02's lookout 3428,
        // dicastes02's 4652
        {"malangdo_ship_154", "3.0.24-beta.154", "",
         {"Malangdo, bif_fild01/02 and dicastes02 without a crash: the big models fit",
          "Malangdo, bif_fild01/02 і dicastes02 без вильоту: великі моделі вміщаються",
          "Malangdo, bif_fild01/02 и dicastes02 без вылета: большие модели помещаются"},
         {"@warp malangdo, look at the big ship by the pier (in the 3D view too) and stay 2 minutes - no crash. "
          "uaro-graphics.log at the start: «models: their projected vertices in a room of ours for 65536 ...»; once "
          "the ship is in sight: «models: a node of 3431 vertices projected - ... ours holds it whole». No «mode "
          "guard: ... met no game mode» line any more. The same on bif_fild01 by the flower lookout (3428).",
          "@warp malangdo, подивіться на великий корабель біля пристані (і в 3D-виді) і побудьте там 2 хвилини - без "
          "вильоту. uaro-graphics.log на початку: «models: their projected vertices in a room of ours for 65536 "
          "...»; щойно корабель у полі зору: «models: a node of 3431 vertices projected - ... ours holds it whole». "
          "Рядка «mode guard: ... met no game mode» більше немає. Те саме на bif_fild01 біля квіткової оглядової "
          "вежі (3428).",
          "@warp malangdo, посмотрите на большой корабль у пристани (и в 3D-виде) и побудьте там 2 минуты - без "
          "вылета. uaro-graphics.log в начале: «models: their projected vertices in a room of ours for 65536 ...»; "
          "как только корабль в поле зрения: «models: a node of 3431 vertices projected - ... ours holds it whole». "
          "Строки «mode guard: ... met no game mode» больше нет. То же на bif_fild01 у цветочной смотровой башни "
          "(3428)."}},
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
        // 3.0.24-beta.151 (5.12, the owner's «да» to the crash reports and malangdo): the game's cache under its own
        // lock while a map's models load; a player's figure's class checked by the client's names (R-NX46YS)
        {"malangdo_lock_151", "3.0.24-beta.151", "",
         {"Malangdo opens without a crash; the log tells the cache's waits",
          "Malangdo відкривається без вильоту; журнал показує очікування кешу",
          "Malangdo открывается без вылета; журнал показывает ожидания кэша"},
         {"@warp malangdo 3 times (and once by its ship from alberta) - no crash, the map's models all come. "
          "uaro-graphics.log at the start: «resources: 5 of the game's 5 cache functions with no lock take its lock "
          "while a map's models load», «actor class: a player's figure's class checked by the names (caught)». After "
          "malangdo lines «resources: a file's unload waited ... ms for the map's model loader» may come - the moments "
          "the crash came from, now waited for. A freeze on malangdo - send the report.",
          "@warp malangdo 3 рази (і раз кораблем з alberta) - без вильоту, усі моделі карти з'являються. "
          "uaro-graphics.log на початку: «resources: 5 of the game's 5 cache functions with no lock take its lock "
          "while a map's models load», «actor class: a player's figure's class checked by the names (caught)». Після "
          "malangdo можуть бути рядки «resources: a file's unload waited ... ms for the map's model loader» - моменти, "
          "з яких був виліт, тепер з очікуванням. Гра завмерла на malangdo - надішліть звіт.",
          "@warp malangdo 3 раза (и раз кораблём из alberta) - без вылета, все модели карты появляются. "
          "uaro-graphics.log в начале: «resources: 5 of the game's 5 cache functions with no lock take its lock "
          "while a map's models load», «actor class: a player's figure's class checked by the names (caught)». После "
          "malangdo могут быть строки «resources: a file's unload waited ... ms for the map's model loader» - моменты, "
          "из-за которых был вылет, теперь с ожиданием. Игра зависла на malangdo - отправьте отчёт."}},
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
        // 3.0.24-beta.147 (5.12, the owner's «да» to the builder's server-items.grf, «Оновлення клієнта» row 63): the
        // server's items' pictures and cards' illustrations from the update, named only where the game finds them
        {"item_pictures_147", "3.0.24-beta.147", "",
         {"The server's items have their own pictures, its cards their illustrations",
          "Предмети сервера мають власні картинки, карти - ілюстрації",
          "У предметов сервера свои картинки, у карт - иллюстрации"},
         {"Start the game with «Play» in the app: it downloads updates\\2026-12-05-server-items.grf (23 MB) once. "
          "@item 11621 (Red Syrup) and @item 1320 (Diva Axe): the bag and «obtained» show their icons, not a red "
          "«no» sign; drop one - its picture lies on the ground. Right click the Scaraba Card (@item 4505): its "
          "illustration. uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 1190 ... added», «item "
          "card illustrations: ...num2cardillustnametable.txt - 314 ... added». Without the update: «... left out - "
          "their pictures in none of the game's files» and the red sign stays.",
          "Запустіть гру кнопкою «Грати» в програмі: вона один раз завантажить updates\\2026-12-05-server-items.grf "
          "(23 МБ). @item 11621 (Red Syrup) і @item 1320 (Diva Axe): у сумці й в «obtained» їхні іконки, а не "
          "червоний знак заборони; викиньте один - на землі лежить його картинка. Правий клік на Scaraba Card "
          "(@item 4505): її ілюстрація. uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 1190 ... "
          "added», «item card illustrations: ...num2cardillustnametable.txt - 314 ... added». Без оновлення: «... "
          "left out - their pictures in none of the game's files», і червоний знак лишається.",
          "Запустите игру кнопкой «Играть» в программе: она один раз скачает updates\\2026-12-05-server-items.grf "
          "(23 МБ). @item 11621 (Red Syrup) и @item 1320 (Diva Axe): в сумке и в «obtained» их иконки, а не "
          "красный знак запрета; выбросьте один - на земле лежит его картинка. Правый клик по Scaraba Card "
          "(@item 4505): её иллюстрация. uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 1190 ... "
          "added», «item card illustrations: ...num2cardillustnametable.txt - 314 ... added». Без обновления: «... "
          "left out - their pictures in none of the game's files», и красный знак остаётся."}},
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
        // 3.0.24-beta.145 (5.12, «сделай по максимуму»: a server's card a red «no» sign in the bag; z_agit, itemmall,
        // schg_cas04/05 with the client's blank minimaps)
        {"card_pictures_145", "3.0.24-beta.145", "",
         {"The server's cards have a picture, blank minimaps show the scheme",
          "Карти сервера мають картинку, порожні мінікарти показують схему",
          "У карт сервера есть картинка, пустые миникарты показывают схему"},
         {"@item 4505 (Scaraba Card): the bag and «obtained» show the card's picture, not a red «no» sign - as 595 "
          "more of the server's cards and 92 items like the client's (Claymore_C, «Illusion War Axe»). @warp z_agit "
          "100 100 (also itemmall, schg_cas04): the minimap draws «Scheme», the map's walkable cells, not an empty "
          "square. uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 688 ... added», «minimap: "
          "z_agit's picture ... blank».",
          "@item 4505 (Scaraba Card): у сумці й у «obtained» картинка карти, а не червоний знак заборони - так само ще "
          "595 карт сервера і 92 предмети, схожі на клієнтські (Claymore_C, «Illusion War Axe»). @warp z_agit 100 100 "
          "(і itemmall, schg_cas04): мінікарта малює «Scheme» - прохідні клітинки карти, а не порожній квадрат. "
          "uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 688 ... added», «minimap: z_agit's "
          "picture ... blank».",
          "@item 4505 (Scaraba Card): в сумке и в «obtained» картинка карты, а не красный знак запрета - так же ещё "
          "595 карт сервера и 92 предмета, похожих на клиентские (Claymore_C, «Illusion War Axe»). @warp z_agit 100 "
          "100 (и itemmall, schg_cas04): миникарта рисует «Scheme» - проходимые клетки карты, а не пустой квадрат. "
          "uaro-graphics.log: «item pictures: ...idnum2itemresnametable.txt - 688 ... added», «minimap: z_agit's "
          "picture ... blank»."}},
        // 3.0.24-beta.144 (5.12, «чтобы ты или сборщик все проверили и сами загрузили»): the names of the server's new
        // maps come with the client's files from the site; the MCP start brings them as «Грати» does
        {"map_names_144", "3.0.24-beta.144", "",
         {"The server's new maps have names", "Нові карти сервера мають назви", "У новых карт сервера есть названия"},
         {"The names come from the site with the client's files (data\\english\\mapnametable.txt and three copies). "
          "@warp que_san04: the minimap says «Holy Ground», force_5-1 «Time Limit Fight», dic_dun03 «Skarava Hall», "
          "not the map's code. uaro-graphics.log: «minimap: 830 names of maps from the client's mapnametable.txt».",
          "Назви приходять із сайту разом із файлами клієнта (data\\english\\mapnametable.txt і три копії). "
          "@warp que_san04: мінікарта пише «Holy Ground», force_5-1 - «Time Limit Fight», dic_dun03 - «Skarava "
          "Hall», а не код карти. uaro-graphics.log: «minimap: 830 names of maps from the client's "
          "mapnametable.txt».",
          "Названия приходят с сайта вместе с файлами клиента (data\\english\\mapnametable.txt и три копии). "
          "@warp que_san04: миникарта пишет «Holy Ground», force_5-1 - «Time Limit Fight», dic_dun03 - «Skarava "
          "Hall», а не код карты. uaro-graphics.log: «minimap: 830 names of maps from the client's "
          "mapnametable.txt»."}},
        // 3.0.24-beta.143 (5.12, the 23 new maps walked through: Bossnia and the sanctuary maps unlike their own)
        {"new_maps_look_143", "3.0.24-beta.143", "",
         {"Bossnia and the sanctuary maps look as the maps they are made of",
          "Bossnia та карти святилища виглядають як карти, з яких їх зроблено",
          "Bossnia и карты святилища выглядят как карты, из которых они сделаны"},
         {"@warp bossnia_01 in the 3D view: a rock vault over the passages as on gef_dun03, the sound echoes as in a "
          "cave. uaro-graphics.log: «3D sky: bossnia_01 - a vault over its passages ...». The floors of que_temsky and "
          "que_san04 reflect as on ra_temsky and ra_san04, z_agit's floor has a faint gloss as job_prist's.",
          "@warp bossnia_01 у 3D: над проходами кам'яне склепіння, як на gef_dun03, звук луною, як у печері. "
          "uaro-graphics.log: «3D sky: bossnia_01 - a vault over its passages ...». Підлоги que_temsky і que_san04 "
          "відбивають, як на ra_temsky і ra_san04, підлога z_agit ледь блищить, як у job_prist.",
          "@warp bossnia_01 в 3D: над проходами каменный свод, как на gef_dun03, звук эхом, как в пещере. "
          "uaro-graphics.log: «3D sky: bossnia_01 - a vault over its passages ...». Полы que_temsky и que_san04 "
          "отражают, как на ra_temsky и ra_san04, пол z_agit слегка блестит, как у job_prist."}},
        // 3.0.24-beta.142 (5.12: .137-.141 died at the start - a '#' in a server item name, the game's table split)
        {"game_starts_142", "3.0.24-beta.142", "",
         {"The game starts again (the server's item names no longer break its table)",
          "Гра знову запускається (імена предметів із сервера більше не ламають її таблицю)",
          "Игра снова запускается (имена предметов с сервера больше не ломают её таблицу)"},
         {"The game comes to its login screen. uaro-graphics.log: «item names: ...IdNum2ItemDisplayNameTable.txt - "
          "3288 ... added», then «item names: ...IdNum2itemDescTable.txt - 216 ... added», then «uaRO Graphics "
          "3.0.24-beta.142 in ...». Item 32404 is named «Engine pile bunker».",
          "Гра доходить до екрана входу. uaro-graphics.log: «item names: ...IdNum2ItemDisplayNameTable.txt - 3288 ... "
          "added», далі «item names: ...IdNum2itemDescTable.txt - 216 ... added», далі «uaRO Graphics 3.0.24-beta.142 "
          "in ...». Предмет 32404 зветься «Engine pile bunker».",
          "Игра доходит до экрана входа. uaro-graphics.log: «item names: ...IdNum2ItemDisplayNameTable.txt - 3288 ... "
          "added», дальше «item names: ...IdNum2itemDescTable.txt - 216 ... added», дальше «uaRO Graphics "
          "3.0.24-beta.142 in ...». Предмет 32404 называется «Engine pile bunker»."}},
        // 3.0.24-beta.141 (5.12: .140 on the owner's PC gone within 5 s of its start, not a line in any log)
        {"early_log_141", "3.0.24-beta.141", "",
         {"The game's log from its very start: a crash before the window is told",
          "Лог гри від самого запуску: падіння до вікна записане",
          "Лог игры с самого запуска: падение до окна записано"},
         {"uaro-graphics.log starts with «start: uaRO Graphics ... loaded in ...», then «start: the game's first file "
          "read: ...». A game gone before its window: «crash: exception ... at <module>+0x...» or «start: the game "
          "ends ... before its window».",
          "uaro-graphics.log починається з «start: uaRO Graphics ... loaded in ...», далі «start: the game's first "
          "file read: ...». Гра, що зникла до вікна: «crash: exception ... at <module>+0x...» або «start: the game "
          "ends ... before its window».",
          "uaro-graphics.log начинается с «start: uaRO Graphics ... loaded in ...», дальше «start: the game's first "
          "file read: ...». Игра, пропавшая до окна: «crash: exception ... at <module>+0x...» или «start: the game "
          "ends ... before its window»."}},
        // 3.0.24-beta.140 (the client build session 5.12: the 23 maps are the client's aliases; player logs: «map
        // objects: arug_cas05.rsw / lhz_airport.rsw is in neither ...»)
        {"res_names_140", "3.0.24-beta.140", "",
         {"Maps the game knows by another name: the driver finds their files",
          "Карти, які гра знає під іншим ім'ям: драйвер знаходить їхні файли",
          "Карты, которые игра знает под другим именем: драйвер находит их файлы"},
         {"lhz_airport, the PvP and guild rooms, arug_cas04/05, 06guild_01-08, bossnia_01-04 (196 maps of the server). "
          "uaro-graphics.log at the start: «game files: N names the game loads by others (data\\resnametable.txt from "
          "data.grf)»; on such a map «map objects: lhz_airport from data.grf - ...» instead of «is in neither».",
          "lhz_airport, PvP- і гільдійські кімнати, arug_cas04/05, 06guild_01-08, bossnia_01-04 (196 карт сервера). "
          "uaro-graphics.log на старті: «game files: N names the game loads by others (data\\resnametable.txt from "
          "data.grf)»; на такій карті «map objects: lhz_airport from data.grf - ...» замість «is in neither».",
          "lhz_airport, PvP- и гильдейские комнаты, arug_cas04/05, 06guild_01-08, bossnia_01-04 (196 карт сервера). "
          "uaro-graphics.log на старте: «game files: N names the game loads by others (data\\resnametable.txt from "
          "data.grf)»; на такой карте «map objects: lhz_airport from data.grf - ...» вместо «is in neither»."}},
        // 3.0.24-beta.139 (the owner 5.12 «делай» on «своя метка клиента для сервера»)
        {"login_mark_139", "3.0.24-beta.139", "",
         {"Network: the map login marked as uaRO Graphics",
          "Мережа: вхід на карту позначено як uaRO Graphics",
          "Сеть: вход на карту отмечен как uaRO Graphics"},
         {"Enter the game: it logs in and changes maps as before. uaro-graphics\\logs\\uaro-pad.log: «map login "
          "marked: UAG 3024, language 1» (2 Ukrainian, 3 Russian) at each map server. The server does not read the "
          "mark yet. Off: the settings app, Diagnostics, «Tell the server it is uaRO Graphics».",
          "Увійдіть у гру: вхід і перехід між картами як раніше. uaro-graphics\\logs\\uaro-pad.log: «map login marked: "
          "UAG 3024, language 1» (2 українська, 3 російська) на кожному сервері карт. Сервер позначку поки не читає. "
          "Вимкнути: програма налаштувань, «Діагностика», «Казати серверу, що це uaRO Graphics».",
          "Войдите в игру: вход и переход между картами как раньше. uaro-graphics\\logs\\uaro-pad.log: «map login "
          "marked: UAG 3024, language 1» (2 украинский, 3 русский) на каждом сервере карт. Сервер отметку пока не "
          "читает. Выключить: программа настроек, «Диагностика», «Говорить серверу, что это uaRO Graphics»."}},
        // 3.0.24-beta.138 (the owner 2.12: «куда пропала настройка звука и музыки в игре?»; 5.12 «делай»)
        {"game_sound_place_138", "3.0.24-beta.138", "",
         {"Settings: the game's music and sounds under «Sound and notifications»",
          "Налаштування: музика і звуки гри у «Звук і сповіщення»",
          "Настройки: музыка и звуки игры в «Звук и уведомления»"},
         {"Alt+O, «Sound and notifications»: «The game's music and sounds» first - «Music» and «Sounds» with their "
          "volumes, as the game's own options window had them. The first entry keeps the game's other four.",
          "Alt+O, «Звук і сповіщення»: першою стоїть «Музика і звуки гри» - «Музика» і «Звуки» з гучністю, як у "
          "власному вікні налаштувань гри. У першому розділі лишилися інші чотири налаштування гри.",
          "Alt+O, «Звук и уведомления»: первой стоит «Музыка и звуки игры» - «Музыка» и «Звуки» с громкостью, как "
          "в собственном окне настроек игры. В первом разделе остались другие четыре настройки игры."}},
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
        // 3.0.24-beta.136 (the testers' docs of 5.12, R-DZPF2T and R-SRDKYB: crashes at a guild storage's thing and
        // at an item with no name; «коли зламали вещь не відображається що вона зламана»)
        {"storage_names_136", "3.0.24-beta.136", "interface.storage",
         {"Storage: a big guild storage, items with no name, broken things",
          "Склад: великий склад гільдії, речі без назви, зламані речі",
          "Склад: большой склад гильдии, вещи без названия, сломанные вещи"},
         {"Open a guild storage with over 1000 things in «Склад»: clothes and weapons under «Спорядження», not "
          "«Витратне»; a right click on any thing shows its card, no crash. Getting an item the client has no name "
          "for (the Dead Branch Box from an old box) no longer closes the game. A broken thing's card starts with a "
          "red «Broken» line.",
          "Відкрийте в «Склад» склад гільдії, де понад 1000 речей: одяг і зброя у «Спорядження», а не у «Витратне»; "
          "ПКМ на будь-якій речі показує її картку, без вильоту. Отримати річ, якої клієнт не знає за назвою (Dead "
          "Branch Box зі старої скриньки), більше не закриває гру. Картка зламаної речі починається червоним "
          "рядком «Зламано».",
          "Откройте в «Склад» склад гильдии, где больше 1000 вещей: одежда и оружие в «Спорядження», а не в "
          "«Витратне»; ПКМ на любой вещи показывает её карточку, без вылета. Получить вещь, которой клиент не знает "
          "по названию (Dead Branch Box из старой шкатулки), больше не закрывает игру. Карточка сломанной вещи "
          "начинается красной строкой «Сломано»."}},
        // 3.0.24-beta.76 (R-3YAQNJ «на краю карти видно артефакти зшивки між картами, потрібно заповнити порожнини»)
        {"gaps_filled_76", "3.0.24-beta.76", "view3d.near_maps",
         {"3D view: no dark lines or pale bands between the maps",
          "3D-режим: між картами немає темних ліній і світлих смуг",
          "3D-режим: между картами нет тёмных линий и светлых полос"},
         {"With «Сусідні карти поруч» drawn, on prt_fild06's south-west shore look south past the sea to Izlude and "
          "prt_fild08: the sea runs on without a straight pale band, and no dark line lies between the maps' ground.",
          "Коли «Сусідні карти поруч» малюються, з південно-західного берега prt_fild06 подивіться на південь через "
          "море на Ізлюд і prt_fild08: море тягнеться без прямої світлої смуги, між землею карт немає темної лінії.",
          "Когда «Сусідні карти поруч» рисуются, с юго-западного берега prt_fild06 посмотрите на юг через море на "
          "Изллюд и prt_fild08: море тянется без прямой светлой полосы, между землёй карт нет тёмной линии."}},
        // 3.0.24-beta.118 (the 3D combat concept, stage 4 - the fan; the owner on the piles: «как справа»)
        {"combat_fan_118", "3.0.24-beta.118", "view3d.fan",
         {"3D view: monsters in one cell drawn apart, in a fan",
          "3D-режим: монстри в одній клітинці - віялом",
          "3D-режим: монстры в одной клетке - веером"},
         {"Let a few monsters chase you in the 3D view until they stand in one cell: they are drawn a little apart, "
          "each its own target for the crosshair; Tab and the keys take the one hitting you, in a pile the most hurt. "
          "Switch: Alt+O -> «3D-режим» -> «Камера й приціл» -> «Монстри в одній клітинці - віялом».",
          "Дайте кільком монстрам гнатися за вами в 3D-режимі, доки вони не стануть в одну клітинку: вони малюються "
          "трохи нарізно, кожен - окрема ціль для прицілу; Tab і клавіші беруть того, хто б'є вас, у купі - "
          "найпораненішого. Вимикач: Alt+O -> «3D-режим» -> «Камера й приціл» -> «Монстри в одній клітинці - віялом».",
          "Дайте нескольким монстрам гнаться за вами в 3D-режиме, пока они не встанут в одну клетку: они рисуются "
          "немного врозь, каждый - отдельная цель для прицела; Tab и клавиши берут того, кто бьёт вас, в куче - самого "
          "раненого. Выключатель: Alt+O -> «3D-режим» -> «Камера й приціл» -> «Монстри в одній клітинці - віялом»."}},
        // 3.0.24-beta.117 (the 3D combat concept, stage 3 - skills; the owner approved the scheme: «да, годится»)
        {"combat_skills_117", "3.0.24-beta.117", "",
         {"3D view: skills land by themselves; Ctrl with the key - by hand",
          "3D-режим: уміння лягають самі; Ctrl з клавішею - вручну",
          "3D-режим: умения ложатся сами; Ctrl с клавишей - вручную"},
         {"In the 3D view press a skill's F-key: an attack skill goes to the locked one, else the one hitting you "
          "or the nearest; Storm Gust and the like by the pad's rules, Sanctuary under you; Heal to the ally at the "
          "crosshair, else to you. Ctrl with the F-key: place it by hand (left click), right click cancels. Turn away "
          "from the locked one: an arrow at the screen's edge.",
          "У 3D-режимі натисніть F-клавішу вміння: бойове йде в закріпленого, інакше в того, хто б'є вас, чи в "
          "найближчого; Storm Gust і подібні - за правилами пада, Sanctuary - під вас; Heal - союзнику біля прицілу, "
          "інакше вам. Ctrl з F-клавішею - поставити вручну (ЛКМ), ПКМ скасовує. Відверніться від закріпленого: "
          "стрілка біля краю екрана.",
          "В 3D-режиме нажмите F-клавишу умения: боевое идёт в закреплённого, иначе в того, кто бьёт вас, или в "
          "ближайшего; Storm Gust и подобные - по правилам пада, Sanctuary - под вас; Heal - союзнику у прицела, "
          "иначе вам. Ctrl с F-клавишей - поставить вручную (ЛКМ), ПКМ отменяет. Отвернитесь от закреплённого: "
          "стрелка у края экрана."}},
        // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки», «делай»); .132 (R-PJA97A
        // «корабль ... дальше в море», «чтобы корабли не врезались», «и не пропадали близко к игроку»)
        {"vessels_132", "3.0.24-beta.132", "view3d.sea_ships",
         {"3D view: ships at sea, boats on lakes", "3D-режим: кораблі в морі, човни на озерах",
          "3D-режим: корабли в море, лодки на озёрах"},
         {"Stand by a sea in the 3D view (alberta's piers, cmd_fild02's beach) and look out a minute or two: a ship "
          "comes out of the haze far out at sea, crosses swaying and goes into it again - never by the cliffs, never "
          "appearing or vanishing in sight (walk toward it: it sails on or lies at anchor). On a map with a lake "
          "or a river (hugel, payon's fields, mjolnir) a boat goes about it slowly, resting now and then, never by the "
          "shore. To switch: Alt+O, 3D view, Sky and horizon, Ships at sea, Boats on lakes.",
          "Станьте біля моря в 3D-режимі (причали alberta, пляж cmd_fild02) і подивіться хвилину-дві: корабель "
          "виринає з серпанку далеко в морі, пропливає, гойдаючись, і знову в ньому зникає - ніколи біля скель, ніколи "
          "не з'являється й не зникає на очах (підійдіть ближче: він пливе далі чи стає на якір). На карті з озером "
          "чи річкою (hugel, поля payon, mjolnir) човен повільно ходить по воді, часом зупиняється, ніколи не біля "
          "берега. Перемкнути: Alt+O, 3D-режим, «Небо й обрій», «Кораблі в морі», «Човни на озерах».",
          "Встаньте у моря в 3D-режиме (причалы alberta, пляж cmd_fild02) и посмотрите минуту-две: корабль выходит "
          "из дымки далеко в море, проплывает, покачиваясь, и снова в ней пропадает - никогда у скал, никогда не "
          "появляется и не пропадает на глазах (подойдите ближе: он плывёт дальше или встаёт на якорь). На карте с "
          "озером или рекой (hugel, поля payon, mjolnir) лодка медленно ходит по воде, иногда останавливается, никогда "
          "не у берега. Переключить: Alt+O, 3D-режим, «Небо и горизонт», «Корабли в море», «Лодки на озёрах»."}},
        // 3.0.24-beta.129 (the owner: «можно ли воду как-то сделать чтобы она была быстрее ... и красивее?», «делай
        // 1-5»; R-K425VA «полосы в воде»)
        {"water_one_sea_129", "3.0.24-beta.129", "view3d.one_sea",
         {"3D view: the sea - no dashes, no band at the horizon, no grid",
          "3D-режим: море - без пунктиру, без смуги біля обрію, без сітки",
          "3D-режим: море - без пунктира, без полосы у горизонта, без сетки"},
         {"Look over a sea in the 3D view (cmd_fild02 by the beach): no dark dashes along the map's edge, no striped "
          "band under the horizon, no picture repeating in a grid; the sky and its clouds in the water. To compare: "
          "Alt+O, 3D view, Sky and horizon, One sea.",
          "Подивіться на море в 3D-режимі (cmd_fild02 біля пляжу): без темного пунктиру по краю карти, без смугастої "
          "смуги під обрієм, без малюнка, що повторюється сіткою; небо й хмари у воді. Порівняти: Alt+O, 3D-режим, "
          "«Небо й обрій», «Одне море».",
          "Посмотрите на море в 3D-режиме (cmd_fild02 у пляжа): без тёмного пунктира по краю карты, без полосатой "
          "полосы под горизонтом, без рисунка, повторяющегося сеткой; небо и облака в воде. Сравнить: Alt+O, "
          "3D-режим, «Небо и горизонт», «Одно море»."}},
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
        // 3.0.24-beta.119 (the owner on .116's: «некрасиво выглядит прицел, огромный и корявый») - .116's check
        {"crosshair_small_119", "3.0.24-beta.119", "view3d.crosshair",
         {"3D view: a small smooth crosshair; the lock's marks",
          "3D-режим: малий гладкий приціл; позначки закріпленого",
          "3D-режим: маленький гладкий прицел; метки закреплённого"},
         {"In the 3D view the crosshair is now as small as the cursor and drawn smooth: four thin corners or a thin "
          "ring about a dot (Alt+O -> «3D-режим» -> «Камера й приціл» -> «Приціл»), pale, warm over a monster, red "
          "over the locked one. Lock one with Tab: the game's ring under its feet, its gem over its head.",
          "У 3D-режимі приціл тепер завбільшки з курсор і гладкий: чотири тонкі кутики або тонке кільце навколо крапки "
          "(Alt+O -> «3D-режим» -> «Камера й приціл» -> «Приціл»), блідий, теплий над монстром, червоний над "
          "закріпленим. Закріпіть монстра Tab: кільце гри під ногами, самоцвіт над головою.",
          "В 3D-режиме прицел теперь размером с курсор и гладкий: четыре тонких уголка или тонкое кольцо вокруг точки "
          "(Alt+O -> «3D-режим» -> «Камера й приціл» -> «Приціл»), бледный, тёплый над монстром, красный над "
          "закреплённым. Закрепите монстра Tab: кольцо игры под ногами, самоцвет над головой."}},
        // 3.0.24-beta.115 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, stage 1; the owner: «ближайший
        // моб выбирается совсем не тот ... когда бьешь он бежит к дальнему мобу»)
        {"combat_targets_115", "3.0.24-beta.115", "",
         {"3D view: the keys hit the one hitting you or the nearest, never a far monster",
          "3D-режим: клавіші б'ють того, хто б'є вас, або найближчого, а не далекого монстра",
          "3D-режим: клавиши бьют того, кто бьёт вас, или ближайшего, а не дальнего монстра"},
         {"Among monsters in the 3D view press Space or 1-9 with nothing locked: the character attacks the one hitting "
          "it, else the nearest. Tab locks those hitting you first; a left click on a monster near the crosshair "
          "locks it, a click past the monsters hits the locked one.",
          "Серед монстрів у 3D-режимі натисніть Пробіл або 1-9, нічого не закріпивши: персонаж атакує того, хто б'є "
          "його, інакше найближчого. Tab спершу закріплює тих, хто б'є вас; ЛКМ по монстру біля прицілу закріплює "
          "його, клік повз монстрів б'є закріпленого.",
          "Среди монстров в 3D-режиме нажмите Пробел или 1-9, ничего не закрепив: персонаж атакует того, кто бьёт "
          "его, иначе ближайшего. Tab сначала закрепляет тех, кто бьёт вас; ЛКМ по монстру у прицела закрепляет "
          "его, клик мимо монстров бьёт закреплённого."}},
        // 3.0.24-beta.113 (the owner on .112: «когда двигаю камеру то мигает», «и когда идешь»; turning in place it
        // held still - DLSS took the cards' history by the ground's motion)
        {"grass_dlss_113", "3.0.24-beta.113", "quality.dlss",
         {"DLSS/DLAA: the 3D grass holds still while walking and moving the camera",
          "DLSS/DLAA: трава в 3D-режимі не мигає, коли йдете й рухаєте камеру",
          "DLSS/DLAA: трава в 3D-режиме не мигает, когда идёте и двигаете камеру"},
         {"With DLAA or DLSS on, walk over a meadow in the 3D view and move the camera round the character: the "
          "grass no longer smears or blinks. Also look at the characters' edges as they run: no trail behind them.",
          "З увімкненим DLAA чи DLSS пройдіться лугом у 3D-режимі й порухайте камеру навколо персонажа: трава "
          "більше не розмазується й не мигає. Гляньте й на краї персонажів, коли вони біжать: за ними немає сліду.",
          "С включённым DLAA или DLSS пройдитесь по лугу в 3D-режиме и подвигайте камеру вокруг персонажа: трава "
          "больше не размазывается и не мигает. Посмотрите и на края персонажей, когда они бегут: за ними нет следа."}},
        // 3.0.24-beta.112 (the owner 30.11 on .111: «похоже», «оставляй такую, можно гуще», «мигает когда иду»,
        // «когда камеру двигаю тоже мигает»)
        {"grass_steady_112", "3.0.24-beta.112", "view3d.grass",
         {"3D view: denser grass that holds still as you walk or turn the camera",
          "3D-режим: густкіша трава, що не мигає, коли йдете чи крутите камеру",
          "3D-режим: более густая трава, которая не мигает, когда идёте или крутите камеру"},
         {"The grass clumps stand closer and carry more blades. Walk across a meadow and turn the camera slowly all "
          "the way round: the grass no longer blinks as a whole at some turns, and no band of clumps changes about "
          "ten steps in front of the character.",
          "Пучки трави стоять тісніше й мають більше травинок. Пройдіться лугом і повільно поверніть камеру "
          "навколо: трава більше не блимає вся разом на деяких поворотах, і смуга пучків приблизно за десять кроків "
          "перед персонажем не змінюється.",
          "Пучки травы стоят теснее и несут больше травинок. Пройдитесь по лугу и медленно поверните камеру "
          "вокруг: трава больше не мигает вся разом на некоторых поворотах, и полоса пучков примерно в десяти шагах "
          "перед персонажем не меняется."}},
        // 3.0.24-beta.111 (the owner 30.11: «огромные стебли, не выглядит как трава, толстые очень» -> way Б of
        // uaro.kiev.ua/docs/grass-3d/, «Б»; «подкорректируем когда сделаешь»)
        {"grass_cards_111", "3.0.24-beta.111", "view3d.grass",
         {"3D view: the grass as clumps of thin blades",
          "3D-режим: трава — пучки тонких травинок",
          "3D-режим: трава — пучки тонких травинок"},
         {"In the 3D view the grass is now clumps of crossed cards, each with many thin blades painted on it, instead "
          "of thick wide stems. Look on payon by the totems (96, 66) and on any meadow: is it grass now, are the "
          "clumps dense and tall enough, do they blink standing or walking.",
          "У 3D-режимі трава тепер — пучки з перехрещених пластинок, на кожній намальовано багато тонких травинок, "
          "замість товстих широких стебел. Подивіться на payon біля тотемів (96, 66) і на будь-якому лузі: чи схоже "
          "на траву, чи досить густо й високо, чи мигає, коли стоїте чи йдете.",
          "В 3D-режиме трава теперь — пучки из перекрещенных пластинок, на каждой нарисовано много тонких травинок, "
          "вместо толстых широких стеблей. Посмотрите на payon у тотемов (96, 66) и на любом лугу: похоже ли на "
          "траву, достаточно ли густо и высоко, мигает ли, когда стоите или идёте."}},
        // 3.0.24-beta.110 (the owner 30.11 after .109: «не вижу траву» - the players' compiler gave up on .109's roots)
        {"grass_back_110", "3.0.24-beta.110", "view3d.grass",
         {"3D view: the grass is there again",
          "3D-режим: трава знову є",
          "3D-режим: трава снова есть"},
         {"In the 3D view the grass grows again (3.0.24-beta.109 lost it: its shader did not compile on Windows' "
          "compiler). On payon at 96, 66 the tufts on the mossy bush by the totems stand steady, standing or walking.",
          "У 3D-режимі трава знову росте (у 3.0.24-beta.109 вона зникла: її шейдер не збирався компілятором "
          "Windows). На payon біля 96, 66 пучки на мохнатому кущі біля тотемів стоять спокійно, коли ви стоїте чи "
          "йдете.",
          "В 3D-режиме трава снова растёт (в 3.0.24-beta.109 она пропала: её шейдер не собирался компилятором "
          "Windows). На payon у 96, 66 пучки на мохнатом кусте у тотемов стоят спокойно, когда вы стоите или идёте."}},
        // 3.0.24-beta.109 (the owner 30.11 after .108: «зашел, посмотрел. мигает»): tufts found every other frame no
        // longer come and go; the blades' edges soft under DLSS's jitter
        {"grass_steady_109", "3.0.24-beta.109", "view3d.grass",
         {"3D view: the grass on the bush by the totems holds still",
          "3D-режим: трава на кущі біля тотемів стоїть спокійно",
          "3D-режим: трава на кусте у тотемов стоит спокойно"},
         {"On payon at 96, 66 look at the mossy bush by the totems with DLAA on: standing still the tufts on it no "
          "longer blink in colour or come and go, their edges do not flicker; walking left and right they grow and "
          "fade smoothly.",
          "На payon біля 96, 66 гляньте з DLAA на мохнатий кущ біля тотемів: коли стоїте, пучки на ньому більше не "
          "мигають кольором і не зникають, їхні краї не мерехтять; коли йдете вліво й вправо, вони плавно "
          "з'являються й зникають.",
          "На payon у 96, 66 посмотрите с DLAA на мохнатый куст у тотемов: когда стоите, пучки на нём больше не "
          "мигают цветом и не пропадают, их края не мерцают; когда идёте влево и вправо, они плавно появляются и "
          "исчезают."}},
        // 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет» - payon 96,66: the bush by the totems, under
        // DLAA, even standing still; frames in a row: a tuft's colour pale and olive by turns)
        {"grass_colour_steady_108", "3.0.24-beta.108", "view3d.grass",
         {"3D view: the grass blades keep their colour, standing or moving",
          "3D-режим: травинки не мигають кольором, коли ви стоїте чи рухаєтесь",
          "3D-режим: травинки не мигают цветом, когда вы стоите или двигаетесь"},
         {"On payon at 96, 66 look at the mossy bush by the totems in the 3D view, stand still, then walk left and "
          "right: the pale tufts on it keep their colour, no longer turn light and dark from frame to frame.",
          "На payon біля 96, 66 гляньте у 3D-режимі на мохнатий кущ біля тотемів, постійте, потім пройдіться вліво й "
          "вправо: бліді пучки на ньому тримають колір, більше не стають то світлими, то темними від кадру до кадру.",
          "На payon у 96, 66 посмотрите в 3D-режиме на мохнатый куст у тотемов, постойте, потом пройдитесь влево и "
          "вправо: бледные пучки на нём держат цвет, больше не становятся то светлыми, то тёмными от кадра к кадру."}},
        // 3.0.24-beta.107 (the owner 30.11: «когда двигаешься то трава мигает» - frames in a row at payon's bridge:
        // the world in the water dropping and coming back for a frame as the camera moved)
        {"mirror_plane_107", "3.0.24-beta.107", "effects.world_reflections",
         {"Water: the world in it stays in place as the camera moves",
          "Вода: відображення світу у воді не стрибає, коли камера рухається",
          "Вода: отражение мира в воде не прыгает, когда камера движется"},
         {"On payon by the south bridge (122, 31) look from the water at the bridge and move the camera: the dark "
          "reflection of the bridge's underside under its arches stays in place, no longer drops for a frame and "
          "leaves the water light.",
          "На payon біля південного мосту (122, 31) гляньте від води на міст і рухайте камеру: темне відображення "
          "низу мосту під арками стоїть на місці, більше не падає вниз на кадр і не лишає воду світлою.",
          "На payon у южного моста (122, 31) посмотрите от воды на мост и двигайте камеру: тёмное отражение низа "
          "моста под арками стоит на месте, больше не падает вниз на кадр и не оставляет воду светлой."}},
        // 3.0.24-beta.106 (the owner 30.11: «когда двигаешься то трава мигает» - frames in a row at payon's bridge:
        // the tufts on the river's steep mossy bank and by its water blinking as the camera moved)
        {"grass_steady_106", "3.0.24-beta.106", "view3d.grass",
         {"3D view: the grass holds still on steep banks and by the water as you move",
          "3D-режим: трава не мигає на крутих берегах і біля води, коли ви рухаєтесь",
          "3D-режим: трава не мигает на крутых берегах и у воды, когда вы двигаетесь"},
         {"On payon by the south bridge (122, 31) look at the river's steep mossy bank and move the camera or walk: "
          "the grass on it no longer blinks; on a cliff's face there is none, on gentler slopes it grows lower.",
          "На payon біля південного мосту (122, 31) гляньте на крутий замшілий берег річки й рухайте камеру чи "
          "йдіть: трава на ньому більше не мигає; на стрімкій стіні її немає, на пологіших схилах вона нижча.",
          "На payon у южного моста (122, 31) посмотрите на крутой замшелый берег реки и двигайте камеру или идите: "
          "трава на нём больше не мигает; на отвесной стене её нет, на более пологих склонах она ниже."}},
        // 3.0.24-beta.105 (the owner 30.11: «когда двигаешься то трава мигает» - payon's south bridge; frames in a
        // row: the reflection under the bridge in and out from frame to frame)
        {"reflection_steady_105", "3.0.24-beta.105", "effects.world_reflections",
         {"Water: the reflections hold still as the camera moves",
          "Вода: відображення не мигають, коли камера рухається",
          "Вода: отражения не мигают, когда камера движется"},
         {"On payon by the south bridge (122, 31) look from the water at the bridge and move the camera slowly: under "
          "the bridge the water no longer turns dark and light from frame to frame, the banks in the river stay "
          "still.",
          "На payon біля південного мосту (122, 31) гляньте від води на міст і повільно рухайте камеру: під мостом "
          "вода більше не стає то темною, то світлою від кадру до кадру, береги у річці стоять спокійно.",
          "На payon у южного моста (122, 31) посмотрите от воды на мост и медленно двигайте камеру: под мостом вода "
          "больше не становится то тёмной, то светлой от кадра к кадру, берега в реке стоят спокойно."}},
        // 3.0.24-beta.103 (the owner's frame 30.11: payon's south bridge in two halves at two heights; brown discs in
        // the sky)
        {"bridge_leaves_103", "3.0.24-beta.103", "view3d.near_maps",
         {"3D view: payon's south bridge one deck end to end; falling leaves look like leaves",
          "3D-режим: південний міст payon - один настил від краю до краю; листя падає листям",
          "3D-режим: южный мост payon - один настил от края до края; листья падают листьями"},
         {"On payon go down to the south bridge (122, 31) and look along it from the water: its two halves meet at "
          "one height, the railing goes on without a step. In the air the falling leaves are small pointed leaves, "
          "not brown round spots.",
          "На payon спустіться до південного мосту (122, 31) і гляньте вздовж нього від води: обидві його половини "
          "сходяться на одній висоті, поруччя йде без сходинки. У повітрі листя - маленькі загострені листочки, а не "
          "коричневі круглі плями.",
          "На payon спуститесь к южному мосту (122, 31) и посмотрите вдоль него от воды: обе его половины сходятся "
          "на одной высоте, перила идут без ступеньки. В воздухе листья - маленькие заострённые листочки, а не "
          "коричневые круглые пятна."}},
        // 3.0.24-beta.102 (the desktop check 30.11: magenta squares on a far tower north of geffen)
        {"landmark_key_102", "3.0.24-beta.102", "view3d.far_landmarks",
         {"3D view: no magenta squares on the far landmarks",
          "3D-режим: немає пурпурових квадратів на далеких орієнтирах",
          "3D-режим: нет пурпурных квадратов на дальних ориентирах"},
         {"On geffen raise the 3D camera and look north: the far tower over the forest on the horizon has no magenta "
          "squares in an arc round it (its flags see-through as the game shows them). The horizon is baked again once "
          "on the first map.",
          "На geffen підніміть 3D-камеру й гляньте на північ: далека вежа над лісом на обрії без пурпурових квадратів "
          "дугою довкола (її прапорці прозорі, як у грі). Обрій один раз запікається наново на першій карті.",
          "На geffen поднимите 3D-камеру и посмотрите на север: дальняя башня над лесом на горизонте без пурпурных "
          "квадратов дугой вокруг (её флажки прозрачны, как в игре). Горизонт один раз запекается заново на первой "
          "карте."}},
        // 3.0.24-beta.100 (the desktop check 30.11: a dark line round hugel's sea at its edge)
        {"sea_edge_100", "3.0.24-beta.100", "view3d.near_maps",
         {"3D view: hugel's sea goes on past the town's edge, no dark line along it",
          "3D-режим: море hugel тягнеться за край міста, без темної лінії вздовж нього",
          "3D-режим: море hugel тянется за край города, без тёмной линии вдоль него"},
         {"On hugel raise the 3D camera and look east over the sea: no thin dark line outlining the town's own water "
          "where it meets the sea past it; the water one sheet across.",
          "На hugel підніміть 3D-камеру й гляньте на схід над морем: немає тонкої темної лінії по контуру власної "
          "води міста там, де вона сходиться з морем за ним; вода - одне полотно.",
          "На hugel поднимите 3D-камеру и посмотрите на восток над морем: нет тонкой тёмной линии по контуру "
          "собственной воды города там, где она сходится с морем за ним; вода - одно полотно."}},
        // 3.0.24-beta.99 (the desktop check 30.11: payon's south river - a dashed dark line along the seam, a lime
        // patch floating on the water at the three maps' corner)
        {"river_seam_99", "3.0.24-beta.99", "view3d.near_maps",
         {"3D view: payon's south river one water across the seam, no dashed line, no patch on it",
          "3D-режим: південна річка payon - одна вода через шов, без пунктиру й латки на ній",
          "3D-режим: южная река payon - одна вода через шов, без пунктира и заплатки на ней"},
         {"On payon stand by the south bridge (121, 30), raise the 3D camera a little and look east along the river: "
          "no dashed dark line where payon's water meets the next map's, no small green patch floating on the water "
          "where three maps meet.",
          "На payon станьте біля південного мосту (121, 30), трохи підніміть 3D-камеру й гляньте на схід уздовж "
          "річки: немає темного пунктиру там, де вода payon сходиться з водою сусідньої карти, немає маленької "
          "зеленої латки на воді там, де сходяться три карти.",
          "На payon встаньте у южного моста (121, 30), немного поднимите 3D-камеру и посмотрите на восток вдоль "
          "реки: нет тёмного пунктира там, где вода payon сходится с водой соседней карты, нет маленькой зелёной "
          "заплатки на воде там, где сходятся три карты."}},
        // 3.0.24-beta.97 (the desktop check 30.11 with [view3d] hide_part: light strips by alb2trea's island - gaps
        // between the near ring's cells at a step with no wall)
        {"ring_gaps_97", "3.0.24-beta.98", "view3d.near_maps",
         {"3D view: no light strips or slits in the neighbouring maps' ground and sea",
          "3D-режим: немає світлих смуг і щілин у землі та морі сусідніх карт",
          "3D-режим: нет светлых полос и щелей в земле и море соседних карт"},
         {"On alberta raise the 3D camera and look north-east at the island: the sea round it one dark sheet, no pale "
          "strips along straight lines and no dark fence standing out of the water along the town's east edge (.98). "
          "On morocc, payon and prontera look along the seams between the maps: no light slits or dashed lines.",
          "На alberta підніміть 3D-камеру й гляньте на північний схід, на острів: море навколо - одне темне полотно, "
          "немає блідих смуг уздовж прямих і темного паркану з води вздовж східного краю міста (.98). На morocc, "
          "payon і prontera гляньте вздовж швів між картами: немає світлих щілин чи пунктирних ліній.",
          "На alberta поднимите 3D-камеру и посмотрите на северо-восток, на остров: море вокруг - одно тёмное полотно, "
          "нет бледных полос вдоль прямых и тёмного забора из воды вдоль восточного края города (.98). На morocc, "
          "payon и prontera посмотрите вдоль швов между картами: нет светлых щелей или пунктирных линий."}},
        // 3.0.24-beta.96 (the desktop check 30.11: the 3D view's switches since .74 did nothing under Direct3D 12 - the
        // effects' message to the 64-bit renderer stopped at near_maps)
        {"view3d_switches_96", "3.0.24-beta.96", "view3d.world_bend",
         {"3D view: «Земля за обрій», «Плавні шви між картами», «Наступні карти вдалині», «Море з карти світу», "
          "«Дирижаблі в небі», «Уміння не сліплять» work under Direct3D 12",
          "3D-режим: «Земля за обрій», «Плавні шви між картами», «Наступні карти вдалині», «Море з карти світу», "
          "«Дирижаблі в небі», «Уміння не сліплять» працюють під Direct3D 12",
          "3D-режим: «Земля за обрій», «Плавні шви між картами», «Наступні карти вдалині», «Море з карти світу», "
          "«Дирижаблі в небі», «Уміння не сліплять» работают под Direct3D 12"},
         {"Under Direct3D 12 turn «Дирижаблі в небі» off in Alt+O: the airships leave the 3D view's sky at once; "
          "turn «Земля за обрій» off - the far land no longer bends under the horizon. «Плавні шви між картами», "
          "«Наступні карти вдалині» and «Море з карти світу» take effect from the next map you enter.",
          "Під Direct3D 12 вимкніть «Дирижаблі в небі» в Alt+O: дирижаблі одразу зникають з неба 3D-режиму; "
          "вимкніть «Земля за обрій» - далека земля більше не згинається за обрій. «Плавні шви між картами», "
          "«Наступні карти вдалині» і «Море з карти світу» діють з наступної карти, на яку ви зайдете.",
          "Под Direct3D 12 выключите «Дирижаблі в небі» в Alt+O: дирижабли сразу исчезают с неба 3D-режима; "
          "выключите «Земля за обрій» - дальняя земля больше не загибается за горизонт. «Плавні шви між картами», "
          "«Наступні карти вдалині» и «Море з карти світу» действуют со следующей карты, на которую вы зайдёте."}},
        // 3.0.24-beta.95 (the desktop check 30.11 on .94: light strips on alberta's sea by alb2trea's island)
        {"coast_95", "3.0.24-beta.95", "view3d.near_maps",
         {"3D view: no light strips on the sea by the neighbouring maps' coasts; rivers at their edges with no trench",
          "3D-режим: немає світлих смуг на морі біля берегів сусідніх карт; річки біля їхніх країв без канави",
          "3D-режим: нет светлых полос на море у берегов соседних карт; реки у их краёв без канавы"},
         {"On alberta raise the 3D camera and look north-east to the island: the sea round it dark, no pale strips "
          "with straight edges on the water. On payon and pay_fild01 look where the neighbours' rivers leave the "
          "maps: the land past them meets the water's surface, no dry ditch beside the river.",
          "На alberta підніміть 3D-камеру й гляньте на північний схід, на острів: море навколо темне, немає блідих "
          "смуг з прямими краями на воді. На payon і pay_fild01 гляньте, де річки сусідів виходять за карти: земля "
          "за ними сходиться з поверхнею води, немає сухої канави біля річки.",
          "На alberta поднимите 3D-камеру и посмотрите на северо-восток, на остров: море вокруг тёмное, нет бледных "
          "полос с прямыми краями на воде. На payon и pay_fild01 посмотрите, где реки соседей выходят за карты: "
          "земля за ними сходится с поверхностью воды, нет сухой канавы у реки."}},
        // 3.0.24-beta.94 (the desktop check 29.11-30.11: alberta's north-east a light field to the horizon; the census:
        // the neighbours' water twice where their maps overlap - gef_fild07 5592 cells, geffen)
        {"sea_corner_94", "3.0.24-beta.94", "view3d.near_maps",
         {"3D view: Alberta's sea dark all round, no light field north-east; one water where maps overlap",
          "3D-режим: море Альберти темне навколо, без світлого поля на північному сході; одна вода, де карти "
          "накладаються",
          "3D-режим: море Альберты тёмное вокруг, без светлого поля на северо-востоке; одна вода, где карты "
          "накладываются"},
         {"On alberta raise the 3D camera and look north and east: the sea past the town dark to the horizon, no pale "
          "cyan field with straight edges. On gef_fild07 and geffen the water by the seams one even sheet, no darker "
          "bands or flicker where two maps meet.",
          "На alberta підніміть 3D-камеру й гляньте на північ і схід: море за містом темне до горизонту, немає блідо-"
          "блакитного поля з прямими краями. На gef_fild07 і geffen вода біля швів одна рівна, без темніших смуг чи "
          "мерехтіння там, де сходяться дві карти.",
          "На alberta поднимите 3D-камеру и посмотрите на север и восток: море за городом тёмное до горизонта, нет "
          "бледно-голубого поля с прямыми краями. На gef_fild07 и geffen вода у швов одна ровная, без более тёмных "
          "полос или мерцания там, где сходятся две карты."}},
        // 3.0.24-beta.93 (the desktop check 29.11, morocc south: the neighbour's field a table with cliff walls)
        {"ring_edge_93", "3.0.24-beta.93", "view3d.near_maps",
         {"3D view: the neighbouring maps go over into the land past them, no tables with cliffs",
          "3D-режим: сусідні карти переходять у землю за ними, без «столів» з обривами",
          "3D-режим: соседние карты переходят в землю за ними, без «столов» с обрывами"},
         {"On morocc raise the 3D camera and look south and west: the fields round the town slope down into the land "
          "past them, no plateau standing on cliff walls over a flat plain. On geffen and gef_fild07 likewise.",
          "На morocc підніміть 3D-камеру й гляньте на південь і захід: поля навколо міста схилом переходять у землю "
          "за ними, немає плато на стінах-обривах над рівною рівниною. На geffen і gef_fild07 так само.",
          "На morocc поднимите 3D-камеру и посмотрите на юг и запад: поля вокруг города склоном переходят в землю "
          "за ними, нет плато на стенах-обрывах над ровной равниной. На geffen и gef_fild07 так же."}},
        // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon - our edge's grass)
        {"far_colours_92", "3.0.24-beta.92", "view3d.far_maps",
         {"3D view: the land far off in the next maps' own colours, not one flat lime",
          "3D-режим: дальня земля у власних кольорах наступних карт, а не одна рівна салатова",
          "3D-режим: дальняя земля в собственных цветах следующих карт, а не одна ровная салатовая"},
         {"On prontera raise the 3D camera high and look round: past the neighbouring maps the land has the colours "
          "of the fields there (greens, browns, sand, rock), not one flat lime to the horizon. On morocc the far "
          "land sandy, by geffen green and grey.",
          "На prontera підніміть 3D-камеру високо й огляньтеся: за сусідніми картами земля має кольори тамтешніх "
          "полів (зелені, бурі, пісок, камінь), а не одну рівну салатову до обрію. Біля morocc дальня земля піщана, "
          "біля geffen зелена й сіра.",
          "На prontera поднимите 3D-камеру высоко и оглядитесь: за соседними картами земля имеет цвета тамошних "
          "полей (зелёные, бурые, песок, камень), а не одну ровную салатовую до горизонта. У morocc дальняя земля "
          "песчаная, у geffen зелёная и серая."}},
        // 3.0.24-beta.91 (the desktop check 29.11: alb2trea's sea light cyan by alberta's dark one)
        {"sea_beds_91", "3.0.24-beta.91", "view3d.near_maps",
         {"3D view: a neighbouring sea as dark as the map's own",
          "3D-режим: сусіднє море таке ж темне, як своє",
          "3D-режим: соседнее море такое же тёмное, как своё"},
         {"On alberta raise the 3D camera and look east over the sea past the small island (alb2trea): its sea as dark "
          "as alberta's own, no light cyan field with a straight seam.",
          "На alberta підніміть 3D-камеру й гляньте на схід через море за острівцем (alb2trea): його море таке ж "
          "темне, як у alberta, немає світло-блакитного поля з прямим швом.",
          "На alberta поднимите 3D-камеру и посмотрите на восток через море за островком (alb2trea): его море такое "
          "же тёмное, как у alberta, нет светло-голубого поля с прямым швом."}},
        // 3.0.24-beta.88-.90 (R-B5URTU's left: a dark fin standing in payon's river at the seam)
        {"fin_88", "3.0.24-beta.90", "view3d.near_maps",
         {"3D view: no dark upright slabs in the water by a map's edge",
          "3D-режим: біля краю карти у воді немає темних стоячих плит",
          "3D-режим: у края карты в воде нет тёмных стоячих плит"},
         {"On payon look along the river at the map's south edge from the free camera: no dark upright slab stands "
          "in the water, the river's surface is whole.",
          "На payon гляньте з вільної камери вздовж річки на південному краю карти: у воді не стоїть темна плита, "
          "поверхня річки ціла.",
          "На payon посмотрите со свободной камеры вдоль реки на южном краю карты: в воде не стоит тёмная плита, "
          "поверхность реки целая."}},
        // 3.0.24-beta.87 (R-B5URTU's left: a dry strip between payon's river and pay_fild07's 17 lower)
        {"rivers_87", "3.0.24-beta.87", "view3d.near_maps",
         {"3D view: a river goes on from one map into the next at one height",
          "3D-режим: річка переходить з однієї карти в сусідню на одній висоті",
          "3D-режим: река переходит из одной карты в соседнюю на одной высоте"},
         {"On payon fly the free camera over the river along the map's south edge and on into the fields past it: "
          "one water at one height, no dry strip or step between the town's river and the field's.",
          "На payon проведіть вільну камеру над річкою вздовж південного краю карти й далі в поля за ним: одна вода "
          "на одній висоті, між річкою міста й річкою поля немає сухої смуги чи сходинки.",
          "На payon проведите свободную камеру над рекой вдоль южного края карты и дальше в поля за ним: одна вода "
          "на одной высоте, между рекой города и рекой поля нет сухой полосы или ступеньки."}},
        // 3.0.24-beta.86 (R-B5URTU's left: payon's own border a mossy ridge with a fin over its river)
        {"band_86", "3.0.24-beta.86", "view3d.near_maps",
         {"3D view: no ridge along a map's own edge, the land goes on to the next map",
          "3D-режим: уздовж краю своєї карти немає гряди, земля переходить у сусідню карту",
          "3D-режим: вдоль края своей карты нет гряды, земля переходит в соседнюю карту"},
         {"On payon fly the free camera over the river along the map's south edge: no mossy ridge or dark fin in the "
          "water by the seam - the river goes on into the field past it. Look along the edges of other maps: the "
          "ground at the seam as low as the land beside it.",
          "На payon проведіть вільну камеру над річкою вздовж південного краю карти: біля шва у воді немає моховитої "
          "гряди чи темного «плавця» - річка тече далі в поле. Гляньте вздовж країв інших карт: земля біля шва така ж "
          "низька, як поряд.",
          "На payon проведите свободную камеру над рекой вдоль южного края карты: у шва в воде нет моховой гряды или "
          "тёмного «плавника» - река течёт дальше в поле. Посмотрите вдоль краёв других карт: земля у шва такая же "
          "низкая, как рядом."}},
        // 3.0.24-beta.85 (R-B5URTU, payon: «мост поломаный, обрыв» - a black strip along the river at the seam, the
        // bridge cut there)
        {"edges_85", "3.0.24-beta.85", "view3d.near_maps",
         {"3D view: no black strip along a map's edge, payon's south bridge whole",
          "3D-режим: уздовж краю карти немає чорної смуги, південний міст Пайона цілий",
          "3D-режим: вдоль края карты нет чёрной полосы, южный мост Пайона целый"},
         {"On payon fly the free camera over the river along the map's south edge: no black strip in the water by "
          "the seam, the bridge goes on over the river into the field past it. On other fields look along an edge: no "
          "thin black line where two maps meet.",
          "На payon проведіть вільну камеру над річкою вздовж південного краю карти: біля шва у воді немає чорної "
          "смуги, міст тягнеться через річку далі в поле. На інших полях гляньте вздовж краю: там, де сходяться дві "
          "карти, немає тонкої чорної лінії.",
          "На payon проведите свободную камеру над рекой вдоль южного края карты: у шва в воде нет чёрной полосы, "
          "мост тянется через реку дальше в поле. На других полях посмотрите вдоль края: там, где сходятся две "
          "карты, нет тонкой чёрной линии."}},
        // 3.0.24-beta.84 (the desktop check of .83: tur_dun01's sea by alberta still light - a next map's own water)
        {"far_sea_84", "3.0.24-beta.84", "view3d.far_maps",
         {"3D view: the next maps' seas as dark as the map's own",
          "3D-режим: моря наступних карт такі ж темні, як своє",
          "3D-режим: моря следующих карт такие же тёмные, как своё"},
         {"On alberta raise the 3D camera and look north-east over the sea towards the turtle island: its sea is as "
          "dark as alberta's own, no light cyan field with straight edges.",
          "На alberta підніміть 3D-камеру й гляньте на північний схід через море, до черепашого острова: його море "
          "таке ж темне, як у alberta, немає світло-блакитного поля з прямими краями.",
          "На alberta поднимите 3D-камеру и посмотрите на северо-восток через море, на черепаший остров: его море "
          "такое же тёмное, как у alberta, нет светло-голубого поля с прямыми краями."}},
        // 3.0.24-beta.83 (the desktop check 29.11 over MCP: water sheets by the seams, the far sea light cyan, a white
        // ghost of an airship)
        {"sea_83", "3.0.24-beta.83", "view3d.near_maps",
         {"3D view: no water sheets by the seams, the far sea as dark as the near",
          "3D-режим: біля швів немає водяних плит, дальнє море таке ж темне, як ближнє",
          "3D-режим: у швов нет водяных плит, дальнее море такое же тёмное, как ближнее"},
         {"On izlude raise the 3D camera and look at Prontera's south-east corner: no sheet of water over the slope "
          "and no saw of water triangles by the seam. On alberta look over the sea: the water past the map is as dark "
          "as the map's own, no light cyan with a hard edge between. An airship far off is in its own colours, not a "
          "white ghost.",
          "На izlude підніміть 3D-камеру й гляньте на південно-східний кут Пронтери: над схилом немає плити води й "
          "біля шва немає «пилки» з водяних трикутників. На alberta гляньте на море: вода за картою така ж темна, як "
          "своя, немає світло-блакитної з різкою межею. Дирижабль удалині у своїх кольорах, а не білий привид.",
          "На izlude поднимите 3D-камеру и посмотрите на юго-восточный угол Пронтеры: над склоном нет плиты воды и у "
          "шва нет «пилы» из водяных треугольников. На alberta посмотрите на море: вода за картой такая же тёмная, как "
          "своя, нет светло-голубой с резкой границей. Дирижабль вдали в своих цветах, а не белый призрак."}},
        // 3.0.24-beta.82 (the desktop check 29.11 over MCP: a black slab and dark lines in the far landmarks, the strip
        // floating over a band of sky from high up)
        {"far_landmarks_82", "3.0.24-beta.82", "view3d.far_landmarks",
         {"3D view: the far landmarks without black slabs, lines in the sky or a gap under them",
          "3D-режим: «Далекі орієнтири» без чорних плит, ліній у небі й щілини під ними",
          "3D-режим: «Далекі орієнтири» без чёрных плит, линий в небе и щели под ними"},
         {"On morocc raise the 3D camera high and look west: no long black slab on the horizon, the beach of the field "
          "beyond instead. Look south: no thin dark lines or a floating piece of land over the horizon. On izlude from "
          "high up the far land and towns stand on the world's edge, no pale band of sky under them.",
          "На morocc підніміть 3D-камеру високо й гляньте на захід: на обрії немає довгої чорної плити, натомість "
          "пляж дальнього поля. Гляньте на південь: над обрієм немає тонких темних ліній чи шматка землі, що висить. "
          "На izlude згори дальні землі й міста стоять на краю світу, під ними немає блідої смуги неба.",
          "На morocc поднимите 3D-камеру высоко и посмотрите на запад: на горизонте нет длинной чёрной плиты, вместо "
          "неё пляж дальнего поля. Посмотрите на юг: над горизонтом нет тонких тёмных линий или висящего куска земли. "
          "На izlude сверху дальние земли и города стоят на краю мира, под ними нет бледной полосы неба."}},
        // 3.0.24-beta.81 (R-S6D2VR, izlude: «у нас тут с высотами есть проблемы»): the neighbours lifted by one sea
        // between the maps, else by their dry land
        {"heights_81", "3.0.24-beta.81", "view3d.near_maps",
         {"3D view: one sea round izlude, no slab over the water",
          "3D-режим: навколо izlude одне море, над водою немає плити",
          "3D-режим: вокруг izlude одно море, над водой нет плиты"},
         {"With «Сусідні карти поруч» drawn, on izlude raise the 3D view over its west side and look round: the sea "
          "past the town and by prt_fild08's coast is one water at one height, the coast rises from it, no flat green "
          "slab with a cliff and a black gap under it.",
          "Коли «Сусідні карти поруч» малюються, на izlude підніміть 3D-камеру над його західним боком і огляньтеся: "
          "море за містом і біля узбережжя prt_fild08 - одна вода на одній висоті, берег піднімається з неї, немає "
          "рівної зеленої плити з обривом і чорною щілиною під нею.",
          "Когда «Сусідні карти поруч» рисуются, на izlude поднимите 3D-камеру над его западной стороной и оглядитесь: "
          "море за городом и у побережья prt_fild08 - одна вода на одной высоте, берег поднимается из неё, нет ровной "
          "зелёной плиты с обрывом и чёрной щелью под ней."}},
        // 3.0.24-beta.80 (the owner: «посмотри на нарисованную карту мира, как должен выглядеть мир», ideas 6 and 2):
        // the next maps' real land past the near ring, the world map's open sea past a coast
        {"far_maps_80", "3.0.24-beta.80", "view3d.far_maps",
         {"3D view: the next maps' hills and water far off, the sea past the coast",
          "3D-режим: вдалині пагорби й вода наступних карт, за узбережжям море",
          "3D-режим: вдали холмы и вода следующих карт, за побережьем море"},
         {"With «Сусідні карти поруч» drawn, on gef_fild07 raise the 3D view and look past the neighbouring maps: the "
          "land goes on in hills, valleys and lakes, not a flat green plain. On izlude look round: the mainland west, "
          "the open sea east. «Наступні карти вдалині» and «Море з карти світу» are in Alt+O - «3D-режим» - «Небо й "
          "обрій» (from the next map).",
          "Коли «Сусідні карти поруч» малюються, на gef_fild07 підніміть 3D-камеру й подивіться за сусідні карти: "
          "земля тягнеться пагорбами, долинами й озерами, а не рівною зеленою рівниною. На izlude огляньтеся: на "
          "заході материк, на сході відкрите море. «Наступні карти вдалині» і «Море з карти світу» - в Alt+O - "
          "«3D-режим» - «Небо й обрій» (з наступної карти).",
          "Когда «Сусідні карти поруч» рисуются, на gef_fild07 поднимите 3D-камеру и посмотрите за соседние карты: "
          "земля тянется холмами, долинами и озёрами, а не ровной зелёной равниной. На izlude оглядитесь: на западе "
          "материк, на востоке открытое море. «Наступні карти вдалині» и «Море з карти світу» - в Alt+O - «3D-режим» - "
          "«Небо й обрій» (со следующей карты)."}},
        // 3.0.24-beta.79 (the owner on gef_fild07: «стыки между картами ... некрасиво», idea 1): the neighbours'
        // borders by the seams eased to the ground across
        {"seams_eased_79", "3.0.24-beta.79", "view3d.ease_seams",
         {"3D view: slopes, not walls, between the maps",
          "3D-режим: між картами схили, а не стіни",
          "3D-режим: между картами склоны, а не стены"},
         {"With «Сусідні карти поруч» drawn, from gef_fild07's portal to Geffen (333, 187) look east: Geffen's land "
          "rises from the field's edge in a gentle slope, no green wall before the town; look round the other seams "
          "too. Compare with «Плавні шви між картами» off (Alt+O - «3D-режим» - «Небо й обрій»; from the next map).",
          "Коли «Сусідні карти поруч» малюються, від порталу gef_fild07 до Геффена (333, 187) подивіться на схід: "
          "земля Геффена піднімається від краю поля пологим схилом, перед містом немає зеленої стіни; огляньте й інші "
          "шви. Порівняйте з вимкненими «Плавні шви між картами» (Alt+O - «3D-режим» - «Небо й обрій»; з наступної "
          "карти).",
          "Когда «Сусідні карти поруч» рисуются, от портала gef_fild07 в Геффен (333, 187) посмотрите на восток: "
          "земля Геффена поднимается от края поля пологим склоном, перед городом нет зелёной стены; осмотрите и другие "
          "швы. Сравните с выключенными «Плавні шви між картами» (Alt+O - «3D-режим» - «Небо й обрій»; со следующей "
          "карты)."}},
        // 3.0.24-beta.78 (the owner on gef_fild07: «дымку надо убрать», «вдали полосы», «фпс маленький когда смотрю на
        // мир издалека» - ideas 4, 5, 7): the far land under the horizon, no haze over it, the water's cells gathered
        {"far_view_78", "3.0.24-beta.78", "view3d.world_bend",
         {"3D view far out: no haze, no edge of the world, more frames over water",
          "3D-режим здалека: без серпанку, без краю світу, більше кадрів над водою",
          "3D-режим издалека: без дымки, без края мира, больше кадров над водой"},
         {"On gef_fild07 raise the 3D view high and look over the fields: the far land in its own colours, no white "
          "veil; it goes down behind the horizon, no flat band or edge where it ends. The frame rate over the lake is "
          "higher than in 3.0.24-beta.77. «Земля за обрій» and «Серпанок над далекою землею» are in Alt+O - «3D-режим» "
          "- «Небо й обрій».",
          "На gef_fild07 підніміть 3D-камеру високо й подивіться на поля: далека земля у своїх кольорах, без білої "
          "пелени; вона йде вниз за обрій, без рівної смуги чи краю там, де закінчується. Кадрів над озером більше, "
          "ніж у 3.0.24-beta.77. «Земля за обрій» і «Серпанок над далекою землею» - в Alt+O - «3D-режим» - «Небо й "
          "обрій».",
          "На gef_fild07 поднимите 3D-камеру высоко и посмотрите на поля: дальняя земля в своих цветах, без белой "
          "пелены; она уходит вниз за горизонт, без ровной полосы или края там, где кончается. Кадров над озером "
          "больше, чем в 3.0.24-beta.77. «Земля за обрій» и «Серпанок над далекою землею» - в Alt+O - «3D-режим» - "
          "«Небо й обрій»."}},
        // 3.0.24-beta.78 (R-8CFYCW «какаято стена за порталом»): the black band at the foot of the neighbour past the
        // portal - the ring's land took the game's black filler cells' colour
        {"portal_band_78", "3.0.24-beta.78", "view3d.near_maps",
         {"3D view: no black band past gef_fild07's east portal",
          "3D-режим: за східним порталом gef_fild07 немає чорної смуги",
          "3D-режим: за восточным порталом gef_fild07 нет чёрной полосы"},
         {"With «Сусідні карти поруч» drawn, stand by gef_fild07's portal to Geffen (333, 187) and look east: the "
          "ground at the foot of the slope towards Geffen is green, no black band under it.",
          "Коли «Сусідні карти поруч» малюються, станьте біля порталу gef_fild07 до Геффена (333, 187) і подивіться на "
          "схід: земля біля підніжжя схилу до Геффена зелена, під ним немає чорної смуги.",
          "Когда «Сусідні карти поруч» рисуются, встаньте у портала gef_fild07 в Геффен (333, 187) и посмотрите на "
          "восток: земля у подножия склона к Геффену зелёная, под ним нет чёрной полосы."}},
        // 3.0.24-beta.77 (the owner: «игра ... существенно тормозит по графике» - «делать»): the far models on the
        // card, the game's ground noted a quarter a picture, the far water on threads (.75's airships' line kept)
        {"far_world_card_77", "3.0.24-beta.77", "view3d.near_maps",
         {"3D view: more frames in Prontera, the far houses and trees as before",
          "3D-режим: більше кадрів у Пронтері, далекі будинки й дерева як були",
          "3D-режим: больше кадров в Пронтере, дальние дома и деревья как были"},
         {"With «Сусідні карти поруч» and «Будинки й дерева вдалині» on, in Prontera turn the 3D view round slowly "
          "over the fields and the towns past its walls: the frame rate is higher than in 3.0.24-beta.76, the far "
          "houses and trees stand where they stood, in the same colours, none black or blinking; the sea past Izlude "
          "moves as before. Airships never pass through each other.",
          "Коли «Сусідні карти поруч» і «Будинки й дерева вдалині» увімкнені, у Пронтері повільно поверніть 3D-камеру "
          "по полях і містах за стінами: кадрів більше, ніж у 3.0.24-beta.76, далекі будинки й дерева стоять де "
          "стояли, тих самих кольорів, жодне не чорне й не блимає; море за Ізлюдом рухається як було. Дирижаблі "
          "ніколи не проходять один крізь одного.",
          "Когда «Сусідні карти поруч» и «Будинки й дерева вдалині» включены, в Пронтере медленно поверните "
          "3D-камеру по полям и городам за стенами: кадров больше, чем в 3.0.24-beta.76, дальние дома и деревья "
          "стоят где стояли, тех же цветов, ни одно не чёрное и не мигает; море за Изллюдом движется как было. "
          "Дирижабли никогда не проходят друг сквозь друга."}},
        // 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они
        // двигались в небе»)
        {"airships_74", "3.0.24-beta.74", "view3d.airships",
         {"3D view: airships cross the sky over every map outdoors",
          "3D-режим: дирижаблі перелітають небо над кожною картою",
          "3D-режим: дирижабли пролетают по небу над каждой картой"},
         {"In the 3D view on any field or town look up and round: within a minute or two an airship comes out of the "
          "haze, flies slowly across and goes; three of them, one after another. «Дирижаблі в небі» turns them off.",
          "У 3D-режимі на будь-якому полі чи в місті подивіться вгору й навколо: за хвилину-дві з серпанку виходить "
          "дирижабль, повільно перелітає й зникає; їх три, один за одним. «Дирижаблі в небі» вимикає їх.",
          "В 3D-режиме на любом поле или в городе посмотрите вверх и вокруг: за минуту-две из дымки выходит "
          "дирижабль, медленно пролетает и уходит; их три, один за другим. «Дирижаблі в небі» выключает их."}},
        // 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»; the census of 176 maps)
        {"seams_water_73", "3.0.24-beta.73", "view3d.near_maps",
         {"3D view: no strip of land between two seas by Izlude, no flooded fields round a sea",
          "3D-режим: біля Ізлюда між двома морями немає смуги землі, поля біля моря не залиті",
          "3D-режим: у Изллюда между двумя морями нет полосы земли, поля у моря не залиты"},
         {"With «Сусідні карти поруч» drawn, from Prontera's south-east corner look east: the long olive strip between "
          "the seas is gone (a short landing of Izlude's north way stays); from its south-west corner prt_fild07 is "
          "meadow again, not water.",
          "Коли «Сусідні карти поруч» малюються, з південно-східного кута Пронтери погляньте на схід: довгої оливкової "
          "смуги між морями немає (лишається короткий виступ північного виходу Ізлюда); з південно-західного кута "
          "prt_fild07 знову луг, а не вода.",
          "Когда «Сусідні карти поруч» рисуются, из юго-восточного угла Пронтеры посмотрите на восток: длинной "
          "оливковой полосы между морями нет (остаётся короткий выступ северного выхода Изллюда); из юго-западного "
          "угла prt_fild07 снова луг, а не вода."}},
        // 3.0.24-beta.72 (the census of 176 maps: .71 left out the fields' own trees by the seams too)
        {"seam_trees_72", "3.0.24-beta.72", "view3d.near_maps",
         {"3D view: the neighbours' trees by a seam stay; only a town's wall copies go",
          "3D-режим: дерева сусідів біля стику лишаються; зникають лише копії міських стін",
          "3D-режим: деревья соседей у стыка остаются; исчезают только копии городских стен"},
         {"With «Сусідні карти поруч» drawn, on a field by another field (prt_fild07 looking at prt_fild08) the "
          "neighbour's trees and bushes stand right up to the seam; by Prontera's walls still one wall.",
          "Коли «Сусідні карти поруч» малюються, на полі біля іншого поля (prt_fild07, погляд на prt_fild08) дерева й "
          "кущі сусіда стоять до самого стику; біля стін Пронтери як і раніше одна стіна.",
          "Когда «Сусідні карти поруч» рисуются, на поле у другого поля (prt_fild07, взгляд на prt_fild08) деревья и "
          "кусты соседа стоят до самого стыка; у стен Пронтеры по-прежнему одна стена."}},
        // 3.0.24-beta.71 (R-R5PM44: «тут стык двойная стена, не очень както. и таких мест много»)
        {"seam_wall_71", "3.0.24-beta.71", "view3d.near_maps",
         {"3D view: one town wall at a seam, not two",
          "3D-режим: на стику одна міська стіна, а не дві",
          "3D-режим: на стыке одна городская стена, а не две"},
         {"With «Сусідні карти поруч» drawn, by Prontera's east wall look along it: the field's copy of the wall (the "
          "game's backdrop) is gone, the town's own stands alone.",
          "Коли «Сусідні карти поруч» малюються, біля східної стіни Пронтери погляньте вздовж неї: копії стіни з поля "
          "(тло гри) немає, стоїть лише стіна самого міста.",
          "Когда «Сусідні карти поруч» рисуются, у восточной стены Пронтеры посмотрите вдоль неё: копии стены из поля "
          "(фон игры) нет, стоит только стена самого города."}},
        // 3.0.24-beta.70 (R-WHF87X: «в дали за излудом плохо ... чтобы там не залито цветом»)
        {"far_sea_70", "3.0.24-beta.70", "view3d.panorama",
         {"3D view: the far horizon past Izlude the sea, not a flat olive plain",
          "3D-режим: далекий горизонт за Ізлюдом - море, а не рівна оливкова рівнина",
          "3D-режим: дальний горизонт за Изллюдом - море, а не ровная оливковая равнина"},
         {"In Prontera (147,163) look east over the wall in the 3D view: past Izlude the sea runs to the horizon; the "
          "first visit to a map bakes its horizon anew (a second or two).",
          "У Пронтері (147,163) погляньте на схід через стіну в 3D-режимі: за Ізлюдом море йде до горизонту; перший "
          "прихід на карту випікає її горизонт заново (секунду-дві).",
          "В Пронтере (147,163) посмотрите на восток через стену в 3D-режиме: за Изллюдом море идёт до горизонта; "
          "первый приход на карту выпекает её горизонт заново (секунду-две)."}},
        // 3.0.24-beta.69 (Q3, the owner 29.11 01:20: «если дыра листа рядом с морской картой, рисовать там море»)
        {"sea_holes_69", "3.0.24-beta.69", "view3d.near_maps",
         {"3D view: the sea, not a flat field, in the world map's holes beside the sea",
          "3D-режим: море, а не рівне поле, у дірах карти світу біля моря",
          "3D-режим: море, а не ровное поле, в дырах карты мира у моря"},
         {"With «Сусідні карти поруч» drawn: in Alberta (120,60) look south, in prt_fild08 (330,230) look east past "
          "Izlude - the sea goes on past the edge, no raised flat green slab; between Alberta and Payon's fields the "
          "land stays land.",
          "Коли «Сусідні карти поруч» малюються: в Альберті (120,60) погляньте на південь, у prt_fild08 (330,230) - на "
          "схід за Ізлюд: море йде за край, без піднятої рівної зеленої плити; між Альбертою й полями Пайона земля "
          "лишається землею.",
          "Когда «Сусідні карти поруч» рисуются: в Альберте (120,60) посмотрите на юг, в prt_fild08 (330,230) - на "
          "восток за Изллюд: море идёт за край, без поднятой ровной зелёной плиты; между Альбертой и полями Пайона "
          "земля остаётся землёй."}},
        // 3.0.24-beta.68 (the owner: «сделай» - the near ring off on weak cards as now, said plainly)
        {"near_maps_why_68", "3.0.24-beta.68", "view3d.near_maps",
         {"«Сусідні карти поруч» says what it needs",
          "«Сусідні карти поруч» каже, чого їм бракує",
          "«Сусідні карти поруч» говорит, чего им не хватает"},
         {"Alt+O, «3D-режим» - «Небо й обрій»: with «Своя земля швидше: рахує відеокарта» off (a weak card's «auto» "
          "leaves it off) «Сусідні карти поруч» says «Щоб працювало, увімкніть: «Своя земля швидше: рахує "
          "відеокарта»»; on Direct3D 11 - «Працює лише на Direct3D 12».",
          "Alt+O, «3D-режим» - «Небо й обрій»: коли «Своя земля швидше: рахує відеокарта» вимкнена (на слабкій "
          "відеокарті «auto» її вимикає), «Сусідні карти поруч» каже «Щоб працювало, увімкніть: «Своя земля "
          "швидше: рахує відеокарта»»; на Direct3D 11 - «Працює лише на Direct3D 12».",
          "Alt+O, «3D-режим» - «Небо й обрій»: когда «Своя земля швидше: рахує відеокарта» выключена (на слабой "
          "видеокарте «auto» её выключает), «Сусідні карти поруч» говорит «Щоб працювало, увімкніть: «Своя земля "
          "швидше: рахує відеокарта»»; на Direct3D 11 - «Працює лише на Direct3D 12»."}},
        // 3.0.24-beta.67 (the owner on the full check: «1. простое небо», «2. реши» - the chat's red, the room's place)
        {"sky_chat_room_67", "3.0.24-beta.67", "",
         {"3D view with the effects off: a plain sky; the chat's red lines readable; the chat room beside the block",
          "3D-режим без ефектів: просте небо; червоні рядки чату читаються; чат-кімната поруч із блоком",
          "3D-режим без эффектов: простое небо; красные строки чата читаются; чат-комната рядом с блоком"},
         {"Alt+O, «Якість ефектів» - «Вимкнено: власна картинка гри», then the 3D view in a field: a blue sky with "
          "clouds over the "
          "horizon, not a wall of the fog's colour (lime, black). Cancel a trade: «The deal has been canceled.» in a "
          "light red, easy to read. Open a chat room: its window right of the character's block, not over it.",
          "Alt+O, «Якість ефектів» - «Вимкнено: власна картинка гри», потім 3D-режим у полі: синє небо з хмарами над "
          "горизонтом, а не "
          "стіна кольору туману (салатова, чорна). Скасуйте обмін: «The deal has been canceled.» світло-червоним, "
          "читається легко. Відкрийте чат-кімнату: її вікно праворуч від блоку персонажа, а не поверх нього.",
          "Alt+O, «Якість ефектів» - «Вимкнено: власна картинка гри», затем 3D-режим в поле: синее небо с облаками "
          "над горизонтом, а "
          "не стена цвета тумана (салатовая, чёрная). Отмените обмен: «The deal has been canceled.» светло-красным, "
          "читается легко. Откройте чат-комнату: её окно справа от блока персонажа, а не поверх него."}},
        // 3.0.24-beta.66 (the full check 29.11: the 3D view black near Geffen, high over the map's edge looking out)
        {"world_alone_66", "3.0.24-beta.66", "view3d.near_maps",
         {"3D view: high over a map's edge looking out - the sky and the neighbours, not black",
          "3D-режим: високо над краєм карти, погляд назовні - небо й сусіди, а не чорний кадр",
          "3D-режим: высоко над краем карты, взгляд наружу - небо и соседи, а не чёрный кадр"},
         {"Near the edge of a field (for one, gef_fild07 by Geffen's west), the 3D view behind the character, the free "
          "camera on (Ctrl+Shift+C): fly up high (Space) and turn to look past the edge - the neighbours' land and the "
          "sky stay, the picture never goes black.",
          "Біля краю поля (наприклад, gef_fild07 біля заходу Геффена), 3D-режим за персонажем, вільна камера "
          "(Ctrl+Shift+C): злетіть високо (Space) і подивіться за край - земля сусідів і небо лишаються, кадр не "
          "чорніє.",
          "У края поля (например, gef_fild07 у запада Геффена), 3D-режим за персонажем, свободная камера "
          "(Ctrl+Shift+C): взлетите высоко (Space) и посмотрите за край - земля соседей и небо остаются, кадр не "
          "чернеет."}},
        // 3.0.24-beta.65 (the full check 29.11: «Друзі й група» past the right edge of a small game window)
        {"social_inside_65", "3.0.24-beta.65", "",
         {"«Friends and party» inside a small game window",
          "«Друзі й група» всередині маленького вікна гри",
          "«Друзі й група» внутри маленького окна игры"},
         {"Play in a window smaller than the screen. Alt+Z, then Alt+H: «Друзі й група» and «Шепіт» stand whole inside "
          "the game's picture, their right edge not cut.",
          "Грайте у вікні, меншому за екран. Alt+Z, потім Alt+H: «Друзі й група» і «Шепіт» стоять цілими всередині "
          "картинки гри, правий край не обрізаний.",
          "Играйте в окне меньше экрана. Alt+Z, потом Alt+H: «Друзі й група» и «Шепіт» стоят целиком внутри "
          "картинки игры, правый край не обрезан."}},
        // 3.0.24-beta.64 (the full check over the MCP on both PCs, 29.11)
        {"full_check_64", "3.0.24-beta.64", "",
         {"The full check's fixes: the free camera at once, the skills' tree names, the sound behind",
          "Виправлення повної перевірки: вільна камера одразу, назви в дереві навичок, звук позаду",
          "Исправления полной проверки: свободная камера сразу, названия в дереве навыков, звук позади"},
         {"Alt+O - «3D-режим»: change the free camera's speed and smoothness while playing - they act at once, no "
          "restart. «Навички» (Alt+S), the tree, English names: a long name ends in «…» inside its tile, not cut. With "
          "«Гучність у фоні» at 0 the game is silent behind other windows.",
          "Alt+O — «3D-режим»: змініть швидкість і плавність вільної камери під час гри — діють одразу, без "
          "перезапуску. «Навички» (Alt+S), дерево, англійські назви: довга назва закінчується «…» у своїй плитці, а "
          "не обрізана. З «Гучність у фоні» на 0 гра мовчить позаду інших вікон.",
          "Alt+O — «3D-режим»: измените скорость и плавность свободной камеры во время игры — действуют сразу, без "
          "перезапуска. «Навички» (Alt+S), дерево, английские названия: длинное название заканчивается «…» в своей "
          "плитке, а не обрезано. С «Гучність у фоні» на 0 игра молчит позади других окон."}},
        // 3.0.24-beta.63 (R-NV4XPK, R-JKZHES: «мосты не сходятся. и таких много мест»)
        {"near_ring_63", "3.0.24-beta.63", "view3d.near_maps",
         {"3D view: the neighbouring maps placed by the warps - roads and bridges meet",
          "3D-режим: сусідні карти стоять за переходами — дороги й мости сходяться",
          "3D-режим: соседние карты стоят по переходам — дороги и мосты сходятся"},
         {"On Payon's south bridge (122, 35) look south: the bridge goes on into the next field's bridge over the same "
          "river, no flat olive strips across the water or along the seam. In prt_fild08 north: the road runs into "
          "Prontera's south gate. Wherever two maps meet - no gap of made-up land between them. The log says «near "
          "ring: <map> - placed ...» with each neighbour «by a warp» or «touching».",
          "На південному мосту Пайону (122, 35) подивіться на південь: міст переходить у міст сусіднього поля над тією "
          "ж річкою, без пласких оливкових смуг через воду чи вздовж шва. На prt_fild08 на північ: дорога входить у "
          "південну браму Пронтери. Де б дві карти не сходилися — між ними немає смуги вигаданої землі. У журналі "
          "«near ring: <карта> - placed ...», кожен сусід «by a warp» або «touching».",
          "На южном мосту Пайона (122, 35) посмотрите на юг: мост переходит в мост соседнего поля над той же рекой, "
          "без плоских оливковых полос через воду или вдоль шва. На prt_fild08 на север: дорога входит в южные ворота "
          "Пронтеры. Где бы две карты ни сходились — между ними нет полосы выдуманной земли. В журнале «near ring: "
          "<карта> - placed ...», каждый сосед «by a warp» или «touching»."}},
        // 3.0.24-beta.62 (the owner 29.11: «всем»; stage 2: «Своя земля» off too, [view3d] near_maps on)
        {"near_ring_62", "3.0.24-beta.62", "view3d.near_maps",
         {"3D view: the neighbouring maps for everyone, their water, no black line at the seam",
          "3D-режим: сусідні карти для всіх, їхня вода, без чорної лінії на шві",
          "3D-режим: соседние карты для всех, их вода, без чёрной линии на шве"},
         {"Direct3D 12, «Своя земля» off (as everyone has it). In prt_fild08 raise the camera: past the edge the "
          "neighbours in 3D - north Prontera's houses right behind the wall, east Izlude with the water of its bay, "
          "the fields' rivers. Walk up to an edge: their houses and trees stand close by too, not only far off. Where "
          "the map meets a neighbour no black line or trench. Nearby the game's own land as before. Alt+O - 3D-режим "
          "- Небо й обрій - «Сусідні карти поруч» off: the old picture back.",
          "Direct3D 12, «Своя земля» вимкнена (як у всіх). На prt_fild08 підніміть камеру: за краєм сусіди в 3D — на "
          "півночі будинки Пронтери одразу за стіною, на сході Ізлюд з водою затоки, річки сусідніх полів. Підійдіть "
          "до краю: їхні будинки й дерева стоять і поруч, а не лише вдалині. Там, де карта сходиться із сусідом, "
          "немає чорної лінії чи рову. Поблизу земля гри, як раніше. Alt+O — «3D-режим» — «Небо й обрій» — «Сусідні "
          "карти поруч» вимкнути: повертається стара картина.",
          "Direct3D 12, «Своя земля» выключена (как у всех). На prt_fild08 поднимите камеру: за краем соседи в 3D — "
          "на севере дома Пронтеры сразу за стеной, на востоке Изллюд с водой залива, реки соседних полей. Подойдите "
          "к краю: их дома и деревья стоят и рядом, а не только вдали. Там, где карта сходится с соседом, нет чёрной "
          "линии или рва. Вблизи земля игры, как раньше. Alt+O — «3D-режим» — «Небо й обрій» — «Сусідні карти "
          "поруч» выключить: возвращается старая картина."}},
        // 3.0.24-beta.61 (the owner 29.11: «Вариант 1: соседи в 3D вплотную», «всем»; stage 1: «Своя земля» on)
        {"near_ring_61", "3.0.24-beta.61", "effects.own_ground",
         {"3D view: the neighbouring maps in 3D past the edge («Своя земля» on)",
          "3D-режим: сусідні карти в 3D за краєм («Своя земля» увімкнена)",
          "3D-режим: соседние карты в 3D за краем («Своя земля» включена)"},
         {"Direct3D 12, «Своя земля» on. In prt_fild08 raise the camera and look north: right past the wall Prontera's "
          "real streets and roofs, not a flat band; east - Izlude by its bay; south and west - the next fields' "
          "forests and hills. The map's own land and the neighbours' meet with no step. The haze comes only where "
          "the neighbours end. A map's first visit reads its neighbours (1-2 s more); the log says «near ring: ...».",
          "Direct3D 12, «Своя земля» увімкнена. На prt_fild08 підніміть камеру й подивіться на північ: одразу за "
          "стіною справжні вулиці й дахи Пронтери, а не пласка смуга; на схід — Ізлюд біля затоки; на південь і "
          "захід — ліси й пагорби сусідніх полів. Земля карти й сусідів сходиться без сходинки. Серпанок — лише там, "
          "де сусіди закінчуються. Перший прихід на карту читає сусідів (на 1-2 с довше); у журналі «near ring: ...».",
          "Direct3D 12, «Своя земля» включена. На prt_fild08 поднимите камеру и посмотрите на север: сразу за стеной "
          "настоящие улицы и крыши Пронтеры, а не плоская полоса; на восток — Изллюд у залива; на юг и запад — леса "
          "и холмы соседних полей. Земля карты и соседей сходится без ступеньки. Дымка — только там, где соседи "
          "кончаются. Первый приход на карту читает соседей (на 1-2 с дольше); в журнале «near ring: ...»."}},
        // 3.0.24-beta.60 (the owner's R-56R8F6: Izlude on a striped plateau)
        {"real_horizon_60", "3.0.24-beta.60", "view3d.panorama",
         {"3D view: Izlude at its own height, no stripes under the far land",
          "3D-режим: Ізлюд на своїй висоті, без смуг під далекою землею",
          "3D-режим: Изллюд на своей высоте, без полос под дальней землёй"},
         {"In prt_fild08 raise the camera and look east: Izlude on its island at the sea's level, its houses a little "
          "taller (the far towns' buildings rise now, not their ground), the sea round it; under the far land an even "
          "ground, no curtain of stripes.",
          "На prt_fild08 підніміть камеру й подивіться на схід: Ізлюд на своєму острові на рівні моря, будинки трохи "
          "вищі (тепер піднімаються будівлі далеких міст, а не їхня земля), море довкола; під далекою землею рівна "
          "земля, без завіси смуг.",
          "На prt_fild08 поднимите камеру и посмотрите на восток: Изллюд на своём острове на уровне моря, дома чуть "
          "выше (теперь поднимаются здания дальних городов, а не их земля), море вокруг; под дальней землёй ровная "
          "земля, без завесы полос."}},
        // 3.0.24-beta.59 (the owner on beta.58: «смотрится квадратно», «дымка, туман всю картину портит»)
        {"real_horizon_59", "3.0.24-beta.59", "view3d.panorama",
         {"3D view: the horizon in its own pictures, the haze lighter",
          "3D-режим: обрій у власних текстурах, серпанок легший",
          "3D-режим: горизонт в своих текстурах, дымка легче"},
         {"In prt_fild08 look north: Prontera's houses, roofs and trees in their own pictures, the walls without dark "
          "stripes, the shade a soft grey-blue, not black. In gef_fild07 look east: Geffen's walls, purple roofs and "
          "the tower. Raise the camera: the field's far ground meets the land beyond, no white band of haze before "
          "it. The first visit of a map takes 1-2 s again (the old strips are made anew).",
          "На prt_fild08 подивіться на північ: будинки, дахи й дерева Пронтери у власних текстурах, стіни без темних "
          "смуг, тінь м'яка сіро-блакитна, не чорна. На gef_fild07 подивіться на схід: стіни Геффена, фіолетові дахи "
          "й вежа. Підніміть камеру: далека земля поля сходиться із землею за ним, без білої смуги серпанку перед нею. "
          "Перший прихід на карту знову 1-2 с (старі смуги готуються наново).",
          "На prt_fild08 посмотрите на север: дома, крыши и деревья Пронтеры в своих текстурах, стены без тёмных "
          "полос, тень мягкая серо-голубая, не чёрная. На gef_fild07 посмотрите на восток: стены Геффена, фиолетовые "
          "крыши и башня. Поднимите камеру: дальняя земля поля сходится с землёй за ним, без белой полосы дымки перед "
          "ней. Первый приход на карту снова 1-2 с (старые полосы готовятся заново)."}},
        // 3.0.24-beta.58 (the owner 28.11: «делай» - the real horizon, K = 4, on by default)
        {"real_horizon_58", "3.0.24-beta.58", "view3d.panorama",
         {"3D view: the real horizon - the neighbouring maps on it",
          "3D-режим: справжній обрій — сусідні карти на ньому",
          "3D-режим: настоящий горизонт — соседние карты на нём"},
         {"In the 3D view stand in gef_fild07 and look east: Geffen and its tower over the fields; north-west - "
          "Glast Heim. In prt_fild08 look north: Prontera's walls, east - Izlude. A map's first visit takes 1-2 s (the "
          "far land fades in), the next at once. Alt+O, «3D-режим» → «Небо й обрій» → «Далекі орієнтири»: x2 or "
          "«Вимкнено» - the towns lower. A map not on the world map (an event's) keeps its region's mountains.",
          "У 3D-режимі станьте на gef_fild07 і подивіться на схід: Геффен і його вежа над полями; на північний "
          "захід — Гласт Хейм. На prt_fild08 подивіться на північ: стіни Пронтери, на схід — Ізлюд. Перший прихід "
          "на карту — 1-2 с (далека земля з'являється плавно), наступні — одразу. Alt+O, «3D-режим» → «Небо й "
          "обрій» → «Далекі орієнтири»: x2 чи «Вимкнено» — міста нижчі. Карта, якої немає на світовій мапі "
          "(подієва), лишається з горами свого регіону.",
          "В 3D-режиме встаньте на gef_fild07 и посмотрите на восток: Геффен и его башня над полями; на северо-запад "
          "— Гласт Хейм. На prt_fild08 посмотрите на север: стены Пронтеры, на восток — Изллюд. Первый приход на "
          "карту — 1-2 с (дальняя земля появляется плавно), следующие — сразу. Alt+O, «3D-режим» → «Небо й обрій» "
          "→ «Далекі орієнтири»: x2 или «Вимкнено» — города ниже. Карта, которой нет на карте мира (событийная), "
          "остаётся с горами своего региона."}},
        // 3.0.24-beta.56 (the owner's «давай» on items 4-7 of 28.11)
        {"keys_named_56", "3.0.24-beta.56", "",
         {"Your keys named; Alt+` the next window; no monsters' list in towns",
          "Ваші клавіші в підказках; Alt+` — наступне вікно; у містах без списку монстрів",
          "Ваши клавиши в подсказках; Alt+` — следующее окно; в городах без списка монстров"},
         {"Give the walk mode another toggle key (Alt+O, «Controls»): the chat line's walk hint and the settings app's "
          "«Main» keys list name it. Open two or three windows, press Alt+`: the bottom one comes on top each time, "
          "the arrows lead it. In Prontera the list of monsters under the minimap is gone (the city cleaners), in a "
          "field it shows.",
          "Дайте режиму ходьби іншу клавішу (Alt+O, «Керування»): підказка ходьби в рядку чату й список клавіш на "
          "«Головне» в програмі налаштувань називають її. Відкрийте два-три вікна, натисніть Alt+`: щоразу наверх "
          "виходить нижнє, стрілки ведуть його. У Пронтері списку монстрів під мінікартою немає (прибиральники), у "
          "полі — є.",
          "Дайте режиму ходьбы другую клавишу (Alt+O, «Управление»): подсказка ходьбы в строке чата и список клавиш "
          "на «Главное» в программе настроек называют её. Откройте два-три окна, нажмите Alt+`: каждый раз наверх "
          "выходит нижнее, стрелки ведут его. В Пронтере списка монстров под мини-картой нет (уборщики), в поле — "
          "есть."}},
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
        // 3.0.24-beta.55 (the owner: «пока делай все что можешь без проверки», «можно в одну бету»): the audit's rest
        {"windows_rest_55", "3.0.24-beta.55", "",
         {"Windows: Alt+H closes, macros keep themselves, the reference smaller",
          "Вікна: Alt+H закриває, макроси зберігаються самі, довідник менший",
          "Окна: Alt+H закрывает, макросы сохраняются сами, справочник меньше"},
         {"Alt+H opens the friends' window, Alt+H again closes it. Chat macros (Alt+M): type a line, close the card by "
          "its cross or Esc - open it again: the line is kept (no Save button now). The reference (Ctrl+F) opens "
          "smaller, its corner makes it bigger. Settings: the reset of all is the footer's last button, apart; the "
          "search field no longer says Ctrl+F. The character block: both rows of buttons framed alike.",
          "Alt+H відкриває вікно друзів, ще раз Alt+H — закриває. Макроси чату (Alt+M): введіть рядок, закрийте "
          "картку хрестиком чи Esc — відкрийте знову: рядок на місці (кнопки «Зберегти» більше немає). Довідник "
          "(Ctrl+F) відкривається меншим, кут збільшує його. Налаштування: «Усе за замовчуванням» — остання кнопка "
          "внизу, окремо; поле пошуку більше не пише Ctrl+F. Блок персонажа: обидва ряди кнопок в однакових рамках.",
          "Alt+H открывает окно друзей, ещё раз Alt+H — закрывает. Макросы чата (Alt+M): введите строку, закройте "
          "карточку крестиком или Esc — откройте снова: строка на месте (кнопки «Сохранить» больше нет). Справочник "
          "(Ctrl+F) открывается меньше, угол увеличивает его. Настройки: «Всё по умолчанию» — последняя кнопка "
          "внизу, отдельно; поле поиска больше не пишет Ctrl+F. Блок персонажа: оба ряда кнопок в одинаковых рамках."}},
        {"light_rest_55", "3.0.24-beta.55", "",
         {"The light look, the chat and the item card",
          "Світлий вигляд, чат і картка речі",
          "Светлый вид, чат и карточка вещи"},
         {"Light look: the skill bar's empty cells seen over light stones; «Emotions» on grey cells (the white ones "
          "seen); the minimap's sides light, not black. Chat: a line said again shows ×2 as a pill apart from the "
          "words; the chat resting is a little denser over light ground. An item's card: the table's labels in your "
          "language (Weight - Вага), the element «Property: Wind» as Стихія: Вітер.",
          "Світлий вигляд: порожні клітинки панелі вмінь видно над світлою бруківкою; «Емоції» на сірих клітинках "
          "(білі емоції видно); боки мінікарти світлі, не чорні. Чат: повтор рядка — плашка ×2 окремо від слів; "
          "чат у спокої трохи щільніший над світлою землею. Картка речі: підписи таблиці вашою мовою (Weight — Вага), "
          "стихія як Стихія: Вітер.",
          "Светлый вид: пустые ячейки панели умений видно над светлой брусчаткой; «Эмоции» на серых ячейках (белые "
          "эмоции видно); бока мини-карты светлые, не чёрные. Чат: повтор строки — плашка ×2 отдельно от слов; "
          "чат в покое чуть плотнее над светлой землёй. Карточка вещи: подписи таблицы на вашем языке "
          "(Weight — Вес), стихия как Стихия: Ветер."}},
        {"minimap_thin_55", "3.0.24-beta.55", "",
         {"Minimap: Prontera's marks no longer a heap",
          "Мінікарта: позначки Пронтери більше не купою",
          "Мини-карта: метки Пронтеры больше не кучей"},
         {"In Prontera zoom the minimap out: NPC dots under a warp or a Kafra and rings over each other are left out "
          "of the small square, the far ones stay; pointing at a mark names only the ones shown. The big map (M) "
          "keeps all of them.",
          "У Пронтері віддаліть мінікарту: точки NPC під порталом чи Кафрою і кільця одне на одному в маленькому "
          "квадраті більше не показуються, далекі лишаються; під курсором — лише показані. Велика карта (M) — з усіма.",
          "В Пронтере отдалите мини-карту: точки NPC под порталом или Кафрой и кольца друг на друге в маленьком "
          "квадрате больше не показываются, дальние остаются; под курсором — только показанные. Большая карта (M) — "
          "со всеми."}},
        {"keys_rebind_55", "3.0.24-beta.55", "interface.walk_mode",
         {"The walk mode's keys: your own", "Клавіші режиму ходьби: свої", "Клавиши режима ходьбы: свои"},
         {"Settings (Alt+O), «Controls», «The walk mode's keys»: give the toggle, attack, pick up, talk, sit, target "
          "and the camera other keys (Q E R F C G T Z X V B, Space, Tab, `). A key another action has: the two swap. "
          "Applied at once: turn the walk mode on with its new key, try them; «Keys» in the Esc menu names your keys.",
          "Налаштування (Alt+O), «Керування», «Клавіші режиму ходьби»: дайте увімкненню, атаці, підбиранню, NPC, "
          "сиданню, цілі й камері інші клавіші (Q E R F C G T Z X V B, пробіл, Tab, `). Клавіша іншої дії: вони "
          "міняються. Діє одразу: увімкніть режим новою клавішею, спробуйте; «Клавіші» в меню Esc називають ваші.",
          "Настройки (Alt+O), «Управление», «Клавиши режима ходьбы»: дайте включению, атаке, подбору, NPC, сидению, "
          "цели и камере другие клавиши (Q E R F C G T Z X V B, пробел, Tab, `). Клавиша другого действия: они "
          "меняются. Действует сразу: включите режим новой клавишей, попробуйте; «Клавиши» в меню Esc называют ваши."}},
        // 3.0.24-beta.53 (the owner's «делай все» after the audit 28.11, items 12 and 13): the water lighter on a weak
        // card, its whole cost seen; the living ground timed
        {"water_lean_53", "3.0.24-beta.53", "frames.keep_fps",
         {"A weak card: the water lighter; keep_fps sees all of it and the sand",
          "Слабка відеокарта: вода легша; «Тримати частоту кадрів» бачить її всю і пісок",
          "Слабая видеокарта: вода легче; «Держать частоту кадров» видит её всю и песок"},
         {"On the laptop in a port (alberta 167 162): the frames a little higher than in the last beta, the water "
          "without its fine noise ripples (the swells and the reflections stay); standing still no steps' rings are "
          "worked out. The MCP's perf: «water» now holds all of the water's draws. In Morocco with «Sand drift» on: "
          "«ground_life» in perf - «Keep the frame rate» can turn the sand off when it is the dearest.",
          "На ноутбуці в порту (alberta 167 162): кадрів трохи більше, ніж у минулій беті, вода без дрібної шумової "
          "ряби (хвилі й відображення лишаються); коли стоїте, кола від кроків не рахуються. У perf через MCP «water» "
          "тепер — усі малювання води. У Морокко з увімкненим дрейфом піску: у perf з'явився «ground_life» — "
          "«Тримати частоту кадрів» може вимкнути пісок, коли він найдорожчий.",
          "На ноутбуке в порту (alberta 167 162): кадров чуть больше, чем в прошлой бете, вода без мелкой шумовой ряби "
          "(волны и отражения остаются); когда стоите, круги от шагов не считаются. В perf через MCP «water» теперь — "
          "все отрисовки воды. В Морокко с включённым дрейфом песка: в perf появился «ground_life» — «Держать "
          "частоту кадров» может выключить песок, когда он самый дорогой."}},
        // 3.0.24-beta.52 (the owner's «делай все» after the audit 28.11, item 10): the lists' corner adds rows
        {"list_rows_52", "3.0.24-beta.52", "",
         {"«Skills» and the NPC shop: the corner adds rows",
          "«Навички» і крамниця NPC: кут додає рядки",
          "«Навыки» и магазин NPC: угол добавляет строки"},
         {"Pull the lower right corner of «Skills» (Alt+S) down: more rows of skills (4-16), the rows as big as "
          "before - up to as many as the biggest tab has. The same in an NPC's shop: more wares seen at once. Kept "
          "for the next start. Ctrl and the wheel over them still makes the whole window bigger or smaller.",
          "Потягніть нижній правий кут «Навичок» (Alt+S) донизу: більше рядків навичок (4-16), рядки того ж розміру "
          "— до стількох, скільки в найбільшій вкладці. Так само в крамниці NPC: видно більше товарів одразу. "
          "Запам'ятовується. Ctrl і коліщатко над ними, як і раніше, робить усе вікно більшим чи меншим.",
          "Потяните нижний правый угол «Навыков» (Alt+S) вниз: больше строк навыков (4-16), строки того же размера "
          "— до стольких, сколько в самой большой вкладке. Так же в магазине NPC: видно больше товаров сразу. "
          "Запоминается. Ctrl и колесо над ними, как и раньше, делает всё окно больше или меньше."}},
        // 3.0.24-beta.51 (the owner's «делай все» after the audit 28.11): the NPC talk's polish
        {"npc_talk_51", "3.0.24-beta.51", "",
         {"NPC talk: no «-» before the options; the window stays; the menu off the picture",
          "Розмова з NPC: без «-» у пунктах; вікно не стрибає; меню не під картинкою",
          "Разговор с NPC: без «-» в пунктах; окно не прыгает; меню не под картинкой"},
         {"Talk to a Kafra: the options read «Save», «Use Storage» - no dash before them. Go through a few steps: the "
          "talk window's top stays where it was (a longer text lifts it once). The Kafra's picture stands at the "
          "right: the menu opens at the talk's left, not under the picture. The footer has no «the text is the "
          "server's» line.",
          "Поговоріть із Кафрою: пункти «Save», «Use Storage» — без дефіса попереду. Пройдіть кілька кроків: верх "
          "вікна розмови лишається на місці (довший текст піднімає його раз). Картинка Кафри праворуч: меню "
          "відкривається ліворуч від розмови, а не під картинкою. Унизу більше немає рядка «Текст — як у сервера».",
          "Поговорите с Кафрой: пункты «Save», «Use Storage» — без дефиса впереди. Пройдите несколько шагов: верх "
          "окна разговора остаётся на месте (более длинный текст поднимает его раз). Картинка Кафры справа: меню "
          "открывается слева от разговора, а не под картинкой. Внизу больше нет строки «Текст — как у сервера»."}},
        // 3.0.24-beta.51: «Склад»'s own buttons
        {"storage_buttons_51", "3.0.24-beta.51", "",
         {"Storage: «Sort», «Put all of «Misc»», «Take all of the tab»",
          "«Склад»: «Упорядкувати», «Покласти все з «Різне»», «Забрати все з вкладки»",
          "«Склад»: «Упорядочить», «Положить всё из «Разное»», «Забрать всё со вкладки»"},
         {"Open the storage with our windows on. Under the grid three buttons. «Sort»: the things by kind and name "
          "(again - the server's order). «Put all of «Misc»»: the bag's misc things go into the storage one by one "
          "(the starred stay). «Take all of the tab»: the tab's (or the search's) things into the bag; on «All» "
          "without a search the button is not there.",
          "Відкрийте склад (наші вікна). Під сіткою три кнопки. «Упорядкувати»: речі за видом і назвою (ще раз — "
          "порядок сервера). «Покласти все з «Різне»»: різне з сумки по черзі йде на склад (обране лишається). "
          "«Забрати все з вкладки»: речі вкладки (чи пошуку) — у сумку; на «Усе» без пошуку кнопки немає.",
          "Откройте склад (наши окна). Под сеткой три кнопки. «Упорядочить»: вещи по виду и названию (ещё раз — "
          "порядок сервера). «Положить всё из «Разное»»: разное из сумки по очереди идёт на склад (избранное "
          "остаётся). «Забрать всё со вкладки»: вещи вкладки (или поиска) — в сумку; на «Всё» без поиска кнопки нет."}},
        // 3.0.24-beta.51: «Створити групу» without a command
        {"party_create_51", "3.0.24-beta.51", "",
         {"«Friends»/«Party»: «Create a party» with a name field",
          "«Друзі / Група»: «Створити групу» з полем назви",
          "«Друзья / Группа»: «Создать группу» с полем названия"},
         {"Without a party open the friends' window (Alt+H), the party's tab: a name field and «Create a party» under "
          "the hint. Type a name, press the button: the party is made (the game's /organize sent for you).",
          "Без групи відкрийте вікно друзів (Alt+H), вкладку групи: під підказкою поле назви й «Створити групу». "
          "Введіть назву, натисніть кнопку: група створиться (за вас надіслано /organize гри).",
          "Без группы откройте окно друзей (Alt+H), вкладку группы: под подсказкой поле названия и «Создать группу». "
          "Введите название, нажмите кнопку: группа создастся (за вас отправлен /organize игры)."}},
        // 3.0.24-beta.50 (the owner's «делай все» after the audit 28.11): «Речі»'s tabs as pictures
        {"items_tabs_icons_50", "3.0.24-beta.50", "",
         {"«Items»: the tabs are pictures, the name shows when pointed at",
          "«Речі»: вкладки — значки, назва з'являється під курсором",
          "«Вещи»: вкладки — значки, название появляется под курсором"},
         {"Open «Items» (Alt+E): the tabs at the left are pictures (all, a flask, a shield, a card, a box, a star), "
          "the chosen one framed in gold. Point at one: its name beside it. The hint lines say «right click - the "
          "card» everywhere. Check both the light and the dark look.",
          "Відкрийте «Речі» (Alt+E): вкладки ліворуч — значки (усе, колба, щит, карта, коробка, зірка), обрана в "
          "золотій рамці. Наведіть на значок: поруч його назва. У рядках підказок усюди «ПКМ — картка». Перевірте "
          "світлий і темний вигляд.",
          "Откройте «Вещи» (Alt+E): вкладки слева — значки (всё, колба, щит, карта, коробка, звезда), выбранная в "
          "золотой рамке. Наведите на значок: рядом его название. В строках подсказок везде «ПКМ — карточка». "
          "Проверьте светлый и тёмный вид."}},
        // 3.0.24-beta.50: «Навички» as tall as its biggest tab; a skill without the client's picture has a sign
        {"skills_height_50", "3.0.24-beta.50", "",
         {"«Skills»: as tall as its biggest tab; no empty icon squares",
          "«Навички»: висота за найбільшою вкладкою, без порожніх квадратів",
          "«Навыки»: высота по самой большой вкладке, без пустых квадратов"},
         {"Open «Skills» (Alt+S) on a character with few skills (a novice, a first job): the window is as tall as its "
          "biggest tab (4-8 rows), no empty half; switching the tabs does not change its height. A skill the client "
          "has no picture of (Increase Weight Limit R) shows a grey lightning sign, not an empty square.",
          "Відкрийте «Навички» (Alt+S) на персонажі з кількома навичками (новачок, перша професія): вікно заввишки "
          "як найбільша вкладка (4-8 рядків), без порожньої половини; між вкладками висота не змінюється. Навичка "
          "без картинки в клієнті (Increase Weight Limit R) — сіра блискавка, а не порожній квадрат.",
          "Откройте «Навыки» (Alt+S) на персонаже с несколькими навыками (новичок, первая профессия): окно высотой "
          "как самая большая вкладка (4-8 строк), без пустой половины; между вкладками высота не меняется. Навык "
          "без картинки в клиенте (Increase Weight Limit R) — серая молния, а не пустой квадрат."}},
        // 3.0.24-beta.50: the stats' grey «+» says why; the panel keeps its last item; the free points a button
        {"stats_points_50", "3.0.24-beta.50", "",
         {"Status: the grey «+» says why; «+N points» opens it",
          "«Характеристики»: сірий «+» пояснює чому; «+N очки» відкриває вікно",
          "«Характеристики»: серый «+» объясняет почему; «+N очки» открывает окно"},
         {"With free points: click the gold «+4 points» chip under the name in the character block - «Status» opens "
          "(skill points - «Skills»). In «Status» point at a grey «+» (a stat dearer than the points you have): "
          "beside it «needs 8, you have 4». The panel «How it is counted» at the bottom is never empty: opened, it "
          "tells of the first stat a point can raise, then of the row pointed at last.",
          "Маючи вільні очки: клацніть золоту кнопку «+4 очки» під іменем у блоці персонажа — відкриються "
          "«Характеристики» (очки навичок — «Навички»). У «Характеристиках» наведіть на сірий «+» (стат дорожчий, "
          "ніж у вас очок): поруч «потрібно 8, є 4». Панель «Як рахується» внизу ніколи не порожня: щойно "
          "відкрито — про перший стат, який можна підняти, далі — про останній рядок під курсором.",
          "Имея свободные очки: нажмите золотую кнопку «+4 очки» под именем в блоке персонажа — откроются "
          "«Характеристики» (очки навыков — «Навыки»). В «Характеристиках» наведите на серый «+» (стат дороже, "
          "чем у вас очков): рядом «нужно 8, есть 4». Панель «Как считается» внизу никогда не пустая: сразу "
          "после открытия — о первом стате, который можно поднять, дальше — о последней строке под курсором."}},
        // 3.0.24-beta.50: a sound's switch and its slider as one
        {"sound_slider_50", "3.0.24-beta.50", "",
         {"Settings: music at 0 is off; switched on, it is heard",
          "Налаштування: музика на 0 — вимкнена; увімкнена — чути",
          "Настройки: музыка на 0 — выключена; включена — слышно"},
         {"In the game's settings move the «Music» slider to 0: its switch turns off by itself; move it up: on again. "
          "Turn the switch on while the slider is at 0: the slider goes half way and the music plays. The same for "
          "«Sounds». The list «Checking now» shows the two newest betas' checks only (marked, the ones before come).",
          "У налаштуваннях гри посуньте повзунок «Музика» до 0: її перемикач вимкнеться сам; посуньте вгору — "
          "увімкнеться знову. Увімкніть перемикач, коли повзунок на 0: повзунок стане на середину, і музика заграє. "
          "Так само для «Звуки». Список «Перевіряємо зараз» показує перевірки лише двох найновіших бет (відмічені "
          "— з'являються попередні).",
          "В настройках игры передвиньте ползунок «Музыка» на 0: её переключатель выключится сам; поднимите — "
          "включится снова. Включите переключатель, когда ползунок на 0: ползунок встанет на середину, и музыка "
          "заиграет. Так же для «Звуки». Список «Проверяем сейчас» показывает проверки только двух новейших бет "
          "(отмеченные — появляются предыдущие)."}},
        // 3.0.24-beta.48 (the audit 28.11, the owner's «сделать»): a grid window's corner adds cells; Ctrl+wheel
        {"window_cells_48", "3.0.24-beta.48", "",
         {"Pull «Речі»'s corner: more cells; Ctrl and the wheel: bigger or smaller",
          "Потягніть кут «Речей»: більше клітинок; Ctrl і коліщатко: більше чи менше",
          "Потяните угол «Речей»: больше клеток; Ctrl и колесо: крупнее или мельче"},
         {"Pull the lower right corner of «Речі», «Склад» or «Візок»: whole columns and rows of cells come or go "
          "(5-12 by 3-10), the cells as big as before; kept for the next start. Ctrl and the wheel over any window "
          "with a corner: the whole window bigger or smaller, 70-150 %.",
          "Потягніть нижній правий кут «Речей», «Складу» чи «Візка»: додаються чи зникають цілі стовпці й рядки "
          "клітинок (5-12 на 3-10), клітинки того ж розміру; запам'ятовується. Ctrl і коліщатко над будь-яким вікном "
          "із кутом: усе вікно більше чи менше, 70-150 %.",
          "Потяните нижний правый угол «Речей», «Склада» или «Візка»: добавляются или исчезают целые столбцы и строки "
          "клеток (5-12 на 3-10), клетки того же размера; запоминается. Ctrl и колесо над любым окном с углом: всё "
          "окно крупнее или мельче, 70-150 %."}},
        // 3.0.24-beta.47 (the audit 28.11, the owner's answers 2 and 6): the chat as the original's, the item windows
        {"chat_original_47", "3.0.24-beta.47", "",
         {"Light theme: the chat as the original's", "Світла тема: чат як в оригіналі",
          "Светлая тема: чат как в оригинале"},
         {"Light theme: the chat's strip stays dark with the original's colours, its line white with dark words. "
          "Tab passes the party's and the guild's channels you have not; a line in one with no party or guild is "
          "not sent - the chat says why.",
          "Світла тема: стрічка чату лишається темною з кольорами оригіналу, рядок — білий із темними словами. "
          "Tab оминає канали групи й гільдії, яких у вас немає; рядок у такому каналі не надсилається — чат пише "
          "чому.",
          "Светлая тема: лента чата остаётся тёмной с цветами оригинала, строка — белая с тёмными словами. Tab "
          "пропускает каналы группы и гильдии, которых у вас нет; строка в таком канале не отправляется — чат "
          "пишет почему."}},
        {"item_windows_back_47", "3.0.24-beta.47", "",
         {"«Спорядження», «Склад» and the count window on again", "«Спорядження», «Склад» і вікно кількості знову",
          "«Спорядження», «Склад» и окно количества снова"},
         {"Alt+Q opens «Спорядження»: a two-hander's other place says «Taken by …». The Kafra's storage opens as "
          "«Склад» beside «Речі». At an NPC «Продати» lists your arrows that are not worn, never the worn ones.",
          "Alt+Q відкриває «Спорядження»: друге місце дворучної зброї пише «Зайнято: …». Склад Кафри — «Склад» "
          "поряд із «Речі». У NPC «Продати» показує ненадіті стріли, надітих — ніколи.",
          "Alt+Q открывает «Спорядження»: второе место двуручного оружия пишет «Занято: …». Склад Кафры — «Склад» "
          "рядом с «Речі». У NPC «Продати» показывает ненадетые стрелы, надетые — никогда."}},
        // 3.0.24-beta.46 (the audit 28.11, the owner's answers): the chat's line as the original's, NPC digits
        {"chat_line_46", "3.0.24-beta.46", "",
         {"The chat line: ↑ ↓ the lines sent before, as in the original",
          "Рядок чату: ↑ ↓ — надіслані раніше рядки, як в оригіналі",
          "Строка чата: ↑ ↓ — отправленные раньше строки, как в оригинале"},
         {"Send «/where», then Enter (the line opens) and ↑: «/where» comes back, Enter sends it again; the messages "
          "scroll by PgUp, PgDn and the wheel. With the line closed the arrows walk. At a Kafra pick «2» by its key: "
          "nothing is left in the chat line.",
          "Надішліть «/where», потім Enter (рядок відкривається) і ↑: «/where» повертається, Enter надсилає ще раз; "
          "стрічку гортають PgUp, PgDn і коліщатко. Коли рядок закритий, стрілки водять персонажа. У Кафри виберіть "
          "«2» клавішею: у рядку чату нічого не лишається.",
          "Отправьте «/where», затем Enter (строка открывается) и ↑: «/where» возвращается, Enter отправляет ещё раз; "
          "ленту листают PgUp, PgDn и колесо. Когда строка закрыта, стрелки водят персонажа. У Кафры выберите «2» "
          "клавишей: в строке чата ничего не остаётся."}},
        {"audit_fixes_46", "3.0.24-beta.46", "",
         {"Light theme icons, opaque windows, the menu, the sale", "Значки світлої теми, непрозорі вікна, меню, продаж",
          "Значки светлой темы, непрозрачные окна, меню, продажа"},
         {"Light theme: the character block's buttons and the minimap's «+» and «−» are seen. Windows no longer show "
          "the ones under them. Esc: the settings first, the ways out together lower. «Продати» at an NPC: no worn "
          "arrows. A stack double clicked from «Речі» into «Склад» asks how many.",
          "Світла тема: кнопки блоку персонажа й «+» та «−» мінікарти видно. Крізь вікна більше не видно те, "
          "що під ними. "
          "Esc: спершу налаштування, виходи разом нижче. «Продати» в NPC: без надітих стріл. Пачка подвійним кліком "
          "з «Речі» в «Склад» питає кількість.",
          "Светлая тема: кнопки блока персонажа и «+» и «−» миникарты видны. Сквозь окна больше не видно то, что под "
          "ними. Esc: сначала настройки, выходы вместе ниже. «Продати» у NPC: без надетых стрел. Пачка двойным "
          "кликом из «Речі» в «Склад» спрашивает количество."}},
        // 3.0.24-beta.45 (the owner: «нажал руками обновить, оно не закрыло лаунчер и начало устанавливать»): the
        // update closes the settings app before its files go in
        {"update_closes_app_45", "3.0.24-beta.45", "",
         {"The update closes the uaRO app first", "Оновлення спершу закриває утиліту uaRO",
          "Обновление сначала закрывает утилиту uaRO"},
         {"«UPDATE» in the launcher, or «Update» in the game's question at its start with the launcher open: the "
          "update's window says «Closing the uaRO app...», the app closes (the settings' changes kept), the files go "
          "in, the app opens again. Each step: uaro-graphics\\logs\\uaro-graphics-update.log.",
          "«ОНОВИТИ» в лаунчері або «Оновити» в питанні гри на її старті, коли лаунчер відкритий: вікно оновлення "
          "пише «Закриваємо утиліту uaRO…», утиліта закривається (зміни налаштувань збережено), файли ставляться, "
          "утиліта відкривається знову. Кожен крок: uaro-graphics\\logs\\uaro-graphics-update.log.",
          "«ОБНОВИТЬ» в лаунчере или «Обновить» в вопросе игры на её старте, когда лаунчер открыт: окно обновления "
          "пишет «Закрываем утилиту uaRO…», утилита закрывается (изменения настроек сохранены), файлы ставятся, "
          "утилита открывается снова. Каждый шаг: uaro-graphics\\logs\\uaro-graphics-update.log."}},
        // 3.0.24-beta.43 (the owner: «делай оптимизации для ноута»): a weak card's water and torches lighter
        {"weak_card_lean_43", "3.0.24-beta.43", "",
         {"A weak card: the water and the torches lighter", "Слабка відеокарта: вода й факели легші",
          "Слабая видеокарта: вода и факелы легче"},
         {"On a card under 4 GB (a laptop's): in a port (alberta 167 162) the frames higher than before with «Modern "
          "water», its reflections a little coarser; in a dungeon of many torches (moc_pryd01 89 80) the far torches "
          "burn but light nothing around them. A card of 4 GB and more: as before.",
          "На відеокарті до 4 ГБ (ноутбука): у порту (alberta 167 162) кадрів більше, ніж було, із «Сучасною "
          "водою», її відображення трохи грубші; у підземеллі з багатьма факелами (moc_pryd01 89 80) дальні факели "
          "горять, але не освітлюють довкола. Відеокарта від 4 ГБ — як раніше.",
          "На видеокарте до 4 ГБ (ноутбука): в порту (alberta 167 162) кадров больше, чем было, с «Современной "
          "водой», её отражения чуть грубее; в подземелье с многими факелами (moc_pryd01 89 80) дальние факелы "
          "горят, но не освещают вокруг. Видеокарта от 4 ГБ — как раньше."}},
        // 3.0.24-beta.42 (the laptop's effects run): the water's own draws timed - keep_fps takes it for what it costs
        {"water_cost_42", "3.0.24-beta.42", "frames.keep_fps",
         {"Keep the frame rate: the water goes before lighter effects",
          "Тримати частоту кадрів: вода йде раніше за легші ефекти",
          "Держать частоту кадров: вода уходит раньше более лёгких эффектов"},
         {"A weak card (a laptop's), «Keep the frame rate» on, a port (alberta 167 162): if the frames fall under it, "
          "after the smoothing it is «Modern water» that goes off first, not the colour or the shadows - and the "
          "frames come back.",
          "Слабка відеокарта (ноутбука), «Тримати частоту кадрів» увімкнено, порт (alberta 167 162): якщо кадрів "
          "менше, після згладжування першою вимикається «Сучасна вода», а не колір чи тіні, — і кадри повертаються.",
          "Слабая видеокарта (ноутбука), «Держать частоту кадров» включено, порт (alberta 167 162): если кадров "
          "меньше, после сглаживания первой выключается «Современная вода», а не цвет или тени, — и кадры "
          "возвращаются."}},
        // 3.0.24-beta.41 (the laptop's effects run): the remaster mode's own rows say so in «Класика+»
        {"remaster_rows_41", "3.0.24-beta.41", "",
         {"Effects: the remaster mode's own rows say so", "Ефекти: рядки лише для «Ремастеру» кажуть це",
          "Эффекты: строки только для «Ремастера» говорят это"},
         {"Alt+O → «Picture» → «Mode» «Classic+ (any card)». «Fire and smoke» → «Shadows from torches and lamps» and "
          "«Water» → «World reflections in water»: each row greyed, «Remaster mode only» under it. «Mode» "
          "«Remaster (a strong card)»: the line gone, the shadows by the torches (moc_pryd01) drawn.",
          "Alt+O → «Картинка» → «Режим» «Класика+ (будь-яка відеокарта)». «Вогонь і дим» → «Тіні від факелів і ламп» "
          "і «Вода» → «Відображення світу у воді»: рядки сірі, під ними «Лише в режимі «Ремастер»». «Режим» «Ремастер "
          "(сильна відеокарта)»: рядка немає, тіні від факелів (moc_pryd01) малюються.",
          "Alt+O → «Картинка» → «Режим» «Классика+ (любая видеокарта)». «Огонь и дым» → «Тени от факелов и ламп» и "
          "«Вода» → «Отражения мира в воде»: строки серые, под ними «Только в режиме «Ремастер»». «Режим» «Ремастер "
          "(сильная видеокарта)»: строки нет, тени от факелов (moc_pryd01) рисуются."}},
        // 3.0.24-beta.38 (the owner: «оба»): keep_fps lowers MSAA first
        {"keep_fps_msaa_38", "3.0.24-beta.38", "frames.keep_fps",
         {"Keep the frame rate: smoothing lowered first", "Тримати частоту кадрів: спершу менше згладжування",
          "Держать частоту кадров: сначала меньше сглаживания"},
         {"Direct3D 12, Alt+O → «Speed and screen» → «Smoothing» → «Edge smoothing (MSAA)» 4×, «Frames» → «Keep the "
          "frame rate» on. On a map where the frames fall under it (Yuno, Morroc on a weak card): within 10-20 s "
          "«Smoothing (MSAA) 4× → 2× for the rest of the game», then «→ Off»; an effect goes off only after that.",
          "Direct3D 12, Alt+O → «Швидкість і екран» → «Згладжування» → «Згладжування країв (MSAA)» 4×, «Кадри» → "
          "«Тримати частоту кадрів» увімкнено. На карті, де кадрів менше (Юно, Морок на слабкій відеокарті): за "
          "10-20 с «Згладжування (MSAA) 4× → 2× до кінця гри», потім «→ Вимкнено»; ефект вимикається лише після цього.",
          "Direct3D 12, Alt+O → «Скорость и экран» → «Сглаживание» → «Сглаживание краёв (MSAA)» 4×, «Кадры» → "
          "«Держать частоту кадров» включено. На карте, где кадров меньше (Юно, Морок на слабой видеокарте): за "
          "10-20 с «Сглаживание (MSAA) 4× → 2× до конца игры», потом «→ Выключено»; эффект выключается только после "
          "этого."}},
        // 3.0.24-beta.36 (the laptop's run): uaro-render64.exe's shaders past the game's 90 s - kept now, waited for
        {"start_slow_pc_36", "3.0.24-beta.36", "",
         {"Start on a slow computer: the second one quick", "Старт на слабкому комп'ютері: другий швидкий",
          "Старт на слабом компьютере: второй быстрый"},
         {"Where the game took a minute and a half or more to show its picture (a weak laptop): start it, wait for "
          "«Compiling shaders: N of M» to end (once, it may take two or three minutes), close it and start it again - "
          "the picture in a few seconds.",
          "Там, де гра показувала картинку півтори хвилини й довше (слабкий ноутбук): запустіть, дочекайтеся кінця "
          "«Збираємо шейдери: N з M» (один раз, може тривати дві-три хвилини), закрийте й запустіть знову — "
          "картинка за кілька секунд.",
          "Там, где игра показывала картинку полторы минуты и дольше (слабый ноутбук): запустите, дождитесь конца "
          "«Собираем шейдеры: N из M» (один раз, может длиться две-три минуты), закройте и запустите снова — "
          "картинка за несколько секунд."}},
        // 3.0.24-beta.36 (the laptop's run): «Навички»'s names and their lines up to the level
        {"skill_names_36", "3.0.24-beta.36", "",
         {"Skills: the names whole", "Навички: назви цілі", "Навыки: названия целые"},
         {"Alt+S: the skills' names and the lines under them (Increase Weight Limit, «Quest - not learned with "
          "points») whole up to the level on the right, nothing cut short beside an empty room.",
          "Alt+S: назви навичок і рядки під ними (Increase Weight Limit, «Квест — очками не вчиться») цілі аж до "
          "рівня праворуч, нічого не обрізано поруч із порожнім місцем.",
          "Alt+S: названия навыков и строки под ними (Increase Weight Limit, «Квест — очками не изучается») целые до "
          "уровня справа, ничего не обрезано рядом с пустым местом."}},
        // 3.0.24-beta.34 (R-AVW884): «Речі»'s vertical tabs their column's width, the word in the frame's middle
        {"bag_tabs_34", "3.0.24-beta.34", "interface.items",
         {"Items: the tabs on the left whole", "Речі: вкладки зліва цілі", "Вещи: вкладки слева целые"},
         {"Alt+E, then each tab on the left: its frame as wide as the column, its word in the frame's middle; the "
          "chosen one's gold frame round its word (100 % and a larger interface alike).",
          "Alt+E, потім кожна вкладка зліва: рамка на всю ширину колонки, слово посередині рамки; золота рамка "
          "вибраної — довкола її слова (і при 100 %, і при більшому інтерфейсі).",
          "Alt+E, затем каждая вкладка слева: рамка на всю ширину колонки, слово посередине рамки; золотая рамка "
          "выбранной — вокруг её слова (и при 100 %, и при большем интерфейсе)."}},
        // 3.0.24-beta.33 (R-8BCJAH, R-VMTY6D): the theme changed with the windows open; the light theme read
        {"theme_switch_33", "3.0.24-beta.33", "",
         {"Theme: changed at once, the light one readable", "Тема: міняється одразу, світла читається",
          "Тема: меняется сразу, светлая читается"},
         {"Open the bag, the chat and the character's block; Alt+O → «Interface» → «Interface theme» → «Light»: every "
          "word turns dark at once (no restart), the chat and the block less see-through, the game's coloured lines "
          "readable. «Accent colour»: its words wide, the chips on the right. Back to «Dark» - as it was.",
          "Відкрийте «Речі», чат і блок персонажа; Alt+O → «Інтерфейс» → «Тема інтерфейсу» → «Світла»: усі слова "
          "одразу темні (без перезапуску), чат і блок менш прозорі, кольорові рядки гри читаються. «Колір "
          "акценту»: слова широко, кнопки праворуч. Назад «Темна» — як було.",
          "Откройте «Вещи», чат и блок персонажа; Alt+O → «Интерфейс» → «Тема интерфейса» → «Светлая»: все слова "
          "сразу тёмные (без перезапуска), чат и блок менее прозрачные, цветные строки игры читаются. «Цвет "
          "акцента»: слова широко, кнопки справа. Назад «Тёмная» — как было."}},
        // 3.0.24-beta.32 (the server's 0x02c4 of 27.11): «Група»'s invite by name
        {"party_invite_name", "3.0.24-beta.32", "interface.party_invite",
         {"Party: invite by name", "Група: запросити за ім'ям", "Группа: пригласить по имени"},
         {"From the server's restart at 03:01 on 28.11. Be in a party; in the friends' card, the «Party» tab: under "
          "the list a player's name and «Invite» - the player is asked as by the game's own invite; a name not in "
          "the game - «… is not in the game now» in the chat.",
          "З перезапуску сервера 28.11 о 03:01. Будьте в групі; у картці друзів, вкладка «Група»: під списком ім'я "
          "гравця і «Запросити» — гравцеві прийде запрошення, як від запрошення самої гри; ім'я, якого немає в грі, "
          "— у чаті «… зараз не в грі».",
          "С перезапуска сервера 28.11 в 03:01. Будьте в группе; в карточке друзей, вкладка «Группа»: под списком "
          "имя игрока и «Пригласить» — игроку придёт приглашение, как от приглашения самой игры; имени нет в игре — "
          "в чате «… сейчас не в игре»."}},
        // 3.0.24-beta.32 (the server's vending tax taken since its fix of 27.11): «Зароблено» what the server paid
        {"shop_paid_32", "3.0.24-beta.32", "interface.my_shop",
         {"My shop: «Earned» what the server paid", "Моя лавка: «Зароблено» — скільки заплатив сервер",
          "Моя лавка: «Заработано» — сколько заплатил сервер"},
         {"Open a shop and sell something: «Earned» grows by as much as your zeny did. From the server's restart "
          "at 03:01 on 28.11 it keeps 2 % back - «Earned» shows it so.",
          "Відкрийте лавку й продайте щось: «Зароблено» росте на стільки ж, на скільки ваші зені. З перезапуску "
          "сервера 28.11 о 03:01 сервер утримує 2 % — «Зароблено» так і покаже.",
          "Откройте лавку и продайте что-нибудь: «Заработано» растёт на столько же, на сколько ваши зени. С "
          "перезапуска сервера 28.11 в 03:01 сервер удерживает 2 % — «Заработано» так и покажет."}},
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
        // 3.0.24-beta.30: the deferred small fixes of parts 1-3
        {"small_fixes_30", "3.0.24-beta.30", "interface.theme",
         {"Small fixes: the light theme, the shop's weight, the pad", "Дрібні виправлення: світла тема, вага, геймпад",
          "Мелкие исправления: светлая тема, вес, геймпад"},
         {"In the «Light» theme with the effects on the windows' shadows dark, the words on red and green buttons "
          "light. «Merchant's shop» refuses a purchase 0.5 over the weight as the server does. In «Choice of things» "
          "with a search the pad's ↑ ↓ walk the rows shown. The reference's kept star in the accent.",
          "У темі «Світла» з ефектами тіні вікон темні, написи на червоних і зелених кнопках світлі. «Лавка торговця» "
          "не дає купити на 0,5 понад вагу, як і сервер. У «Вибір речі» з пошуком ↑ ↓ геймпада йдуть по видимих "
          "рядках. Зірочка довідника — кольору акценту.",
          "В теме «Светлая» с эффектами тени окон тёмные, надписи на красных и зелёных кнопках светлые. «Лавка "
          "торговца» не даёт купить на 0,5 сверх веса, как и сервер. В «Выбор вещи» с поиском ↑ ↓ геймпада идут по "
          "видимым строкам. Звёздочка справочника — цвета акцента."}},
        // 3.0.24-beta.29 (part 4): the site market's average deal price; its line in the item card
        {"market_average", "3.0.24-beta.29", "interface.items",
         {"Site market: the average, in the item card", "Ринок сайту: середня ціна, у картці речі",
          "Рынок сайта: средняя цена, в карточке вещи"},
         {"Point at a thing sold on the site's market three times or more: after «Market: from X z · N lots» comes "
          "«average Y z · M deals»; the same line in its card (a right click) under «An NPC pays».",
          "Наведіть на річ, яку на ринку сайту продали тричі й більше: після «Ринок: від X z · лотів N» іде "
          "«середня Y z · угод M»; той самий рядок у її картці (ПКМ) під «NPC заплатить».",
          "Наведите на вещь, которую на рынке сайта продали трижды и больше: после «Рынок: от X z · лотов N» идёт "
          "«средняя Y z · сделок M»; та же строка в её карточке (ПКМ) под «NPC заплатит»."}},
        // 3.0.24-beta.28 (part 3, task 6): the windows in the old layout already - each in both themes
        {"guild_old_layout", "3.0.24-beta.28", "interface.guild",
         {"Guild card: as in the old game, both themes", "Картка гільдії: як у старій грі, обидві теми",
          "Карточка гильдии: как в старой игре, обе темы"},
         {"Alt+G in the dark and the «Light» theme: the tabs over it, the emblem and the data, who is online, the "
          "guild's experience a bar.",
          "Alt+G у темній і «Світла» темі: вкладки згори, герб і дані, хто в грі, досвід гільдії смужкою.",
          "Alt+G в тёмной и «Светлая» теме: вкладки сверху, герб и данные, кто в игре, опыт гильдии полоской."}},
        {"char_select_old_layout", "3.0.24-beta.28", "interface.char_select",
         {"Character select: as in the old game, both themes", "Вибір персонажа: як у старій грі, обидві теми",
          "Выбор персонажа: как в старой игре, обе темы"},
         {"In both themes: the characters' cards in a carousel (the chosen in the middle), HP and SP and the stats on "
          "a card; enter, make, delete, back.",
          "В обох темах: картки персонажів каруселлю (обраний посередині), HP і SP та параметри на картці; увійти, "
          "створити, видалити, назад.",
          "В обеих темах: карточки персонажей каруселью (выбранный посередине), HP и SP и параметры на карточке; "
          "войти, создать, удалить, назад."}},
        {"login_make_themes", "3.0.24-beta.28", "interface.login",
         {"Login and making a character: both themes", "Вхід і створення персонажа: обидві теми",
          "Вход и создание персонажа: обе темы"},
         {"Switch the theme to «Light» and back: the login window and the character's making read well in both, "
          "the stats at the making as in the old game.",
          "Перемкніть тему на «Світла» й назад: вікно входу та створення персонажа читаються в обох, характеристики "
          "при створенні — як у старій грі.",
          "Переключите тему на «Светлая» и обратно: окно входа и создание персонажа читаются в обеих, "
          "характеристики при создании — как в старой игре."}},
        {"hud_old_places", "3.0.24-beta.28", "interface.theme_hud",
         {"Main screen: the old places, both themes", "Основний екран: старі місця, обидві теми",
          "Основной экран: старые места, обе темы"},
         {"The character's block top left, the minimap top right, F1-F9 under, the chat bottom left - in both themes; "
          "the buffs, the target's card, the bosses, the hunt, the key hints and «The line on a thing picked up» "
          "too.",
          "Блок персонажа ліворуч угорі, мінікарта праворуч угорі, F1-F9 знизу, чат ліворуч унизу — в обох темах; "
          "бафи, картка цілі, боси, полювання, підказки клавіш і «Рядок про підібрану річ» теж.",
          "Блок персонажа слева вверху, миникарта справа вверху, F1-F9 снизу, чат слева внизу — в обеих темах; "
          "баффы, карточка цели, боссы, охота, подсказки клавиш и «Строка о подобранной вещи» тоже."}},
        // 3.0.24-beta.27 (part 3, task 5): «Запросити в групу» for a friend - our own packet (the testers' box)
        {"party_invite", "3.0.24-beta.27", "interface.party_invite",
         {"Friends: invite to the party", "Друзі: запросити в групу", "Друзья: пригласить в группу"},
         {"Be in a party; in the friends' card a friend in the game, not of it, has «Invite to the party»: press it - "
          "the friend is asked as by the game's own invite.",
          "Будьте в групі; у картці друзів друг у грі, не з неї, має «Запросити в групу»: натисніть — другові прийде "
          "запрошення, як від запрошення самої гри.",
          "Будьте в группе; в карточке друзей друг в игре, не из неё, имеет «Пригласить в группу»: нажмите — другу "
          "придёт приглашение, как от приглашения самой игры."}},
        // 3.0.24-beta.27 (part 3, task 4): the NPC's choice its own list beside the talk
        {"npc_choice_list", "3.0.24-beta.27", "interface.npc_talk",
         {"NPC: the choice a list of its own", "NPC: вибір — окремим списком", "NPC: выбор — отдельным списком"},
         {"Talk to an NPC with a choice (a Kafra): the answers stand in their own list right of the talk (left or "
          "under it at the screen's edge); the mouse, the wheel, ↑ ↓, 1-9, Enter, Esc and the pad choose.",
          "Поговоріть з NPC, що дає вибір (Кафра): відповіді стоять окремим списком праворуч від розмови (ліворуч чи "
          "під нею біля краю екрана); обирають миша, коліщатко, ↑ ↓, 1-9, Enter, Esc і геймпад.",
          "Поговорите с NPC, который даёт выбор (Кафра): ответы стоят отдельным списком справа от разговора (слева или "
          "под ним у края экрана); выбирают мышь, колесо, ↑ ↓, 1-9, Enter, Esc и геймпад."}},
        // 3.0.24-beta.27 (part 3, task 3): «Характеристики» - «база + бонус» as the old game's
        {"stats_base_bonus", "3.0.24-beta.27", "interface.status",
         {"Stats: «base + bonus» as in the old game", "Характеристики: «база + бонус», як у старій грі",
          "Характеристики: «база + бонус», как в старой игре"},
         {"Alt+A: each stat «9 + 3» in one column, its cost and «+»; the battle's numbers wider on the right; "
          "«Planning» and the formulas as before.",
          "Alt+A: кожна характеристика «9 + 3» в одному стовпці, ціна й «+»; бойові числа праворуч ширше; "
          "«Планування» й формули — як було.",
          "Alt+A: каждая характеристика «9 + 3» в одном столбце, цена и «+»; боевые числа справа шире; "
          "«Планирование» и формулы — как было."}},
        // 3.0.24-beta.26 (part 3, task 2): «Навички» a narrow list as the old game's; the facts in the card
        {"skills_narrow", "3.0.24-beta.26", "interface.skills",
         {"Skills: a narrow list, the facts by a right click", "Навички: вузький список, відомості — ПКМ",
          "Навыки: узкий список, сведения — ПКМ"},
         {"Alt+S: a narrow list - icon, name, its line, the use level's arrows, «N/M», «+»; a long name ends in «…». "
          "A right click on a skill: its card with the level, what it needs (✓ or how far), what it opens, SP by "
          "level. «Tree» as before.",
          "Alt+S: вузький список — значок, назва, рядок під нею, стрілки рівня застосування, «N/M», «+»; довга назва "
          "закінчується «…». ПКМ на навичці: її картка з рівнем, що потрібно (✓ або скільки бракує), що відкриває, SP "
          "за рівнями. «Дерево» — як було.",
          "Alt+S: узкий список — значок, название, строка под ним, стрелки уровня применения, «N/M», «+»; длинное "
          "название заканчивается «…». ПКМ по навыку: его карточка с уровнем, что нужно (✓ или сколько не хватает), "
          "что открывает, SP по уровням. «Дерево» — как было."}},
        // 3.0.24-beta.26 (part 3, task 1): every window's signs letters of the interface's font, or drawn
        {"font_signs", "3.0.24-beta.26", "interface.items",
         {"Windows' signs: all from the font", "Знаки у вікнах — усі зі шрифту", "Знаки в окнах — все из шрифта"},
         {"Look at the closes of the chat rooms, emotes, guild, skills, stats, trade, settings: a drawn cross, no "
          "box. The party leader and a room's owner: a small gold diamond; the reference's star drawn; «Hunt»'s "
          "«again» an arrow; folds + and -.",
          "Подивіться на закриття чат-кімнат, емоцій, гільдії, навичок, характеристик, обміну, налаштувань: "
          "намальований хрестик, без квадратика. Лідер групи й власник кімнати — маленький золотий ромбик; "
          "зірочка довідника намальована; «знову» в «Полюванні» — стрілка; згортання — + і −.",
          "Посмотрите на закрытие чат-комнат, эмоций, гильдии, навыков, характеристик, обмена, настроек: "
          "нарисованный крестик, без квадратика. Лидер группы и владелец комнаты — маленький золотой ромбик; "
          "звёздочка справочника нарисована; «снова» в «Охоте» — стрелка; сворачивание — + и −."}},
        // 3.0.24-beta.25 (the final review): the item card's cards without the table's lines; «Речі» counts the worn
        {"card_effects_fixed", "3.0.24-beta.25", "interface.cards",
         {"Item card: the cards' effects alone; the bag's count", "Картка речі: лише дія карт; лік сумки",
          "Карточка вещи: только действие карт; счёт сумки"},
         {"Right-click a thing with cards: under each card's name only what it gives - no «Item Class», «Compound on», "
          "«Weight». «Items» title: the worn gear counted too (it holds bag places).",
          "ПКМ на річ із картами: під назвою кожної карти лише те, що вона дає, — без «Item Class», «Compound on», "
          "«Weight». Заголовок «Речі»: вдягнене теж пораховано (воно займає місця сумки).",
          "ПКМ по вещи с картами: под названием каждой карты только то, что она даёт, — без «Item Class», «Compound "
          "on», «Weight». Заголовок «Вещи»: надетое тоже посчитано (оно занимает места сумки)."}},
        // 3.0.24-beta.24 (the plan's task 11): «Вибір речі» - a search over a list of more than 6 rows
        {"pick_search", "3.0.24-beta.24", "interface.picks",
         {"Choosing a thing: the search", "Вибір речі: пошук", "Выбор вещи: поиск"},
         {"Open a long list (the magnifier with many things not known, a card over many pieces): «Search by the name» "
          "over it - click, type part of a name, the list keeps those; Esc stops the typing, a right click - its card.",
          "Відкрийте довгий список (лупа з багатьма неопізнаними речами, карта на багато речей): над ним «Пошук за "
          "назвою» — клацніть, наберіть частину назви, у списку лишаться ці; Esc зупиняє набір, ПКМ — картка речі.",
          "Откройте длинный список (лупа со многими неопознанными вещами, карта на много вещей): над ним «Поиск по "
          "названию» — щёлкните, наберите часть названия, в списке останутся эти; Esc останавливает набор, ПКМ — "
          "карточка вещи."}},
        // 3.0.24-beta.24 (the plan's task 10): «Обмін» - the red frame 5 s before your «Готово» too; the buttons by
        // our own packets (the testers' box)
        {"trade_late", "3.0.24-beta.24", "interface.trade",
         {"Trade: the red frame, 5 s before «Ready» too", "Обмін: червона рамка й за 5 с до «Готово»",
          "Обмен: красная рамка и за 5 с до «Готово»"},
         {"Ask a friend to put a thing in and press «Ready» within 5 s: that thing is framed red, «Changed within 5 s "
          "before your «Ready» or after» shows; a thing put in earlier stays plain.",
          "Попросіть друга покласти річ і натисніть «Готово» протягом 5 с: ця річ у червоній рамці, видно «Змінено за "
          "5 с до вашого «Готово» або після»; річ, покладена раніше, — без рамки.",
          "Попросите друга положить вещь и нажмите «Готово» в течение 5 с: эта вещь в красной рамке, видно «Изменено "
          "за 5 с до вашего «Готово» или после»; вещь, положенная раньше, — без рамки."}},
        {"trade_packets", "3.0.24-beta.24", "interface.trade_packets",
         {"Trade: our own packets for the buttons", "Обмін: свої пакети для кнопок",
          "Обмен: свои пакеты для кнопок"},
         {"Trade with a friend: «Ready» (with zeny typed), «Trade» and «Cancel» work as before.",
          "Обміняйтеся з другом: «Готово» (з набраними зені), «Обмін» і «Скасувати» працюють як раніше.",
          "Обменяйтесь с другом: «Готово» (с набранными зени), «Обмен» и «Отменить» работают как раньше."}},
        // 3.0.24-beta.23 (the plan's task 9): «Відкрити лавку» by our own packet - the testers' box
        {"vend_open_packets", "3.0.24-beta.23", "interface.vend_open_packets",
         {"Opening a shop: our own packet", "Відкриття лавки: свій пакет", "Открытие лавки: свой пакет"},
         {"Use Vending, put things in, press «Open the shop»: the shop opens as before (the game's «My shop» card). "
          "Without a name or a price - a line over the prices says why, nothing is sent.",
          "Скористайтеся навичкою «Vending», покладіть речі, натисніть «Відкрити лавку»: лавка відкривається як "
          "раніше (картка гри «Моя лавка»). Без назви чи без ціни — над цінами написано чому, нічого не надіслано.",
          "Используйте навык «Vending», положите вещи, нажмите «Открыть лавку»: лавка открывается как раньше "
          "(карточка игры «Моя лавка»). Без названия или без цены — над ценами написано почему, ничего не "
          "отправлено."}},
        // 3.0.24-beta.23 (the plan's task 9): the prices remembered for the next shop
        {"vend_prices", "3.0.24-beta.23", "interface.vend_setup",
         {"Opening a shop: the prices remembered", "Відкриття лавки: ціни запам'ятовуються",
          "Открытие лавки: цены запоминаются"},
         {"Open a shop once with prices; next time the same things put in take those prices by themselves.",
          "Відкрийте лавку з цінами; наступного разу ті самі речі самі отримають ці ціни.",
          "Откройте лавку с ценами; в следующий раз те же вещи сами получат эти цены."}},
        // 3.0.24-beta.23 (the plan's task 9): «Моя лавка» - sold N of M, the last buyer, a soft chime
        {"my_shop_sales", "3.0.24-beta.23", "interface.my_shop",
         {"My shop: sold N of M, the buyer, a chime", "Моя лавка: продано N з M, покупець, звук",
          "Моя лавка: продано N из M, покупатель, звук"},
         {"Sell something from your shop: its row says «2 of 5 sold», «Last buyer» names who bought, two quiet "
          "notes sound; «Earned» is what the server paid.",
          "Продайте щось зі своєї лавки: у рядку «продано 2 з 5», «Останній покупець» — хто купив, звучать дві "
          "тихі ноти; «Зароблено» — скільки заплатив сервер.",
          "Продайте что-то из своей лавки: в строке «продано 2 из 5», «Последний покупатель» — кто купил, звучат "
          "две тихие ноты; «Заработано» — сколько заплатил сервер."}},
        // 3.0.24-beta.22 (the plan's task 8): the item card tells what its cards give and what an NPC pays
        {"card_effects", "3.0.24-beta.22", "interface.cards",
         {"Item card: what its cards give, the NPC's price", "Картка речі: що дають карти, ціна NPC",
          "Карточка вещи: что дают карты, цена NPC"},
         {"Right-click a thing with cards: under its words each card's name and what it gives; at the end «An NPC "
          "pays: X z».",
          "ПКМ на річ із картами: під описом — назва кожної карти й що вона дає; наприкінці «NPC заплатить: X z».",
          "ПКМ по вещи с картами: под описанием — название каждой карты и что она даёт; в конце «NPC заплатит: "
          "X z»."}},
        // 3.0.24-beta.22 (the plan's task 7): «Скільки штук» - four quick choices and what fits
        {"count_limit", "3.0.24-beta.22", "interface.storage_packets",
         {"How many: 1 / 10 / half / all and what fits", "Скільки штук: 1 / 10 / половина / усе і що влізе",
          "Сколько штук: 1 / 10 / половина / всё и что влезет"},
         {"With «Storage» by packets, take a big stack into a nearly full bag: four buttons 1, 10, half, all; «N fit "
          "in the bag» under the title, and no more than that is offered.",
          "Зі «Складом» пакетами візьміть велику пачку в майже повну сумку: чотири кнопки 1, 10, половина, усе; «у "
          "сумку влізе N» під заголовком, і більше не пропонує.",
          "Со «Складом» пакетами возьмите большую пачку в почти полную сумку: четыре кнопки 1, 10, половина, всё; «в "
          "сумку влезет N» под заголовком, и больше не предлагает."}},
        // 3.0.24-beta.21 (the plan's task 6): the player's shop tells the weight after the purchase
        {"vend_weight", "3.0.24-beta.21", "interface.vending",
         {"Merchant's shop: weight after the purchase", "Лавка торговця: вага після покупки",
          "Лавка торговца: вес после покупки"},
         {"Open a player's shop, choose things: «Weight after buying X / Y» under the sum; too heavy - it turns red "
          "and «Buy» is off.",
          "Відкрийте лавку гравця, виберіть речі: «Вага після покупки X / Y» під сумою; заважко — червона, і «Купити» "
          "вимкнена.",
          "Откройте лавку игрока, выберите вещи: «Вес после покупки X / Y» под суммой; слишком тяжело — красная, и "
          "«Купить» выключена."}},
        // 3.0.24-beta.21 (the plan's task 5): selling to an NPC, guarded
        {"shop_sell_guard", "3.0.24-beta.21", "interface.shop",
         {"NPC shop: selling, guarded", "Крамниця NPC: продаж із захистом", "Магазин NPC: продажа с защитой"},
         {"Sell at an NPC: the starred things are not in the list; a thing with a card or of +5 asks a second click "
          "(the note says why); «All of «Misc»» puts all the misc in.",
          "Продаж NPC: речей з «Обране» немає в списку; річ із картою чи від +5 просить другого кліку (підказка каже "
          "чому); «Усе з «Різне»» кладе все різне.",
          "Продажа NPC: вещей из «Избранное» нет в списке; вещь с картой или от +5 просит второго клика (подсказка "
          "говорит почему); «Всё из «Разное»» кладёт всё разное."}},
        // 3.0.24-beta.21 (the plan's task 4): the cart opens a shop
        {"cart_open_shop", "3.0.24-beta.21", "interface.cart",
         {"Cart: «Open a shop»", "Візок: «Відкрити лавку»", "Тележка: «Открыть лавку»"},
         {"A merchant with Vending: open «Cart» (Alt+W) - «Open a shop» at the bottom; press it: the shop's making "
          "opens. Pick something with Ctrl - the button takes the picked instead.",
          "Торговець із «Vending»: відкрийте «Візок» (Alt+W) — унизу «Відкрити лавку»; натисніть: відкриється "
          "підготовка лавки. Виберіть щось із Ctrl — кнопка забирає вибране.",
          "Торговец с «Vending»: откройте «Тележку» (Alt+W) — внизу «Открыть лавку»; нажмите: откроется подготовка "
          "лавки. Выберите что-то с Ctrl — кнопка забирает выбранное."}},
        // 3.0.24-beta.20 (docs/superpowers/plans/2026-11-27-item-windows-old-layout.md, tasks 1-2)
        {"items_layout", "3.0.24-beta.20", "interface.items",
         {"Items: the old layout", "Речі: стара розкладка", "Вещи: старая раскладка"},
         {"Turn «Items» on, Alt+E: the six tabs one under another at the left (All ... Starred), «Items 16/100» in the "
          "head, the keys' hint under the cells, the weight and zeny at the bottom; «Storage» and «Cart» alike.",
          "Увімкніть «Речі», Alt+E: шість вкладок одна під одною зліва (Усе ... Обране), «Речі 16/100» у заголовку, "
          "підказка клавіш під клітинками, вага й зені внизу; так само «Склад» і «Візок».",
          "Включите «Вещи», Alt+E: шесть вкладок одна под другой слева (Всё ... Избранное), «Вещи 16/100» в "
          "заголовке, подсказка клавиш под ячейками, вес и зени внизу; так же «Склад» и «Тележка»."}},
        {"items_packets", "3.0.24-beta.20", "interface.items_packets",
         {"Items: our own packets - use, wear, drop", "Речі: свої пакети — використати, вдягнути, викинути",
          "Вещи: свои пакеты — использовать, надеть, выбросить"},
         {"Turn «Items» and this on. Double-click a potion, then a weapon; drag a thing onto the ground (a stack asks "
          "how many); take a thing off in «Equipment»: each happens once, the cell waits for the server.",
          "Увімкніть «Речі» і цю галочку. Подвійний клік на зілля, потім на зброю; перетягніть річ на землю (пачка "
          "спитає скільки); зніміть річ у «Спорядженні»: кожне — один раз, клітинка чекає сервера.",
          "Включите «Вещи» и эту галочку. Двойной клик по зелью, потом по оружию; перетащите вещь на землю (пачка "
          "спросит сколько); снимите вещь в «Снаряжении»: каждое — один раз, ячейка ждёт сервера."}},
        {"ui_themes", "3.0.24-beta.19", "",
         {"Interface: dark and light", "Інтерфейс: темний і світлий", "Интерфейс: тёмный и светлый"},
         {"Alt+O -> «Interface» -> «Theme and colours»: pick the light picture - every window turns light at once "
          "(the chat, the bag, the shops, the main screen). Full mode: a theme per group, «Accent colour» with «own "
          "colour»'s palette. The launcher: «Interface: Dark | Light».",
          "Alt+O -> «Інтерфейс» -> «Тема й кольори»: виберіть світлу картинку - усі вікна одразу світлі (чат, речі, "
          "крамниці, основний екран). Повний режим: тема для кожної групи, «Колір акценту» з палітрою «свій "
          "колір». У лаунчері: «Інтерфейс: Темний | Світлий».",
          "Alt+O -> «Интерфейс» -> «Тема и цвета»: выберите светлую картинку - все окна сразу светлые (чат, вещи, "
          "магазины, основной экран). Полный режим: тема для каждой группы, «Цвет акцента» с палитрой «свой "
          "цвет». В лаунчере: «Интерфейс: Тёмный | Светлый»."}},
        {"vend_packets", "3.0.24-beta.18", "interface.vend_packets",
         {"Merchant's shop: the new purchase", "Лавка торговця: нова покупка", "Лавка торговца: новая покупка"},
         {"Turn «Merchant's shop» and this on. Buy a few things at a player's shop: the shop closes when they come; "
          "with too little zeny it says why.",
          "Увімкніть «Лавка торговця» і цю галочку. Купіть кілька речей у лавці гравця: лавка закривається, коли "
          "речі прийшли; без зені каже чому.",
          "Включите «Лавка торговца» и эту галочку. Купите несколько вещей в лавке игрока: лавка закрывается, когда "
          "вещи пришли; без зени говорит почему."}},
        {"comodo_caves", "3.0.24-beta.16", "view3d.cave_grotto",
         {"Comodo's caves: the new vault", "Печери Комодо: нове склепіння", "Пещеры Комодо: новый свод"},
         {"beach_dun, beach_dun2, beach_dun3, Ctrl+Shift+V, look up: folds of rock in the cave's own light, "
          "stalactites in clusters, the water's light, a few crystals; no rift.",
          "beach_dun, beach_dun2, beach_dun3, Ctrl+Shift+V, погляньте вгору: складки скелі у власному світлі "
          "печери, сталактити гронами, відблиски води, кілька кристалів; без розлому.",
          "beach_dun, beach_dun2, beach_dun3, Ctrl+Shift+V, посмотрите вверх: складки скалы в собственном свете "
          "пещеры, сталактиты гроздьями, блики воды, несколько кристаллов; без разлома."}},
        {"comodo_rift", "3.0.24-beta.11", "view3d.cave_rift",
         {"Comodo: the rift, crystals, grotto", "Комодо: розлом, кристали, грот", "Комодо: разлом, кристаллы, грот"},
         {"Comodo, Ctrl+Shift+V, look up over the bay: the night sky with fireworks in the rift, crystals and the "
          "water's light on the vault, stalactites; no spike down to a lamp post.",
          "Комодо, Ctrl+Shift+V, погляньте вгору над затокою: у розломі нічне небо з феєрверками, на склепінні "
          "кристали й відблиски води, сталактити; жодного «шипа» до ліхтаря.",
          "Комодо, Ctrl+Shift+V, посмотрите вверх над заливом: в разломе ночное небо с фейерверками, на своде "
          "кристаллы и блики воды, сталактиты; никакого «шипа» к фонарю."}},
        {"comodo_cave", "3.0.24-beta.10", "",
         {"Comodo: a cave, no sky", "Комодо: печера, без неба", "Комодо: пещера, без неба"},
         {"Comodo, Ctrl+Shift+V: a rock roof over the town, no sun, no horizon; its fields keep the sky.",
          "Комодо, Ctrl+Shift+V: над містом кам'яний свод, без сонця й обрію; на полях навколо небо як було.",
          "Комодо, Ctrl+Shift+V: над городом каменный свод, без солнца и горизонта; на полях вокруг небо как было."}},
        {"shop_packets", "3.0.24-beta.9", "interface.shop_packets",
         {"NPC shops: the new deal", "Крамниці NPC: нова угода", "Магазины NPC: новая сделка"},
         {"Turn «NPC shops» and this on. Buy a few things at an NPC, then sell some: the window closes when done; with "
          "too little zeny it says why.",
          "Увімкніть «Крамниці NPC» і цю галочку. Купіть у NPC кілька речей, потім продайте: вікно "
          "закривається, коли готово; без зені каже чому.",
          "Включите «Магазины NPC» и эту галочку. Купите у NPC несколько вещей, потом продайте: окно "
          "закрывается, когда готово; без зени говорит почему."}},
        {"cart_packets", "3.0.24-beta.8", "interface.cart_packets",
         {"Cart: the new passing of things", "Візок: нова передача речей", "Тележка: новая передача вещей"},
         {"Turn «Cart» and this on. Drag a stack bag -> cart, double-click to take back, drag cart <-> storage: «How "
          "many» asks.",
          "Увімкніть «Візок» і цю галочку. Перетягніть пачку із сумки у візок, двічі клацніть - назад, перетягніть "
          "візок <-> склад: спитає скільки.",
          "Включите «Тележка» и эту галочку. Перетащите пачку из сумки в тележку, двойной клик - назад, перетащите "
          "тележка <-> склад: спросит сколько."}},
        {"vend_card_right", "3.0.24-beta.6", "",
         {"A shop's ware: its card", "Товар у лавці: його картка", "Товар в лавке: его карточка"},
         {"Open a player's shop, press the right button on a ware: its card with its description and its slots' "
          "cards.",
          "Відкрийте лавку гравця, натисніть правою кнопкою по товару: картка з описом і картами в слотах.",
          "Откройте лавку игрока, нажмите правой кнопкой по товару: карточка с описанием и картами в слотах."}},
        {"settings_reset_all", "3.0.24-beta.5", "",
         {"Settings: all to defaults", "Налаштування: усе за замовчуванням", "Настройки: всё по умолчанию"},
         {"Alt+O, at the bottom «All to defaults», then once more within 4 s: every row back as shipped, «Changed» "
          "empty.",
          "Alt+O, унизу «Усе за замовчуванням», потім ще раз за 4 с: усі рядки як після встановлення, «Змінені» "
          "порожні.",
          "Alt+O, внизу «Всё по умолчанию», затем ещё раз за 4 с: все строки как после установки, «Изменённые» "
          "пусты."}},
        {"storage_packets", "3.0.24-beta.7", "interface.storage_packets",
         {"Storage: the new passing of things", "Склад: нова передача речей", "Склад: новая передача вещей"},
         {"Turn «Kafra storage» and this on. Drag a stack in, double-click to take: «How many» asks, Enter for all. "
          "Alt+RMB moves it whole; click one cell fast - one move.",
          "Увімкніть «Склад Кафри» і цю галочку. Перетягніть пачку, двічі клацніть - забрати: спитає скільки, Enter "
          "- усе. Alt+ПКМ - цілою; швидкі клацання - одна передача.",
          "Включите «Склад Кафры» и эту галочку. Перетащите пачку, двойной клик - забрать: спросит сколько, Enter "
          "- всё. Alt+ПКМ - целиком; быстрые клики - одна передача."}},
        {"settings_simple", "3.0.24-beta.2", "",
         {"Simple settings", "Простий режим налаштувань", "Простой режим настроек"},
         {"Alt+O opens on «Simple»: the three sets, then cards. Turn «Water» off - the water is the game's. «In detail "
          "· N ›» opens that group in «Full».",
          "Alt+O відкривається на «Просто»: три набори, далі картки. Вимкніть «Вода» - вода стає як у грі. "
          "«Детально · N ›» відкриває цю групу в «Повністю».",
          "Alt+O открывается на «Просто»: три набора, дальше карточки. Выключите «Вода» - вода становится как в игре. "
          "«Подробно · N ›» открывает эту группу в «Полностью»."}},
        {"item_windows_game", "3.0.24-beta.1", "",
         {"Item windows are the game's own", "Вікна речей - рідні вікна гри", "Окна вещей - родные окна игры"},
         {"Alt+E, the storage, a shop: the game's own windows. Opened over the character block or the chat, a window "
          "moves itself aside.",
          "Alt+E, склад, магазин: рідні вікна гри. Відкрите поверх блока персонажа чи чату, вікно саме відсувається.",
          "Alt+E, склад, магазин: родные окна игры. Открытое поверх блока персонажа или чата, окно само "
          "отодвигается."}},
        {"guild_fit", "3.0.23-beta.15", "",
         {"The guild window fits the screen", "Вікно гільдії вміщається в екран", "Окно гильдии помещается в экран"},
         {"Alt+G: its bottom and corner are seen. «Members»: drag the scroll bar.",
          "Alt+G: видно низ і куток. «Учасники»: потягніть смугу прокрутки.",
          "Alt+G: виден низ и угол. «Участники»: потяните полосу прокрутки."}},
        {"chat_arrows", "3.0.23-beta.14", "",
         {"The chat leaves the arrows", "Чат не забирає стрілки", "Чат не забирает стрелки"},
         {"The arrows walk. Click the chat, press ↑ - its history. Send a line - the arrows walk again.",
          "Стрілки ведуть персонажа. Клацніть по чату, ↑ - історія. Надішліть рядок - стрілки знову ведуть.",
          "Стрелки ведут персонажа. Кликните по чату, ↑ - история. Отправьте строку - стрелки снова ведут."}},
        {"shop_signs_3d", "3.0.23-beta.12", "",
         {"Shop signs in the 3D view", "Вивіски лавок у 3D-режимі", "Вывески лавок в 3D-режиме"},
         {"Prontera, Ctrl+Shift+V: a sign over its merchant's head; a shop passed - its sign gone.",
          "Пронтера, Ctrl+Shift+V: вивіска над головою продавця; пройдена лавка - вивіски немає.",
          "Пронтера, Ctrl+Shift+V: вывеска над головой продавца; пройденная лавка - вывески нет."}},
        {"malangdo", "3.0.23-beta.12", "",
         {"Malangdo without a crash", "Малангдо без вильоту", "Малангдо без вылета"},
         {"Go to Malangdo a few times (the cat in Alberta).", "Зайдіть на Малангдо кілька разів (кіт в Альберті).",
          "Зайдите на Малангдо несколько раз (кот в Альберте)."}},
        {"room_walls_d3d11", "3.0.23-beta.8", "",
         {"Room walls on Direct3D 11", "Стіни кімнат на Direct3D 11", "Стены комнат на Direct3D 11"},
         {"Direct3D 11, new_zone02, Ctrl+Shift+V: the hall's open sides closed by a plain wall up to the ceiling.",
          "Direct3D 11, new_zone02, Ctrl+Shift+V: відкриті боки залу закриті однотонною стіною до стелі.",
          "Direct3D 11, new_zone02, Ctrl+Shift+V: открытые бока зала закрыты однотонной стеной до потолка."}},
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
