# Расследование боевого перехода J010 (Vita → CRO-U)

**Последнее обновление:** 3 декабря 2026  
**Статус:** C++ fix внесён: native slot 9 теперь корректно отображается на C++ index 8; J010 распознаётся как in-place и завершает built-in 9 через DirectNext на idle built-in 1. CI Build + CTest прошли на Linux, Linux-DLSS и Windows-DLSS; Android APK собран. Обычный Windows Build/CTest — ещё в текущем run.

> **Точка продолжения:** native-доказательство — §5.7–§5.10; фактическое C++-исправление — §11. Главное правило индексации: native slot IDs one-based, C++ arrays zero-based; native slot 9 / built-in 9 = C++ index 8. Не повторять аудит костных каналов.

## 1. Контекст и контрольные ссылки

- Репозиторий: [metastigma-translations/CRO-U-metastigma-0.7.4](https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4)
- Рабочая ветка PR: `fix/camp-menu-transitions`
- PR: [#12 — Restore smooth Camp and battle menu animations](https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4/pull/12)
- Базовый C++-снимок reverse-engineering сравнения: `cb48339d4a264009c33931aa5c7b9e6fb407f8fd`. Фактический fix добавлен последующими коммитами ветки `fix/camp-menu-transitions`; актуальный SHA брать из HEAD PR #12.
- Хеш последнего docs-коммита намеренно не закреплён в этом файле: он меняется при каждом обновлении журнала. Для продолжения читать актуальный файл из `fix/camp-menu-transitions` и получать его текущий commit/blob SHA из GitHub, а не использовать хеши из старых handoff-сообщений.
- PR #12 остаётся открыт, Draft.
- Этот документ фиксирует установленную причину, C++ fix и проверки; продолжать с текущего состояния PR, не повторяя расследование.

### Исходные материалы

| Материал | Что использовано |
|---|---|
| `EbootOmegaIDA.zip` | Полный Thumb IDA-дамп Vita `eboot.txt` |
| `j010.bin` | Оригинальный боевой пакет модели, 635 680 байт |
| `ChaosRingsOmegaHDeng` | Оригинальный iOS Mach-O для отдельной сверки; адреса Vita на него автоматически не переносить |
| PR #12, HEAD выше | Проверяемая реализация порта |

SHA-256 локально исследованных файлов:

- `j010.bin`: `010da2d361fc945e21dfb717326643c05a75e4a2643f8795c8640febc11c3fc2`
- `eboot.txt`: `18e1639a699f81bbd8d01e53a2b0248deb5f80d6066940f3db0f778b38e07d3a`
- `ChaosRingsOmegaHDeng`: `a7641475e4e3b97d011a89b99da8647e829b483e7dee0bc1d1970d3eae11e081`

Важно: в `ChaosRingsOmega.zip` находились iOS Mach-O и `eboot.bin`, но не `j010.bin`. `j010.bin` был найден отдельно в Library. Не считать, что архив ресурсов содержит все три материала.

## 2. Краткий вывод

1. У `j010` все необходимые костные каналы есть; отсутствие дорожек исключено.
2. Пакет модели 9 имеет встроенный action 9 (35) и action 1 (60). По таблице боевых слотов порт выбирает action 9 для атаки.
3. Это именно **атака на месте**. Native slot 9 — C++ index 8 (`built-in 9`). Старый код проверял C++ index 9 (`built-in 10`), поэтому `inPlace` оставался false, а специальная ветка `attackCounts()` не срабатывала.
4. Vita action 9 создаётся с marker `0x2710`. После завершения он приводит к `sub_6978(actor, 0)`, который выбирает built-in 1. Это прямой next-action, а не переход к built-in 4.
5. В Vita `sub_6978` очищает активную blend-пару и напрямую устанавливает следующий action. В исправленном порте этот путь для J010 воспроизводит `playSlotDirect()` / `MotionBlend::setDirect()`; обычный `playSlot()` сохраняет cross-fade.
6. Native marker `0x2710` приводит к прямой смене action через `sub_6978`, без нового двухконтроллерного cross-fade; код сохраняет счётчик атаки на последнем игровом кадре 34 перед сменой.
7. **Причина до fix:** auto `then = idle` безусловно вызывал `playSlot()` и создавал under-source; после `fmod(36,35)` source проходил назад от terminal sample к frame 1. Теперь DirectNext удаляет under-source до следующего render snapshot.
8. Ключи skin-матриц терминальной атаки и idle frame0 почти совпадают: Figure123 до 0,105°/0,016 единицы, Figure76 до 0,031°/0,00081. Но ошибочный обратный проход к attack frame1 отклоняет Figure123 на 45,2°/38,7° по двум костям и Figure76 на 48,3°.

## 3. Оригинальные данные J010

### 3.1. Пакет и таблица клипов

Пакет разбирался непосредственно из `j010.bin`. В нём:

- 83 узла скелета;
- 15 Figure-записей;
- 14 skin/deformer-записей;
- 13 action-табличных позиций, включая пустые placeholders.

Длительности MCA-клипов (имя `built-in N.1`, где N — номер встроенной записи):

| Built-in | Длительность | Наличие |
|---:|---:|---|
| 1 | 60 | есть |
| 2 | 84 | есть |
| 3 | — | пустой placeholder |
| 4 | 17 | есть |
| 5 | 42 | есть |
| 6 | 19 | есть |
| 7 | 38 | есть |
| 8 | 43 | есть |
| 9 | 35 | есть |
| 10 | — | пустой placeholder |
| 11 | — | пустой placeholder |
| 12 | 30 | есть |
| 13 | 57 | есть |

Для J010 основная пара атаки и автоматического idle — **built-in 9 (duration 35)** и **built-in 1 (duration 60)**. Built-in 4 (duration 17) — отдельный return-клип, используемый в ветках, где actor действительно возвращается с точки подхода. Не смешивать duration, счётчик maxFrame (`duration - 1 = 34`) и последний time-key: дорожки built-in 9 содержат terminal key на frame 35. В порте переход на следующий action срабатывает после увеличения actor time до 35.

### 3.2. Соответствие таблице боевых слотов

В `engine/src/game/stage_tables.cpp` имя `j010.bin` находится в позиции модели **9** (индекс с нуля). Таблица `kBattleAnimTable` имеет ширину 17; для строки модели 9 ненулевые action-слоты — индексы с нуля:

`0, 3, 5, 8, 11, 12`

Это соответствует встроенным записям:

`built-in 1, 4, 6, 9, 12, 13`

Порт использует нумерацию с нуля: C++ index 3 (`kSlotReturn`) вызывает `built-in 4`; native slot 9 / `built-in 9` — C++ index 8, native slot 10 — index 9, native slot 13 — index 12. Не передавать native slot ID напрямую в `battleAction()`, `BattleData::anim()` или `battleMaxFrame()`.

### 3.3. Figure, attachments и skin-кости

| Figure | NodeDeformer attachment | Skin | Используемые кости |
|---:|---:|---:|---|
| 76 | node 69 | 75 | 52 |
| 123 | node 78 | 122 | 68 и 54 |

У Figure 123 ровно 36 skin-позиций: 18 имеют единственное влияние от кости 68, ещё 18 — единственное влияние от кости 54. Это не два канала одной геометрии, а два самостоятельных набора вершин, подчинённых разным костям.

Для актуальной пары J010, built-in 9 (атака) и built-in 1 (idle), на узлах 52, 54 и 68 присутствуют дорожки типов:

- 1 — translation;
- 5 — rotation (Euler XYZ);
- 11 — scale.

У built-in 9 вращательные дорожки на этих узлах содержат 36 ключей (кадры 0..35); у built-in 1 — 61 ключ (кадры 0..60). У отдельного return-клипа built-in 4 тоже есть те же дорожки (18 ключей, кадры 0..17). Гипотеза об отсутствующих каналах исключена для всех трёх действий.

## 4. Численная проверка skin-позы

Выполнена статическая реконструкция позы по данным `j010.bin`, с композицией мировых матриц и skin-матриц по формулам порта из `engine/src/scene/pose.cpp`:

`skin(bone) = W_anim[bone] × inverse(W_rest[bone]) × W_rest[attach]`

Это позволяет проверять именно итоговую матрицу деформации меша, а не только отдельный Euler-угол узла.

### 4.1. Figure 123: кости 68 и 54

Расстояние между началами skin-матриц двух костей:

| Action / кадр | Расстояние между origin костей 68 и 54 |
|---|---:|
| built-in 9, frame 1 | 7,618 |
| built-in 9, frame 17 | 8,266 |
| built-in 9, frame 34 | 0,0421 |
| built-in 9, frame 35 (terminal key) | 0,0000 |
| built-in 1, frame 0 (idle) | 0,0000 |
| built-in 1, frame 1 (idle) | 0,0000 |

Terminal attack sample 35 практически совпадает с idle frame 0. Для Figure123 расхождение skin-матриц между built-in 9/frame35 и built-in 1/frame0 составляет около **0,105°** и **0,016 единицы** для каждой из костей 68 и 54. Даже предыдущий игровой кадр attack frame34 близок к idle frame0: около 1,31° / 0,095 единицы у кости68 и 1,16° / 0,057 единицы у кости54.

Проблема возникает не из-за несовместимости конечной атаки с idle. При ошибочном продолжении исходной атаки с frame35 назад к frame1 skin-матрицы резко уходят: поворот около **45,20°** у кости68 и **38,70°** у кости54, смещения origin около **5,54** и **2,92** единицы. Расстояние между началами двух костных матриц меняется с 0,000 до 7,618 единицы. Это и есть сильная деформация старого source во время fade-out.

### 4.2. Figure 76: кость 52

Для Figure76 skin-матрица кости52 между built-in 9/frame35 и built-in 1/frame0 практически идентична: отличие около **0,030°** и **0,00081 единицы**. Между attack frame34 и idle frame0 — около 0,362° и 0,0317 единицы. Но обратный проход built-in 9/frame35 → frame1 меняет ориентацию примерно на **48,26°**, а origin — на **1,417 единицы**. Следовательно, авторские позы атаки и idle состыкованы; скачок появляется из-за обратного просмотра исходного клипа.

Это отдельный однокостный меш. Его скачок нельзя автоматически приписывать ошибке Figure 123; обе части должны быть проверены независимо.

**Оговорка по числам:** это результат статической реконструкции пакета и формул матриц, а не запись фактической GPU-позы в игре. Цифры в модельных единицах; они служат для сравнения sample-поз, не для оценки размера на экране. Терминальный key frame 35 взят из MCA; gameplay counter в порте отдельно использует `duration - 1 = 34`.

## 5. Оригинальная Vita-цепочка

Имена `sub_...` — автоматические метки IDA для Vita Thumb dump, не восстановленные имена символов.

### 5.1. Инициализация атаки: `sub_1F5EC` → `sub_6D5A`

В `sub_1F5EC`, адреса около `0x1F8E4–0x1F96C`, подготавливается action 9. В точке `0x1F96C` вызывается:

- R0 — controller/model instance;
- R1 = 9 — built-in action 9;
- R2 = 2 — длина смешивания в два шага;
- R3 = `0x2710` — специальный marker в поле продолжения.

Это соответствует атакующему action `j010` длительностью 35 кадров.

### 5.2. Что делает `sub_6D5A`

В `sub_6D5A`:

- R1 выбирает action-слот;
- R2 задаёт длину blend;
- R3 сохраняется в поле `DF4`;
- если длительность выбранного слота не больше 3 кадров, выполняется переход к следующему слоту через `sub_F17BA`;
- для j010 built-in 9 имеет длительность 35, поэтому этот конкретный слот не должен быть пропущен;
- создаются текущий и предыдущий animation controllers, сбрасываются счётчики blend, запоминается предыдущий и новый слот.

### 5.3. Критический порядок в `sub_7188`

В `sub_7188` (примерно `0x7188–0x73E4`) оригинал обрабатывает два контроллера. Важный порядок инструкций:

1. Вычисляется прогресс cross-fade и веса старого/нового контроллеров.
2. Старому контроллеру назначается время из предыдущего action descriptor: загрузка около `0x725A`, вызов установки frame около `0x7262`.
3. Новому контроллеру назначается время текущего action descriptor: загрузка около `0x726C`, установка frame около `0x7274`.
4. **Только после установки обоих controller frames** увеличивается время старого descriptor на 1: `0x728C–0x7296`.
5. Если увеличенное время достигло длительности старого action, descriptor time сбрасывается в 0 по ветке `0x72A6–0x72A8`.
6. Завершившийся blend уничтожает старый controller и очищает ссылки.

Это показывает порядок нативной выборки: controller получает frame из descriptor **до** его инкремента и возможного сброса. Для клипа J010 terminal sample в пакете — frame 35, а игровая логика считает maxFrame равным 34; не утверждать без дальнейшей проверки, какой именно из этих двух samples является последним отображённым нативным кадром. Существенно другое: native не переоценивает старый action как frame 1 с ненулевым source blend weight при плавной интерполяции между render snapshots.

### 5.4. Marker `0x2710` — не команда возврата в built-in 4

После завершения текущего action `sub_7188` смотрит на `DF4`:

- если значение не меньше `0x2710`, из него вычитается `0x2710` и вызывается `sub_6978(actor, marker - 0x2710)`;
- в случае `sub_1F5EC` это означает `sub_6978(actor, 0)`;
- `sub_6978` ищет подходящий action начиная с переданного индекса, перескакивая записи длительностью не больше 3 кадров;
- у j010 built-in 1 (слот 0 в нумерации с нуля) длится 60 кадров и поэтому уже является подходящим первым кандидатом.

Следовательно, автоматическая ветка `0x2710 → sub_6978(actor, 0)` ведёт к обычному idle/standing action, а не доказывает переход к built-in 4. Ранее считать `0x2710` непосредственным номером return slot было бы неверно.

### 5.5. Явный return slot 3 — другая ветка, не штатная атака J010 на месте

В `sub_201F4` существует state path `0x3E8 → 0x406`, который при завершении attack phase запрашивает slot 3 и вызывает `sub_6D5A(actor, 3, 2, 0)` (call-site около `0x2040A–0x20418`). Для модели J010 slot 3 соответствует built-in 4.

Это подтверждает существование двухшагового return action, но **не доказывает, что его использует J010 в рассматриваемой обычной атаке**. В портированной логике модель с valid slot 9 длительностью более 3 кадров выбирает его как in-place action:

- `attackSlot()` возвращает C++ slot 9 и устанавливает `inPlace = true`;
- `startTurn()` рассчитывает `approach = !inPlace && battleApproachEnabled(...)`, поэтому `approach = false`;
- `playSlot()` запускает slot 9 с `then = kSlotIdle`, а не `kSlotReturn`;
- специальная ветка `attackCounts()` для slot 9 + in-place задаёт `attackEndAt` и сразу выходит, не задавая `attackBackAt`;
- поэтому автоматический переход actor после завершения slot 9 идёт в idle, а не в `startAttackReturn()`.

Это согласуется с комментарием к оригинальной боевой логике: slot 9 — удар на месте; для него фаза `0x406` ожидает завершения/задержки без физического возвращения к исходной позиции. Явный built-in 4 относится к return-маршруту других атак, где actor сначала подходил к цели.

### 5.6. `sub_1C852` — дополнительная обработка участников после возвратной фазы

После запуска slot 3 в ветке `sub_201F4` состояние `0x406` обрабатывается по ветке около `0x20802`:

- счётчик возвратной фазы увеличивается;
- по окончании интервала состояние меняется на `0x7CF`;
- затем цикл около `0x2082C–0x20846` проходит по пяти actor positions и вызывает `sub_1C852(actorIndex)` для существующих участников.

У `sub_1C852` есть также отдельный caller в `sub_215D0`. Сама функция действительно способна условно запустить built-in action 4 с blend длиной 2 через `sub_6EBE`; для actor index 0..1 проверяются `+0xB90`, `+0xA5`, `+0x16D`, для actor index 2..4 — `+0xB94`, `+0x235`, `+0x2FD` или per-actor поля. Это дополнительная логика других участников, не основание назначать J010 return slot 4 в его in-place атаке.

### 5.7. Реальный автоматический next-action J010: built-in 9 → built-in 1

В `sub_1F5EC` Vita запускает built-in 9 с R3 = `0x2710`. При завершении action handler `sub_7188` проходит ветку `0x739A–0x73C8`: увеличивает descriptor clock, при достижении duration вычитает единицу перед сохранением и затем вычитает marker `0x2710`, вызывая `sub_6978(actor, 0)`.

Для J010 при duration 35 и предыдущем descriptor clock 34 вычисленная граница равна 35, но в descriptor записывается обратно 34 (`0x73A2–0x73B8`), после чего выполняется прямое переключение. То есть terminal key frame35 есть в MCA как крайний ключ, но нативная action-clock ветка сохраняет последний игровой counter на frame34 перед установкой idle.

Код `sub_6978` (ROM `0x6978–0x6A10`) делает следующее:

1. Начиная с запрошенного индекса, ищет action с длительностью больше 3 кадров.
2. Если активен предыдущий blend controller, освобождает его и очищает указатели `F6C/F70` (около `0x69DA–0x69F2`).
3. Сбрасывает clock и поля transition-state текущего action descriptor.
4. Вызывает `sub_D83B6` для установки нового controller и записывает выбранный slot в `FC8`.

В этой функции нет создания двух контроллеров и настройки двухшагового blend, как в `sub_6D5A`. Для J010 начальный кандидат slot 0 — built-in 1 длительностью 60 кадров, поэтому он выбирается сразу.

Следовательно, штатный автоматический путь J010 — **built-in 9 → built-in 1 (idle)** через прямую установку next-action. Built-in 4 не является штатной целью этой ветки.

### 5.8. Порядок обновления на кадре Vita

В обычной ветке `sub_4560` при `0x463C` вызывается `sub_1BE96`. Внутри `sub_1BE96`:

1. Сначала вызывается `sub_19394` (`0x1BEA0`) — обработчик игрового/event state. В нём находятся вызовы `sub_1C6CC` (`0x19BA8`) и `sub_1C786` (`0x19BD2`), откуда диспетчеризуются battle-state handlers, включая `sub_201F4` / `sub_215D0`.
2. После обработки состояния и сопутствующей логики вызывается `sub_778C` (`0x1BFE8`).
3. В `sub_778C` для подходящих actor records вызывается `sub_7188` (`0x785E`). Ещё один actor pass `sub_7BFA` вызывает ту же функцию `sub_7188` по адресу `0x7C82`.

Это фиксирует общий порядок: battle/event state processing выполняется раньше actor animation-controller update в данном основном frame path. Прямой автоматический next-action J010 (`sub_6978`) обрабатывается в `sub_7188` после state update; explicit transition setters, вызванные state handler-ом, могут быть установлены ещё до controller update этого кадра.
### 5.9. Независимая сверка с iOS-бинарником

Проверен второй оригинальный исполняемый образ `ChaosRingsOmegaHDeng` (Mach-O ARMv7, Thumb-код). Его адреса **не совпадают** с Vita Eboot. В Mach-O локальные имена C/C++ функций stripped; поэтому ниже приведены адреса функций, восстановленные по `LC_FUNCTION_STARTS`, control flow и обращениям к тем же полям animation controller. Это не попытка перенести Vita-адреса на iOS.

Существенно, что в iOS образе совпадает не только marker `0x2710`, но и вся структура animation-control state:

| Роль | Vita Eboot | iOS Mach-O |
|---|---:|---:|
| Attack setup, который передаёт action 9 / blend 2 / marker 0x2710 | `sub_1F5EC`, call `0x1F96C` | caller в районе `0x19495`, call `0x1978A` |
| Setter с двумя controllers (blend) | `sub_6D5A` | routine `0x17BAC` |
| Controller/action updater | `sub_7188` | routine `0x17FA8` (Thumb function-start marker `0x17FA9`) |
| Direct next-action setter | `sub_6978` | routine `0x17874` |

#### iOS attack setup

В caller-функции, начинающейся около `0x19495`, ветка slot 9:

- вызывает helper с action index 9;
- передаёт duration/blend параметр 2;
- загружает marker `0x2710`;
- устанавливает R1=9;
- вызывает routine `0x17BAC` по адресу call-site `0x1978A`.

Это та же конфигурация: attack action 9, two-step blend setup и continuation marker `0x2710`.

#### iOS updater: адреса и порядок

В routine `0x17FA8` обнаружены те же поля и последовательность, что в Vita `sub_7188`:

1. Текущий action slot берётся из `[actor + 0xFBC]`; его descriptor располагается относительно `DE4`, а duration — `DE8`.
2. Наличие предыдущего controller проверяется через `[actor + 0xF6C]`.
3. Blend elapsed хранится в `F78`, длительность — в `F74`; previous/new slots — `F7C/F7E`.
4. Сначала выставляются веса старого и нового controllers (вызовы около `0x18016`, `0x18022`, `0x1802E`, `0x1803A`).
5. Затем старому controller назначается время из предыдущего descriptor (около `0x1807C–0x18084`), после чего новому controller назначается время из текущего descriptor (около `0x18088–0x18092`).
6. Только после этого увеличивается clock старого descriptor (около `0x18096–0x180B2`); при достижении границы он обнуляется.
7. При завершении blend освобождаются оба старых controller и очищаются поля `F6C/F70`.
8. Далее обновляется текущий action descriptor. При достижении его duration updater обрабатывает поле `DF4`: marker `0x2710` вычитается, затем вызывается direct setter `0x17874` (call около `0x181B4`).

Значит, iOS подтверждает важный для нашей гипотезы порядок: время старого controller назначается **до** увеличения/сброса descriptor clock; автоматическая continuation-ветка вызывает отдельный direct setter, а не новый двух-controller blend setter.

#### iOS direct setter против blend setter

Routine `0x17874`:

- выбирает допустимый slot, пропуская clips длительностью не больше 3;
- при наличии активного blend освобождает controllers из `F70` и `F6C`, очищает `F6C`;
- сбрасывает clock/transition поля выбранного descriptor (`DEC`, `DF0`, `DF4`);
- вызывает controller rebind/update routine `0x831B8`;
- записывает новый current slot в `FBC`.

Она не создаёт пару controllers и не записывает blend duration/elapsed в `F74/F78`.

В отличие от неё routine `0x17BAC` действительно создаёт два controllers, заполняет `F64/F6C` и `F68/F70`, задаёт их веса, инициализирует `F74` / `F78=0`, сохраняет old/new slot в `F7C/F7E` и меняет current slot. То есть разделение между **explicit blend setter** и **direct next-action setter** в iOS то же, что и в Vita.

#### Вывод по межплатформенной сверке

- [x] iOS attack setup использует action 9, blend duration 2, marker `0x2710`.
- [x] iOS updater повторяет native-порядок: old controller time → new controller time → old descriptor clock increment/reset.
- [x] iOS marker continuation вызывает direct setter `0x17874`, который освобождает старый blend и не создаёт новый cross-fade.
- [x] iOS использует те же animation-state offsets `F6C/F70/F74/F78/F7C/F7E/FBC` и descriptor offsets `DE4/DE8/DEC/DF0/DF4/DF6/DF8`.

Эта независимая сверка существенно укрепляет вывод, что прямое переключение J010 с built-in 9 на built-in 1 — не особенность Vita-версии или ошибочная интерпретация одного дампа, а общая логика оригинального игрового animation controller. Адреса и функции всё равно остаются разными для каждого исполняемого образа.


### 5.10. Writer-ы continuation field DF4 и их call-site-ы

DF4 — не отдельный boolean marker. Это halfword continuation field текущего action descriptor. В зависимости от диапазона оно содержит либо закодированный target slot для direct path, либо сам target slot для blended path, либо отрицательное значение, при котором completion handler не вызывает следующий setter.

#### Все найденные writer-ы DF4

| Функция | Что записывает | Назначение функции |
|---|---|---|
| `sub_6D5A(actor, slot, blend, R3)` | записывает R3 в DF4 (ROM 0x6DF0); DF6/DF8 очищает | setter двух animation controllers с cross-fade |
| `sub_6A14(actor, slot, R2)` | записывает R2 в DF4 (descriptor +0x10, ROM 0x6A9A); DF6/DF8 очищает | direct setter: освобождает прежнюю blend-пару и создаёт один controller |
| `sub_6E96(actor, R1)` | если R1 отличается от текущего slot, пишет R1 в DF4 (ROM 0x6EA6) | меняет continuation target у текущего action, не переключая текущий action |
| `sub_6978(actor, slot)` | записывает DF4 = -1 (ROM 0x6A02) | direct next-action setter |
| `sub_6AC4(actor, slot)` | записывает DF4 = -1 (ROM 0x6B58) | direct action setter, освобождает старую blend-пару |
| `sub_6B6A(actor, slot, mode, flags)` | записывает DF4 = -1 (ROM 0x6C24) | direct action setter с дополнительным режимом DFA |
| `sub_6C34(actor, slot, blend)` | записывает DF4 = -1 (ROM 0x6CD8) | setter двух controllers / cross-fade |
| `sub_6EBE(actor, slot, blend, R3, stackArg)` | записывает DF4 = -1 (ROM 0x6EF4, если slot уже текущий; иначе около 0x6F84) | blended-next setter; после установки следующему action не задаётся новая цепочка |
| `sub_7008(...)` | собственная blended-ветка записывает DF4 = -1 (ROM 0x70F2); при current duration=0 вызывает `sub_6B6A` | wrapper с direct и blended ветками |

Отдельный setter `sub_6E84(actor, slot, R2, R3)` **не меняет DF4**: он записывает только DF6=R2 и DF8=R3 (ROM 0x6E8C–0x6E90). Эти два поля позднее передаются как дополнительные аргументы в `sub_6EBE`: DF6 идёт в R3, DF8 — через stack argument. Target slot для blended continuation по-прежнему берётся из DF4.

`sub_6A14` и `sub_6AC4` важно не путать: оба ставят один controller и убирают старую blend-пару, но у первого DF4 берётся из R2 вызывающего кода, а второй безусловно выставляет DF4=-1. `sub_6D5A` тоже получает continuation value от caller, но запускает пару controllers.

#### Значения DF4 в подтверждённых call-site-ах

| Call-site | Setter / переданное значение | Результат при completion |
|---|---|---|
| `sub_1F5EC`, ROM call `0x1F96C` | `sub_6D5A(slot 9, blend 2, R3=0x2710)` | DirectNext на slot 0; для J010 это built-in 9 → built-in 1 |
| `sub_1CEAC`, ROM call `0x1CEE0` | `sub_6A14(model slot, R2=0x2710)` | DirectNext на slot 0, хотя начальный action поставлен single-controller setter-ом |
| `sub_1F5EC`, calls `0x1FA26`, `0x1FAA0`, `0x1FDC0`, `0x1FE00`, `0x1FF44`, `0x1FFC2`, `0x20106` | `sub_6D5A(..., R3=0)` | BlendedNext на slot 0; в этих ветках R1 динамический и выбирает action текущего участника |
| `sub_201F4`, calls `0x20418`, `0x205A6`, `0x2070A` | `sub_6D5A(slot 3, blend 2, R3=0)` | Return action built-in 4, затем blended-next на slot 0 |
| `sub_1D6A8`, `sub_1DC90`, `sub_1DE18`, `sub_1E140`, `sub_1E7FC`, `sub_1EAF8`, `sub_1EE4C`, `sub_1F44C` | `sub_6D5A(..., R3=0)` | BlendedNext target slot 0; state semantics конкретного caller здесь не переименовываются без отдельной трассировки |
| `sub_1E470`, ROM calls `0x1E49E` и `0x1E4F4`; `sub_1F06C`, call `0x1F09E` | `sub_6A14(..., R2=0)` | BlendedNext target slot 0 после single-controller setup |
| `sub_243F2`, calls `0x2443E` и `0x245A0` | `sub_6A14(slot 5, R2=6)`, затем `sub_6E84` записывает DF6/DF8 | BlendedNext на slot 6 с дополнительными параметрами DF6/DF8 |
| `sub_243F2`, calls `0x24600`, `0x24634`, `0x2467A`, `0x248E4`; `sub_25C92`, call `0x25CD2`; `sub_27514`, call `0x2756E` | `sub_6A14(..., R2=0)` | BlendedNext target slot 0 |
| `sub_19394`, calls `0x1A1DE`, `0x1A200`, `0x1A234`, `0x1A256` | `sub_6E96(R1=0,1,2,3)` | изменяет target slot у текущего action, если он отличается от current slot |
| `sub_1D226`, call `0x1D3C6`; `sub_215D0`, call `0x21AA8`; `sub_22390`, call `0x226AC` | `sub_6E96(R1=0x17 / 0)` | меняет continuation target; значения ниже 0x2710 означают target slot для blended-next |

Эта карта call-site-ов подтверждает четыре правила:

1. DirectNext value для slot N равен `0x2710 + N`. Поэтому `DF4=0x2710` — direct-next на slot 0.
2. BlendedNext value — это сам номер target slot. Поэтому `DF4=0` означает blended-next на slot 0, а `DF4=6` — blended-next на slot 6.
3. DF6/DF8 — отдельные auxiliary arguments к `sub_6EBE`, а не часть номера target slot.
4. DF4=-1 означает, что completion branch сбрасывает DEC и не вызывает next setter. Не называть это loop/stop без дополнительной проверки DFA и остальных descriptor fields.

## 6. Что обнаружено в PR #12

### 6.1. Немедленное начало blend — правильное исправление

В `engine/src/app/battle.cpp`, `playSlot()`, PR #12 уже вызывает:

`a.blend.begin(a.action, outgoingTime, lm.actions)`

сразу при смене action. Это устраняет первоначальный сырой кадр нового action до следующего `stepBattle()`. Сохранять это поведение.

### 6.2. Несоответствие native next-action и порта

В `engine/src/app/battle.cpp`, при завершении one-shot action с `then >= 0`, `stepBattle()` выполняет:

```cpp
const int next = a.then;
const bool back = next == btlui::kSlotReturn;
if (back) startAttackReturn(app, a);
else playSlot(app, a, next, -1);
```

Для J010 `then` равен `kSlotIdle`. Следовательно, автоматическое завершение built-in 9 вызывает `playSlot(idle)`, а тот запускает `MotionBlend::begin()` с предыдущим attack-action как source.

Это отличается от нативной последовательности `sub_7188 → sub_6978(actor, 0)`: `sub_6978` освобождает предыдущий blend controller и напрямую ставит следующий action, а не создаёт двухконтроллерный cross-fade. В пакете это не требуется и по форме самих клипов: attack terminal frame35 и idle frame0 почти совпадают по skin-matrices. Порт искусственно создаёт fade со старой анимацией, затем зацикливает её source-clock назад к frame1. Значит, исправление должно воспроизводить direct next-action для этой ветки, а не просто подкручивать clamp последнего кадра.

Отдельно: в `playSlot()` есть специальный clamp на `oldDuration - 1`, но он выполняется **только** при `a.slot == kSlotReturn`. Для J010 переход идёт в idle, поэтому этот clamp к нему вообще не применяется.

### 6.3. Точная последовательность артефакта при J010

В `MotionBlend` длина blend равна 2 simulation frames. В `pose.hpp`:

- `under()` отдаёт исходный action, пока `since < length - 1`;
- `weight()` возвращает вес нового action: `min(1, (since + 1) / length)`.

Переход между двумя render snapshots состоит из двух интервалов.

| Интервал | Исходная поза | Веса / часы |
|---|---|---|
| До конца атаки | built-in9, `a.time=34` | старого source нет |
| Первый tick: смена action | `stepBattle()` повышает `a.time` до35; затем `playSlot(idle)` запускает blend с `outgoingTime=35`, `since=0` | новый action — idle; старый source — attack9/frame35 |
| Первый render interval | `drawBattle()` видит смену `p0.action=attack9` → `p1.action=idle` и специальной веткой `0x3803–0x3811` интерполирует old source | `fromTime: 34→35`; `since: -1→0`; новый вес `0→0,5`; старый вес `1→0,5` |
| Следующий simulation tick | `MotionBlend::step()`: `35+1=36`, `fmod(36,35)=1`; `since=1` | source time сброшено на frame1 |
| Второй render interval | `drawBattle()` интерполирует два snapshot-а с одинаковым новым action | `fromTime: 35→1`; `since: 0→1`; старый source вес `0,5→0` |

Для второго render interval с alpha = `a`:

- source time = `35 - 34a`;
- вес нового idle = `(1 + a) / 2`;
- вес старого attack source = `(1 - a) / 2`.

Например, при alpha 0,5 старая атака вычисляется около frame18 при весе 25%; при alpha0,9 — около frame4,4 при весе 5%. При alpha1 старый source удаляется. Таким образом, старый action один render interval движется назад почти через весь клип, пока ещё участвует в позе.

Native frame semantics отличаются ещё и на один счётчик: `sub_7188` при достижении duration=35 оставляет descriptor clock на 34 перед `sub_6978`, а пакетный frame35 — terminal key. Порт передаёт `outgoingTime=35` из уже увеличенного `a.time`; на первом render interval он интерполирует frame34→35, а затем ошибочно оборачивает 35→1.

Статическая skin-реконструкция объясняет видимость артефакта: attack9/frame35 почти совпадает с idle1/frame0 (Figure123 расхождение ~0,105°/0,016 единицы; Figure76 ~0,030°/0,00081), но обратный source-проход frame35→frame1 раздвигает Figure123 bone gap с 0 до 7,618, поворачивает её кости примерно на 45,20°/38,70°, а Figure76 bone52 — на 48,26°. Это согласуется с кратким изгибом крыла/рывком отдельного меша; runtime-захват пока не выполнен.

### 6.4. Путь от interpolated MotionBlend к skin-матрицам

Это поведение доходит до деформации меша по прямому пути:

- `engine/src/scene/pose.hpp:41–47`: `MotionBlend::begin()` сохраняет старый action в `from`, а outgoing time — в `fromTime`.
- `engine/src/scene/pose.hpp:56–61`: `under()` возвращает исходный action, пока `since < length - 1`; `weight()` возвращает вес нового action `min(1,(since+1)/length)`.
- `engine/src/app/field_puzzle.cpp:938–945`: общая `poseWorld()` получает `under = blend.under(actions)`. Если он есть, функция вызывает `cr::computeBlendedWorld(skel, under, blend.fromTime, act, time, blend.weight(), ...)`; если нет — вычисляет только текущий action.
- `engine/src/scene/pose.cpp:226–234`: `computeBlendedWorld()` рассчитывает локальные blended poses, строит локальные матрицы и разрешает world hierarchy.
- `engine/src/scene/pose.cpp:274–310`: `skinMesh()` применяет skin palette к каждой позиции меша.
- `engine/src/app/battle.cpp:3793–3811`: `drawBattle()` интерполирует `blend.since` и `blend.fromTime` между logic snapshots, а затем вызывает `poseWorld()` около строки 3822.

Следовательно, source-time 35→1 проходит через весь путь до `computeBlendedWorld()` и `skinMesh()`. Это подтверждает, что ошибка не ограничена bookkeeping: значение реально используется при расчёте позы, пока `under()` ещё возвращает старый action.

### 6.5. В порте смешаны два разных native transition mode

В проверенном C++ снимке PR #12 одна функция скрывает два разных по смыслу native перехода:

- `playSlot()` (battle.cpp:55–81) всегда вызывает `a.blend.begin(...)`, когда меняется action.
- `stepBattle()` (battle.cpp:3253–3258) при завершении one-shot и `then >= 0` вызывает тот же `playSlot()`, за исключением return-слота, который проходит через `startAttackReturn()`.
- `startAttackReturn()` (battle.cpp:2082–2093) действительно должен сохранять явный двухконтроллерный transition: native return state вызывает blend setter `sub_6D5A(slot3, blend2)`.
- Но для J010 automatic continuation marker `0x2710` native вызывает direct setter `sub_6978(actor, 0)`, который освобождает прежние controllers и не создаёт новый old/new pair.
- В `app.hpp:765–796` Actor хранит один `MotionBlend`; поля `lastAction/lastTime/from/fromTime/since` не кодируют, каким native setter-путём был вызван переход.
- В `pose.hpp:23–25` коммент `MotionBlend` описывает `_mdl_set_act_motion` cross-fade; в `app.hpp:786` тот же объект описан как `mdl_set_act_motion_nextanm` cross-fade. Это слишком широкая/неоднозначная документация: анализ оригинальных setter paths показывает, что automatic marker-next не всегда равен explicit blend setter.

**Важный предел вывода:** не отключать blend для всех вызовов `playSlot()` и не переписывать все `then` переходы одним махом. Вызовы обслуживают разные native situations. Для J010 доказана только конкретная automatic continuation ветка после built-in 9 / marker `0x2710`.

### 6.6. Три native continuation mode — ключ к правильному API

Важное уточнение по ветке `sub_7188` около `0x739A–0x73E4`: режим следующего action кодируется не самим номером next slot, а полем `DF4` текущего action descriptor. После того как текущий action достиг duration (при `DFA != 1`), оригинал делает:

| Значение `DF4` | Native вызов / поведение | Смысл |
|---|---|---|
| `DF4 >= 0x2710` | вычитает `0x2710`, передаёт `DF4 - 0x2710` как target slot в `sub_6978` | **DirectNext** — старые blend controllers освобождаются, следующий action ставится напрямую |
| `0 <= DF4 < 0x2710` | передаёт само значение `DF4` как target slot в `sub_6EBE(actor, DF4, 2, DF6, DF8)` | **BlendedNext** — следующий action ставится через двухшаговый blend |
| `DF4 < 0` | ветка `0x73DE` записывает `DEC = 0`; следующий setter не вызывается | **NoNext / ClockReset** — только сбрасывается action clock |

Это следует из фактической последовательности инструкций:

- `0x739A`: загружает `DF4`.
- `0x73A0`: отрицательное значение уходит в отдельную ветку.
- `0x73B4–0x73C8`: значения не меньше `0x2710` превращаются в slot index и идут в `sub_6978`.
- `0x73CA–0x73D8`: значение DF4 остаётся target slot в R1 для `sub_6EBE`; R2 устанавливается в 2, DF6 передаётся в R3, DF8 — через stack argument.

Поэтому `then = idle` недостаточно, чтобы определить вид перехода:

- **J010 attack9 → idle1:** call-site `0x1F96C` вызывает `sub_6D5A` с `R3 = 0x2710`; это DirectNext.
- **Подходной return slot3 → idle1:** call-site `0x20418` вызывает `sub_6D5A` с `R3 = 0`; при завершении это BlendedNext через `sub_6EBE(actor, 0, 2, ...)`.
- Множество других боевых call-sites `sub_6D5A` также передают `R3 = 0`; они принадлежат blended-next class, а не direct class.
- `sub_6EBE` при создании следующего action сам ставит новому descriptor `DF4 = -1`, поэтому это не бесконечная цепочка переходов.

### 6.7. Рекомендуемое разделение в порте (исторический план до C++ fix)

Порт должен хранить **continuation mode отдельно от target slot**. Минимально достаточная модель:

- **ExplicitBlend** — смена текущего action, соответствующая native setter-ам с двумя controllers (например `sub_6D5A` / `sub_6EBE`). Сохраняет текущий `MotionBlend::begin()`.
- **DirectNext** — завершение action с native marker `DF4 >= 0x2710`; очищает старый under-source, ставит новый action без нового cross-fade.
- **BlendedNext** — завершение action с `0 <= DF4 < 0x2710`; создаёт двухшаговый blend следующего action, как native `sub_6EBE`.
- **NoNext / ClockReset** — отрицательный DF4; completion branch сбрасывает DEC и не вызывает next setter. Не приписывать этому значению loop/stop semantics без дополнительного анализа DFA и других descriptor fields.

Для J010 доказано: исходный built-in9 имеет DirectNext continuation value `0x2710` (target slot 0), а target — built-in1. Для явного return built-in4 исходный setter передаёт `DF4 = 0`, то есть target slot 0 для BlendedNext. Это объясняет, почему одинаковый target idle в двух сценариях должен обрабатываться по-разному.

Практическая точка разделения — не безусловное отключение `playSlot()`, а хранение continuation mode у запущенного action и его проверка в ветке окончания `stepBattle()` (battle.cpp около 3253–3258). Явная смена action продолжает использовать ExplicitBlend. На завершении one-shot:

- DirectNext должен сбросить `blend.from`/under-source, установить новый action и синхронизировать `lastAction/lastTime`, чтобы следующий explicit switch корректно увидел текущий idle;
- BlendedNext должен запустить двухшаговое смешивание;
- Return slot остаётся отдельной state-machine операцией и не должен терять свои native параметры continuation.

В render interpolation DirectNext обязан убрать старый source до построения следующего snapshot; простой `blend.reset()` с `lastAction = -1` опасен, потому что последующий explicit switch до следующего actor tick может потерять корректное исходное действие.

**Не классифицировать остальные действия только по `then` или имени слота.** Сначала установить continuation marker, который native setter задаёт этому исходному action. Особенно проверить staged/cast/hit/down/rise/guard: их target может быть idle, но native marker может быть DirectNext или BlendedNext в зависимости от конкретного setter call-site.

Минимальный набор регрессионных проверок:

1. **J010 DirectNext:** action9 duration35 / marker0x2710 → built-in1; отсутствие старого under-source в обоих render intervals.
2. **BlendedNext:** action/return с marker0 → следующий slot через двухшаговое смешивание.
3. **ExplicitBlend:** начальный attack/return switch сохраняет ожидаемую пару controllers.
4. **NoNext / ClockReset:** отрицательный DF4 приводит к сбросу DEC без вызова next setter; loop/hold поведение проверять отдельно по DFA.
5. **Immediate second switch:** после DirectNext новый explicit action до следующего actor tick должен корректно видеть текущий idle через `lastAction/lastTime`.
6. **Staged/cast continuation:** loops, release и последующий next-mode не должны регрессировать.


### 6.8. Тестовое покрытие до C++ fix

`engine/tools/battle_animation_test.cpp` проверяет примирование blend и базовую sequence blend с маленькими временами; там нет проверки завершения one-shot с terminal time, последующего auto-next и render interpolation между snapshots.

`engine/tools/pose_blend_test.cpp` покрывает pose/loop/skin и циклические границы, но не проверяет, что automatic next-action после однократного клипа не оставляет старую анимацию в двухкадровом cross-fade.

Нужны regression tests для цепочки J010-like (attack duration 35 → idle DirectNext), явного attack/return cross-fade и staged/cast next-action. Tests должны проверять и logic state, и render interpolation между snapshots.

## 7. Что уже доказано

- [x] Оригинальный `j010.bin` найден, прочитан и разобран.
- [x] 83 узла скелета; built-in 9 = 35 кадров; built-in 4 = 17 кадров.
- [x] Вращательные дорожки присутствуют у узлов 52, 54, 68 в обоих клипах.
- [x] Figure 76 прикреплена к node69 и skin-ится костью52.
- [x] Figure 123 прикреплена к node78 и использует кости68/54 (по 18 позиций на каждую).
- [x] Строка `_btlanmtbl` для модели j010 разрешает built-in 1,4,6,9,12,13.
- [x] PR #12 сразу запускает blend в `playSlot()`.
- [x] В PR #12 source clock может сброситься через `fmod` до позднего clamp.
- [x] Vita `sub_7188` обрабатывает marker `0x2710` в automatic next-action ветке `sub_6978(actor,0)`.
- [x] Перед `sub_6978` нативная action clock после проверки duration=35 сохраняется на frame34, не на 35.
- [x] Основной frame path: `sub_4560` → `sub_1BE96`; внутри сначала `sub_19394` (state/event processing), затем `sub_778C`/`sub_7188` (actor controller update).
- [x] Vita `sub_6978` не создаёт новый двухконтроллерный blend: очищает прежние blend controllers, сбрасывает action descriptor и ставит следующий action через `sub_D83B6`.
- [x] Исправленный `attackSlot()` проверяет native slot 9 по C++ index 8, помечает J010 in-place и назначает idle continuation.
- [x] `stepBattle()` теперь использует `playSlotDirect()` для `thenDirect`; under-source очищается, а `lastAction` сохраняется для следующего explicit blend.
- [x] `attackCounts()` и парные hit/back frame lookups используют те же zero-based индексы для native slots 8/9/10/13.
- [x] В native DF4 кодирует continuation target: `DF4 >= 0x2710` — direct target `DF4-0x2710`; `0..0x270F` — blended target slot `DF4`; отрицательное значение — сброс DEC без вызова next setter.
- [x] J010 action9 DF4=`0x2710` (direct target slot0); return slot3 DF4=`0` (blended target slot0).
- [x] Для доказанного J010 DirectNext добавлен отдельный `Actor::thenDirect`; полная поддержка всех DF4 continuation variants для остальных action families в этот узкий fix не включалась.
- [x] Старый defect path делал source frame34→35, затем `fmod` оборачивал его 35→1 при ненулевом весе; после DirectNext у этого перехода `blend.from = -1`, и старый source больше не рисуется.
- [x] Attack9 terminal frame35 и idle1 frame0 почти идентичны по Figure76/Figure123 skin matrices.
- [x] Обратный source проход terminal frame35→frame1 резко меняет Figure76/Figure123 pose.
- [x] Отдельный return path slot3/built-in4 существует для подходной ветки; его нельзя переносить на J010 in-place.
- [x] В iOS Mach-O независимо подтверждены attack setup action9/blend2/marker0x2710, controller updater и direct next-action setter с теми же state offsets, что в Vita.

## 8. Осталось проверить

1. Дождаться завершения обычного Windows CI job (Build + CTest); Linux, Linux-DLSS и Windows-DLSS уже прошли, Android APK собран.
2. Проверить в реальном бою на Windows/Android модель `j010`: `built-in 9` должен проигрываться на месте и напрямую переходить в idle без однокадрового обратного проигрывания source; отдельно проверить крыло и оружие.
3. Если артефакт останется, снять новый короткий capture и сопоставить уже исправленную in-place/DirectNext ветку с фактическим кадром. Runtime-захват пока не выполнен.

## 9. Запреты на повторные ложные заходы

- Не возвращаться к предположению, что у костей 52/54/68 отсутствуют каналы: в j010 они присутствуют.
- Не менять геометрию Figure76/Figure123, пока не доказана ошибка данных или skin map.
- Не трактовать `0x2710` как команду «перейти в return4»: у J010 он ведёт через `sub_6978(actor,0)` к built-in1.
- Не применять DirectNext ко всем `then` transitions: DF4=0 означает blended target slot0, DF4=6 — blended target slot6.
- Не называть отрицательный DF4 loop/stop marker: непосредственно доказано только обнуление DEC и отсутствие вызова next setter.
- Не считать слот3/built-in4 штатным продолжением J010 slot9: слот9 выбран как in-place и завершается idle.
- Не утверждать, что `sub_1C852` всегда выбирает action4: выбор зависит от флагов.
- Не переносить адреса Vita на iOS Mach-O только по совпадению функций; это отдельный исполняемый образ.
- Не заявлять, что игра проверена на runtime: на текущем этапе это статический анализ дампа, пакета и кода порта.

## 11. Реализованный fix в PR #12

- Проверка нативного слота 9 остаётся `battleAction(lm, 9)`: `battleAction` принимает уже нулевой индекс и ищет `built-in 10`. Не вычитать единицу из этого индекса.
- Если слот 9 имеет длительность больше трёх кадров, нативная ветка выбирает in-place атаку (режим `0x76C), как у J010. Если условие не выполняется, стандартная атака использует слот 8 (`built-in 9)) и его `moveStart/moveEnd` для сближения.
- Для специальных атак через слот 10 условие использует поле класса действия `cls` (+0x17), не поле `motion`.
- `attackSlot()` получает `cls`; обычное сближение определяется противоположной целью и окном перемещения выбранного модельного слота. Байтовое поле `motion` из `sys.evt` не блокирует это нативное перемещение: `sub_1F5EC` выбирает слот 8 и использует его move start/end.
- `Actor::thenDirect` / `playSlotDirect()` остаются узко применены к подтверждённому J010 DirectNext; обычные возвраты сохраняют blend.

**Коррекция предыдущей заметки:** утверждение, что native slot 9 переводится в C++ index 8, было неверным. В порте `battleAction(lm, 9)` уже означает девятый индекс и ищет built-in 10; именно его отдельно проверяет Vita. Слот 8 — стандартный подход к цели. Предыдущая проверка через `battleSlotIndex()` удалена.

Визуальная runtime-проверка после этой коррекции ещё не выполнена; кодовый diff и CI не следует считать заменой проверки атаки в бою.
## 10. Источники в репозитории

- `engine/src/app/battle.cpp`: `playSlot`, `attackSlot`, `startTurn`, `stepBattle`, `drawBattle`, `startAttackReturn` (проверены call sites и раздельный путь automatic completion).
- `engine/src/scene/pose.cpp`: `MotionBlend::step`, `computeLocalPoses`, `skinMesh`.
- Vita `eboot.txt`: `sub_4560`, `sub_1BE96`, `sub_19394`, `sub_778C`, `sub_7BFA`, `sub_7188`, `sub_6978`, `sub_6A14`, `sub_6AC4`, `sub_6B6A`, `sub_6C34`, `sub_6D5A`, `sub_6E84`, `sub_6E96`, `sub_6EBE`, `sub_7008`.
- iOS `ChaosRingsOmegaHDeng` (Mach-O ARMv7): attack caller около `0x19495`, blend setter `0x17BAC`, updater `0x17FA8`, direct setter `0x17874`; функции сопоставлены по controller state offsets и control flow, так как локальные имена stripped.
- `engine/src/scene/pose.hpp`: `MotionBlend::begin`, `under`, `weight`.
- `engine/src/app/field_puzzle.cpp`: общая `poseWorld` — путь от MotionBlend к computeBlendedWorld.
- `engine/tools/battle_animation_test.cpp`: текущая проверка sequence blend.
- `engine/tools/pose_blend_test.cpp`: текущие pose/loop/skin tests.
- `engine/src/game/stage_tables.cpp` и `stage_tables.hpp`: `kBattleModelFile`, `kBattleAnimTable`, размеры таблиц.

**Состояние файлов на момент записи:** C++ fix находится в ветке PR #12. Этот коммит меняет только MD; ресурсы игры не изменяются.

## 12. Удержание конечной позы при переходе в return-slot

**3 декабря 2026 — исправление добавлено в HEAD PR #12 (`13ada0c773fcb638f3fce4c2b5b9979d656f99bc`).**

- Причина рывка: `startAttackReturn()` создаёт cross-fade с исходной атакой на её terminal frame. Старый код ограничивал `fromTime` до `duration - 1`, но уже следующий `MotionBlend::step()` прибавлял кадр и выполнял `fmod(duration)`. Для атаки длиной 35 кадров исходная поза перескакивала с frame 34 на frame 0, пока ещё участвовала в render blend.
- Исправление: `MotionBlend::holdFromAtEnd()` включает удержание terminal frame только у исходного action перехода в `kSlotReturn`. Пока blend активен, `fromTime` остаётся равным последнему авторскому кадру; после завершения режима флаг очищается.
- Обычные циклические переходы не меняются: без `holdFromEnd` исходный action по-прежнему зацикливается через `fmod`.
- Regression coverage: 35-frame one-shot остаётся на frame 34 во время return blend; обычный cross-fade продолжает wrap; дополнительная проверка очищает hold-режим при самостоятельном обнаружении смены action через `MotionBlend::step()`.
- Для обычного cross-fade также сохраняется effective loop range исходного action: исходное время и skin-поза оборачиваются по тому же диапазону, а render interpolation идёт вперёд через границу цикла вместо линейного прохода назад через клип. Это отдельный случай от one-shot hold.
- Логика подхода к цели не менялась.
- Автоматический CI по предыдущему HEAD: [run #516](https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4/actions/runs/47180589000). Состояние и результат запуска нужно проверять отдельно; сборка и in-game runtime не объявляются проверенными по одному лишь diff.
- Automatic action changes also clear the old outgoing loop range, so it cannot leak into a later blend; `begin()` stores loop bounds only when a valid under-action exists.

### Проверка компиляции после loop-boundary fix

- CI run #518 выявил один compile issue в `pose.cpp`: `std::clamp` использовался без прямого include `<algorithm>` (ошибки Linux и Linux-DLSS на одной строке).
- Исправление: добавлен явный `#include <algorithm>`; это compile-only correction, алгоритм интерполяции не меняется.
- Текущий кодовый HEAD до этой коррекции: `84f728a21e3e017a8022f28626341137b66b9140`. Новый CI будет запущен коммитом с include fix.
- Проверка в игре по-прежнему не выполнена; автоматические тесты не заменяют Windows / Android runtime capture.
### Regression-test compile correction

- CI run #520 caught a test-order mistake: the outgoing-loop blend test referenced its `loop` fixture before that fixture was declared.
- Moved the fixture declaration above the first use; no production code or animation logic changed.
- The CTest status for that regression test remains pending the next build run.
## 13. Euler branch discontinuity in j010 action 9

**3 декабря 2026 — подтверждённая причина краткого разворота/исчезновения меша на промежуточном кадре.**

- `j010.bin`: Figure 76 is attached to NodeDeformer node 69 and its BoneDeformer uses skeleton node 52. Its action-9 segment 52 contains an Euler rotation track.
- Authored keys at frames 4 and 5 are approximately `(0, 0, -0.0505434)` and `(-0.5, 0.5, 0.4298067)` turns. They are two Euler representations of almost the same orientation: the actual endpoint difference is approximately 7.1 degrees.
- The old sub-frame sampler independently chose the shortest turn for each component. At the exact half-turn differences on X/Y, that selected the wrong Euler branch; the sampled midpoint was approximately 177.5 degrees away from both endpoints. The same branch change occurs again around frames 20–21.
- Fix: before interpolating an Euler track, compare the ordinary representation with the equivalent Tait–Bryan representation `(first + 0.5, 0.5 - middle, last + 0.5)` for the track's axis order, wrap both near the previous sample, and interpolate the closer representation. The same helper is used by normal and looped track sampling.
- Regression test uses the actual frame-4/frame-5 values from `j010.bin`, compares the resulting rotation matrices, and verifies that the midpoint stays within 4 degrees of either endpoint.
- This patch does not touch attack approach, target position, move windows or attack timing.
## 14. Smягчение перехода камеры выбора цели

- `sys.evt` camera records used by the target chooser (IDs `0x1d`–`0x35`) are static: `raw[7]` and `raw[14]` are zero. The visible travel is therefore supplied by the PR's own `beginTargetCameraMove`, not by a camera-authored turn/move duration.
- The initial implementation used a straight 8-tick segment with constant velocity, which produced a hard launch and stop. The current target-selection orbit uses 15 simulation ticks (0.75 s at 20 Hz) and smoothstep progress `t²(3−2t)`.
- The shared `targetCameraProgress` helper is tested for monotonicity, endpoints, midpoint symmetry and eased first/last samples. Actor approach and attack movement windows are unchanged.
## 15. Остаточный скачок при вставании после отскока (return -> idle)

- Уточнённая фаза дефекта: не вход в return и не сам отскок назад, а момент, когда завершившийся return-slot передаёт управление idle-slot и персонаж встаёт из приседа.
- В `stepBattle` return заканчивается по `a.then == kSlotIdle`; `playSlot(idle)` создаёт cross-fade с последнего кадра return. Но прежний `setSlot` включал `holdFromAtEnd()` только при входе в return. Поэтому `MotionBlend::step()` мог увеличить исходный return clock и выполнить `fmod(duration)`, подменив последний присевший кадр первым кадром return прямо во время вставания.
- Fix: при переходе завершившегося одноразового действия в idle определяется outgoing action / `then` / время. Если исходный клип действительно достиг длительности и его continuation — idle, последний исходный кадр удерживается на всём cross-fade. Удержание не включается при досрочном прерывании клипа и не меняет цикл/отскок.
- Added predicate coverage in `battle_animation_test.cpp` and a `MotionBlend` terminal-frame regression named for the return-to-idle get-up transition in `pose_blend_test.cpp`.
- Attack approach, return movement window, retreat timing and camera timing are unchanged by this fix.
- Compile correction: the finished-return predicate takes the outgoing clip duration directly, avoiding an `Action` type dependency in `battle_data.hpp`.

## 16. Облёт камеры при выборе Соло / Пара

- `battleMenu(Commands)` changes the camera from the wide formation view (`formation + 12`) to `28 + member` for Solo or `30` for Pair. In `sys.evt`, formation cameras `12..27` look from behind the party (yaw approximately −9°..−27°), while cameras `28..30` look from the front (yaw approximately −174°..−176°). The old `setBattleCamera()` cut directly between those positions.
- The transition now runs for 15 simulation ticks (0.75 s at 20 Hz) with the same smoothstep timing as the target-camera move. The eye follows a spherical path around the interpolated focus: yaw takes the shortest angular route, pitch and radius change smoothly, and the focus point travels from the formation center to the selected Solo / Pair framing.
- The orbit is only used for the first `Top -> Commands` transition (the Solo / Pair choice). Returning from Genes / Items to Commands and target-selection camera transitions keep their existing behavior.
- `battle_animation_test.cpp` covers the actual `sys.evt` camera-12 -> camera-28 path: the midpoint is side-on and remains at a nonzero orbital radius, and the Pair camera-30 destination is also checked.
- Actor positions, formation placement, approach / retreat windows and attack timing are unchanged.

## 17. Радиальный выбор цели и обратные переходы камеры

**4 декабря 2026 — реализация добавлена в PR #12.**

- Выбор цели раньше вызывал `beginTargetCameraMove()`: камера шла к новому ракурсу по прямой. Теперь `cameraForTarget()` запускает `beginBattleCameraOrbit()`, то есть сферический обход за 15 simulation ticks (0,75 с при 20 Гц) с smoothstep. Это действует при первом открытии списка целей и при переключении курсора между противниками / персонажами.
- При возврате из Targets в Commands камера возвращается тем же радиальным путём к выбранному участнику / паре. Это также распространяется на списки предметов и генов, которые открывали выбор цели.
- При возврате из Commands в Top («Соло / Пара») камера теперь проходит обратную дугу: от фронтального плана участника / пары к широкому плану строя. Прямой и обратный переходы используют одну и ту же геометрию орбиты, но с переставленными началом и концом.
- Отдельный переход между командами двух участников в режиме Solo (member 1 → member 0) сохранён как линейный hand-off; это не возврат к выбору Solo / Pair. Остальные атачные камеры, камера вступления и движение персонажей не затрагиваются.
- В `battle_animation_test.cpp` добавлено сравнение координат eye и target прямой и обратной траекторий на каждом тике 0..15, включая оба конца. Это проверяет точное совпадение обратного пути с прямым при проигрывании назад.
- Кодовый коммит: `52fc0634b19093445b0c1428cfc69ee5ca09ac5e`. Сборка CI для текущего PR HEAD должна быть проверена отдельно; тестирование в самой игре на Windows / Android пока не заявляется.


## 18. Увеличение длительности радиального облёта до 15 тиков

**4 декабря 2026 — по запросу изменена скорость камеры для визуального сравнения в игре.**

- Все сферические облёты камеры используют теперь 15 simulation ticks вместо 12: переход из построения к Соло / Пара, первоначальное кадрирование и переключение цели, возврат из Targets в Commands и возврат из Commands к построению.
- При 20 Гц длительность движения составляет 0,75 секунды вместо 0,6 секунды. Используется тот же smoothstep и та же сферическая траектория; меняется только временной масштаб.
- Прямой и обратный маршруты остаются геометрически согласованными. Regression test проверяет пары положений на каждом тике 0..15.
- Линейный переход между командами двух участников в режиме Solo остаётся на прежних 12 тиках и не менялся.


## 19. CI correction: odd-duration smoothstep midpoint assertion

**4 декабря 2026 — исправлена регрессия теста после перехода с 12 на 15 тиков.**

- CI run #531: компиляция Linux, Linux-DLSS, Windows и Windows-DLSS завершилась успешно; во всех четырёх случаях CTest падал только на `battle-animation` с `1 problems`. Остальные 15 тестов проходили (кроме штатно skipped `gl-context-recovery`).
- Причина: тест проверял `targetCameraProgress(frames / 2, frames) == 0.5`. При чётном числе тиков 12 существует один средний тик, а при нечётном числе 15 середина находится между тиками 7 и 8; целочисленное деление выбирало только тик 7 и давало примерно 0,4501, что и создавало единственный ложный failure.
- Исправление теста: проверять симметрию двух средних отсчётов — `progress(frames / 2) + progress((frames + 1) / 2) == 1`. Для чётного числа тиков оба индекса совпадают и проверяют 0,5 + 0,5; для нечётного — 7-й и 8-й отсчёты дополняют друг друга до 1.
- Production camera code, 15-tick duration, spherical path and easing are unchanged. The reverse-path comparison still checks each tick 0..15.
- macOS job was not acquired by a hosted runner; this is separate runner availability, not a source/test failure. Workflow-level internal-server error is also infrastructure-side.


## 20. Vita: сохранение исходной 4:3 высоты кадра и подгонка крупных целей

**4 декабря 2026 — добавлено в follow-up PR после слияния PR #12.**

### Геометрия проекции

- В `drawBattle()` исходный угол задан как `0.0792 turns = 28.5° vertical`; это высота оригинального 4:3 кадра. На Vita `Renderer::mapScreen()` задаёт логический aspect `960/544`, а `drawBattle()` использует полный viewport.
- При одинаковом vertical FOV переход 4:3 → широкий aspect Vita 960:544 не обрезает верх: центральная область сохраняет ту же вертикальную проекцию, а по бокам появляется дополнительная сцена. Это и есть нужный 4:3-style side outpaint для 3D, без текстурного заполнения/растяжения.
- Следовательно, верхнее обрезание близких летающих и крупных моделей вызвано не aspect ratio сам по себе, а тем, что отдельные статические camera records слишком близко кадрируют субъект относительно его высоты/габаритов.

### Кадрирование без изменения масштаба

- На Vita для тех же групп close-up камер используется не изменение FOV и не отъезд камеры, а небольшой off-axis сдвиг проекции вниз, только когда верхняя граница модели подходит к обрезу кадра.
- Для каждого участника берётся AABB из реально загруженной модели. Его вертикальный и глубинный радиусы рассчитываются по локальным осям bounding box с учётом yaw и неравномерного scale; широкие крылья не превращают весь 3D-габарит в чрезмерно большой сферический радиус.
- Сдвиг выполняется через `proj.m[9]`: eye, target, 28.5° FOV и мировые позиции акторов остаются неизменными. Поэтому размер персонажа не уменьшается, а камера физически не перемещается и не может уйти под землю.
- Сдвиг ограничен 0.32 NDC (16% высоты кадра) и включается только при выходе верхней границы за 0.88 NDC. Он отдаёт приоритет сохранению головы/крыльев; если вся модель физически выше доступной области, показывается максимально возможная часть без уменьшения сцены.
- Группы и парные кадры используют участников, которых показывает конкретная камера; multi-target атаки используют фактические цели текущего хода.
- Боковое расширение по-прежнему даёт сама проекция 960:544 с прежним вертикальным FOV. Обычные построения и остальные платформы не затрагиваются.

### Regression coverage

- Центральная модель не получает лишний сдвиг.
- Умеренное обрезание сверху вызывает небольшой lens-shift без изменения FOV.
- Экстремальный верхний выход ограничивается 0.32 NDC.
- Нижние/не обрезанные кадры не сдвигаются.
- Некорректный FOV не создаёт произвольного смещения.
- In-game verification on Vita is still required; CI verifies compilation and the pure camera-fit tests only.
### Дополнительные камеры

- Расширен диапазон fit с больших hit-camera видов до `0x66`, включая close-up крупных врагов.
- Для cinematic attack camera IDs `0x78..0x1ae` (включая максимальный парный enemy-camera ID) и `0x1b0..0x20f` кадрирование берёт уникальные реальные цели из текущих `BattleTurn` hits; одиночная атака не расширяет кадр до всех врагов.
- Групповые target cameras определяются точной парой camera ID + actor marker, одиночные enemy close-ups остаются привязаны к выбранному актёру. Side-wide hit/cast кадры используют список фактически затронутых бойцов.


### Точная геометрия Vita и учёт roll

- В camera-fit regression tests теперь используется точное отношение `960.0f / 544.0f`, а не приближение `16.0f / 9.0f`.
- Исправлен поворот экранных right/up базисов для camera roll: он теперь соответствует фактическому `view = Rz(-roll) * lookAt`. Без этого при наклонённых камерах измерение вертикального смещения субъекта могло идти в противоположном направлении относительно проекции.

### Обратная связь по масштабу и высоте камеры

- Первая версия fit (FOV до 50° + pull-back) давала слишком мелкое изображение, а вдоль наклонённого взгляда могла опустить eye ниже уровня сцены. Этот способ полностью удалён.
- Production correction теперь меняет только off-axis projection offset; код не имеет права менять eye/target, actor transforms или FOV.