#include "Lang.h"
#include <atomic>
#include <unordered_map>
#include <vector>

namespace fugue {
static std::atomic<Lang> current{Lang::Ru};
Lang lang() { return current; }
void setLang(Lang l) { current = l; }

// {} is a part that is translated in its turn, {=} is copied as it is (file names, quoted input).
// The parts keep their order. Among the templates the first match wins, so the more specific ones go first.
struct Entry { const char *ru, *en; };
static const Entry kEntries[] = {
    // ---- buttons and labels ----
    {"Сгенерировать", "Generate"}, {"Перегенерировать", "Regenerate"}, {"Сочиняю…", "Composing…"},
    {"▶ Фуга", "▶ Fugue"}, {"▶ Тема", "▶ Subject"}, {"■ Стоп", "■ Stop"},
    {"Файл", "File"}, {"Экспорт MIDI…", "Export MIDI…"}, {"Тащите MIDI", "Drag MIDI"}, {"Синхр.", "Sync"}, {"Настройки", "Settings"},
    {"Карандаш", "Pencil"}, {"Ввод MIDI", "MIDI input"}, {"Очистить", "Clear"}, {"Примеры", "Examples"}, {"Вставить", "Insert"}, {"● Запись", "● Record"},
    {"Тема", "Subject"}, {"Противосложение", "Countersubject"}, {"Дорожки", "Lanes"}, {"Вместе", "Overlay"},
    {"Подписи", "Labels"}, {"Фиксировать", "Lock"}, {"Вся фуга", "Fit"},
    {"Фуга", "Fugue"}, {"Секвенсор", "Sequencer"}, {"Сетка", "Grid"}, {"Длина", "Length"}, {"Начало с", "Starts on"},
    {"S тема", "S subject"}, {"A ответ", "A answer"}, {"CS противосложение", "CS countersubject"}, {"E эпизод", "E episode"}, {"свободно", "free"},
    {"Сопрано", "Soprano"}, {"Сопрано 1", "Soprano 1"}, {"Сопрано 2", "Soprano 2"}, {"Альт", "Alto"}, {"Тенор", "Tenor"}, {"Бас", "Bass"},
    {"ось симметрии", "axis of symmetry"},
    {"1 дол.", "1 beat"}, {"1 такт.", "1 bar"},
    // ---- settings strip ----
    {"Форма", "Form"}, {"Письмо", "Texture"}, {"Стретто и педаль", "Stretto and pedal"}, {"Крабий канон", "Crab canon"}, {"Изоморфизмы", "Isomorphisms"},
    {"Голоса", "Voices"}, {"Лад", "Key"}, {"Ответ", "Answer"}, {"План", "Plan"}, {"Эпизоды", "Episodes"}, {"Правила", "Rules"}, {"Ритм", "Rhythm"},
    {"Сдвиг", "Offset"}, {"Интервал", "Interval"}, {"Для", "For"}, {"Операции", "Operations"}, {"Точность", "Precision"}, {"Формула", "Formula"},
    {"Тональный", "Tonal"}, {"Реальный", "Real"}, {"Строго", "Strict"}, {"Свободно", "Free"}, {"Хром.", "Chrom."}, {"Диат.", "Diat."}, {"Контур", "Contour"},
    {"Стретто", "Stretto"}, {"Органный пункт", "Pedal point"}, {"Пересчёт сразу", "Auto update"},
    {"Правила…", "Rules…"}, {"Диапазоны…", "Ranges…"}, {"Применить к теме", "Apply to subject"}, {"Сбросить все", "Reset all"},
    {"По умолчанию", "Defaults"}, {"от", "from"}, {"до", "to"},
    {"авто", "auto"}, {"унисон", "unison"}, {"+ квинта", "+ fifth"}, {"+ кварта", "+ fourth"}, {"+ октава", "+ octave"},
    {"− кварта", "− fourth"}, {"− квинта", "− fifth"}, {"− октава", "− octave"}, {"− 2 октавы", "− 2 octaves"},
    {"Разрешить ход на тритон", "Allow tritone leaps"}, {"Наибольший скачок", "Largest leap"},
    // ---- names used by the core ----
    {"мажор", "major"}, {"минор", "minor"}, {"дорийский", "Dorian"}, {"фригийский", "Phrygian"}, {"лидийский", "Lydian"}, {"миксолидийский", "Mixolydian"},
    {"тема", "subject"}, {"ответ", "answer"}, {"противосложение", "countersubject"}, {"эпизод", "episode"}, {"свободный контрапункт", "free counterpoint"},
    {"каденция", "cadence"}, {"педаль", "pedal"}, {"стретто", "stretto"}, {"крабий канон", "crab canon"}, {"зафиксированные ноты", "locked notes"},
    {"зафиксировано", "locked"}, {"доминантовый органный пункт", "dominant pedal point"}, {"CS (к ответу)", "CS (against the answer)"},
    {"Диссонанс на сильной доле", "Dissonance on a strong beat"}, {"Диссонанс без подготовки/разрешения", "Dissonance not prepared or resolved"},
    {"Параллельные квинты/октавы", "Parallel fifths/octaves"}, {"Скрытые квинты/октавы", "Hidden fifths/octaves"}, {"Вводный тон не разрешён", "Unresolved leading tone"},
    {"Недопустимый мелодический ход", "Forbidden melodic interval"}, {"Выход за диапазон", "Out of range"}, {"Перекрещивание голосов", "Voice crossing"}, {"Каденция", "Cadence"},
    {"C-dur: спокойная", "C major: calm"}, {"a-moll: с квинтовым ходом", "A minor: with a leap of a fifth"}, {"d-moll: строгая", "D minor: strict"},
    {"g-moll: моторная", "G minor: motoric"}, {"Хроматическая (a-moll)", "Chromatic (A minor)"}, {"G-dur: танцевальная", "G major: dance-like"},
    {"Дорийская", "Dorian"}, {"Крабий канон: готовая линия", "Crab canon: ready-made line"},
    // ---- help ----
    {"Язык интерфейса: русский или английский. Выбор запоминается для всех проектов.", "Interface language: Russian or English. The choice is remembered for all projects."},
    {"Сочинить фугу по теме с текущими настройками.", "Compose a fugue on the subject with the current settings."},
    {"Следующий вариант: Seed увеличивается на 1, после 100 снова 1.", "Next variant: Seed goes up by 1, and after 100 starts again from 1."},
    {"Воспроизвести фугу внутри плагина. Пробел — пуск и стоп. Когда играет Live, фуга идёт за его транспортом.", "Play the fugue inside the plugin. Space starts and stops. While Live is playing, the fugue follows its transport."},
    {"Воспроизвести только тему и противосложение.", "Play only the subject and the countersubject."},
    {"Остановить звук плагина. Если играет Live, фуга замолчит до следующего пуска Live или нажатия «▶ Фуга».", "Stop the plugin's sound. If Live is playing, the fugue stays silent until Live is started again or “▶ Fugue” is pressed."},
    {"Отменить, Ctrl+Z.", "Undo, Ctrl+Z."}, {"Повторить, Ctrl+Y.", "Redo, Ctrl+Y."},
    {"Открыть и сохранить проект .fugue.json, скопировать JSON, загрузить тему из MIDI.", "Open and save a .fugue.json project, copy the JSON, load a subject from MIDI."},
    {"Сохранить фугу в MIDI-файл: каждый голос на своей дорожке.", "Save the fugue as a MIDI file with each voice on its own track."},
    {"Перетащите отсюда MIDI-файл фуги на дорожку Live или в папку.", "Drag the fugue from here as a MIDI file onto a Live track or into a folder."},
    {"Отдавать ноты фуги наружу: голоса 1–5 в MIDI-каналах 1–5. На другой дорожке Live выберите эту в «MIDI From».", "Send the fugue's notes out: voices 1–5 on MIDI channels 1–5. On another Live track, choose this one in “MIDI From”."},
    {"Следовать за транспортом Live: темп, позиция, цикл.", "Follow Live's transport: tempo, position, loop."},
    {"Такт аранжировки Live, с которого начинается фуга.", "The bar of the Live arrangement where the fugue starts."},
    {"Общая громкость встроенного синтезатора, дБ.", "Master volume of the built-in synthesizer, dB."},
    {"Показать или скрыть полосу настроек.", "Show or hide the settings strip."},
    {"Развернуть секвенсор или вернуть обе панели.", "Maximize the sequencer or bring back both panels."}, {"Развернуть фугу или вернуть обе панели.", "Maximize the fugue or bring back both panels."},
    {"Рисование протягиванием, клавиша B. Без карандаша протягивание выделяет рамкой, двойной щелчок добавляет ноту.", "Draw notes by dragging, key B. With the pencil off, dragging selects with a frame and a double-click adds a note."},
    {"Пошаговый ввод: каждая нота с MIDI-клавиатуры встаёт в конец темы длиной в шаг сетки.", "Step input: each note from the MIDI keyboard is added to the end of the subject, one grid step long."},
    {"Удалить все ноты слоя.", "Delete all notes of the layer."}, {"Готовые темы.", "Ready-made subjects."},
    {"Какой слой редактировать. Без нарисованного противосложения плагин сочинит своё.", "Which layer to edit. If you draw no countersubject, the plugin composes its own."},
    {"Ракоход темы или выделенных нот.", "Retrograde of the subject or the selected notes."}, {"Инверсия относительно первой ноты.", "Inversion around the first note."},
    {"Инверсия, затем ракоход.", "Inversion, then retrograde."},
    {"На полутон вверх. Shift — на октаву.", "Up a semitone. Shift: up an octave."}, {"На полутон вниз. Shift — на октаву.", "Down a semitone. Shift: down an octave."},
    {"Увеличение: все длительности вдвое длиннее.", "Augmentation: all durations twice as long."}, {"Уменьшение: все длительности вдвое короче.", "Diminution: all durations half as long."},
    {"Шаг сетки.", "Grid step."}, {"Длина темы в долях, четыре доли — такт.", "Length of the subject in beats; four beats make a bar."},
    {"Начальная нота темы: вся тема сдвигается вместе с ней.", "First note of the subject: the whole subject moves with it."},
    {"Каждый голос на своей дорожке или все голоса на общей сетке.", "Each voice in its own lane, or all voices on one grid."},
    {"Подписи проведений: S — тема, A — ответ, CS — противосложение, E — эпизод; R, I, T — преобразования.", "Labels of the entries: S subject, A answer, CS countersubject, E episode; R, I, T are transformations."},
    {"Зафиксировать выбранную ноту: она сохранится при пересчёте.", "Lock the selected note so that it survives regeneration."}, {"Показать фугу целиком.", "Show the whole fugue."},
    {"Предупреждения и нарушения. Щелчок по нарушению показывает его место.", "Warnings and violations. Click a violation to see where it is."},
    {"Вставить мелодию из буфера обмена или MIDI-файла. MIDI-файл можно и просто перетащить в окно темы.", "Insert a melody from the clipboard or a MIDI file. You can also just drag a MIDI file into the subject window."},
    {"Записать тему из Live: включите запись и запустите клип на дорожке плагина или играйте на клавиатуре. Закончится сама после такта тишины; можно и нажать ещё раз.", "Record a subject from Live: turn recording on, then launch a clip on the plugin's track or play the keyboard. It ends by itself after a bar of silence, or when you press again."},
    {"Готовая фуга. Щелчок по ноте показывает её источник в теме и формулу, двойной щелчок фиксирует ноту. Ctrl + колесо — масштаб, протягивание — прокрутка, щелчок по линейке — позиция воспроизведения.", "The finished fugue. Click a note to see its source in the subject and its formula, double-click to lock it. Ctrl + wheel zooms, dragging scrolls, a click on the ruler sets the playback position."},
    {"Заглушить голос.", "Mute the voice."}, {"Слушать только голоса с включённым Solo.", "Hear only the voices with Solo on."}, {"Громкость голоса, дБ.", "Volume of the voice, dB."},
    {"Сетка темы. Карандаш: протяните по пустому месту — новая нота. Щелчок выделяет, двойной щелчок удаляет, края меняют длину. Shift — добавить к выделению, правая кнопка — рамка, Ctrl + колесо — масштаб.", "Subject grid. Pencil: drag over an empty spot to draw a note. Click selects, double-click deletes, the edges change the length. Shift adds to the selection, the right button draws a frame, Ctrl + wheel zooms."},
    {"Число голосов фуги.", "Number of voices in the fugue."}, {"Тоника темы.", "Tonic of the subject."}, {"Лад темы.", "Mode of the subject."},
    {"Тональный ответ меняет в начале темы V ступень на I. Реальный — точный перенос на квинту.", "A tonal answer replaces degree V with I at the start of the subject. A real one is an exact transposition by a fifth."},
    {"Проведения средней части: T — тоника, D — доминанта, S — субдоминанта, P — параллельная тональность, DP и SP — её доминанта и субдоминанта. Можно ввести свой ряд через пробел.", "Entries of the middle section: T tonic, D dominant, S subdominant, P relative key, DP and SP its dominant and subdominant. You can type your own series, separated by spaces."},
    {"Длина эпизода между проведениями в тактах, 0 — без эпизодов.", "Length of the episodes between entries in bars; 0 means no episodes."},
    {"Пересчитывать фугу сразу после каждой правки темы и настроек.", "Regenerate the fugue right after every change to the subject or the settings."},
    {"Строго — все жёсткие правила обязательны. Свободно — часть правил превращается в пожелания.", "Strict: all hard rules are mandatory. Free: some of the rules become preferences."},
    {"Включить или выключить отдельные правила контрапункта.", "Turn individual rules of counterpoint on or off."}, {"Диапазоны голосов.", "Ranges of the voices."},
    {"Плотность ритма свободных голосов: 0 — половинные, 100 — почти сплошные шестнадцатые.", "Rhythmic density of the free voices: 0 is half notes, 100 is almost continuous sixteenths."},
    {"Номер варианта от 1 до 100. Один и тот же номер при тех же настройках всегда даёт одну и ту же фугу.", "Variant number from 1 to 100. The same number with the same settings always gives the same fugue."},
    {"Перед заключением тема вступает, не дождавшись конца предыдущего проведения.", "Before the conclusion the subject enters without waiting for the previous entry to end."},
    {"Через сколько долей вступает второй голос стретто. Если сдвиг невозможен без нарушений, берётся ближайший подходящий.", "After how many beats the second stretto voice enters. If the offset is impossible without violations, the nearest suitable one is used."},
    {"Интервал второго голоса стретто.", "Interval of the second stretto voice."}, {"Выдержанный бас на доминанте под последним проведением.", "A bass note held on the dominant under the last entry."},
    {"Вместо фуги — канон из двух голосов: второй играет вашу линию от конца к началу.", "A two-voice canon instead of a fugue: the second voice plays your line from end to beginning."},
    {"Вступление второго голоса в долях. 0 — оба голоса начинают одновременно и идут навстречу.", "Entry of the second voice in beats. With 0 both voices start together and move towards each other."},
    {"Транспозиция второго голоса. «Авто» выбирает вариант с наименьшим числом нарушений.", "Transposition of the second voice. “Auto” picks the variant with the fewest violations."},
    {"Голос или отдельное проведение, которому назначается преобразование темы. Назначение для проведения важнее назначения для голоса.", "The voice or single entry that gets a transformation of the subject. A setting for an entry overrides the one for its voice."},
    {"Ракоход: тема от конца к началу.", "Retrograde: the subject from end to beginning."}, {"Инверсия: интервалы вверх и вниз меняются местами.", "Inversion: rising and falling intervals swap places."},
    {"Транспозиция: полутоны, в диатоническом режиме — ступени лада.", "Transposition in semitones, or in scale degrees in diatonic mode."}, {"Увеличение или уменьшение длительностей.", "Augmentation or diminution of the durations."},
    {"Хроматически — сохраняются полутоны, диатонически — ступени лада, контур — только направление движения.", "Chromatic keeps the semitones, diatonic keeps the scale degrees, contour keeps only the direction of movement."},
    {"Порядок чтения — справа налево.", "Read it from right to left."},
    {"Применить это преобразование к самой теме в секвенсоре.", "Apply this transformation to the subject itself in the sequencer."}, {"Снять преобразования со всех голосов и проведений.", "Remove the transformations from all voices and entries."},
    // ---- menus and file windows ----
    {"Открыть .fugue.json…", "Open .fugue.json…"}, {"Сохранить как .fugue.json…", "Save as .fugue.json…"}, {"Загрузить тему из MIDI…", "Load subject from MIDI…"},
    {"Экспорт фуги в MIDI…", "Export fugue to MIDI…"}, {"Копировать JSON", "Copy JSON"}, {"Вставить JSON", "Paste JSON"},
    {"Тема из MIDI", "Subject from MIDI"}, {"Открыть проект", "Open project"}, {"Экспорт MIDI", "Export MIDI"}, {"Сохранить проект", "Save project"},
    {"Из буфера обмена (Ctrl+V)", "From the clipboard (Ctrl+V)"}, {"Из MIDI-файла…", "From a MIDI file…"},
    // ---- messages of the plugin ----
    {"Нарисуйте тему слева и нажмите «Сгенерировать».", "Draw a subject on the left and press “Generate”."},
    {"Здесь появится фуга.\nНажмите «Сгенерировать».", "The fugue will appear here.\nPress “Generate”."},
    {"Нарисуйте тему: протяните мышью по сетке.\nИли перетащите сюда MIDI-файл, нажмите «Вставить» или выберите готовую в «Примерах».", "Draw a subject: drag the mouse over the grid.\nOr drop a MIDI file here, press “Insert”, or pick a ready-made one in “Examples”."},
    {"Вставить как противосложение", "Insert as countersubject"}, {"Вставить как тему", "Insert as subject"},
    {"Нарушений нет.", "No violations."}, {"Сначала выберите ноту в окне фуги.", "First select a note in the fugue window."}, {"Сначала сгенерируйте фугу.", "Generate a fugue first."},
    {"JSON скопирован в буфер обмена.", "JSON copied to the clipboard."}, {"Проект вставлен из буфера обмена.", "Project pasted from the clipboard."},
    {"Файл слишком большой.", "The file is too large."}, {"Не удалось прочитать файл.", "Could not read the file."}, {"В MIDI-файле нет нот.", "The MIDI file has no notes."},
    {"Не удалось создать временный MIDI-файл.", "Could not create a temporary MIDI file."},
    {"В буфере нет ни MIDI-файла, ни нот текстом. Ноты, скопированные в самом Live, сюда не попадают: нажмите «● Запись» и запустите клип.", "The clipboard holds neither a MIDI file nor notes as text. Notes copied inside Live do not get here: press “● Record” and launch the clip."},
    {"Язык переключён, но запомнить выбор не удалось.", "The language was switched, but the choice could not be saved."},
    {"Неизвестная ошибка генерации.", "Unknown generation error."}, {"Нот для вставки нет.", "There are no notes to insert."},
    {"запись", "recording"}, {"из текста", "from text"}, {"из текста, лишнее пропущено", "from text, the rest skipped"},
    {"Запись включена: запустите клип в Live или играйте на клавиатуре.", "Recording is on: launch a clip in Live or play the keyboard."},
    {"Ничего не записано: на дорожку плагина не пришло ни одной ноты.", "Nothing was recorded: no notes reached the plugin's track."},
    {"Диапазон голоса должен быть не меньше октавы.", "A voice needs a range of at least an octave."},
    {"Зафиксирована: двойной щелчок снимет фиксацию", "Locked: double-click to unlock"},
    {"Фиксация снята: при пересчёте нота может измениться.", "Unlocked: the note may change on regeneration."}, {"Нота зафиксирована и сохранится при пересчёте.", "The note is locked and will survive regeneration."},
    {"Тема заполнена: увеличьте длину, чтобы продолжить пошаговый ввод.", "The subject is full: increase its length to continue step input."},
    {"Преобразование выводит ноты за пределы MIDI-диапазона.", "The transformation moves notes outside the MIDI range."},
    {"Преобразование не выполнено: тема должна длиться от 1 доли до 16 тактов.", "The transformation was not applied: a subject must last from 1 beat to 16 bars."},
    {"Громкость", "Volume"}, {"Следовать за транспортом", "Follow transport"}, {"Начать с такта", "Start at bar"},
    // ---- messages of the core ----
    {"Наложения нот в линии устранены: линия канона одноголосная.", "Overlapping notes in the line were removed: the line of a canon has one voice."},
    {"Линия пуста: нарисуйте хотя бы одну ноту.", "The line is empty: draw at least one note."},
    {"Для этой линии нет партнёра в пределах MIDI-диапазона.", "This line has no partner within the MIDI range."},
    {"Интервал изменён: при заданном нарушений больше.", "The interval was changed: the requested one gives more violations."},
    {"Вместо точного ракохода R взята ракоходная инверсия: она даёт меньше нарушений.", "Retrograde inversion was used instead of the exact retrograde R: it gives fewer violations."},
    {"Наложения нот в теме устранены: тема одноголосная.", "Overlapping notes in the subject were removed: a subject has one voice."},
    {"Ноты за пределами заданной длины темы не использованы.", "Notes beyond the set length of the subject were not used."},
    {"Тема пуста: нарисуйте хотя бы одну ноту.", "The subject is empty: draw at least one note."}, {"Генерация отменена.", "Generation cancelled."},
    {"К этой теме не нашлось обратимого противосложения: голоса заполнены свободным контрапунктом.", "No invertible countersubject was found for this subject: the voices are filled with free counterpoint."},
    {"Нарисованное противосложение не прошло проверку правил в части проведений и там заменено свободным контрапунктом.", "The countersubject you drew breaks the rules in some entries and was replaced there with free counterpoint."},
    {"Стретто пропущено: тема не сочетается сама с собой без нарушений ни при одном сдвиге вступления.", "Stretto skipped: the subject does not combine with itself without violations at any offset."},
    {"Органный пункт не удалось разместить без нарушений.", "The pedal point could not be placed without violations."},
    {"Каденцию не удалось построить в заданных диапазонах голосов.", "The cadence could not be built within the given voice ranges."},
    {"Число голосов должно быть от 2 до 5.", "The number of voices must be from 2 to 5."},
    {"нет заключительного хода V–I в басу", "the bass has no final V–I progression"},
    {"План проведений: не больше 8 проведений.", "Entry plan: no more than 8 entries."},
    {"Слишком длинный текст.", "The text is too long."}, {"Слишком длинная мелодия.", "The melody is too long."}, {"В тексте нет нот.", "The text has no notes."},
    {"MIDI-файл повреждён: неожиданный конец данных", "Damaged MIDI file: unexpected end of data"}, {"MIDI-файл повреждён: неверная длина", "Damaged MIDI file: wrong length"},
    {"MIDI-файл повреждён: неверный размер блока", "Damaged MIDI file: wrong chunk size"}, {"MIDI-файл повреждён: неверный заголовок", "Damaged MIDI file: wrong header"},
    {"MIDI-файл повреждён: нет статусного байта", "Damaged MIDI file: missing status byte"}, {"Это не MIDI-файл", "This is not a MIDI file"},
    {"MIDI-файлы с SMPTE-временем не поддерживаются", "MIDI files with SMPTE time are not supported"}, {"MIDI-файл слишком длинный", "The MIDI file is too long"},
    {"Диапазон голоса должен быть не меньше октавы", "A voice needs a range of at least an octave"}, {"Число диапазонов не совпадает с числом голосов", "The number of ranges does not match the number of voices"},
    {"Модуль ссылается на несуществующий голос", "A module refers to a voice that does not exist"}, {"В файле нет раздела «project»", "The file has no “project” section"},
    {"Это не файл FugueForge: нет поля format = \"fugueforge\"", "This is not a FugueForge file: there is no field format = \"fugueforge\""},
    {"документ", "document"}, {"целое число", "an integer"}, {"число", "a number"}, {"true или false", "true or false"}, {"строка", "a string"}, {"массив", "an array"}, {"объект", "an object"},
    {"неполная последовательность \\u", "incomplete \\u sequence"}, {"неверная последовательность \\u", "invalid \\u sequence"}, {"незакрытая строка", "unterminated string"},
    {"неполная суррогатная пара", "incomplete surrogate pair"}, {"неверная суррогатная пара", "invalid surrogate pair"}, {"неизвестное экранирование", "unknown escape sequence"},
    {"слишком глубокая вложенность", "nesting is too deep"}, {"неожиданный конец файла", "unexpected end of file"}, {"неожиданный символ", "unexpected character"},
    {"неверное число", "invalid number"}, {"лишние данные после конца документа", "extra data after the end of the document"},

    // ---- templates ----
    {"Готово за {} мс · seed {} · нарушений: {}", "Done in {} ms · seed {} · violations: {}"},
    {"Противосложение вставлено: {}, нот: {}.{}", "Countersubject inserted: {}, notes: {}.{}"},
    {"Тема вставлена: {}, нот: {}.{}", "Subject inserted: {}, notes: {}.{}"},
    {" Повторы клипа отброшены.{}", " Repeats of the clip were dropped.{}"},
    {" Тональность определена как {} — если неверно, поправьте «Лад».{}", " The key was detected as {}; if that is wrong, correct “Key”.{}"},
    {" Оставлен верхний голос, не длиннее 16 тактов.{}", " Only the top voice was kept, up to 16 bars.{}"},
    {"Идёт запись, нот: {}. Закончится сама после такта тишины, или нажмите «Запись» ещё раз.", "Recording, notes: {}. It ends by itself after a bar of silence, or press “Record” again."},
    {"Состояние проекта не прочитано: {}", "The project state could not be read: {}"},
    {"Открыт файл {=}", "Opened {=}"}, {"Сохранено: {=}", "Saved: {=}"}, {"Не удалось записать файл: {=}", "Could not write the file: {=}"},
    {"В буфере текст, который не похож на ноты. {}\nНоты, скопированные в самом Live, сюда не попадают: нажмите «● Запись» и запустите клип.", "The text in the clipboard does not look like notes. {}\nNotes copied inside Live do not get here: press “● Record” and launch the clip."},
    {"Не понимаю «{=}». Пишите ноты так: C4 D4/8 F#4/4. r/8", "Cannot read “{=}”. Write notes like this: C4 D4/8 F#4/4. r/8"},
    {"Сдвиг вступления изменён на {} дол.: при заданном нарушений больше.", "The entry offset was changed to {} beats: the requested one gives more violations."},
    {"Эта линия не образует чистого крабьего канона: у лучшего варианта нарушений правил — {}. Исправьте отмеченные места линии.", "This line does not form a clean crab canon: rule violations in the best variant: {}. Correct the marked places in the line."},
    {"Диапазон голоса {} расширен до {}: иначе тема не помещается ни в одной октаве.", "The range of voice {} was extended to {}: otherwise the subject does not fit in any octave."},
    {"Ослаблено правило «Диапазон»: проведение {} не помещается в диапазон голоса {} ни в одной октаве.", "The “Range” rule was relaxed: entry {} does not fit the range of voice {} in any octave."},
    {"Проведение {} ({}) перенесено по октавам в диапазон голоса {}.", "Entry {} ({}) was moved by octaves into the range of voice {}."},
    {"Стретто со сдвигом {} дол. невозможно без нарушений; взят ближайший подходящий сдвиг: {} дол.", "Stretto with an offset of {} beats is impossible without violations; the nearest suitable offset was used: {} beats."},
    {"Зафиксированные ноты сохранены, хотя могут спорить с правилами: {}.", "Locked notes were kept although they may conflict with the rules: {}."},
    {"Зафиксированные ноты попали на проведения темы нового плана или до вступления голоса и пропущены: {}.", "Locked notes that fell on subject entries of the new plan or before the voice enters were skipped: {}."},
    {"мотив темы с доли {}, сдвиг на {} ступ.", "motif of the subject from beat {}, shifted by {} degrees"},
    {"План проведений: неизвестное обозначение «{=}». Допустимы T, D, S, P, DP, SP.", "Entry plan: unknown symbol “{=}”. Allowed: T, D, S, P, DP, SP."},
    {"Неверная запись преобразования: «{=}»", "Invalid transformation: “{=}”"},
    {"Поле «{}»: ожидается {}", "Field “{}”: expected {}"}, {"Поле «{=}»: значение {} вне диапазона {}…{}", "Field “{=}”: value {} is outside the range {}…{}"},
    {"Поле «{=}»: слишком много нот", "Field “{=}”: too many notes"}, {"В ноте нет обязательного поля «{=}»", "A note lacks the required field “{=}”"},
    {"Ошибка JSON (строка {}, позиция {}): {}", "JSON error (line {}, column {}): {}"}, {"ожидается «{=}»", "expected “{=}”"},
    {"Неизвестный лад «{=}»", "Unknown mode “{=}”"}, {"Поддерживается только ppq = {}", "Only ppq = {} is supported"}, {"Неизвестный тип ответа «{=}»", "Unknown answer type “{=}”"},
    {"Неизвестный тип модуля «{=}»", "Unknown module type “{=}”"},
    {"Файл создан более новой версией плагина (схема {}, поддерживается до {})", "The file was made by a newer version of the plugin (schema {}, supported up to {})"},
    {"ход {} в голосе {}", "{} in voice {}"}, {"диссонанс: {} и {}", "dissonance: {} and {}"},
    {"параллельные квинты: голоса {} и {}", "parallel fifths: voices {} and {}"}, {"параллельные октавы: голоса {} и {}", "parallel octaves: voices {} and {}"},
    {"скрытая квинта: голоса {} и {}", "hidden fifth: voices {} and {}"}, {"скрытая октава: голоса {} и {}", "hidden octave: voices {} and {}"},
    {"вводный тон {} в голосе {} не идёт вверх", "leading tone {} in voice {} does not rise"},
    {"{} выходит за диапазон", "{} is out of range"}, {"{} ниже, чем {}", "{} is below {}"},
    {"Проведение {}: голос {}, такт {} ({})", "Entry {}: voice {}, bar {} ({})"}, {"Голос {} — все проведения", "Voice {}: all entries"},
    {"Голос {}: громкость", "Voice {}: Volume"}, {"Голос {}: Mute", "Voice {}: Mute"}, {"Голос {}: Solo", "Voice {}: Solo"},
    {"{}, такт {}, длина {} дол.", "{}, bar {}, length {} beats"}, {"Нота темы №{}", "Subject note No. {}"},
    {"с такта {}", "from bar {}"}, {"Голос {}", "Voice {}"}, {"голос {}", "voice {}"},
    {"{} полутонов", "{} semitones"}, {"{} дол.", "{} beats"}, {"{} такт.", "{} bars"}, {"{} тик.", "{} ticks"}, {"{} дБ", "{} dB"},
    {"{} диат.", "{} diat."}, {"{} контур", "{} contour"},
    {"{} мажор", "{} major"}, {"{} минор", "{} minor"}, {"{} дорийский", "{} Dorian"}, {"{} фригийский", "{} Phrygian"}, {"{} лидийский", "{} Lydian"}, {"{} миксолидийский", "{} Mixolydian"},
};

namespace {
struct Template {
    std::vector<std::string> ru, en;        // literal text around the parts
    std::vector<bool> raw;
};
struct Table {
    std::unordered_map<std::string, const char*> exact;
    std::vector<Template> templates;
    Table() {
        for (auto& e : kEntries) {
            const std::string s = e.ru;
            if (s.find("{}") == std::string::npos && s.find("{=}") == std::string::npos) { exact.emplace(s, e.en); continue; }
            Template t;
            t.ru = split(s, &t.raw);
            t.en = split(e.en, nullptr);
            if (t.ru.size() == t.en.size()) templates.push_back(std::move(t));
        }
    }
    static std::vector<std::string> split(const std::string& s, std::vector<bool>* raw) {
        std::vector<std::string> out(1);
        for (size_t i = 0; i < s.size();) {
            const bool part = s.compare(i, 2, "{}") == 0, copy = s.compare(i, 3, "{=}") == 0;
            if (!part && !copy) { out.back() += s[i++]; continue; }
            if (raw) raw->push_back(copy);
            out.emplace_back();
            i += copy ? 3 : 2;
        }
        return out;
    }
};
bool match(const Template& t, const std::string& s, std::vector<std::string>& parts) {
    parts.clear();
    if (s.compare(0, t.ru[0].size(), t.ru[0]) != 0) return false;
    size_t at = t.ru[0].size();
    for (size_t i = 1; i < t.ru.size(); ++i) {
        const auto& next = t.ru[i];
        size_t end;
        if (i + 1 == t.ru.size()) {
            if (s.size() < at + next.size() || s.compare(s.size() - next.size(), next.size(), next) != 0) return false;
            end = s.size() - next.size();
        }
        else if (end = s.find(next, at); end == std::string::npos) return false;
        parts.push_back(s.substr(at, end - at));
        at = end + next.size();
    }
    return true;
}
bool hasCyrillic(const std::string& s) { return s.find_first_of("\xD0\xD1") != std::string::npos; }
std::string translate(const std::string& s, int depth) {
    static const Table table;
    if (depth > 6 || !hasCyrillic(s)) return s;
    if (auto it = table.exact.find(s); it != table.exact.end()) return it->second;
    std::vector<std::string> parts;
    for (auto& t : table.templates) if (match(t, s, parts)) {
        std::string out = t.en[0];
        for (size_t i = 0; i < parts.size(); ++i) out += (t.raw[i] ? parts[i] : translate(parts[i], depth + 1)) + t.en[i + 1];
        return out;
    }
    return s;
}
}
std::string toEnglish(const std::string& russian) { return translate(russian, 0); }
}
