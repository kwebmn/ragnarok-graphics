#include "core/checks_now.hpp"

#include <algorithm>
#include <functional>
#include <sstream>

namespace uagfx::checksnow {

const std::vector<Check>& all() {
    static const std::vector<Check> list = {
        // 3.0.29-beta.90 (core/circle_*, core/hero_bust, win/hero_circle)
        {"circle_29b90", "3.0.29-beta.90", "interface.circle_look",
         {"Your character in the circle", "Ваш персонаж у кружку", "Ваш персонаж в кружке"},
         {"Fold the character block to its circle: Alt+V, once more if it is still unfolded. Your character looks "
          "out of it with its own hair and headgear, the HP poured round it, the SP a ring. Under a blow the HP "
          "splashes and what was lost flows away, under a quarter it is red. Other looks: Alt+O → “Interface” → "
          "“Character circle”. A problem - the head is cut or is not yours, or the circle blinks.",
          "Згорніть блок персонажа до кружка: Alt+V, ще раз, якщо він не згорнувся до кінця. З кружка дивиться ваш "
          "персонаж зі своєю зачіскою та капелюхами, HP налито навколо нього, SP — кільцем. Від удару HP хлюпає, а "
          "втрачене стікає; коли лишилося менше чверті, воно червоне. Інші вигляди: Alt+O → «Інтерфейс» → «Кружок "
          "персонажа». Проблема - голова обрізана чи не ваша або кружок блимає.",
          "Сверните блок персонажа до кружка: Alt+V, ещё раз, если он свернулся не до конца. Из кружка смотрит ваш "
          "персонаж со своей причёской и шапками, HP налито вокруг него, SP — кольцом. От удара HP плещется, а "
          "потерянное стекает; когда осталось меньше четверти, оно красное. Другие виды: Alt+O → «Интерфейс» → "
          "«Кружок персонажа». Проблема - голова обрезана или не ваша либо кружок мигает."}},
        // 3.0.29-beta.90 (core/map_axes kGameAxes)
        {"vaults_29b90", "3.0.29-beta.90", "view3d.cave_rift",
         {"Comodo's vault at once", "Склепіння Комодо одразу", "Свод Комодо сразу"},
         {"Turn on the 3D view (Ctrl+Shift+V) and enter Comodo: the rock's vault with the sky over the bay is there "
          "at once. On a PC where the game had not seen four torches a black sky stood in its place. A problem - "
          "there is no vault over Comodo.",
          "Увімкніть 3D-режим (Ctrl+Shift+V) і зайдіть у Комодо: склепіння зі скелі з небом над бухтою видно "
          "одразу. На комп'ютері, де гра ще не побачила чотирьох факелів, замість нього стояло чорне небо. Проблема "
          "- над Комодо немає склепіння.",
          "Включите 3D-режим (Ctrl+Shift+V) и зайдите в Комодо: скальный свод с небом над бухтой виден сразу. На "
          "компьютере, где игра ещё не видела четырёх факелов, вместо него стояло чёрное небо. Проблема - над Комодо "
          "нет свода."}},
        // 3.0.29-beta.86 (core/hud_tip, win/hud_tip, core/ui_theme_css's pointer-events, core/hud_layout roomBy)
        {"hud_tip_29b86", "3.0.29-beta.86", "",
         {"What the panels say is seen whole", "Підказки панелей видно повністю", "Подсказки панелей видны целиком"},
         {"Point at your character's block - unfolded and folded, Alt+V folds it -, at a buff, at a skill in the "
          "bar: what it says comes in half a second, over the other panels and the windows, and never past the "
          "screen's edge. A click on the ground right beside these panels walks there. A problem - the words lie "
          "under something or are cut, or a click beside a panel does nothing.",
          "Наведіть мишу на блок персонажа - розгорнутий і згорнутий, його згортає Alt+V, - на баф, на навичку в "
          "панелі: підказка з'являється за пів секунди поверх інших панелей і вікон і не виходить за край екрана. "
          "Клік по землі поруч із цими панелями веде туди персонажа. Проблема - підказка лежить під чимось чи "
          "обрізана або клік поруч із панеллю нічого не робить.",
          "Наведите мышь на блок персонажа - развёрнутый и свёрнутый, его сворачивает Alt+V, - на баф, на навык в "
          "панели: подсказка появляется за полсекунды поверх других панелей и окон и не выходит за край экрана. Клик "
          "по земле рядом с этими панелями ведёт туда персонажа. Проблема - подсказка лежит под чем-то или обрезана "
          "либо клик рядом с панелью ничего не делает."}},
        // 3.0.29-beta.85 (core/window_stack MapChange and see's `back`, win/window_stack)
        {"windows_portal_29b85", "3.0.29-beta.85", "",
         {"Windows stay as they were after a portal",
          "Після порталу вікна стоять, як стояли",
          "После портала окна стоят, как стояли"},
         {"Open a few windows one over another - the bag (Alt+E), the skills (Alt+S), your mercenary's (Ctrl+R) - "
          "and go through a portal: each stands where it stood, the same one is in front, and Esc closes it first. A "
          "problem - another one is in front, or a window has moved.",
          "Відкрийте кілька вікон одне поверх іншого - «Речі» (Alt+E), «Навички» (Alt+S), вікно найманця (Ctrl+R) - "
          "і пройдіть крізь портал: кожне стоїть там, де стояло, спереду те саме, і Esc спершу закриває його. "
          "Проблема - спереду інше або якесь вікно перемістилося.",
          "Откройте несколько окон одно поверх другого - «Вещи» (Alt+E), «Навыки» (Alt+S), окно наёмника (Ctrl+R) - "
          "и пройдите через портал: каждое стоит там, где стояло, впереди то же самое, и Esc сначала закрывает его. "
          "Проблема - впереди другое или какое-то окно переместилось."}},
        // 3.0.29-beta.83 (core/companion_card kindOf) - told as .85's: two betas' cards are shown
        {"merc_kind_29b83", "3.0.29-beta.85", "interface.merc",
         {"A mercenary's kind is named right", "Вид найманця названо правильно", "Вид наёмника назван правильно"},
         {"Hire a mercenary swordsman or spearman: the block under your character's and its window (Ctrl+R) call it "
          "what its scroll does. The two were the wrong way round. A problem - another kind is told.",
          "Найміть найманця-мечника чи найманця-списника: блок під вашим персонажем і вікно (Ctrl+R) називають його "
          "так само, як сувій. Раніше ці двоє були переплутані. Проблема - вид названо інший.",
          "Наймите наёмника-мечника или наёмника-копейщика: блок под вашим персонажем и окно (Ctrl+R) называют его "
          "так же, как свиток. Раньше эти двое были перепутаны. Проблема - вид назван другой."}},
        // 3.0.29-beta.82 (core/res_lock enterBeside, win/resource_lock) - told as .85's, to be shown beside .86's
        {"freeze_29b82", "3.0.29-beta.85", "",
         {"No freeze when a window opens right after a portal",
          "Гра не зависає, коли вікно відкривається одразу після порталу",
          "Игра не зависает, когда окно открывается сразу после портала"},
         {"Go through a portal and press Alt+D at once, while the new map is still loading its models: the settings "
          "open. Try it on several maps, big towns first, and with the window of your mercenary open (Ctrl+R). The "
          "game could stand still for good there, in 3.0.28 as well. A problem - the picture stands still and "
          "nothing answers for more than 15 seconds.",
          "Пройдіть крізь портал і одразу натисніть Alt+D, поки нова карта ще завантажує моделі: відкриються "
          "налаштування. Спробуйте на кількох картах, насамперед у великих містах, і з відкритим вікном найманця "
          "(Ctrl+R). Раніше гра могла там зависнути назавжди, у 3.0.28 теж. Проблема - картинка стоїть і гра не "
          "відповідає понад 15 секунд.",
          "Пройдите через портал и сразу нажмите Alt+D, пока новая карта ещё загружает модели: откроются настройки. "
          "Попробуйте на нескольких картах, сначала в больших городах, и с открытым окном наёмника (Ctrl+R). Раньше "
          "игра могла там зависнуть навсегда, в 3.0.28 тоже. Проблема - картинка стоит и игра не отвечает больше 15 "
          "секунд."}},
        // 3.0.29-beta.81 (core/companion_card Attendance, win/companion_window)
        {"companion_window_29b81", "3.0.29-beta.81", "interface.homun",
         {"The window of a homunculus or mercenary stays after a portal",
          "Вікно гомункула чи найманця лишається після порталу",
          "Окно гомункула или наёмника остаётся после портала"},
         {"Open the window of your homunculus (Alt+R) or mercenary (Ctrl+R) and go through a portal: on the next "
          "map it is open again within a moment, as the bag is. In beta.80 that worked only within one map. Closed "
          "by hand, it stays closed. A problem - it is not there on the next map, or it opens though you had closed "
          "it.",
          "Відкрийте вікно гомункула (Alt+R) чи найманця (Ctrl+R) і пройдіть крізь портал: на новій карті воно за "
          "мить знову відкрите, як і сумка. У beta.80 це працювало лише в межах однієї карти. Закрите вами лишається "
          "закритим. Проблема - на новій карті його немає або воно відкривається, хоча ви його закрили.",
          "Откройте окно гомункула (Alt+R) или наёмника (Ctrl+R) и пройдите через портал: на новой карте оно через "
          "мгновение снова открыто, как и сумка. В beta.80 это работало только в пределах одной карты. Закрытое вами "
          "остаётся закрытым. Проблема - на новой карте его нет или оно открывается, хотя вы его закрыли."}},
        // 3.0.29-beta.80 (core/game_packets ownSide, core/hunt_stats)
        {"companions_29b80", "3.0.29-beta.80", "interface.hunt_panel",
         {"Kills of your homunculus or mercenary count as yours",
          "Убиті гомункулом чи найманцем зараховуються вам",
          "Убитые гомункулом или наёмником засчитываются вам"},
         {"Turn on the hunt panel (Ctrl+H) and let your homunculus or your mercenary fight: its kills are counted "
          "there, in the collection and in the chat, and among the shares of the damage there is its own. The time "
          "to the level there is told as in the strip at the bottom: \"level in ~34 h\". A problem - its kills are "
          "not counted, or the time is not told.",
          "Увімкніть «Панель полювання» (Ctrl+H) і дайте повоювати гомункулу чи найманцю: убиті ним рахуються там, "
          "у колекції та в чаті, а серед часток урону є його власна. Час до рівня там тепер як у смужці внизу: «до "
          "рівня ~34 год». Проблема - убиті ним не рахуються або часу немає.",
          "Включите «Панель охоты» (Ctrl+H) и дайте повоевать гомункулу или наёмнику: убитые им считаются там, в "
          "коллекции и в чате, а среди долей урона есть его собственная. Время до уровня там теперь как в полоске "
          "внизу: «до уровня ~34 ч». Проблема - убитые им не считаются или времени нет."}},
        // 3.0.29-beta.79 (core/companion_card Attendance, win/companion_facts gone, win/companion_window)
        {"merc_gone_29b79", "3.0.29-beta.79", "interface.merc",
         {"A mercenary killed leaves the screen",
          "Загиблий найманець зникає з екрана",
          "Погибший наёмник исчезает с экрана"},
         {"Call a mercenary, open its window (Ctrl+R) and let it fall in a fight, or wait for its contract to end: "
          "its block under your character's goes at once, its window too. They used to stay till the next map, as if "
          "it were alive. A living mercenary keeps both, over a portal and a teleport as well. A problem - the block "
          "or the window of a living mercenary vanishes and does not come back.",
          "Покличте найманця, відкрийте його вікно (Ctrl+R) і дайте йому загинути в бою або дочекайтеся кінця "
          "контракту: його блок під блоком персонажа зникає одразу, вікно теж. Раніше вони лишалися до наступної "
          "карти, ніби він живий. У живого найманця обидва на місці, зокрема після порталу й телепорту. Проблема - "
          "блок чи вікно живого найманця зникає й не повертається.",
          "Позовите наёмника, откройте его окно (Ctrl+R) и дайте ему погибнуть в бою или дождитесь конца контракта: "
          "его блок под блоком персонажа исчезает сразу, окно тоже. Раньше они оставались до следующей карты, будто "
          "он жив. У живого наёмника оба на месте, в том числе после портала и телепорта. Проблема - блок или окно "
          "живого наёмника исчезает и не возвращается."}},
        // 3.0.29-beta.79 (core/char_block ofLevel, core/exp_rate kMostMinutes, core/hunt_stats perHour)
        {"exp_words_29b79", "3.0.29-beta.79", "interface.exp_bars",
         {"No numbers that say nothing in the experience",
          "У досвіді немає чисел, які нічого не кажуть",
          "В опыте нет чисел, которые ничего не говорят"},
         {"Kill a monster far weaker than you: beside what it gave there is no \"(0.00 %)\", and while the next "
          "level is more than 999 hours away no time is shown - in the strip at the bottom, in its tip and in the "
          "character block. The hunt panel (Ctrl+H) tells a slow pace too: 0.3 %/h, not 0. A problem - such a number "
          "is still there, or the time is missing at a good pace.",
          "Убийте монстра, значно слабшого за вас: поруч із досвідом за нього немає «(0,00 %)», а поки до рівня "
          "понад 999 годин, час не показується - у смужці внизу, у її підказці та в блоці персонажа. «Панель "
          "полювання» (Ctrl+H) каже й повільний темп: 0,3 %/год, а не 0. Проблема - таке число все ще є або часу "
          "немає за доброго темпу.",
          "Убейте монстра, намного слабее вас: рядом с опытом за него нет «(0,00 %)», а пока до уровня больше 999 "
          "часов, время не показывается - в полоске внизу, в её подсказке и в блоке персонажа. «Панель охоты» "
          "(Ctrl+H) говорит и медленный темп: 0,3 %/ч, а не 0. Проблема - такое число всё ещё есть или времени нет "
          "при хорошем темпе."}},
        // 3.0.29-beta.78 (core/exp_strip, uikit/exp_strip_live, win/exp_bars, win/hud_edit setFoot)
        {"exp_strip_29b78", "3.0.29-beta.78", "interface.exp_bars_look",
         {"The experience at the bottom says how much and how long",
          "Досвід унизу екрана каже, скільки й за який час",
          "Опыт внизу экрана говорит, сколько и за какое время"},
         {"Look at the strip along the bottom edge: Base and Job, each with its level, the per cent, the experience "
          "there is and needed, what is left to the next level and the time at your pace. Kill a monster: what it "
          "gave shows there for a moment. The buttons below choose the look: one row, two rows, two thin lines as "
          "before. The size is in the \"Full\" mode: \"Panels on the screen\". A problem - a word is cut or lies on "
          "another, the strip covers the chat or the skill bar, or the numbers are not those of the character block.",
          "Подивіться на смужку вздовж нижнього краю: Base і Job, у кожної рівень, відсоток, скільки досвіду є і "
          "скільки треба, скільки лишилося до наступного рівня та за який час за вашого темпу. Убийте монстра: "
          "досвід за нього ненадовго з'явиться там само. Кнопки нижче вибирають вигляд: один рядок, два рядки, дві "
          "тонкі лінії, як раніше. Розмір - у режимі «Повністю»: «Панелі на екрані». Проблема - слово обрізане або "
          "лежить на іншому, смужка закриває чат чи панель навичок або числа не такі, як у блоці персонажа.",
          "Посмотрите на полоску вдоль нижнего края: Base и Job, у каждой уровень, процент, сколько опыта есть и "
          "сколько нужно, сколько осталось до следующего уровня и за какое время при вашем темпе. Убейте монстра: "
          "опыт за него ненадолго появится там же. Кнопки ниже выбирают вид: одна строка, две строки, две тонкие "
          "линии, как раньше. Размер - в режиме «Полностью»: «Панели на экране». Проблема - слово обрезано или лежит "
          "на другом, полоска закрывает чат или панель навыков либо числа не такие, как в блоке персонажа."}},
        // 3.0.29-beta.78 (core/exp_count, core/exp_gain gather)
        {"exp_first_kill_29b78", "3.0.29-beta.78", "interface.exp_gain",
         {"Experience over every monster, the first and those side by side",
          "Досвід над кожним монстром: над першим і над сусідніми",
          "Опыт над каждым монстром: над первым и над соседними"},
         {"Enter the game and kill a monster: its experience flies off it at once, not from the second one on. So "
          "does that of the monster that brings a new level. Kill two or three standing side by side: when their "
          "numbers would lie on each other they are one number in the middle. A problem - no number over the first "
          "monster or at a new level, or two numbers lie on each other.",
          "Увійдіть у гру й убийте монстра: досвід розлітається з нього одразу, а не з другого. Так само з монстра, "
          "за якого персонаж отримав новий рівень. Убийте двох-трьох, що стоять поруч: якщо їхні числа лягли б одне "
          "на одне, буде одне число посередині. Проблема - над першим монстром або при новому рівні числа немає чи "
          "два числа лежать одне на одному.",
          "Войдите в игру и убейте монстра: опыт разлетается от него сразу, а не со второго. Так же и от монстра, "
          "за которого персонаж получил новый уровень. Убейте двух-трёх, стоящих рядом: если их числа легли бы друг "
          "на друга, будет одно число посередине. Проблема - над первым монстром или при новом уровне числа нет либо "
          "два числа лежат друг на друге."}},
        // 3.0.29-beta.77 (core/hit_source, core/exp_gain, win/packet_tap)
        {"ground_kills_29b77", "3.0.29-beta.77", "interface.exp_gain",
         {"Ground skills count as yours: experience, hunt, collection",
          "Навички по площі рахуються вашими: досвід, полювання, колекція",
          "Навыки по площади считаются вашими: опыт, охота, коллекция"},
         {"Kill several monsters at once with a skill on the ground: Storm Gust, Meteor Storm, Arrow Shower, a "
          "trap. The experience of each flies off it; a pile that falls together has one number for them all. \"Hunt "
          "panel\", \"Collection\" and the chat's \"Events\" tab count these kills and this damage too. A problem - "
          "a monster killed so has no number over it, or the numbers do not agree with the line by the bars at the "
          "bottom.",
          "Убийте одразу кількох монстрів навичкою по площі: Storm Gust, Meteor Storm, Arrow Shower, пасткою. "
          "Досвід за кожного розлітається з нього, а купа, що впала разом, має одне спільне число. «Панель "
          "полювання», «Колекція» і вкладка чату «Події» теж рахують ці вбивства й цей урон. Проблема - над убитим "
          "так монстром немає числа, або числа не збігаються з рядком біля смужок унизу.",
          "Убейте сразу нескольких монстров навыком по площади: Storm Gust, Meteor Storm, Arrow Shower, ловушкой. "
          "Опыт за каждого разлетается от него, а у кучи, упавшей разом, одно общее число. «Панель охоты», "
          "«Коллекция» и вкладка чата «События» тоже считают эти убийства и этот урон. Проблема - над убитым так "
          "монстром нет числа, либо числа не сходятся со строкой у полосок внизу."}},
        // 3.0.29-beta.76 (core/exp_digits, core/exp_back, core/exp_sheet, win/exp_gain)
        {"exp_burst_29b76", "3.0.29-beta.76", "interface.exp_gain_back",
         {"Experience over a monster: bigger, brighter, with rays",
          "Досвід над монстром: більший, яскравіший, із променями",
          "Опыт над монстром: крупнее, ярче, с лучами"},
         {"Kill a monster: gold and blue numbers fly off it as damage does, each in a glow with slowly turning "
          "rays. They take the same part of the picture on a full screen as in a window. The buttons below choose "
          "what stands behind them: two stars, one star, rays, a dark ribbon, nothing. How they fly is \"Experience "
          "for a monster\" in the section \"Interface\", their size is in the \"Full\" mode. A problem - the numbers "
          "cover each other or the fight, a background is left without its number, or the game stutters at a kill.",
          "Убийте монстра: золоте й блакитне числа розлітаються з нього, як урон, кожне в сяйві з повільними "
          "променями. На повному екрані вони займають таку саму частину картинки, як у вікні. Кнопки нижче "
          "вибирають, що стоїть за ними: дві зірки, одна зірка, промені, темна стрічка, нічого. Як вони летять - "
          "«Досвід за монстра» в розділі «Інтерфейс», розмір - у режимі «Повністю». Проблема - числа закривають одне "
          "одного або бій, фон лишається без числа чи гра смикається при вбивстві.",
          "Убейте монстра: золотое и голубое числа разлетаются от него, как урон, каждое в сиянии с медленными "
          "лучами. На полном экране они занимают такую же часть картинки, как в окне. Кнопки ниже выбирают, что "
          "стоит за ними: две звезды, одна звезда, лучи, тёмная лента, ничего. Как они летят - «Опыт за монстра» в "
          "разделе «Интерфейс», размер - в режиме «Полностью». Проблема - числа закрывают друг друга или бой, фон "
          "остаётся без числа либо игра дёргается при убийстве."}},
        // 3.0.29-beta.76 (core/hp_bar, core/gauge_scale byPicture, win/hp_bars, win/mob_hp)
        {"hp_bars_29b76", "3.0.29-beta.76", "interface.hp_bars",
         {"HP bars grow with the screen, the monsters' in the same look",
          "Смужки HP ростуть з екраном, над монстрами - той самий вигляд",
          "Полоски HP растут с экраном, над монстрами - тот же вид"},
         {"The HP bar under your character takes the same part of the picture on a full screen as in a window: on a "
          "4K screen it is twice as large as before. So are the party's, the homunculus' and the mercenary's. The "
          "bars over the monsters are drawn in the look chosen below too: a hit lights up white and goes out. A "
          "problem - a bar covers a name, stands away from its monster, or a hit is not seen on it.",
          "Смужка HP під вашим персонажем займає на повному екрані таку саму частину картинки, як у вікні: на "
          "екрані 4K вона вдвічі більша, ніж була. Так само смужки групи, гомункула й найманця. Смужки над монстрами "
          "теж намальовано у вигляді, вибраному нижче: удар спалахує білим і згасає. Проблема - смужка закриває "
          "ім'я, стоїть осторонь від монстра або на ній не видно удару.",
          "Полоска HP под вашим персонажем занимает на полном экране такую же часть картинки, как в окне: на экране "
          "4K она вдвое больше прежней. Так же полоски группы, гомункула и наёмника. Полоски над монстрами тоже "
          "нарисованы в виде, выбранном ниже: удар вспыхивает белым и гаснет. Проблема - полоска закрывает имя, "
          "стоит в стороне от монстра или на ней не виден удар."}},
        // 3.0.29-beta.75 (core/settings_window simpleLines, cardPart)
        {"three_looks_29b75", "3.0.29-beta.75", "interface.map_title",
         {"The looks of the HP bars, the experience and the place's name, all in \"Simple\"",
          "Вигляд смужок HP, досвіду й назви місця - разом у режимі «Просто»",
          "Вид полосок HP, опыта и названия места - вместе в режиме «Просто»"},
         {"Open Alt+O in the \"Simple\" mode, the section \"Interface\": \"HP bars\", \"Experience for a monster\" "
          "and \"The place's name on entering it\" stand together, and a look changes at once. The buttons in this "
          "card choose the look of the place's name: go through a portal to another map to see it. A problem - a row "
          "is missing, or a button does not change the look.",
          "Відкрийте Alt+O в режимі «Просто», розділ «Інтерфейс»: «Смужки HP», «Досвід за монстра» і «Назва місця "
          "при вході» стоять разом, і вигляд змінюється одразу. Кнопки в цій картці міняють вигляд назви місця: "
          "пройдіть порталом на іншу карту, щоб побачити. Проблема - рядка немає або кнопка не міняє вигляд.",
          "Откройте Alt+O в режиме «Просто», раздел «Интерфейс»: «Полоски HP», «Опыт за монстра» и «Название места "
          "при входе» стоят вместе, и вид меняется сразу. Кнопки в этой карточке меняют вид названия места: пройдите "
          "через портал на другую карту, чтобы увидеть. Проблема - строки нет или кнопка не меняет вид."}},
        // 3.0.29-beta.74 (core/exp_digits, win/exp_gain, win/exp_bars)
        {"exp_bar_29b74", "3.0.29-beta.74", "interface.exp_gain_look",
         {"Experience flies into its bar", "Досвід летить у свою смужку", "Опыт летит в свою полоску"},
         {"Kill a monster: gold and blue numbers stand over it, then fly down to the experience bars at the bottom "
          "edge, and each bar flashes at its end and grows. The other looks are the buttons below: as a heal, as "
          "damage, a line. With the bars at the bottom off the numbers rise as a heal. A problem - the numbers fly "
          "past the end of the bar, a bar jumps before its number comes, or they stay hanging on the screen.",
          "Убийте монстра: золоте й блакитне числа стоять над ним, потім летять донизу, до смужок досвіду біля "
          "нижнього краю, і кожна смужка спалахує на кінці й росте. Інші вигляди - кнопками нижче: як лікування, як "
          "урон, рядком. Якщо смужки внизу вимкнено, числа спливають, як лікування. Проблема - числа летять повз "
          "кінець смужки, смужка росте раніше, ніж долетіло число, або числа зависають на екрані.",
          "Убейте монстра: золотое и голубое числа стоят над ним, потом летят вниз, к полоскам опыта у нижнего "
          "края, и каждая полоска вспыхивает на конце и растёт. Другие виды - кнопками ниже: как лечение, как урон, "
          "строкой. Если полоски внизу выключены, числа всплывают, как лечение. Проблема - числа летят мимо конца "
          "полоски, полоска растёт раньше, чем долетело число, или числа зависают на экране."}},
        // 3.0.29-beta.73 (core/equip_window listAfter)
        {"empty_place_29b73", "3.0.29-beta.73", "interface.equip",
         {"An empty place in \"Equipment\" lists what fits it",
          "Порожнє місце у «Спорядженні» показує, що туди підходить",
          "Пустое место в «Снаряжении» показывает, что туда подходит"},
         {"Open \"Equipment\" (Alt+Q) and point at an empty place: it says \"choose from the bag\". Click it: the "
          "list shows what of the bag goes there, a click on a row puts it on. Esc, the same place again or a click "
          "beside the list closes the list, not the window. A problem - the list does not open, shows wrong things "
          "or stays.",
          "Відкрийте «Спорядження» (Alt+Q) і наведіть мишу на порожнє місце: там з'явиться «вибрати із сумки». "
          "Клацніть його: список покаже, які речі із сумки туди підходять, а клік по рядку вдягає річ. Esc, ще один "
          "клік по тому ж місцю або клік поруч закриває список, а не вікно. Проблема - список не відкривається, "
          "показує не ті речі або не зникає.",
          "Откройте «Снаряжение» (Alt+Q) и наведите мышь на пустое место: там появится «выбрать из сумки». Щёлкните "
          "его: список покажет, какие вещи из сумки туда подходят, а щелчок по строке надевает вещь. Esc, ещё один "
          "щелчок по тому же месту или щелчок рядом закрывает список, а не окно. Проблема - список не открывается, "
          "показывает не те вещи или не исчезает."}},
        // 3.0.29-beta.72 (core/server_status Again)
        {"login_again_29b72", "3.0.29-beta.72", "interface.login_status",
         {"The login while the server is away", "Вхід, поки сервера немає", "Вход, пока сервера нет"},
         {"During a restart (every night about 03:00 Kyiv time) choose your login on the shelf. The line at the "
          "screen's foot says that the server does not answer or is not ready yet and counts down; when the server "
          "is up, you are logged in by yourself, within ten minutes. A problem - the line is gone and nobody logs "
          "in, or a box \"Server Closed.\" stops the login.",
          "Під час перезапуску (щоночі близько 03:00 за Києвом) виберіть свій логін на полиці. Рядок унизу екрана "
          "каже, що сервер не відповідає або ще не готовий, і відлічує секунди; щойно сервер запрацює, вхід "
          "відбудеться сам, протягом десяти хвилин. Проблема - рядок зник, а входу немає, або вхід зупиняє вікно "
          "«Server Closed.».",
          "Во время перезапуска (каждую ночь около 03:00 по Киеву) выберите свой логин на полке. Строка внизу "
          "экрана говорит, что сервер не отвечает или ещё не готов, и отсчитывает секунды; как только сервер "
          "заработает, вход произойдёт сам, в течение десяти минут. Проблема - строка исчезла, а входа нет, или вход "
          "останавливает окно «Server Closed.»."}},
        // 3.0.29-beta.72 (core/net_trail untold, core/net_reconnect)
        {"notice_cause_29b72", "3.0.29-beta.72", "interface.messages",
         {"The reason under the server's message",
          "Причина під повідомленням сервера",
          "Причина под сообщением сервера"},
         {"Log in with this window's login in a second game window: the server throws this one out, and under its "
          "words stands at once that you logged in in game window 2. After @autotrade the login screen says at its "
          "top that your shop trades on. A problem - the server's words without a reason, or nothing said after "
          "@autotrade.",
          "Увійдіть з логіном цього вікна в другому вікні гри: сервер викине це вікно, і під його словами одразу "
          "стоїть, що ви увійшли у вікні гри 2. Після @autotrade екран входу вгорі каже, що ваша лавка торгує далі. "
          "Проблема - слова сервера без причини або після @autotrade нічого не сказано.",
          "Войдите с логином этого окна во втором окне игры: сервер выбросит это окно, и под его словами сразу "
          "стоит, что вы вошли в окне игры 2. После @autotrade экран входа вверху говорит, что ваша лавка торгует "
          "дальше. Проблема - слова сервера без причины или после @autotrade ничего не сказано."}},
        // 3.0.29-beta.72 (core/item_info of)
        {"ammo_place_29b72", "3.0.29-beta.72", "interface.equip",
         {"Arrows put on in \"Equipment\"", "Стріли вдягаються у «Спорядженні»", "Стрелы надеваются в «Снаряжении»"},
         {"Open \"Equipment\" (Alt+Q) and \"Items\" (Alt+E). Drag arrows or bullets from the bag onto the place "
          "\"Ammo\": the place lights up and they are put on. Take them off with a double click, then click the "
          "empty place: the list shows all the ammo of the bag. A problem - nothing happens, or the list is empty "
          "while there are arrows in the bag.",
          "Відкрийте «Спорядження» (Alt+Q) і «Речі» (Alt+E). Перетягніть стріли чи кулі з сумки на місце «Набої»: "
          "воно підсвічується, і вони вдягаються. Зніміть їх подвійним кліком і клацніть порожнє місце: у списку всі "
          "набої з сумки. Проблема - нічого не відбувається або список порожній, хоча стріли в сумці є.",
          "Откройте «Снаряжение» (Alt+Q) и «Вещи» (Alt+E). Перетащите стрелы или пули из сумки на место «Снаряды»: "
          "оно подсвечивается, и они надеваются. Снимите их двойным кликом и щёлкните пустое место: в списке все "
          "снаряды из сумки. Проблема - ничего не происходит или список пуст, хотя стрелы в сумке есть."}},
        // 3.0.29-beta.72 (core/item_window unknownGear)
        {"not_identified_29b72", "3.0.29-beta.72", "interface.items",
         {"A thing not identified", "Неопізнана річ", "Неопознанная вещь"},
         {"Point at gear with a \"?\" in the bag: its tip says that it needs a Magnifier first. Double-click it or "
          "drag it onto \"Equipment\": the window says the same. A problem - nothing is said, or an identified thing "
          "asks for a Magnifier.",
          "Наведіть мишу на спорядження зі знаком «?» у сумці: підказка каже, що спершу потрібен Magnifier. "
          "Клацніть по ньому двічі або перетягніть у «Спорядження»: вікно скаже те саме. Проблема - вікно мовчить "
          "або просить Magnifier для вже опізнаної речі.",
          "Наведите мышь на снаряжение со знаком «?» в сумке: подсказка говорит, что сначала нужен Magnifier. "
          "Щёлкните по нему дважды или перетащите в «Снаряжение»: окно скажет то же. Проблема - окно молчит или "
          "просит Magnifier для уже опознанной вещи."}},
        // 3.0.29-beta.71 (core/net_trail mapLost, core/window_panel)
        {"lost_window_29b71", "3.0.29-beta.71", "panel.show",
         {"A game window without its server", "Вікно гри, що втратило сервер", "Окно игры, потерявшее сервер"},
         {"With two game windows open, enter in the second one with the first one's login: the server throws the "
          "first one out. In the \"Windows\" panel its card says \"No connection\" instead of the HP and SP bars. A "
          "problem - the card still shows the bars, or a window that plays says \"No connection\".",
          "Відкрийте два вікна гри й увійдіть у другому з логіном першого: сервер викине перше. У панелі «Вікна» на "
          "його картці замість смужок HP і SP написано «Немає зв'язку». Проблема - картка далі показує смужки, або "
          "«Немає зв'язку» написано на вікні, яке грає.",
          "Откройте два окна игры и войдите во втором с логином первого: сервер выбросит первое. В панели «Окна» на "
          "его карточке вместо полосок HP и SP написано «Нет связи». Проблема - карточка всё ещё показывает полоски, "
          "или «Нет связи» написано на окне, которое играет."}},
        // 3.0.29-beta.70 (core/npc_turns, win/npc_turns)
        {"npc_two_29b70", "3.0.29-beta.70", "",
         {"Two NPCs at once", "Два NPC одночасно", "Два NPC одновременно"},
         {"Where the Blessing Master stands beside the Healer (Payon, Izlude, other towns) take a blessing and, "
          "while it goes on, press Esc and speak to the Healer. The Master's last words come into the same window, "
          "the Healer's page keeps its button. Close the talk with Esc: the character walks. A problem - after a "
          "talk the character takes not a step, or a talk closes by itself.",
          "Там, де Майстер Благословень стоїть поруч із Цілителем (Пайон, Ізлуд, інші міста), візьміть "
          "благословення і, поки воно триває, натисніть Esc та заговоріть із Цілителем. Останні слова Майстра "
          "з'являться в тому самому вікні, а сторінка Цілителя збереже свою кнопку. Закрийте розмову клавішею Esc: "
          "персонаж іде. Проблема - після розмови персонаж не робить ані кроку, або розмова закривається сама.",
          "Там, где Мастер благословений стоит рядом с Целителем (Пайон, Излуд, другие города), возьмите "
          "благословение и, пока оно идёт, нажмите Esc и заговорите с Целителем. Последние слова Мастера появятся в "
          "том же окне, а страница Целителя сохранит свою кнопку. Закройте разговор клавишей Esc: персонаж идёт. "
          "Проблема - после разговора персонаж не делает ни шага, или разговор закрывается сам."}},
        // 3.0.29-beta.70 (win/menu_window packet)
        {"raised_29b70", "3.0.29-beta.70", "interface.menu",
         {"Raised where you fell", "Воскресіння на місці", "Воскрешение на месте"},
         {"When a priest or a Yggdrasil Leaf raises you where you fell, the menu \"You died\" closes by itself and "
          "the character walks at once - also when you died in the middle of a talk with an NPC. A problem - the "
          "menu stays on the screen, or the character does not move.",
          "Коли вас воскрешає на місці священник або Yggdrasil Leaf, меню «Ви загинули» закривається саме, і "
          "персонаж одразу йде - навіть якщо ви загинули посеред розмови з NPC. Проблема - меню лишається на екрані, "
          "або персонаж не рухається.",
          "Когда вас воскрешает на месте священник или Yggdrasil Leaf, меню «Вы погибли» закрывается само, и "
          "персонаж сразу идёт - даже если вы погибли посреди разговора с NPC. Проблема - меню остаётся на экране, "
          "или персонаж не двигается."}},
        // 3.0.29-beta.70 (core/shield_look, win/shield_patch)
        {"shields_29b70", "3.0.29-beta.70", "effects.fix_shields",
         {"Every shield in the hand", "Кожен щит видно в руці", "Каждый щит виден в руке"},
         {"Put on a shield that used to be invisible: Valkyrja's Shield, Orleans's Plate, Cross Shield, Sacred "
          "Mission with a slot or another late one, and hit a monster: the game shows shields in the fighting stance "
          "only. It is in the hand then: a round one as the Buckler, a long one as the Shield or the Mirror Shield; "
          "mages, archers and others with no such picture hold the Guard. Look at the other players too. A problem - "
          "the hand is still empty: write the shield's name.",
          "Вдягніть щит, якого раніше не було видно: Valkyrja's Shield, Orleans's Plate, Cross Shield, Sacred "
          "Mission зі слотом чи інший новіший, і вдарте монстра: гра показує щити лише в бойовій стійці. Тоді він у "
          "руці: круглий - як Buckler, довгий - як Shield або Mirror Shield; маги, лучники та інші, для кого такої "
          "картинки немає, тримають Guard. Гляньте й на інших гравців. Проблема - рука досі порожня: напишіть назву "
          "щита.",
          "Наденьте щит, которого раньше не было видно: Valkyrja's Shield, Orleans's Plate, Cross Shield, Sacred "
          "Mission со слотом или другой более новый, и ударьте монстра: игра показывает щиты только в боевой стойке. "
          "Тогда он в руке: круглый - как Buckler, длинный - как Shield или Mirror Shield; маги, лучники и другие, "
          "для кого такой картинки нет, держат Guard. Посмотрите и на других игроков. Проблема - рука всё ещё "
          "пустая: напишите название щита."}},
        // 3.0.29-beta.70 (core/ask_card boxHas, win/msg_box)
        {"box_29b70", "3.0.29-beta.70", "interface.messages",
         {"The server is away: a short message",
          "Сервер недоступний: коротке повідомлення",
          "Сервер недоступен: короткое сообщение"},
         {"While the server restarts (a little after 3 at night) try to enter and leave the message on the screen "
          "for half a minute. It says \"Failed to Connect to Server.\" once and keeps its size. A problem - the "
          "message grows line by line, the game slows down or closes.",
          "Поки сервер перезапускається (трохи після 3-ї ночі), спробуйте увійти й залиште повідомлення на екрані "
          "на пів хвилини. У ньому один раз написано «Failed to Connect to Server.», і воно не росте. Проблема - "
          "повідомлення росте рядок за рядком, гра гальмує чи закривається.",
          "Пока сервер перезапускается (чуть после 3 часов ночи), попробуйте войти и оставьте сообщение на экране "
          "на полминуты. В нём один раз написано «Failed to Connect to Server.», и оно не растёт. Проблема - "
          "сообщение растёт строка за строкой, игра тормозит или закрывается."}},
        // 3.0.29-beta.69 (core/stack_words)
        {"map_opens_29b69", "3.0.29-beta.69", "",
         {"A map opens without a crash", "Карта відкривається без падіння", "Карта открывается без падения"},
         {"Play as usual: enter the game, go from map to map. Until now the game could close with its own error "
          "window just as a map came up, very rarely. A problem - the game closes while a map opens: start it again "
          "and send a report with the map's name.",
          "Грайте як завжди: заходьте в гру, переходьте з карти на карту. Досі гра дуже рідко могла закритися з "
          "власним вікном помилки саме тоді, коли карта з'являлася. Проблема - гра закрилася під час відкриття "
          "карти: запустіть її ще раз і надішліть звіт із назвою карти.",
          "Играйте как обычно: заходите в игру, переходите с карты на карту. До сих пор игра очень редко могла "
          "закрыться со своим окном ошибки как раз тогда, когда карта появлялась. Проблема - игра закрылась при "
          "открытии карты: запустите её ещё раз и отправьте отчёт с названием карты."}},
        // 3.0.29-beta.68 (win/game_camera keepOwnCamera, core/view3d behindMoved)
        {"view3d_camera_29b68", "3.0.29-beta.68", "",
         {"The 3D view and the usual camera", "3D-режим і звичайна камера", "3D-режим и обычная камера"},
         {"Set the usual camera as you like (the wheel, Shift + the right button), turn on the 3D view "
          "(Ctrl+Shift+V), walk through a few maps, go into a house, turn the wheel there, then turn the view off. "
          "The usual camera is as you left it. In the 3D view the look does not rise from map to map, in houses the "
          "camera stands nearer and you see the ceiling. A problem - after the 3D view the usual camera is tilted, "
          "turned or zoomed otherwise, the look jumps up on a new map, or the wheel does not change the distance.",
          "Поставте звичайну камеру, як вам зручно (коліщатко, Shift + права кнопка), увімкніть 3D-режим "
          "(Ctrl+Shift+V), пройдіть кілька карт, зайдіть у будинок, покрутіть там коліщатко й вимкніть режим. "
          "Звичайна камера така, як ви її залишили. У 3D-режимі погляд не здіймається від карти до карти, а в "
          "будинках камера стоїть ближче й видно стелю. Проблема - після 3D-режиму звичайна камера інакше нахилена, "
          "повернута чи наближена, погляд на новій карті стрибає вгору, або коліщатко не змінює відстань.",
          "Поставьте обычную камеру, как вам удобно (колёсико, Shift + правая кнопка), включите 3D-режим "
          "(Ctrl+Shift+V), пройдите несколько карт, зайдите в дом, покрутите там колёсико и выключите режим. Обычная "
          "камера такая, какой вы её оставили. В 3D-режиме взгляд не поднимается от карты к карте, а в домах камера "
          "стоит ближе и виден потолок. Проблема - после 3D-режима обычная камера иначе наклонена, повёрнута или "
          "приближена, взгляд на новой карте прыгает вверх, или колёсико не меняет расстояние."}},
        // 3.0.29-beta.67 (core/arrival, win/arrival); .68 the mouse's button too (win/pick_hook)
        {"portal_back_29b68", "3.0.29-beta.68", "camera.portal_behind",
         {"Out of a portal with your back to it", "З порталу - спиною до нього", "Из портала - спиной к нему"},
         {"Walk through a few portals: into a house and out of it, from a town to the field, down into a dungeon. "
          "You come out with your back to the portal, in the 3D view you look ahead. Hold W through a portal: you "
          "walk on. Hold S through one, or the mouse button with the cursor toward it: you stand still until you let "
          "it go and do not fall back in. A wing, Kafra and a Warp Portal stay as in the game. A problem - you come "
          "out facing the portal, you are thrown back into it, the view turns a moment after the map shows, or the "
          "walk stops.",
          "Пройдіть кількома порталами: у будинок і назад, з міста на поле, у підземелля. Ви виходите спиною до "
          "порталу, у 3D-режимі дивитеся вперед. Тримайте W крізь портал: ви йдете далі. Тримайте S або кнопку миші "
          "з курсором у бік порталу: ви стоїте, поки не відпустите, і не провалюєтеся назад. Крило, Кафра й портал "
          "священника лишаються як у грі. Проблема - ви виходите обличчям до порталу, вас закидає назад, камера "
          "повертається вже після появи карти, або персонаж зупиняється.",
          "Пройдите через несколько порталов: в дом и обратно, из города на поле, в подземелье. Вы выходите спиной "
          "к порталу, в 3D-режиме смотрите вперёд. Держите W через портал: вы идёте дальше. Держите S или кнопку "
          "мыши с курсором в сторону портала: вы стоите, пока не отпустите, и не проваливаетесь обратно. Крыло, "
          "Кафра и портал священника остаются как в игре. Проблема - вы выходите лицом к порталу, вас забрасывает "
          "обратно, камера поворачивается уже после появления карты, или персонаж останавливается."}},
        // 3.0.29-beta.68 (core/gnd modelLight, core/own_models Light)
        {"houses_light_29b68", "3.0.29-beta.68", "view3d.near_maps",
         {"Houses beyond the map's edge", "Будинки за краєм карти", "Дома за краем карты"},
         {"In the 3D view look past the map's edge at the neighbours' houses and walls: at Prontera from the fields "
          "round it, at Geffen, Payon, Aldebaran. They are lit as on that map itself. Walk over to it: the same "
          "houses keep their light. A problem - a wall or a gate much darker than the rest, pieces of one wall light "
          "and dark by turns, or houses that change their light as you come near.",
          "У 3D-режимі гляньте за край карти на будинки й стіни сусідів: на Пронтеру з полів довкола, на Геффен, "
          "Пайон, Альдебаран. Вони освітлені так само, як на тій карті. Перейдіть туди: світло на тих самих будинках "
          "не змінюється. Проблема - стіна чи брама значно темніша за решту, шматки однієї стіни то світлі, то "
          "темні, або будинки міняють світло, коли ви підходите.",
          "В 3D-режиме посмотрите за край карты на дома и стены соседей: на Пронтеру с полей вокруг, на Геффен, "
          "Пайон, Альдебаран. Они освещены так же, как на самой той карте. Перейдите туда: свет на тех же домах не "
          "меняется. Проблема - стена или ворота намного темнее остальных, куски одной стены то светлые, то тёмные, "
          "или дома меняют свет, когда вы подходите."}},
        // 3.0.29-beta.67 (shaders winterStraw, animeBlade, groundGreen, eaveLine)
        {"winter_grass_29b67", "3.0.29-beta.67", "effects.anime",
         {"Winter: grass, slopes and tree crowns",
          "Зима: трава, схили й крони дерев",
          "Зима: трава, склоны и кроны деревьев"},
         {"On a winter map in the anime world: the grass of the 3D view is pale and frosted, not mustard yellow; "
          "the slopes that hold no snow (Hugel's mountains) are a calm green. In both looks the snow on tree crowns "
          "is even, without rings and little crosses; the edges of roofs keep their thin line. A problem - yellow or "
          "glaring green spots on the snow, grass as white as the snow, or circles on the trees.",
          "На зимовій карті в аніме-світі: трава в 3D-режимі світла, з інеєм, а не гірчично-жовта; схили, де сніг "
          "не тримається (гори Хугеля), спокійного зеленого кольору. В обох виглядах сніг на кронах дерев рівний, "
          "без кілець і хрестиків; краї дахів мають свою тонку лінію. Проблема - жовті або кислотно-зелені плями на "
          "снігу, трава така ж біла, як сніг, або кола на деревах.",
          "На зимней карте в аниме-мире: трава в 3D-режиме светлая, с инеем, а не горчично-жёлтая; склоны, где снег "
          "не держится (горы Хугеля), спокойного зелёного цвета. В обоих видах снег на кронах деревьев ровный, без "
          "колец и крестиков; края крыш сохраняют свою тонкую линию. Проблема - жёлтые или кислотно-зелёные пятна на "
          "снегу, трава такая же белая, как снег, или круги на деревьях."}},
        // 3.0.29-beta.67 (core/hp_bar Bar::tall)
        {"head_bars_29b67", "3.0.29-beta.67", "interface.head_bars_party",
         {"HP bars over the heads", "Смужки HP над головами", "Полоски HP над головами"},
         {"Turn on the bar over your own head or the party's over theirs: in each look they are as thick as the "
          "plain ones and easy to read, near and far. The bars under the feet are as they were. A problem - a bar "
          "too thin, over the face, or not in the middle over the head.",
          "Увімкніть смужку над своєю головою або смужки групи: у кожному вигляді вони такі ж товсті, як звичайні, "
          "і добре читаються зблизька й здалеку. Смужки під ногами лишилися як були. Проблема - смужка надто тонка, "
          "закриває обличчя або стоїть не посередині над головою.",
          "Включите полоску над своей головой или полоски группы: в каждом виде они такой же толщины, как обычные, "
          "и хорошо читаются вблизи и издалека. Полоски под ногами остались как были. Проблема - полоска слишком "
          "тонкая, закрывает лицо или стоит не посередине над головой."}},
        // 3.0.29-beta.66 (core/trodden_paths cellUse, shaders snowColour, packedSnow)
        {"snow_ways_29b66", "3.0.29-beta.66", "effects.season_snow_tone",
         {"The snow: its colour, roads and drifts", "Сніг: колір, дороги й замети", "Снег: цвет, дороги и сугробы"},
         {"On a winter map (Prontera, the fields round it) the snow no longer glares: it is a little darker, with "
          "broad waves of light and hollows, of the same colour on the ground, the roofs and the trees. A second or "
          "two after the map shows, packed roads, trodden paths, drifts by the walls and the wind's ripples come "
          "softly into it - with the automatic effects set too, where they were missing. Look in the usual look and "
          "in the anime world. A problem - grey or dirty snow, yellow or violet spots, a town's square much darker "
          "than the snow round it, stripes that move with the camera, or no roads in the snow.",
          "На зимовій карті (Пронтера, поля довкола) сніг більше не сліпить: він трохи темніший, із широкими "
          "хвилями світла й западинами, того самого кольору на землі, дахах і деревах. За секунду-дві після появи "
          "карти на ньому м'яко проступають утоптані дороги, стежки, замети біля стін і брижі від вітру - тепер і з "
          "автоматичним набором ефектів, де їх не було. Гляньте у звичайному вигляді й в аніме-світі. Проблема - "
          "сніг сірий чи брудний, жовті або фіолетові плями, площа міста значно темніша за сніг довкола, смуги їдуть "
          "разом із камерою, або доріг у снігу немає.",
          "На зимней карте (Пронтера, поля вокруг) снег больше не слепит: он чуть темнее, с широкими волнами света "
          "и ложбинами, того же цвета на земле, крышах и деревьях. Через секунду-две после появления карты на нём "
          "мягко проступают утоптанные дороги, тропы, сугробы у стен и рябь от ветра - теперь и с автоматическим "
          "набором эффектов, где их не было. Посмотрите в обычном виде и в аниме-мире. Проблема - снег серый или "
          "грязный, жёлтые или фиолетовые пятна, площадь города намного темнее снега вокруг, полосы едут вместе с "
          "камерой, или дорог в снегу нет."}},
        // 3.0.29-beta.65 (core/packet_lengths, pad/core/proto/framer)
        {"merc_29b65", "3.0.29-beta.65", "interface.merc",
         {"Our windows with a mercenary called",
          "Наші вікна з викликаним найманцем",
          "Наши окна с вызванным наёмником"},
         {"Call a mercenary and go to another map. Put a thing on, take it off, use one from the bag: everything "
          "works, and so does the controller. Let the mercenary kill a few monsters and change the map again - its "
          "card keeps the count. A problem - \"no connection to the map server\", a dead controller, or a "
          "disconnect.",
          "Викличте найманця й перейдіть на іншу карту. Надягніть річ, зніміть її, використайте щось із сумки: усе "
          "працює, і контролер теж. Дайте найманцеві вбити кількох монстрів і знову змініть карту - у його картці "
          "число вбитих лишається. Проблема - «Немає з'єднання з сервером карти», контролер не діє, або гра "
          "відключається.",
          "Вызовите наёмника и перейдите на другую карту. Наденьте вещь, снимите её, используйте что-нибудь из "
          "сумки: всё работает, и контроллер тоже. Дайте наёмнику убить нескольких монстров и снова смените карту - "
          "в его карточке число убитых остаётся. Проблема - «Нет соединения с сервером карты», контроллер не "
          "действует, или игра отключается."}},
        // 3.0.29-beta.65 (core/outdoors, core/living)
        {"open_maps_29b65", "3.0.29-beta.65", "",
         {"Three dungeon maps under the open sky",
          "Три карти підземель просто неба",
          "Три карты подземелий под открытым небом"},
         {"The Royal Tomb by Louyang (lou_dun01), Arcadia by Gonryun (gon_dun03) and the volcano's island by Dewata "
          "(dew_dun01): in the 3D view there is a sky and daylight over them, no roof of rock. A problem - a dark "
          "vault, a hole past the map's edge, or land standing in the air.",
          "«Королівська гробниця» біля Лоуяна (lou_dun01), «Аркадія» біля Гонрюна (gon_dun03) і вулканічний острів "
          "біля Девати (dew_dun01): у 3D-режимі над ними небо й денне світло, склепіння зі скелі немає. Проблема - "
          "темне склепіння, діра за краєм карти або земля, що висить у повітрі.",
          "«Королевская гробница» у Лоуяна (lou_dun01), «Аркадия» у Гонрюна (gon_dun03) и вулканический остров у "
          "Деваты (dew_dun01): в 3D-режиме над ними небо и дневной свет, свода из скалы нет. Проблема - тёмный свод, "
          "дыра за краем карты или земля, висящая в воздухе."}},
        // 3.0.29-beta.65 (win/head_bars, win/party_panel)
        {"party_29b65", "3.0.29-beta.65", "interface.head_bars_party",
         {"One HP bar for a party member", "Одна смужка HP у соратника", "Одна полоска HP у соратника"},
         {"Switch the party's bars over the heads on and let a party member lose some HP: one bar over the head, "
          "none under the feet. Then ask a player with no party to join yours: until they answer, their Friends and "
          "party window shows no party. A problem - two bars at once, or none.",
          "Увімкніть «Смужки групи над головами» і дайте соратникові втратити трохи HP: одна смужка над головою, "
          "під ногами немає. Потім запросіть гравця без групи: доки він не відповів, його вікно «Друзі й група» не "
          "показує жодної групи. Проблема - дві смужки одразу або жодної.",
          "Включите «Полоски группы над головами» и дайте соратнику потерять немного HP: одна полоска над головой, "
          "под ногами нет. Потом пригласите игрока без группы: пока он не ответил, его окно «Друзья и группа» не "
          "показывает никакой группы. Проблема - две полоски сразу или ни одной."}},
        // 3.0.29-beta.64 (own_ground_card beamDrawn, shaders nearDark and lightOnScreen)
        {"rooms_29b64", "3.0.29-beta.64", "view3d.room_walls",
         {"Looking down into a room", "Погляд на кімнату зверху", "Взгляд на комнату сверху"},
         {"In the 3D view stand in a house (Prontera's, Geffen's) and tilt the camera slowly from straight ahead to "
          "right from above: no beam hangs across the room any more, the ceiling goes dark by the camera without "
          "dots. In Payon Cave look at a torch standing at the picture's side: its light ends softly, not in a "
          "straight line. A problem - a dark bar over the room, a ceiling that jumps, dots, or a straight edge of "
          "light.",
          "У 3D-режимі станьте в будинку (у Пронтері, у Геффені) і повільно нахиляйте камеру від погляду прямо до "
          "погляду згори: балка більше не висить упоперек кімнати, а стеля біля камери темнішає без крапок. У печері "
          "Пайона гляньте на смолоскип скраю картинки: його світло згасає м'яко, без прямої лінії. Проблема - темна "
          "смуга над кімнатою, стеля стрибає, крапки або пряма межа світла.",
          "В 3D-режиме встаньте в доме (в Пронтере, в Геффене) и медленно наклоняйте камеру от взгляда прямо до "
          "взгляда сверху: балка больше не висит поперёк комнаты, а потолок у камеры темнеет без точек. В пещере "
          "Пайона посмотрите на факел у края картинки: его свет гаснет мягко, без прямой линии. Проблема - тёмная "
          "полоса над комнатой, потолок прыгает, точки или прямая граница света."}},
        // 3.0.29-beta.63 (core/shells, win/gpu/map_reading_shell)
        {"rooms_29b63", "3.0.29-beta.63", "view3d.room_walls",
         {"Walls and ceilings in the rooms and the caves",
          "Стіни й стелі в кімнатах і печерах",
          "Стены и потолки в комнатах и пещерах"},
         {"In the 3D view go into a house, a castle's hall and a dungeon (Prontera's houses and its castle, Payon "
          "Cave, Byalan) and look round and up: walls, a ceiling or a roof of rock on every side, in the place's own "
          "pictures and light. Turn the camera so that it looks from behind a wall - the room is still seen, the "
          "other rooms are not. Look at it in the anime world too. A problem - blackness where a wall should be, a "
          "wall before your character, another room seen, or a picture that does not belong there.",
          "У 3D-режимі зайдіть у будинок, у зал замку і в підземелля (будинки й замок Пронтери, печера Пайона, "
          "Байлан) і подивіться довкола та вгору: з усіх боків стіни, стеля або склепіння зі скелі, у малюнках і "
          "світлі самого місця. Поверніть камеру так, щоб вона дивилася з-за стіни - кімнату однаково видно, інших "
          "кімнат не видно. Гляньте й в аніме-світі. Проблема - чорнота там, де має бути стіна, стіна перед "
          "персонажем, видно іншу кімнату, або малюнок не звідти.",
          "В 3D-режиме зайдите в дом, в зал замка и в подземелье (дома и замок Пронтеры, пещера Пайона, Байлан) и "
          "посмотрите вокруг и вверх: со всех сторон стены, потолок или свод из скалы, в рисунках и свете самого "
          "места. Поверните камеру так, чтобы она смотрела из-за стены - комнату всё равно видно, других комнат не "
          "видно. Посмотрите и в аниме-мире. Проблема - чернота там, где должна быть стена, стена перед персонажем, "
          "видна другая комната, или рисунок не отсюда."}},
        // 3.0.29-beta.62 (win/hp_bars, core/hp_bar)
        {"hp_bars_29b62", "3.0.29-beta.62", "interface.hp_bars",
         {"The HP bar: every hit is seen", "Смужка HP: видно кожен удар", "Полоска HP: виден каждый удар"},
         {"Let a monster hit you: under your character the part of the bar each hit took lights up white and goes "
          "out, a weak hit at full HP too. Heal yourself: the bar fills and lights up. Look at the party's, the "
          "homunculus' and the mercenary's too. A problem - a hit moves the HP at the top left but not the bar, or "
          "the bar stands beside the character.",
          "Дайте монстрові вдарити вас: під персонажем частина смужки, яку забрав удар, спалахує білим і згасає, "
          "навіть від слабкого удару при повному HP. Полікуйтеся: смужка заповнюється й підсвічується. Гляньте й на "
          "смужки групи, гомункула та найманця. Проблема - від удару HP вгорі зліва змінюється, а смужка ні, або "
          "вона стоїть збоку від персонажа.",
          "Дайте монстру ударить вас: под персонажем часть полоски, которую забрал удар, вспыхивает белым и гаснет, "
          "даже от слабого удара при полном HP. Полечитесь: полоска заполняется и подсвечивается. Посмотрите и на "
          "полоски группы, гомункула и наёмника. Проблема - от удара HP вверху слева меняется, а полоска нет, или "
          "она стоит сбоку от персонажа."}},
        // 3.0.29-beta.62 (win/exp_gain, core/exp_digits)
        {"exp_look_29b62", "3.0.29-beta.62", "interface.exp_gain_look",
         {"Experience in the game's digits", "Досвід цифрами гри", "Опыт цифрами игры"},
         {"Kill a monster: over it two numbers fall into place, rise and fade, gold for your experience and blue "
          "for your job's. Try the other looks of this setting. A problem - no numbers, letters of another kind, or "
          "the numbers go along with the camera instead of staying over the place.",
          "Убийте монстра: над ним два числа падають на місце, спливають і згасають, золоте - ваш досвід, блакитне "
          "- досвід професії. Спробуйте й інші вигляди цього налаштування. Проблема - чисел немає, цифри іншого "
          "вигляду, або числа їдуть разом із камерою, а не лишаються над тим місцем.",
          "Убейте монстра: над ним два числа падают на место, всплывают и гаснут, золотое - ваш опыт, голубое - "
          "опыт профессии. Попробуйте и другие виды этой настройки. Проблема - чисел нет, цифры другого вида, или "
          "числа едут вместе с камерой, а не остаются над тем местом."}},
        // 3.0.29-beta.62 (win/map_title, core/map_title)
        {"map_title_29b62", "3.0.29-beta.62", "interface.map_title",
         {"The place's name on entering it", "Назва місця при вході", "Название места при входе"},
         {"Go through a portal into a field, a dungeon or a town: at the top of the screen, under your panels, its "
          "name comes on a ribbon for four seconds, with its sign and the levels of its monsters. Into a house and "
          "out of it nothing comes. A problem - the ribbon lies over your panels, catches the mouse, or the levels "
          "are wrong.",
          "Перейдіть порталом у поле, підземелля чи місто: угорі екрана, під вашими панелями, на чотири секунди "
          "з'являється стрічка з назвою, знаком і рівнями монстрів. При вході в будинок і виході з нього нічого не "
          "з'являється. Проблема - стрічка закриває панелі, заважає мишці, або рівні неправильні.",
          "Перейдите порталом в поле, подземелье или город: вверху экрана, под вашими панелями, на четыре секунды "
          "появляется лента с названием, знаком и уровнями монстров. При входе в дом и выходе из него ничего не "
          "появляется. Проблема - лента закрывает панели, мешает мыши, или уровни неправильные."}},
        // 3.0.29-beta.60 (core/click_twice, win/game_camera madePress)
        {"emotes_pad_29b60", "3.0.29-beta.60", "interface.emotes",
         {"«Emotions» with the controller", "«Емоції» з контролером", "«Эмоции» с контроллером"},
         {"Open «Emotions» (Alt+L), choose one with the D-pad and press A: the character shows it at once, and the "
          "chat's line stays as it was. With the mouse as before: a click puts the command into the chat's line, two "
          "show the emotion at once. A problem - after A the command stands in the chat's line.",
          "Відкрийте «Емоції» (Alt+L), виберіть емоцію хрестовиною і натисніть A: персонаж показує її одразу, а "
          "рядок чату лишається таким, як був. Мишею - як раніше: клік ставить команду в рядок чату, подвійний "
          "показує емоцію одразу. Проблема - після A команда стоїть у рядку чату.",
          "Откройте «Эмоции» (Alt+L), выберите эмоцию крестовиной и нажмите A: персонаж показывает её сразу, а "
          "строка чата остаётся такой, как была. Мышью - как раньше: щелчок ставит команду в строку чата, двойной "
          "показывает эмоцию сразу. Проблема - после A команда стоит в строке чата."}},
        // 3.0.29-beta.60 (uikit/social_live maxlength, win/social_card)
        {"names_29b60", "3.0.29-beta.60", "interface.social",
         {"Names in «Friends and party»", "Імена у вікні «Друзі й група»", "Имена в окне «Друзья и группа»"},
         {"In «Friends and party» (Alt+H) each name's field takes 23 letters, as the server does: of a longer one "
          "the rest is not typed. Before, the button only emptied the field. A name that could not be sent stays in "
          "the field. A problem - the field takes more, or the words go though nothing was sent.",
          "У вікні «Друзі й група» (Alt+H) поле імені бере 23 літери, як і сервер: решта довшого імені не "
          "набирається. Раніше кнопка лише очищала поле. Ім'я, яке не вдалося надіслати, лишається в полі. Проблема "
          "- поле бере більше, або слова зникають, хоча нічого не надіслано.",
          "В окне «Друзья и группа» (Alt+H) поле имени принимает 23 буквы, как и сервер: остаток более длинного "
          "имени не набирается. Раньше кнопка только очищала поле. Имя, которое не удалось отправить, остаётся в "
          "поле. Проблема - поле принимает больше, или слова исчезают, хотя ничего не отправлено."}},
        // 3.0.29-beta.59 (win/msg_box, core/ask_card enterButton)
        {"question_keys_29b59", "3.0.29-beta.59", "interface.messages",
         {"The game's questions by Enter and Esc", "Запитання гри: Enter і Esc", "Вопросы игры: Enter и Esc"},
         {"On the login screen press Esc: «Are you sure that you want to quit?». Esc answers «No» and the game "
          "stays. Open it again: ← → move the gold between «Yes» and «No», and Enter presses the golden one. The "
          "same in the game: leaving the party, feeding the pet, dismissing the mercenary. A problem - a key answers "
          "with the other button.",
          "На екрані входу натисніть Esc: «Are you sure that you want to quit?». Esc відповідає «Ні», і гра "
          "лишається. Відкрийте запитання знову: ← → переводять золото між «Так» і «Ні», а Enter натискає золоту "
          "кнопку. Так само у грі: вихід із групи, годування улюбленця, звільнення найманця. Проблема - клавіша "
          "відповідає іншою кнопкою.",
          "На экране входа нажмите Esc: «Are you sure that you want to quit?». Esc отвечает «Нет», и игра остаётся. "
          "Откройте вопрос снова: ← → переводят золото между «Да» и «Нет», а Enter нажимает золотую кнопку. Так же в "
          "игре: выход из группы, кормление питомца, увольнение наёмника. Проблема - клавиша отвечает другой "
          "кнопкой."}},
        // 3.0.29-beta.59 (win/chat_window escToWindows, core/walk_mode type by a click)
        {"chat_keys_29b59", "3.0.29-beta.59", "interface.chat",
         {"The chat's line: a click into it and Esc",
          "Рядок чату: клік у нього й Esc",
          "Строка чата: щелчок в неё и Esc"},
         {"With walking by the keyboard on, click into the chat's line: the letters type there. Erase them and "
          "click the ground: W A S D walk again. With that mode off, leave a word in the line, click the ground, "
          "open a window and press Esc: the window closes, the game's menu does not come. A problem - letters walk "
          "while the cursor is in the line, or the character stands still after the click on the ground.",
          "З увімкненою ходьбою з клавіатури клацніть у рядок чату: букви йдуть у нього. Зітріть їх і клацніть на "
          "землю: W A S D знову ведуть персонажа. Без цього режиму лишіть слово в рядку, клацніть на землю, "
          "відкрийте вікно й натисніть Esc: закриється вікно, а меню гри не з'явиться. Проблема - букви ведуть "
          "персонажа, коли курсор у рядку, або він стоїть після кліку на землю.",
          "С включённой ходьбой с клавиатуры щёлкните в строку чата: буквы идут в неё. Сотрите их и щёлкните на "
          "землю: W A S D снова ведут персонажа. Без этого режима оставьте слово в строке, щёлкните на землю, "
          "откройте окно и нажмите Esc: закроется окно, а меню игры не появится. Проблема - буквы ведут персонажа, "
          "когда курсор в строке, или он стоит после щелчка на землю."}},
        // 3.0.29-beta.59 (win/emote_window useByOwnLine)
        {"emotes_29b59", "3.0.29-beta.59", "interface.emotes",
         {"«Emotions»: one click and two", "«Емоції»: один клік і два", "«Эмоции»: один щелчок и два"},
         {"Open «Emotions» (Alt+L). A click puts the command into the chat's line with the cursor after it: Enter "
          "sends it. A double click shows the emotion at once, and the line stays as it was before. With the "
          "controller A shows it at once. A problem - the command stays in the line after a double click, or nothing "
          "is shown.",
          "Відкрийте «Емоції» (Alt+L). Клік ставить команду в рядок чату, курсор за нею: Enter надсилає. Подвійний "
          "клік показує емоцію одразу, а рядок лишається таким, як був. З контролером A показує її одразу. Проблема "
          "- команда лишається в рядку після подвійного кліку або нічого не показано.",
          "Откройте «Эмоции» (Alt+L). Щелчок ставит команду в строку чата, курсор за ней: Enter отправляет. Двойной "
          "щелчок показывает эмоцию сразу, а строка остаётся такой, как была. С контроллером A показывает её сразу. "
          "Проблема - команда остаётся в строке после двойного щелчка или ничего не показано."}},
        // 3.0.29-beta.59 (core/social_card organizeLine)
        {"party_name_29b59", "3.0.29-beta.59", "interface.social",
         {"A party's name of several words", "Назва групи з кількох слів", "Название группы из нескольких слов"},
         {"Without a party open «Friends and party» (Alt+H), type a name of two words and press «Create a party»: "
          "its settings open. Before, the game answered «Invalid Command». A problem - the party has another name.",
          "Без групи відкрийте «Друзі й група» (Alt+H), наберіть назву з двох слів і натисніть «Створити групу»: "
          "відкриваються її налаштування. Раніше гра відповідала «Invalid Command». Проблема - група має іншу назву.",
          "Без группы откройте «Друзья и группа» (Alt+H), наберите название из двух слов и нажмите «Создать "
          "группу»: открываются её настройки. Раньше игра отвечала «Invalid Command». Проблема - у группы другое "
          "название."}},
        // 3.0.29-beta.59 (core/merc_block layout, uikit/companion_live, core/guild_card footOf, core/chat_wheel)
        {"merc_block_29b59", "3.0.29-beta.59", "interface.merc",
         {"The mercenary's block under a folded one", "Блок найманця під згорнутим", "Блок наёмника под свёрнутым"},
         {"With a mercenary hired click your character's block to fold it to its icon: the mercenary's block under "
          "it keeps its full width, and its words stand side by side. With the controller its window and the "
          "homunculus' name «Use» only for a learned skill. A problem - words over each other, or the block off the "
          "screen.",
          "З найнятим найманцем клацніть блок свого персонажа, щоб згорнути його до значка: блок найманця під ним "
          "зберігає повну ширину, слова стоять поруч. З контролером його вікно й вікно гомункула пишуть "
          "«Застосувати» лише для вивченої навички. Проблема - слова одне на одному або блок за краєм екрана.",
          "С нанятым наёмником щёлкните блок своего персонажа, чтобы свернуть его до значка: блок наёмника под ним "
          "сохраняет полную ширину, слова стоят рядом. С контроллером его окно и окно гомункула пишут «Применить» "
          "только для изученного навыка. Проблема - слова друг на друге или блок за краем экрана."}},
        // 3.0.29-beta.58 (win/guild_card on win/placed_part, win/guild_facts)
        {"guild_window_29b58", "3.0.29-beta.58", "interface.guild",
         {"«Guild» keeps its place and its corner",
          "«Гільдія» пам'ятає місце, кут стоїть",
          "«Гильдия» помнит место, угол стоит"},
         {"Open «Guild» (Alt+G), move it, pull its corner, close it and open it again: it stands where you left it, "
          "and its top left corner does not move while you pull. Type into the search of the members: Ctrl+A, Ctrl+V "
          "and Delete work. Open «Expel from the guild…» and close the window: the question is gone when it opens "
          "again. A problem - the window jumps, letters land elsewhere, or a button answers for another member.",
          "Відкрийте «Гільдія» (Alt+G), пересуньте, потягніть за кут, закрийте й відкрийте знову: вікно стоїть там, "
          "де ви його лишили, а лівий верхній кут не рухається, поки ви тягнете. Пишіть у пошуку учасників: Ctrl+A, "
          "Ctrl+V і Delete працюють. Відкрийте «Вигнати з гільдії…» і закрийте вікно: коли воно відкриється знову, "
          "питання вже немає. Проблема - вікно стрибає, букви йдуть в інше місце або кнопка відповідає за іншого "
          "учасника.",
          "Откройте «Гильдия» (Alt+G), передвиньте, потяните за угол, закройте и откройте снова: окно стоит там, "
          "где вы его оставили, а левый верхний угол не движется, пока вы тянете. Пишите в поиске участников: "
          "Ctrl+A, Ctrl+V и Delete работают. Откройте «Изгнать из гильдии…» и закройте окно: когда оно откроется "
          "снова, вопроса уже нет. Проблема - окно прыгает, буквы идут в другое место или кнопка отвечает за другого "
          "участника."}},
        // 3.0.29-beta.58 (win/menu_window on win/live_card, uikit/menu_live)
        {"menu_29b58", "3.0.29-beta.58", "interface.menu",
         {"The menu and the death screen can be moved",
          "Меню й екран загибелі можна пересувати",
          "Меню и экран гибели можно передвигать"},
         {"Press Esc: take the menu by its empty edge and move it. «Keys» in it scrolls when the screen is low, "
          "«Back» is always in sight. A button answers when the mouse button is let go over it; ↑ ↓ and Enter choose "
          "as before, the controller too. A problem - a button does something else, or the menu stands off the "
          "screen.",
          "Натисніть Esc: візьміть меню за порожній край і пересуньте. «Клавіші» в ньому гортаються, коли екран "
          "низький, «Назад» завжди видно. Кнопка відповідає, коли ви відпускаєте над нею кнопку миші; ↑ ↓ і Enter "
          "вибирають, як раніше, контролер теж. Проблема - кнопка робить щось інше або меню стоїть за краєм екрана.",
          "Нажмите Esc: возьмите меню за пустой край и передвиньте. «Клавиши» в нём прокручиваются, когда экран "
          "низкий, «Назад» всегда на виду. Кнопка отвечает, когда вы отпускаете над ней кнопку мыши; ↑ ↓ и Enter "
          "выбирают, как раньше, контроллер тоже. Проблема - кнопка делает что-то другое или меню стоит за краем "
          "экрана."}},
        // 3.0.29-beta.58 (core/shop_window cartRows, the table's least rows)
        {"shop_corner_29b58", "3.0.29-beta.58", "interface.shop",
         {"The NPC's shop: its corner makes the window lower",
          "Крамниця NPC: кут робить вікно нижчим",
          "Магазин NPC: угол делает окно ниже"},
         {"Pull the corner of the shop's window up and down: the list and the cart get shorter and longer together, "
          "from 6 to 16 rows, and no empty room stays under them. A problem - a gap under the list, or rows over the "
          "footer.",
          "Потягніть кут вікна крамниці вгору і вниз: список і кошик коротшають і довшають разом, від 6 до 16 "
          "рядків, і порожнього місця під ними немає. Проблема - порожнеча під списком або рядки поверх підвалу "
          "вікна.",
          "Потяните угол окна магазина вверх и вниз: список и корзина укорачиваются и удлиняются вместе, от 6 до 16 "
          "строк, и пустого места под ними нет. Проблема - пустота под списком или строки поверх нижнего края окна."}},
        // 3.0.29-beta.58 (win/companion_window: one window for both, win/companion_facts)
        {"companions_29b58", "3.0.29-beta.58", "interface.homun",
         {"«Homunculus» and «Mercenary» keep their places",
          "«Гомункул» і «Найманець» пам'ятають місце",
          "«Гомункул» и «Наёмник» помнят место"},
         {"If you have a homunculus (Alt+R) or a mercenary (Ctrl+R): move its window, leave the game and come back "
          "- it stands there. A skill dragged shows its own picture at the cursor and lands on the bar. A problem - "
          "a skill does not land, or the feeding or a level does nothing.",
          "Якщо у вас є гомункул (Alt+R) або найманець (Ctrl+R): пересуньте його вікно, вийдіть з гри й поверніться "
          "- воно стоїть там само. Навичка, яку ви тягнете, показує біля курсора свою картинку і лягає на панель. "
          "Проблема - навичка не лягає або годування чи рівень нічого не робить.",
          "Если у вас есть гомункул (Alt+R) или наёмник (Ctrl+R): передвиньте его окно, выйдите из игры и вернитесь "
          "- оно стоит там же. Навык, который вы тянете, показывает у курсора свою картинку и ложится на панель. "
          "Проблема - навык не ложится или кормление либо уровень ничего не делает."}},
        // 3.0.29-beta.58 (pad/win/runtime: the windows' buttons as tables)
        {"pad_windows_29b58", "3.0.29-beta.58", "pad.enabled",
         {"The controller's buttons in every window",
          "Кнопки контролера в кожному вікні",
          "Кнопки контроллера в каждом окне"},
         {"With a controller walk through the windows you use - «Items», «Equipment», «Skills», «Guild», the "
          "storage, the trade, the shop, the menu: the D-pad moves, and every button does what its hint says. A "
          "problem - a button does nothing, or it does what it should do in another window.",
          "З контролером пройдіться вікнами, якими користуєтеся, - «Речі», «Спорядження», «Навички», «Гільдія», "
          "склад, обмін, крамниця, меню: хрестовина рухає вибір, і кожна кнопка робить те, що каже її підказка. "
          "Проблема - кнопка нічого не робить або робить те, що мала б в іншому вікні.",
          "С контроллером пройдитесь по окнам, которыми пользуетесь, - «Вещи», «Снаряжение», «Навыки», «Гильдия», "
          "склад, обмен, магазин, меню: крестовина двигает выбор, и каждая кнопка делает то, что говорит её "
          "подсказка. Проблема - кнопка ничего не делает или делает то, что должна в другом окне."}},
        // 3.0.29-beta.57 (win/shop_window on win/placed_part, core/scroll_bar)
        {"shop_list_29b57", "3.0.29-beta.57", "interface.shop",
         {"The NPC's shop: a bar beside its lists",
          "Крамниця NPC: смуга біля списків",
          "Магазин NPC: полоса у списков"},
         {"Talk to a shopkeeper with more than ten wares, «Buy»: a bar stands beside the list - pull it, turn the "
          "wheel. Search for a word nobody sells: it says that nothing was found. Click a ware: its icon and name "
          "stand still, the headings are over their columns, a long name ends with dots. A problem - a row jumps, a "
          "heading stands aside, or another ware lands in the cart.",
          "Поговоріть із крамарем, у якого понад десять товарів, «Купити»: біля списку стоїть смуга - потягніть її, "
          "покрутіть коліщатко. Пошукайте слово, якого немає: вікно каже, що нічого не знайдено. Клацніть товар: "
          "його значок і назва стоять на місці, заголовки - над своїми стовпцями, довга назва закінчується крапками. "
          "Проблема - рядок стрибає, заголовок стоїть збоку або в кошик потрапляє інший товар.",
          "Поговорите с торговцем, у которого больше десяти товаров, «Купить»: у списка стоит полоса - потяните её, "
          "покрутите колесо. Поищите слово, которого нет: окно говорит, что ничего не найдено. Щёлкните товар: его "
          "значок и название стоят на месте, заголовки - над своими столбцами, длинное название кончается точками. "
          "Проблема - строка прыгает, заголовок стоит в стороне или в корзину попадает другой товар."}},
        // 3.0.29-beta.57 (core/shop_guard, core/shop_window Clicks)
        {"shop_sale_29b57", "3.0.29-beta.57", "interface.shop",
         {"The NPC's shop: asked before a dear thing is sold",
          "Крамниця NPC: питання перед продажем цінного",
          "Магазин NPC: вопрос перед продажей ценного"},
         {"«Sell» in the same window: a click puts one into the cart, a double click all of them - only when both "
          "presses fall on the same thing. A thing with a card or from +5 up is asked about first, also when its "
          "amount is typed. With nothing to sell the list says so. A problem - such a thing goes into the cart "
          "unasked, or a double click takes a thing you did not press.",
          "«Продати» у тому самому вікні: клік кладе в кошик одну річ, подвійний - усі, і лише коли обидва "
          "натискання припали на ту саму річ. Про річ із карткою або від +5 вікно спершу питає, навіть коли "
          "кількість введено. Якщо продавати нічого, список так і каже. Проблема - така річ іде в кошик без питання "
          "або подвійний клік бере річ, якої ви не натискали.",
          "«Продать» в том же окне: щелчок кладёт в корзину одну вещь, двойной - все, и только когда оба нажатия "
          "пришлись на одну и ту же вещь. О вещи с картой или от +5 окно сначала спрашивает, даже когда количество "
          "введено. Если продавать нечего, список так и говорит. Проблема - такая вещь идёт в корзину без вопроса "
          "или двойной щелчок берёт вещь, которую вы не нажимали."}},
        // 3.0.29-beta.57 (win/game_wnd, the drags of win/game_mode)
        {"game_windows_29b57", "3.0.29-beta.57", "",
         {"Every window opens and closes as before",
          "Кожне вікно відкривається і закривається, як раніше",
          "Каждое окно открывается и закрывается, как раньше"},
         {"Use the ones you need as always - the chat and whispers, the guild, «Settings», the menu, the choice of "
          "a character, the hotbar: nothing of the game's old windows shows under them, what you type goes where you "
          "type it, a thing or a skill dragged out lands where you let it go. A problem - an old window flashes, a "
          "button or a key does nothing, or a drag is lost.",
          "Користуйтеся потрібними, як завжди, - чат і шепіт, гільдія, «Налаштування», меню, вибір персонажа, "
          "панель: старі вікна гри під ними не показуються, слова йдуть туди, де ви їх пишете, а перетягнута річ чи "
          "навичка лягає там, де ви її відпустили. Проблема - блимає старе вікно, кнопка чи клавіша нічого не робить "
          "або перетягування губиться.",
          "Пользуйтесь нужными, как всегда, - чат и шёпот, гильдия, «Настройки», меню, выбор персонажа, панель: "
          "старые окна игры под ними не показываются, слова идут туда, где вы их пишете, а перетащенная вещь или "
          "навык ложится там, где вы её отпустили. Проблема - мелькает старое окно, кнопка или клавиша ничего не "
          "делает или перетаскивание теряется."}},
        // 3.0.29-beta.56 (win/skill_window on win/placed_part, core/window_place Anchor)
        {"skills_list_29b56", "3.0.29-beta.56", "interface.skills",
         {"«Skills»: the list is as tall as its skills",
          "«Навички»: список за кількістю навичок",
          "«Навыки»: список по числу навыков"},
         {"Open «Skills» (Alt+S) as «List»: a tab with few skills makes a short window, a long one scrolls, every "
          "name is whole. Turn the tabs, open «Next»: the top left corner stays where it was. Use a skill by a "
          "double click, drag another on to the hotbar. A problem - rows run out of the window, a name is cut though "
          "there is room, or a skill does not land on the bar.",
          "Відкрийте «Навички» (Alt+S) у вигляді «Список»: вкладка з кількома навичками робить вікно коротким, "
          "довга гортається, кожна назва видна повністю. Погортайте вкладки, відкрийте «Наступна»: лівий верхній кут "
          "лишається на місці. Застосуйте навичку подвійним кліком, іншу перетягніть на панель. Проблема - рядки "
          "вилазять за вікно, назва обрізана, хоча місце є, або навичка не лягає на панель.",
          "Откройте «Навыки» (Alt+S) в виде «Список»: вкладка с несколькими навыками делает окно коротким, длинная "
          "прокручивается, каждое название видно целиком. Полистайте вкладки, откройте «Следующая»: левый верхний "
          "угол остаётся на месте. Примените навык двойным щелчком, другой перетащите на панель. Проблема - строки "
          "вылезают за окно, название обрезано, хотя место есть, или навык не ложится на панель."}},
        // 3.0.29-beta.56 (core/skill_plan Applying)
        {"skills_plan_29b56", "3.0.29-beta.56", "interface.skills",
         {"«Skills»: the plan goes on with the window closed",
          "«Навички»: план діє й із закритим вікном",
          "«Навыки»: план выполняется и с закрытым окном"},
         {"With free points open «Plan» in «Skills», plan a few levels, press «Apply» and close the window at once: "
          "the levels still come one after another. With the controller the plan's hints name only what its buttons "
          "do there: Y +1, X −1, Start «Apply». A problem - the levels stop coming once the window is closed.",
          "Маючи вільні очки, відкрийте «План» у «Навичках», заплануйте кілька рівнів, натисніть «Застосувати» й "
          "одразу закрийте вікно: рівні все одно приходять один за одним. З контролером підказки плану називають "
          "лише те, що там роблять кнопки: Y +1, X −1, Start «Застосувати». Проблема - рівні перестають приходити, "
          "щойно вікно закрито.",
          "Имея свободные очки, откройте «План» в «Навыках», запланируйте несколько уровней, нажмите «Применить» и "
          "сразу закройте окно: уровни всё равно приходят один за другим. С контроллером подсказки плана называют "
          "только то, что там делают кнопки: Y +1, X −1, Start «Применить». Проблема - уровни перестают приходить, "
          "как только окно закрыто."}},
        // 3.0.29-beta.56 (core/ask_card quicks)
        {"count_quick_29b56", "3.0.29-beta.56", "interface.counts",
         {"«How many?»: only the buttons that make sense",
          "«Скільки?»: лише доречні кнопки",
          "«Сколько?»: только нужные кнопки"},
         {"Move a pile of two or three things from «Items» into the storage or a trade: the card offers «1» and "
          "«All». «Half» comes from four things on, «10» from eleven. A problem - a button takes another number than "
          "it says.",
          "Перекладіть стос із двох-трьох речей із «Речей» на склад або в обмін: картка пропонує «1» та «Усі». "
          "«Половина» з'являється від чотирьох речей, «10» - від одинадцяти. Проблема - кнопка бере не стільки, "
          "скільки на ній написано.",
          "Переложите стопку из двух-трёх вещей из «Вещей» на склад или в обмен: карточка предлагает «1» и «Все». "
          "«Половина» появляется от четырёх вещей, «10» - от одиннадцати. Проблема - кнопка берёт не столько, "
          "сколько на ней написано."}},
        // 3.0.29-beta.55 (win/game_item worn(), core/gear_compare)
        {"items_compare_29b55", "3.0.29-beta.55", "",
         {"A thing in the bag compared with the one worn",
          "Річ у сумці порівнюється з надітою",
          "Вещь в сумке сравнивается с надетой"},
         {"Put a weapon on, open «Items» and point at another weapon of your class: the tip names the one you wear "
          "and shows its number, the new one's and the difference. The title counts the gear worn too. A problem - "
          "it says «Nothing worn there» while something is, or names the wrong thing.",
          "Надягніть зброю, відкрийте «Речі» й наведіть на іншу зброю свого класу: підказка називає ту, що на вас, "
          "і показує її число, число нової та різницю. Заголовок рахує й надіте. Проблема - пише «Там нічого не "
          "вдягнуто», хоча щось є, або називає не ту річ.",
          "Наденьте оружие, откройте «Вещи» и наведите на другое оружие своего класса: подсказка называет то, что "
          "на вас, и показывает его число, число нового и разницу. Заголовок считает и надетое. Проблема - пишет "
          "«Там ничего не надето», хотя что-то есть, или называет не ту вещь."}},
        // 3.0.29-beta.55 (win/gear_sets, core/equip_sets PuttingOn)
        {"equip_sets_29b55", "3.0.29-beta.55", "",
         {"A set of gear is put on whole", "Комплект надягається повністю", "Комплект надевается целиком"},
         {"In «Equipment» keep what you wear into a set, change several things, then press «Put on»: everything "
          "goes on, one thing after another, and the line over the sets says so. Two rings may stand the other way "
          "round. With the controller go down past the ammo to the sets' rows. A problem - a thing of the set stays "
          "in the bag.",
          "У «Спорядженні» збережіть надіте в комплект, змініть кілька речей і натисніть «Надягти»: усе "
          "надягається, річ за річчю, і рядок над комплектами каже про це. Дві каблучки можуть стояти навпаки. "
          "Контролером спустіться нижче набоїв - до рядків комплектів. Проблема - якась річ комплекту лишилася в "
          "сумці.",
          "В «Снаряжении» сохраните надетое в комплект, смените несколько вещей и нажмите «Надеть»: всё надевается, "
          "вещь за вещью, и строка над комплектами говорит об этом. Два кольца могут стоять наоборот. Контроллером "
          "спуститесь ниже снарядов - к строкам комплектов. Проблема - какая-то вещь комплекта осталась в сумке."}},
        // 3.0.29-beta.55 (core/equip_window placeIn, hitTest)
        {"equip_slot_29b55", "3.0.29-beta.55", "",
         {"A ring goes into the slot you chose", "Каблучка стає у вибраний слот", "Кольцо встаёт в выбранный слот"},
         {"With two rings in the bag drag one from «Items» on to the left accessory's slot, the other on to the "
          "right one's: each stays where you put it. Do the same from the list with the controller. A click on the "
          "list never turns the character under it. A problem - a ring lands in the other slot.",
          "Маючи дві каблучки в сумці, перетягніть одну з «Речей» на лівий слот аксесуара, другу - на правий: кожна "
          "лишається там, куди ви її поклали. Те саме - зі списку контролером. Клік по списку не повертає персонажа "
          "під ним. Проблема - каблучка опиняється в іншому слоті.",
          "Имея два кольца в сумке, перетащите одно из «Вещей» на левый слот аксессуара, другое - на правый: каждое "
          "остаётся там, куда вы его положили. То же самое - из списка контроллером. Щелчок по списку не "
          "поворачивает персонажа под ним. Проблема - кольцо оказывается в другом слоте."}},
        // 3.0.29-beta.54 (win/trade_window offerZeny, core/trade_window ZenyOffer)
        {"trade_zeny_29b54", "3.0.29-beta.54", "",
         {"Trade: the sum of zeny can be changed", "«Обмін»: суму зені можна змінити",
          "«Обмен»: сумму зени можно изменить"},
         {"In a trade with a friend type a sum and press Enter: the friend sees it at once. Type another one - more or "
          "less - and add a thing after it: the friend sees each change. After «Ready» your own sum still shows right. "
          "A problem - a new sum or a thing does not reach the friend, or your sum shows wrong.",
          "В обміні з другом наберіть суму й натисніть Enter: друг бачить її одразу. Наберіть іншу - більшу чи меншу - "
          "і додайте після неї річ: друг бачить кожну зміну. Після «Готово» ваша сума показана правильно. Проблема - "
          "нова сума або річ не доходить до друга чи ваша сума показана неправильно.",
          "В обмене с другом наберите сумму и нажмите Enter: друг видит её сразу. Наберите другую - больше или "
          "меньше - и добавьте после неё вещь: друг видит каждое изменение. После «Готово» ваша сумма показана "
          "верно. Проблема - новая сумма или вещь не доходит до друга либо ваша сумма показана неверно."}},
        // 3.0.29-beta.54 (win/placed_window Sizing, core/window_stack Docking)
        {"window_corner_29b54", "3.0.29-beta.54", "",
         {"A window stands still while you pull its corner", "Вікно стоїть на місці, коли тягнете його за кут",
          "Окно стоит на месте, когда тянете его за угол"},
         {"Pull the bottom right corner of «Status», «Trade», «Items», «Storage» or «Cart», or turn the wheel over it "
          "with Ctrl held: the top left corner stays where it was. A problem - the window slides away while its size "
          "changes, or stands elsewhere when opened again.",
          "Потягніть за правий нижній кут «Характеристик», «Обміну», «Речей», «Складу» чи «Візка» або покрутіть над "
          "вікном коліщатко з Ctrl: лівий верхній кут лишається на місці. Проблема - вікно з'їжджає, коли змінюється "
          "розмір, або наступного разу відкривається в іншому місці.",
          "Потяните за правый нижний угол «Характеристик», «Обмена», «Вещей», «Склада» или «Тележки» либо покрутите "
          "над окном колесо с Ctrl: левый верхний угол остаётся на месте. Проблема - окно съезжает, когда меняется "
          "размер, или в следующий раз открывается в другом месте."}},
        // 3.0.29-beta.53 (core/stash_book storageOf: the two come by the same packets)
        {"guild_storage_29b53", "3.0.29-beta.53", "",
         {"The guild's storage is told from your own", "Склад гільдії відрізняється від свого",
          "Склад гильдии отличается от своего"},
         {"Open the guild's storage: the window is called «Guild storage», your own one is «Storage». Type a thing's "
          "name in the search of «Items»: the line «Also» names each storage apart. A problem - the wrong name over "
          "the window, or the guild's things told as your own.",
          "Відкрийте склад гільдії: вікно називається «Склад гільдії», а ваш власний - «Склад». Наберіть назву речі в "
          "пошуку вікна «Речі»: рядок «Ще» називає кожен склад окремо. Проблема - над вікном не та назва або речі "
          "гільдії названо вашими.",
          "Откройте склад гильдии: окно называется «Склад гильдии», а ваш собственный - «Склад». Наберите название "
          "вещи в поиске окна «Вещи»: строка «Ещё» называет каждый склад отдельно. Проблема - над окном не то название "
          "или вещи гильдии названы вашими."}},
        // 3.0.29-beta.53 (core/window_stack Docking, win/placed_window moveTo for this once)
        {"window_places_29b53", "3.0.29-beta.53", "",
         {"Windows keep the place you gave them", "Вікна пам'ятають місце, куди ви їх поставили",
          "Окна помнят место, куда вы их поставили"},
         {"Drag «Items» where you like and close it. Open the storage: the bag opens beside it. Close both and open "
          "«Items» alone: it is where you put it. The same for «Status», «Trade», «Cart». A problem - a window stands "
          "in another place than the one you dragged it to.",
          "Перетягніть «Речі», куди зручно, і закрийте. Відкрийте склад: сумка стане поруч із ним. Закрийте обидва й "
          "відкрийте самі «Речі»: вони там, де ви їх поставили. Так само «Характеристики», «Обмін», «Візок». Проблема "
          "- вікно стоїть не там, куди ви його перетягли.",
          "Перетащите «Вещи», куда удобно, и закройте. Откройте склад: сумка встанет рядом с ним. Закройте оба и "
          "откройте одни «Вещи»: они там, где вы их поставили. Так же «Характеристики», «Обмен», «Тележка». Проблема - "
          "окно стоит не там, куда вы его перетащили."}},
        // 3.0.29-beta.53 (win/placed_part: two more windows on the common base)
        {"stats_trade_29b53", "3.0.29-beta.53", "",
         {"Status and Trade work as before", "«Характеристики» й «Обмін» працюють, як раніше",
          "«Характеристики» и «Обмен» работают, как раньше"},
         {"Both are written anew on the common base. Look through the three tabs of «Status», raise a stat, plan a "
          "build (Shift - by ten); trade with a friend: things by a drag and a double click, zeny, «Ready», «Trade». A "
          "problem - a number does not change, a button does nothing, the sum of zeny is wrong, or the game's old "
          "window is seen behind.",
          "Обидва написано наново на спільній основі. Перегляньте три вкладки «Характеристик», підніміть параметр, "
          "сплануйте білд (Shift - по десять); обміняйтеся з другом: речі перетягуванням і двічі кліком, зені, "
          "«Готово», «Обмін». Проблема - число не змінюється, кнопка не працює, не та сума зені або за вікном видно "
          "старе вікно гри.",
          "Оба написаны заново на общей основе. Просмотрите три вкладки «Характеристик», поднимите параметр, "
          "спланируйте билд (Shift - по десять); обменяйтесь с другом: вещи перетаскиванием и двойным кликом, зени, "
          "«Готово», «Обмен». Проблема - число не меняется, кнопка не работает, не та сумма зени или за окном видно "
          "старое окно игры."}},
        // 3.0.29-beta.52 (win/things_window: three windows of things on one base)
        {"things_windows_29b52", "3.0.29-beta.52", "",
         {"Items, Storage and Cart work as before", "«Речі», «Склад» і «Візок» працюють, як раніше",
          "«Вещи», «Склад» и «Тележка» работают, как раньше"},
         {"These three are written anew on one common base. Take and put things as you are used to: a double click, a "
          "drag, several picked with Ctrl or Shift, Alt+right click, the search, the tabs, the star; with a controller "
          "too. A problem - a thing goes elsewhere or not at all, a wrong amount of it, no icon or name, or the game's "
          "old window seen behind.",
          "Ці три вікна написано наново на одній спільній основі. Беріть і кладіть речі, як звикли: двічі клік, "
          "перетягування, кілька вибраних через Ctrl чи Shift, Alt+правий клік, пошук, вкладки, зірочка; контролером "
          "також. Проблема - річ потрапляє не туди або не рухається, не та кількість, немає значка чи назви або за "
          "вікном видно старе вікно гри.",
          "Эти три окна написаны заново на одной общей основе. Берите и кладите вещи, как привыкли: двойной клик, "
          "перетаскивание, несколько выбранных через Ctrl или Shift, Alt+правый клик, поиск, вкладки, звёздочка; "
          "контроллером тоже. Проблема - вещь попадает не туда или не двигается, не то количество, нет значка или "
          "названия либо за окном видно старое окно игры."}},
        // 3.0.29-beta.52 (win/window_stack dockFrame, core/window_drag lost)
        {"bag_gives_way_29b52", "3.0.29-beta.52", "",
         {"The storage opens beside «Items», not over it", "«Склад» відкривається поруч із вікном «Речі», а не поверх",
          "«Склад» открывается рядом с окном «Вещи», а не поверх"},
         {"Put «Items» in the middle of the screen and open the storage: with no room on either side the bag moves "
          "aside and goes back when the storage closes. Then drag a thing out of the bag past the game's window and "
          "let it go there: it stays in the bag. A problem - one lies over the other, the bag does not come back, or "
          "the thing hangs on the cursor.",
          "Поставте «Речі» посередині екрана й відкрийте склад: коли місця немає з жодного боку, сумка відсувається, а "
          "після закриття складу повертається. Потім перетягніть річ із сумки за межі вікна гри й відпустіть: вона "
          "лишається в сумці. Проблема - одне вікно лежить на іншому, сумка не повертається або річ висить на курсорі.",
          "Поставьте «Вещи» посередине экрана и откройте склад: если места нет ни с одной стороны, сумка отодвигается, "
          "а после закрытия склада возвращается. Потом перетащите вещь из сумки за пределы окна игры и отпустите: она "
          "остаётся в сумке. Проблема - одно окно лежит на другом, сумка не возвращается или вещь висит на курсоре."}},
        // 3.0.29-beta.51 (win/live_card: sixteen windows on one base)
        {"live_windows_29b51", "3.0.29-beta.51", "",
         {"Sixteen windows work as before", "Шістнадцять вікон працюють, як раніше",
          "Шестнадцать окон работают, как раньше"},
         {"These windows are written anew on one common base: «Pet», «Friends and party», «Chat macros», «Whisper "
          "settings», an NPC's talk, requests and messages, «How many?», «My shop», another's shop, «Open a shop», "
          "«Choice of things», «Command list», a chat room, «Tip of the day», «Server select». Open those you use - by "
          "the mouse, the keys, the controller. A problem - a window does not open or close, stands in the wrong "
          "place, has words or pictures missing, or the game's old window is seen behind it.",
          "Ці вікна написано наново на одній спільній основі: «Улюбленець», «Друзі й група», «Макроси чату», "
          "«Налаштування шепоту», розмова з NPC, запити й повідомлення, «Скільки?», «Моя лавка», чужа лавка, "
          "«Відкрити лавку», «Вибір речі», «Список команд», чат-кімната, «Порада дня», «Вибір сервера». Відкрийте ті, "
          "якими користуєтеся, - мишею, клавішами, контролером. Проблема - вікно не відкривається чи не закривається, "
          "стоїть не там, у ньому бракує слів чи картинок або за ним видно старе вікно гри.",
          "Эти окна написаны заново на одной общей основе: «Питомец», «Друзья и группа», «Макросы чата», «Настройки "
          "шёпота», разговор с NPC, запросы и сообщения, «Сколько?», «Моя лавка», чужая лавка, «Открыть лавку», "
          "«Выбор вещи», «Список команд», чат-комната, «Совет дня», «Выбор сервера». Откройте те, которыми "
          "пользуетесь, - мышью, клавишами, контроллером. Проблема - окно не открывается или не закрывается, стоит не "
          "там, в нём не хватает слов или картинок либо за ним видно старое окно игры."}},
        // 3.0.29-beta.51 (core/ui_theme_css: rows whose widths came to exactly the whole)
        {"two_columns_29b51", "3.0.29-beta.51", "",
         {"The command list in two columns", "«Список команд» у дві колонки", "«Список команд» в две колонки"},
         {"At some sizes of the interface the command list (Alt+Y) stood in one long column and its foot was past the "
          "screen, and the Reference (Ctrl+F) had four tiles in a row in place of five. Open both, change «Interface "
          "size» once or twice. A problem - one column again, a row of tiles with a hole at its end.",
          "За деяких розмірів інтерфейсу «Список команд» (Alt+Y) стояв в одну довгу колонку й не вміщався на екран, а "
          "«Довідник» (Ctrl+F) мав чотири плитки в рядку замість п'яти. Відкрийте обидва, раз чи два змініть «Розмір "
          "інтерфейсу». Проблема - знову одна колонка, порожнє місце в кінці рядка плиток.",
          "При некоторых размерах интерфейса «Список команд» (Alt+Y) стоял в одну длинную колонку и не помещался на "
          "экран, а в «Справочнике» (Ctrl+F) было четыре плитки в ряду вместо пяти. Откройте оба, раз-другой измените "
          "«Размер интерфейса». Проблема - снова одна колонка, пустое место в конце ряда плиток."}},
        // 3.0.29-beta.50 (win/windows_table: a window is one row)
        {"windows_table_29b50", "3.0.29-beta.50", "",
         {"The windows open and close as before", "Вікна відкриваються й закриваються, як раніше",
          "Окна открываются и закрываются, как раньше"},
         {"Which window is on top, what Esc closes, where a window may be dragged and sized - all of it stands in one "
          "table now. Open several windows at once, drag them, click one behind another, close them by Esc and the "
          "cross. A problem - Esc closes the wrong window, one does not come to the front, jumps aside or does not "
          "close.",
          "Яке вікно зверху, що закриває Esc, куди вікно можна перетягти й як змінити його розмір - усе це тепер "
          "стоїть в одній таблиці. Відкрийте кілька вікон разом, перетягніть їх, клацніть по тому, що ззаду, закрийте "
          "через Esc і хрестиком. Проблема - Esc закриває не те вікно, вікно не виходить наперед, відстрибує чи не "
          "закривається.",
          "Какое окно сверху, что закрывает Esc, куда окно можно перетащить и как изменить его размер - всё это теперь "
          "стоит в одной таблице. Откройте несколько окон сразу, перетащите их, щёлкните по тому, что сзади, закройте "
          "по Esc и крестиком. Проблема - Esc закрывает не то окно, окно не выходит вперёд, отскакивает или не "
          "закрывается."}},
        // 3.0.29-beta.50 (win/context_present: a picture by its steps)
        {"frame_steps_29b50", "3.0.29-beta.50", "",
         {"Each picture is made by steps", "Кожен кадр складається за кроками", "Каждый кадр собирается по шагам"},
         {"The code that shows a picture is laid out in steps; what is seen must be the same. Play as usual, minimise "
          "the game and come back, press Pause twice, take a picture by Ctrl+Shift+F12, hide the interface by "
          "Ctrl+Alt+F12 and bring it back. A problem - a part of the interface is missing or in the wrong place, a key "
          "does nothing, the game stutters.",
          "Код, що показує кадр, розкладено за кроками; на екрані має бути те саме. Грайте як завжди, згорніть гру й "
          "поверніться, двічі натисніть Pause, зробіть знімок через Ctrl+Shift+F12, сховайте інтерфейс через "
          "Ctrl+Alt+F12 і поверніть. Проблема - частини інтерфейсу бракує або вона не на місці, клавіша не діє, гра "
          "смикається.",
          "Код, который показывает кадр, разложен по шагам; на экране должно быть то же самое. Играйте как обычно, "
          "сверните игру и вернитесь, дважды нажмите Pause, сделайте снимок через Ctrl+Shift+F12, спрячьте интерфейс "
          "через Ctrl+Alt+F12 и верните. Проблема - части интерфейса нет или она не на месте, клавиша не действует, "
          "игра дёргается."}},
        // 3.0.29-beta.49 (win/gpu/map_reading: the maps' reader in steps of its own)
        {"map_reading_29b49", "3.0.29-beta.49", "",
         {"The world round you as before", "Світ навколо такий, як був", "Мир вокруг такой, как был"},
         {"The code that reads a map's land, its neighbours and the water past its edges is laid out anew; the "
          "picture must be the same. Go through a few towns and fields, look past a map's edge and over the sea in the "
          "3D view. A problem - a hole in the ground, land or water missing or in the wrong place, a map that loads "
          "much longer.",
          "Код, що читає землю карти, її сусідів і воду за її краєм, розкладено наново; картинка має бути та сама. "
          "Пройдіться кількома містами й полями, гляньте за край карти й на море у 3D-режимі. Проблема - дірка в "
          "землі, землі чи води бракує або вони не на місці, карта вантажиться значно довше.",
          "Код, который читает землю карты, её соседей и воду за её краем, разложен заново; картинка должна быть та "
          "же. Пройдитесь по нескольким городам и полям, посмотрите за край карты и на море в 3D-режиме. Проблема - "
          "дыра в земле, земли или воды не хватает или они не на месте, карта грузится намного дольше."}},
        // 3.0.29-beta.49 (core/settings_window inLauncher)
        {"settings_search_29b49", "3.0.29-beta.49", "",
         {"The search tells of the launcher's settings", "Пошук підказує й налаштування лаунчера",
          "Поиск подсказывает и настройки лаунчера"},
         {"Type «64» or «window size» into this window's search. Under what is found here now stands «In the launcher, "
          "before the game starts» with the setting's name and its page there. A problem - a setting named there that "
          "the launcher does not have, or the field answers late.",
          "Введіть «64» або «розмір вікна» у пошук цього вікна. Під знайденим тепер стоїть «У лаунчері, до запуску "
          "гри» з назвою налаштування та сторінкою. Проблема - там названо налаштування, якого в лаунчері немає, або "
          "поле відповідає із запізненням.",
          "Введите «64» или «размер окна» в поиск этого окна. Под найденным теперь стоит «В лаунчере, до запуска игры» "
          "с названием настройки и страницей. Проблема - там названа настройка, которой в лаунчере нет, или поле "
          "отвечает с опозданием."}},
        // 3.0.29-beta.48 (core/settings/schema: a setting is one row)
        {"settings_table_29b48", "3.0.29-beta.48", "",
         {"Every setting is as you left it", "Кожне налаштування лишилося, як було",
          "Каждая настройка осталась, как была"},
         {"The file of settings is read by new code. Look whether the picture, the windows and the sound are as before "
          "the update, change something here and in the launcher, start the game again. A problem - a setting that "
          "turned back or changed by itself, or does nothing.",
          "Файл налаштувань тепер читає новий код. Подивіться, чи картинка, вікна й звук такі, як до оновлення, "
          "змініть щось тут і в лаунчері, запустіть гру знову. Проблема - налаштування повернулося або змінилося "
          "саме, або нічого не робить.",
          "Файл настроек теперь читает новый код. Посмотрите, такие ли картинка, окна и звук, как до обновления, "
          "измените что-нибудь здесь и в лаунчере, запустите игру снова. Проблема - настройка вернулась или "
          "изменилась сама, или ничего не делает."}},
        // 3.0.29-beta.47 (core/settings/auto_setup bridgeOnce)
        {"own_process_29b47", "3.0.29-beta.47", "renderer.bridge",
         {"The picture drawn beside the game", "Картинку малює окрема програма", "Картинку рисует отдельная программа"},
         {"The world and the interface are now drawn by a program of their own beside the game: more frames a second, "
          "shorter jerks. Play as usual - towns, changing maps, skills, the game minimised and back. A problem - a "
          "black or frozen picture, the game closing while a map loads, the pointer or the windows late.",
          "Світ та інтерфейс тепер малює окрема програма поруч із грою: більше кадрів за секунду, коротші ривки. "
          "Грайте як завжди - міста, переходи між картами, уміння, гру згорнули й повернули. Проблема - чорна чи "
          "завмерла картинка, гра закривається під час завантаження карти, курсор або вікна запізнюються.",
          "Мир и интерфейс теперь рисует отдельная программа рядом с игрой: больше кадров в секунду, рывки короче. "
          "Играйте как обычно - города, переходы между картами, умения, игру свернули и вернули. Проблема - чёрная "
          "или застывшая картинка, игра закрывается при загрузке карты, курсор или окна запаздывают."}},
        // 3.0.29-beta.47 (core/minimap_proto bigLayout)
        {"big_map_buttons_29b47", "3.0.29-beta.47", "interface.minimap",
         {"The big map's buttons on narrow maps", "Кнопки великої карти на вузьких картах",
          "Кнопки большой карты на узких картах"},
         {"The big map of a tall narrow place (Prontera, a dungeon's corridor): the window is as wide as the marks' "
          "buttons and «Scheme» need, all of them inside it (on a small screen in two rows). A problem - a button "
          "outside of the window, over another one or over the map.",
          "Велика карта високого вузького місця (Пронтера, коридор підземелля): вікно завширшки таке, щоб кнопки "
          "позначок і «Схема» вмістилися всі (на малому екрані - у два ряди). Проблема - кнопка за межами вікна, "
          "поверх іншої чи поверх карти.",
          "Большая карта высокого узкого места (Пронтера, коридор подземелья): окно такой ширины, чтобы кнопки "
          "меток и «Схема» поместились все (на малом экране - в два ряда). Проблема - кнопка за пределами окна, "
          "поверх другой или поверх карты."}},
        // 3.0.29-beta.46 (win/gpu/map_world: its steps shared among several threads)
        {"map_sooner_29b46", "3.0.29-beta.46", "view3d.near_maps",
         {"The ground and the neighbouring maps come sooner", "Земля й сусідні карти з'являються раніше",
          "Земля и соседние карты появляются раньше"},
         {"The 3D view: enter towns and fields, teleport, walk through portals. A problem - a hole in the ground, a "
          "neighbouring map missing or shifted, a house or a tree aside from its place, no water or shadows, a jerk "
          "that was not there before.",
          "3D-режим: заходьте в міста й поля, телепортуйтеся, проходьте портали. Проблема - діра в землі, сусідньої "
          "карти немає або вона зсунута, будинок чи дерево не на місці, немає води чи тіней, ривок, якого раніше не "
          "було.",
          "3D-режим: заходите в города и поля, телепортируйтесь, проходите порталы. Проблема - дыра в земле, соседней "
          "карты нет или она сдвинута, дом или дерево не на месте, нет воды или теней, рывок, которого раньше не "
          "было."}},
        // 3.0.29-beta.46 (core/minimap_proto, win/reference_window)
        {"map_labels_29b46", "3.0.29-beta.46", "interface.minimap",
         {"The maps' labels and the scheme", "Підписи на картах і схема", "Подписи на картах и схема"},
         {"The big map with «Scheme» on: no light line at the edges, each label's plate as wide as its words. A map in "
          "the Reference: drag it - the marks under the pointer are named at once. A problem - a word past its plate, "
          "a silent mark.",
          "Велика карта зі «Схемою»: без світлої лінії по краях, підкладка підпису за шириною слів. Карта в "
          "«Довіднику»: перетягніть її - позначки під курсором підписані одразу. Проблема - слово виходить за "
          "підкладку, позначка мовчить.",
          "Большая карта со «Схемой»: без светлой линии по краям, подложка подписи по ширине слов. Карта в "
          "«Справочнике»: перетащите её - метки под курсором подписаны сразу. Проблема - слово выходит за подложку, "
          "метка молчит."}},
        // 3.0.29-beta.45 (core/uaui_pictures)
        {"still_windows_29b45", "3.0.29-beta.45", "",
         {"Every window changes in time", "Кожне вікно оновлюється вчасно", "Каждое окно обновляется вовремя"},
         {"Only the windows in which something changed are drawn anew now. Play as usual: bars, the chat, timers, "
          "lists under the pointer. A problem - a number, a highlight or a picture that stays old for a second or "
          "longer.",
          "Тепер перемальовуються лише ті вікна, де щось змінилося. Грайте як завжди: смуги, чат, таймери, списки під "
          "курсором. Проблема - число, підсвітка чи картинка лишаються старими секунду й довше.",
          "Теперь перерисовываются только те окна, где что-то изменилось. Играйте как обычно: полосы, чат, таймеры, "
          "списки под курсором. Проблема - число, подсветка или картинка остаются старыми секунду и дольше."}},
        // 3.0.29-beta.45 (core/minimap_draw, uikit/map_square)
        {"card_maps_29b45", "3.0.29-beta.45", "interface.minimap",
         {"The minimap and the big map drawn a new way", "Мінікарта й велика карта малюються по-новому",
          "Миникарта и большая карта рисуются по-новому"},
         {"Walk, turn the camera, zoom, open the big map and a map in the Reference. A problem - a seam or a stripe "
          "across the map, a mark aside from its place, the map lagging behind the character.",
          "Пройдіться, поверніть камеру, змініть масштаб, відкрийте велику карту й карту в «Довіднику». Проблема - шов "
          "або смуга на карті, значок не на своєму місці, карта відстає від персонажа.",
          "Пройдитесь, поверните камеру, смените масштаб, откройте большую карту и карту в «Справочнике». Проблема - "
          "шов или полоса на карте, значок не на своём месте, карта отстаёт от персонажа."}},
        // 3.0.29-beta.44 (win/options_card, win/buff_overlay, core/char_make)
        {"light_windows_29b44", "3.0.29-beta.44", "interface.settings_full",
         {"«Settings» shows each change at once", "«Налаштування» одразу показують зміни",
          "«Настройки» сразу показывают изменения"},
         {"Alt+O: switch something, move a slider, open «Changed» - the row changes at once and the game stays even. A "
          "problem - a row with an old value, or a jerk while the window is open.",
          "Alt+O: перемкніть щось, посуньте повзунок, відкрийте «Змінені» - рядок міняється одразу, гра йде рівно. "
          "Проблема - рядок зі старим значенням або ривки, поки вікно відкрите.",
          "Alt+O: переключите что-нибудь, сдвиньте ползунок, откройте «Изменённые» - строка меняется сразу, игра идёт "
          "ровно. Проблема - строка со старым значением или рывки, пока окно открыто."}},
        // 3.0.29-beta.44 (shaders.cpp townWindows: the leaning walls)
        {"dome_windows_29b44", "3.0.29-beta.44", "effects.night_windows",
         {"Veins at night: lights in the domes", "Вейнс уночі: вогні в куполах", "Вейнс ночью: огни в куполах"},
         {"Veins and Morroc at night: the windows of the domes and of leaning walls burn too. A problem - light on a "
          "flat roof or a ledge.",
          "Вейнс і Моррок уночі: горять і вікна куполів та похилих стін. Проблема - світло на пласкому даху чи "
          "карнизі.",
          "Вейнс и Моррок ночью: горят и окна куполов и наклонных стен. Проблема - свет на плоской крыше или "
          "карнизе."}},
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
