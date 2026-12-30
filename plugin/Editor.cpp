#include "Editor.h"
#include "ClipboardFile.h"
#include "Melody.h"
using namespace juce;
using namespace fugue;

void FugueEditor::DragHandle::paint(Graphics& g) {
    const bool on = owner.proc.current().result != nullptr;
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(isMouseOver() && on ? style::header.brighter(0.12f) : style::header); g.fillRoundedRectangle(r, 2.0f);
    g.setColour(style::line); g.drawRoundedRectangle(r, 2.0f, 1.0f);
    g.setColour(on ? style::blue : style::dim.withAlpha(0.5f));
    for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x) g.fillRect(6 + x * 4, 5 + y * 4, 2, 2);
    g.setFont(style::font()); g.drawText(tr("Тащите MIDI"), getLocalBounds().withTrimmedLeft(17), Justification::centredLeft, true);
}
void FugueEditor::DragHandle::mouseDrag(const MouseEvent& e) {
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = owner.writeMidiForDrag();
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
}
void FugueEditor::Divider::mouseDrag(const MouseEvent& e) {
    owner.ratio = jlimit(0.2, 0.75, e.getEventRelativeTo(&owner).position.x / (double) owner.getWidth());
    owner.resized();
}

FugueEditor::FugueEditor(FugueProcessor& p) : AudioProcessorEditor(p), roll(p), view(p), strip(p), proc(p) {
    setLookAndFeel(&look);
    setWantsKeyboardFocus(true);
    for (auto* c : std::initializer_list<Component*>{&roll, &view, &divider, &generate, &again, &playFugue, &playTheme, &stopButton, &undoButton, &redoButton, &fileButton,
             &exportButton, &dragHandle, &midiOut, &follow, &stripButton, &language, &gain, &startBar, &themeMax, &fugueMax, &pencil, &step, &clear, &demos, &insert, &record, &layer, &opR, &opI, &opRI, &tUp, &tDown,
             &slower, &faster, &grid, &length, &firstNote, &layout, &labels, &lock, &fit, &issues, &stripView}) addAndMakeVisible(c);
    stripView.setViewedComponent(&strip, false);
    stripView.setScrollBarsShown(false, true);
    stripView.setScrollBarThickness(8);

    help(language, "Язык интерфейса: русский или английский. Выбор запоминается для всех проектов.");
    help(generate, "Сочинить фугу по теме с текущими настройками.");
    help(again, "Следующий вариант: Seed увеличивается на 1, после 100 снова 1.");
    help(playFugue, "Воспроизвести фугу внутри плагина. Пробел — пуск и стоп. Когда играет Live, фуга идёт за его транспортом.");
    help(playTheme, "Воспроизвести только тему и противосложение.");
    help(stopButton, "Остановить звук плагина. Если играет Live, фуга замолчит до следующего пуска Live или нажатия «▶ Фуга».");
    help(undoButton, "Отменить, Ctrl+Z."); help(redoButton, "Повторить, Ctrl+Y.");
    help(fileButton, "Открыть и сохранить проект .fugue.json, скопировать JSON, загрузить тему из MIDI.");
    help(exportButton, "Сохранить фугу в MIDI-файл: каждый голос на своей дорожке.");
    help(dragHandle, "Перетащите отсюда MIDI-файл фуги на дорожку Live или в папку.");
    help(midiOut, "Отдавать ноты фуги наружу: голоса 1–5 в MIDI-каналах 1–5. На другой дорожке Live выберите эту в «MIDI From».");
    help(follow, "Следовать за транспортом Live: темп, позиция, цикл.");
    help(startBar, "Такт аранжировки Live, с которого начинается фуга.");
    help(gain, "Общая громкость встроенного синтезатора, дБ.");
    help(stripButton, "Показать или скрыть полосу настроек.");
    help(themeMax, "Развернуть секвенсор или вернуть обе панели."); help(fugueMax, "Развернуть фугу или вернуть обе панели.");
    help(pencil, "Рисование протягиванием, клавиша B. Без карандаша протягивание выделяет рамкой, двойной щелчок добавляет ноту.");
    help(step, "Пошаговый ввод: каждая нота с MIDI-клавиатуры встаёт в конец темы длиной в шаг сетки.");
    help(clear, "Удалить все ноты слоя."); help(demos, "Готовые темы.");
    help(layer, "Какой слой редактировать. Без нарисованного противосложения плагин сочинит своё.");
    help(opR, "Ракоход темы или выделенных нот."); help(opI, "Инверсия относительно первой ноты."); help(opRI, "Инверсия, затем ракоход.");
    help(tUp, "На полутон вверх. Shift — на октаву."); help(tDown, "На полутон вниз. Shift — на октаву.");
    help(slower, "Увеличение: все длительности вдвое длиннее."); help(faster, "Уменьшение: все длительности вдвое короче.");
    help(grid, "Шаг сетки."); help(length, "Длина темы в долях, четыре доли — такт."); help(firstNote, "Начальная нота темы: вся тема сдвигается вместе с ней.");
    help(layout, "Каждый голос на своей дорожке или все голоса на общей сетке.");
    help(labels, "Подписи проведений: S — тема, A — ответ, CS — противосложение, E — эпизод; R, I, T — преобразования.");
    help(lock, "Зафиксировать выбранную ноту: она сохранится при пересчёте."); help(fit, "Показать фугу целиком.");
    help(issues, "Предупреждения и нарушения. Щелчок по нарушению показывает его место.");

    generate.setToggleState(true, dontSendNotification);
    generate.onClick = [this] { generate.setToggleState(true, dontSendNotification); proc.requestGenerate(); };
    again.onClick = [this] {
        const auto seed = proc.current().project->settings.seed;
        const bool ready = proc.autoRegenerate && proc.current().result;
        proc.edit([&](Project& x) { x.settings.seed = seed >= ControlStrip::kSeeds || seed < 1 ? 1 : seed + 1; });
        if (!ready) proc.requestGenerate();
    };
    playFugue.onClick = [this] { if (!proc.current().result) { proc.requestGenerate(); return; } proc.togglePlay(false); };
    playTheme.onClick = [this] { proc.togglePlay(true); };
    stopButton.onClick = [this] { proc.stop(); };
    undoButton.onClick = [this] { proc.undo(); };
    redoButton.onClick = [this] { proc.redo(); };
    fileButton.onClick = [this] { fileMenu(); };
    exportButton.onClick = [this] { saveFile(true); };
    midiOut.setClickingTogglesState(true); follow.setClickingTogglesState(true);
    midiOut.getProperties().set("tint", (int64) style::blue.getARGB()); follow.getProperties().set("tint", (int64) style::blue.getARGB());
    midiOutLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.params, "midiOut", midiOut);
    followLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.params, "follow", follow);
    gainLink = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.params, "gain", gain);
    startLink = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.params, "startBar", startBar);
    gain.textFromValueFunction = [](double v) { return tr((v <= -59.9 ? ru("−∞") : String(v, 1)) + ru(" дБ")); };
    startBar.textFromValueFunction = [](double v) { return tr(ru("с такта ") + String((int) v)); };
    gain.updateText(); startBar.updateText();
    for (auto* b : language.buttons) b->getProperties().set("tint", (int64) style::dim.getARGB());      // quieter than the working controls
    language.onPick = [this](int i) {
        const bool saved = chooseLanguage(i == 1 ? Lang::En : Lang::Ru);
        applyLanguage();
        if (!saved) proc.say(ru("Язык переключён, но запомнить выбор не удалось."), true);
    };
    stripButton.setClickingTogglesState(true); stripButton.setToggleState(true, dontSendNotification);
    stripButton.onClick = [this] { stripOpen = stripButton.getToggleState(); resized(); repaint(); };
    themeMax.onClick = [this] { setSplit(split == Split::Theme ? Split::Both : Split::Theme); };
    fugueMax.onClick = [this] { setSplit(split == Split::Fugue ? Split::Both : Split::Fugue); };
    pencil.setClickingTogglesState(true); pencil.setToggleState(true, dontSendNotification);
    pencil.onClick = [this] { roll.pencil = pencil.getToggleState(); };
    step.setClickingTogglesState(true); step.onClick = [this] { roll.stepInput = step.getToggleState(); };
    clear.onClick = [this] { proc.edit([this](Project& x) { (roll.editCounter ? x.countersubject : x.subject).clear(); }, roll.editCounter); };
    help(insert, "Вставить мелодию из буфера обмена или MIDI-файла. MIDI-файл можно и просто перетащить в окно темы.");
    help(record, "Записать тему из Live: включите запись и запустите клип на дорожке плагина или играйте на клавиатуре. Закончится сама после такта тишины; можно и нажать ещё раз.");
    record.getProperties().set("tint", (int64) style::bad.getARGB());
    record.onClick = [this] { if (proc.isRecording()) proc.finishRecording(); else proc.startRecording(roll.editCounter); };
    insert.onClick = [this] { insertMenu(); };
    clipboardFile = midiFileInClipboard;
    roll.onPaste = [this] { pasteMelody(); };
    roll.onCopy = [this](const Notes& n) { writeClipboard(ru(notesToClipboard(n))); };
    demos.onClick = [this] { demoMenu(); };
    layer.onPick = [this](int i) { roll.editCounter = i == 1; roll.repaint(); };
    auto op = [](std::vector<Op> o) { return Transformation{std::move(o)}; };
    opR.onClick = [this, op] { quick(op({{OpKind::R}})); };
    opI.onClick = [this, op] { quick(op({{OpKind::I}})); };
    opRI.onClick = [this, op] { quick(op({{OpKind::I}, {OpKind::R}})); };
    tUp.onClick = [this, op] { quick(op({{OpKind::T, ModifierKeys::currentModifiers.isShiftDown() ? 12 : 1, 1}})); };
    tDown.onClick = [this, op] { quick(op({{OpKind::T, ModifierKeys::currentModifiers.isShiftDown() ? -12 : -1, 1}})); };
    slower.onClick = [this, op] { quick(op({{OpKind::Scale, 2, 1}})); };
    faster.onClick = [this, op] { quick(op({{OpKind::Scale, 1, 2}})); };
    for (auto& g : std::initializer_list<std::pair<const char*, int>>{{"1/4", 480}, {"1/8", 240}, {"1/8T", 160}, {"1/16", 120}, {"1/16T", 80}, {"1/32", 60}}) grid.addItem(g.first, g.second);
    grid.onChange = [this] { proc.edit([this](Project& x) { x.grid = grid.getSelectedId(); }, false); };
    length.onValueChange = [this] { proc.edit([this](Project& x) { x.subjectLength = (int) length.getValue() * kPpq; }, true, "length"); };
    length.textFromValueFunction = [](double v) { return tr(String((int) v) + ru(" дол.")); };
    firstNote.textFromValueFunction = [](double v) { return ru(pitchName((int) v)); };
    firstNote.onValueChange = [this] {
        const int to = (int) firstNote.getValue();
        proc.edit([&](Project& x) {
            if (x.subject.empty()) return;
            const int d = to - x.subject.front().pitch;
            for (auto& n : x.subject) if (n.pitch + d < 0 || n.pitch + d > 127) return;
            for (auto& n : x.subject) n.pitch += d;
        }, true, "first");
    };
    length.updateText(); firstNote.updateText();
    length.setDoubleClickReturnValue(true, Project{}.subjectLength / (double) kPpq);
    firstNote.setDoubleClickReturnValue(true, 60);
    for (auto* b : {&length, &firstNote}) b->onDragStart = [this] { proc.endGesture(); };
    layout.onPick = [this](int i) { view.overlay = i == 1; view.repaint(); repaint(fugueTitle); repaint(); };
    labels.setClickingTogglesState(true); labels.setToggleState(true, dontSendNotification);
    labels.onClick = [this] { view.labels = labels.getToggleState(); view.repaint(); };
    lock.onClick = [this] { if (!view.toggleLock()) proc.say(ru("Сначала выберите ноту в окне фуги.")); };
    fit.onClick = [this] { view.zoomToFit(); };
    issues.setModel(this); issues.setRowHeight(18);
    view.onThemeNote = [this](int i) { roll.highlight = i; roll.repaint(); };
    roll.onViewChange = [this] { pencil.setToggleState(roll.pencil, dontSendNotification); };
    strip.onApplyToTheme = [this](const Transformation& t) { quick(t); };
    // Buttons must not steal the space bar and the arrows from the editor.
    for (auto* c : getChildren()) if (dynamic_cast<TextButton*>(c)) { c->setWantsKeyboardFocus(false); c->setMouseClickGrabsKeyboardFocus(false); }
    for (auto* s : {&layer, &layout, &language}) for (auto* b : s->buttons) { b->setWantsKeyboardFocus(false); b->setMouseClickGrabsKeyboardFocus(false); }

    proc.addChangeListener(this);
    setResizable(true, true);
    setResizeLimits(980, 560, 3840, 2160);
    setSize(1232, 760);
    applyLanguage();
    startTimerHz(30);
}
FugueEditor::~FugueEditor() {
    stopTimer();
    proc.removeChangeListener(this);
    issues.setModel(nullptr);
    if (dragFolder.isDirectory()) dragFolder.deleteRecursively();       // our own temporary folder
    setLookAndFeel(nullptr);
}
void FugueEditor::applyLanguage() {
    shownLang = lang();
    language.set(shownLang == Lang::En ? 1 : 0);
    retranslate(*this);
    strip.languageChanged();
    modelChanged();
}
void FugueEditor::setSplit(Split s) { split = s; resized(); repaint(); }
void FugueEditor::quick(const Transformation& t) { roll.transformSelection([&](const Notes& n, TransformContext& c) { return apply(t, n, c); }); }

void FugueEditor::resized() {
    auto r = getLocalBounds();
    topArea = r.removeFromTop(30);
    auto t = topArea.reduced(6, 5);
    showName = getWidth() >= 1170;                              // a narrow window gives the place of the name to the buttons
    t.removeFromLeft(showName ? 84 : 22);
    const double squeeze = jmin(1.0, getWidth() / 1108.0);      // without the name the top bar needs 1108 px at full size
    auto put = [](Rectangle<int>& row, Component& c, int w, int gap = 3) { c.setBounds(row.removeFromLeft(w)); row.removeFromLeft(gap); };
    auto putT = [&](Component& c, int w, int gap = 3) { put(t, c, (int) (w * squeeze), gap); };
    putT(generate, 100); putT(again, 116, 10);
    putT(playFugue, 60); putT(playTheme, 60); putT(stopButton, 56, 10);
    putT(undoButton, 24); putT(redoButton, 24, 10);
    putT(fileButton, 44); putT(exportButton, 98); putT(dragHandle, 92, 10);
    auto right = t;
    auto putR = [&](Component& c, int w, int gap = 3) { w = (int) (w * squeeze); c.setBounds(right.removeFromRight(w)); right.removeFromRight(gap); };
    putR(language, 66, 6); putR(gain, 62, 6); putR(midiOut, 62, 6); putR(startBar, 76); putR(follow, 48);

    infoArea = r.removeFromBottom(22);
    auto info = infoArea.reduced(4, 2);
    stripButton.setBounds(info.removeFromRight(76));
    if (stripOpen) {
        const int h = ControlStrip::kHeight + (r.getWidth() - 8 < ControlStrip::kWidth ? 9 : 0);
        stripView.setBounds(r.removeFromBottom(h + 4).withTrimmedTop(4).reduced(4, 0));
    }
    stripView.setVisible(stripOpen);

    const int x = split == Split::Theme ? r.getWidth() : split == Split::Fugue ? 0 : jlimit(430, r.getWidth() - 430, (int) (r.getWidth() * ratio));
    auto left = r.removeFromLeft(x);
    const bool showL = split != Split::Fugue, showR = split != Split::Theme;
    for (auto* c : std::initializer_list<Component*>{&roll, &themeMax, &pencil, &step, &clear, &demos, &insert, &record, &layer, &opR, &opI, &opRI, &tUp, &tDown, &slower, &faster, &grid, &length, &firstNote}) c->setVisible(showL);
    for (auto* c : std::initializer_list<Component*>{&view, &fugueMax, &layout, &labels, &lock, &fit, &issues}) c->setVisible(showR);
    divider.setVisible(split == Split::Both);
    themeTitle = fugueTitle = {};
    if (showL) {
        left.removeFromLeft(4);
        themeTitle = left.removeFromTop(24);
        auto row = themeTitle.reduced(4, 2);
        themeMax.setBounds(row.removeFromRight(22)); row.removeFromRight(6);
        demos.setBounds(row.removeFromRight(66)); row.removeFromRight(3);
        clear.setBounds(row.removeFromRight(66)); row.removeFromRight(3);
        row.removeFromLeft(78);
        layer.setBounds(row.removeFromLeft(jmin(170, row.getWidth())));
        auto tools = left.removeFromTop(24).reduced(4, 2);
        const int w = tools.getWidth();
        std::vector<std::pair<Component*, int>> items{{&pencil, 62}, {&step, 66}, {&insert, 62}, {&record, 64}, {&opR, 24}, {&opI, 24}, {&opRI, 32}, {&tDown, 28}, {&tUp, 28}, {&slower, 28}, {&faster, 28}};
        auto second = left.removeFromBottom(24).reduced(4, 2);
        int total = 0;
        for (auto& i : items) total += i.second + 3;
        const double k = jmin(1.0, w / (double) total);
        for (auto& i : items) put(tools, *i.first, (int) (i.second * k));
        second.removeFromLeft(38); put(second, grid, 62, 8); second.removeFromLeft(40); put(second, length, 60, 8); second.removeFromLeft(62); put(second, firstNote, 50);
        roll.setBounds(left);
    }
    if (split == Split::Both) divider.setBounds(r.removeFromLeft(5));
    if (showR) {
        r.removeFromRight(4);
        fugueTitle = r.removeFromTop(24);
        auto row = fugueTitle.reduced(4, 2);
        fugueMax.setBounds(row.removeFromRight(22)); row.removeFromRight(6);
        layout.setBounds(row.removeFromRight(130)); row.removeFromRight(6);
        labels.setBounds(row.removeFromRight(66)); row.removeFromRight(3);
        lock.setBounds(row.removeFromRight(84)); row.removeFromRight(3);
        fit.setBounds(row.removeFromRight(66));
        r.removeFromTop(24);        // legend
        issues.setBounds(r.removeFromBottom(58).withTrimmedTop(4));
        view.setBounds(r);
    }
}

void FugueEditor::drawLegend(Graphics& g, Rectangle<int> r) {
    using K = ModuleKind;
    g.setFont(style::font(10.5f));
    auto item = [&](Colour c, const String& s) {
        const int w = 14 + (int) std::ceil(GlyphArrangement::getStringWidth(g.getCurrentFont(), s)) + 10;
        if (r.getWidth() < w) return;
        auto a = r.removeFromLeft(w);
        g.setColour(c); g.fillRect(a.removeFromLeft(9).withSizeKeepingCentre(9, 9));
        g.setColour(style::dim); g.drawText(s, a.withTrimmedLeft(5), Justification::centredLeft, false);
    };
    if (view.overlay) { for (int v = 0; v < proc.current().project->settings.voices; ++v) item(style::voiceColour(v), tr(ru("Голос ") + String(v + 1))); return; }
    item(style::moduleColour(K::Subject), tr("S тема")); item(style::moduleColour(K::Answer), tr("A ответ")); item(style::moduleColour(K::Countersubject), tr("CS противосложение"));
    item(style::moduleColour(K::Episode), tr("E эпизод")); item(style::moduleColour(K::Free), tr("свободно")); item(style::moduleColour(K::Stretto), tr("стретто"));
    item(style::moduleColour(K::Pedal), tr("педаль")); item(style::moduleColour(K::Cadence), tr("каденция"));
}
void FugueEditor::paint(Graphics& g) {
    g.fillAll(style::back);
    g.setColour(style::header); g.fillRect(topArea);
    g.setColour(proc.sounding ? style::accent : style::dim); g.fillEllipse(9, (float) topArea.getCentreY() - 4, 8, 8);
    g.setColour(style::text); g.setFont(style::font(12.0f, true)); if (showName) g.drawText("FugueForge", 22, 0, 74, topArea.getBottom(), Justification::centredLeft, false);
    for (int i = 0; i < 2; ++i) {
        auto t = i ? fugueTitle : themeTitle;
        if (t.isEmpty()) continue;
        g.setColour(style::panel); g.fillRect(t.withHeight(48));
        g.setColour(style::text); g.setFont(style::font(11.5f, true)); g.drawText(i ? tr("Фуга") : tr("Секвенсор"), t.withTrimmedLeft(8), Justification::centredLeft, false);
        if (i) drawLegend(g, Rectangle<int>(t.getX() + 8, t.getBottom(), t.getWidth() - 12, 22));
        else {
            auto b = Rectangle<int>(t.getX(), roll.getBottom(), t.getWidth(), 24);
            g.setColour(style::panel); g.fillRect(b);
            g.setColour(style::dim); g.setFont(style::font(11.0f));
            g.drawText(tr("Сетка"), grid.getBounds().translated(-38, 0).withWidth(38), Justification::centredLeft, false);
            g.drawText(tr("Длина"), length.getBounds().translated(-40, 0).withWidth(38), Justification::centredLeft, false);
            g.drawText(tr("Начало с"), firstNote.getBounds().translated(-60, 0).withWidth(58), Justification::centredLeft, false);
        }
    }
    g.setColour(style::panel); g.fillRect(infoArea);
    auto r = infoArea.reduced(8, 0).withTrimmedRight(80);
    const bool showHelp = infoText.isNotEmpty();
    g.setColour(showHelp ? style::dim : proc.statusIsError ? style::bad : style::text);
    g.setFont(style::font(11.5f));
    g.drawFittedText(showHelp ? infoText : tr(proc.status), r, Justification::centredLeft, 1, 0.75f);
}

void FugueEditor::modelChanged() {
    auto s = proc.current();
    roll.modelChanged();
    if (shownMelody != proc.melodyVersion) { shownMelody = proc.melodyVersion; roll.notice.clear(); roll.zoomToFit(); }
    record.setToggleState(proc.isRecording(), dontSendNotification);
    view.modelChanged(); strip.modelChanged();
    undoButton.setEnabled(proc.canUndo()); redoButton.setEnabled(proc.canRedo());
    const bool has = s.result != nullptr;
    exportButton.setEnabled(has); lock.setEnabled(has); fit.setEnabled(has); again.setEnabled(!s.project->settings.crabMode);
    grid.setSelectedId(s.project->grid, dontSendNotification);
    if (grid.getSelectedId() != s.project->grid) grid.setText(tr(String(s.project->grid) + ru(" тик.")), dontSendNotification);
    length.set(s.project->subjectLength / (double) kPpq);
    firstNote.setEnabled(!s.project->subject.empty());
    if (!s.project->subject.empty()) firstNote.set(s.project->subject.front().pitch);
    generate.setButtonText(proc.isGenerating() ? tr("Сочиняю…") : tr("Сгенерировать"));
    issueText.clear(); numViolations = 0;
    if (has) {
        numViolations = (int) s.result->violations.size();
        for (auto& v : s.result->violations) issueText.add(style::beatText(v.tick) + "   " + tr(ruleNameRu(v.rule)) + ": " + tr(v.text));
        for (auto& w : s.result->warnings) issueText.add(tr(w));
        if (issueText.isEmpty()) issueText.add(tr("Нарушений нет."));
    }
    issues.updateContent();
    issues.repaint();
    dragHandle.repaint();
    repaint();
}
void FugueEditor::paintListBoxItem(int row, Graphics& g, int w, int h, bool) {
    if (row >= issueText.size()) return;
    const bool bad = row < numViolations;
    g.setColour(bad ? style::bad : style::dim); g.fillEllipse(8, (float) h / 2 - 3, 6, 6);
    g.setColour(bad ? style::text : style::dim); g.setFont(style::font(11.0f)); g.drawFittedText(issueText[row], 20, 0, w - 24, h, Justification::centredLeft, 1, 0.75f);
}
void FugueEditor::listBoxItemClicked(int row, const MouseEvent&) {
    auto r = proc.current().result;
    if (r && row < (int) r->violations.size()) view.focusViolation(r->violations[(size_t) row]);
}

void FugueEditor::timerCallback() {
    if (shownLang != lang()) applyLanguage();        // switched in another instance of the plugin
    if (roll.notice.isNotEmpty() && Time::getMillisecondCounter() > noticeUntil) { roll.notice.clear(); roll.repaint(); }
    // Info line: help of the component under the mouse.
    String t;
    if (auto* c = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c && (c == this || isParentOf(c)))
        for (; c && c != this; c = c->getParentComponent()) if (c->getProperties().contains("help")) { t = tr(c->getProperties()["help"].toString()); break; }
    // Right after an action its outcome is more useful than the help of the button that was pressed.
    if (proc.status != lastStatus) { lastStatus = proc.status; statusUntil = Time::getMillisecondCounter() + 4000; }
    if (Time::getMillisecondCounter() < statusUntil || proc.isRecording()) t.clear();
    if (t != infoText) { infoText = t; repaint(infoArea); }

    const bool theme = proc.playTheme && proc.localPlay, on = proc.sounding;
    roll.setPlayhead(on && theme ? proc.shownPos.load() : -1);
    view.setPlayhead(on && !theme ? proc.shownPos.load() : -1);
    playFugue.setToggleState(on && !theme, dontSendNotification);
    playTheme.setToggleState(on && theme, dontSendNotification);
    if (on != wasSounding) { wasSounding = on; repaint(topArea); }
    int pitch, vel;
    while (proc.popInputNote(pitch, vel)) if (roll.stepInput && !proc.isRecording()) roll.stepNote(pitch, vel);
}

bool FugueEditor::keyPressed(const KeyPress& k) {
    const auto m = k.getModifiers();
    if (k.getKeyCode() == KeyPress::spaceKey) { if (proc.localPlay || proc.followsHost()) proc.stop(); else if (proc.current().result) playFugue.triggerClick(); else playTheme.triggerClick(); return true; }
    if (m.isCommandDown() && k.getKeyCode() == 'Z') { if (m.isShiftDown()) proc.redo(); else proc.undo(); return true; }
    if (m.isCommandDown() && k.getKeyCode() == 'Y') { proc.redo(); return true; }
    if (m.isCommandDown() && k.getKeyCode() == 'S') { saveFile(false); return true; }
    return roll.handleKey(k);
}

// ---- files ----
void FugueEditor::fileMenu() {
    PopupMenu m;
    m.addItem(1, tr("Открыть .fugue.json…")); m.addItem(2, tr("Сохранить как .fugue.json…"));
    m.addSeparator();
    m.addItem(3, tr("Загрузить тему из MIDI…")); m.addItem(4, tr("Экспорт фуги в MIDI…"), proc.current().result != nullptr);
    m.addSeparator();
    m.addItem(5, tr("Копировать JSON")); m.addItem(6, tr("Вставить JSON"));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(fileButton), [safe = SafePointer<FugueEditor>(this)](int id) {
        if (!safe) return;
        auto& p = safe->proc;
        if (id == 1) safe->openFile(false);
        if (id == 2) safe->saveFile(false);
        if (id == 3) safe->openFile(true);
        if (id == 4) safe->saveFile(true);
        if (id == 5) { SystemClipboard::copyTextToClipboard(p.saveText()); p.say(ru("JSON скопирован в буфер обмена.")); }
        if (id == 6) { try { p.loadText(SystemClipboard::getTextFromClipboard(), true); p.say(ru("Проект вставлен из буфера обмена.")); } catch (const std::exception& e) { p.say(ru(e.what()), true); } }
    });
}
void FugueEditor::demoMenu() {
    PopupMenu m;
    auto d = demoThemes();
    for (size_t i = 0; i < d.size(); ++i) m.addItem((int) i + 1, tr(d[i].name));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(demos), [safe = SafePointer<FugueEditor>(this), d](int id) {
        if (!safe || id == 0) return;
        auto& src = d[(size_t) id - 1].project;
        safe->proc.edit([&](Project& p) {
            p.subject = src.subject; p.countersubject.clear(); p.subjectLength = src.subjectLength; p.locked.clear();
            p.settings.key = src.settings.key; p.settings.crabMode = src.settings.crabMode;
            if (!src.settings.crabMode) { p.settings.voices = src.settings.voices; p.settings.ranges.clear(); p.settings.voiceTransforms.clear(); p.settings.entryTransforms.clear(); }
        });
        safe->roll.zoomToFit();
    });
}
void FugueEditor::openFile(bool midi) {
    chooser = std::make_unique<FileChooser>(midi ? tr("Тема из MIDI") : tr("Открыть проект"), File::getSpecialLocation(File::userDocumentsDirectory), midi ? "*.mid;*.midi" : "*.json");
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<FugueEditor>(this), midi](const FileChooser& c) {
        const auto f = c.getResult();
        if (!safe || f == File()) return;
        auto& p = safe->proc;
        try {
            if (f.getSize() > 20 * 1024 * 1024) throw std::runtime_error("Файл слишком большой.");
            if (!midi) { p.loadText(f.loadFileAsString(), true); p.say(ru("Открыт файл ") + f.getFileName()); return; }
            safe->importMidi(f);
        } catch (const std::exception& e) { p.say(ru(e.what()), true); }
    });
}
// ---- melody import ----
bool FugueEditor::importMidi(const File& f) {
    try {
        if (f.getSize() > 20 * 1024 * 1024) throw std::runtime_error("Файл слишком большой.");
        MemoryBlock b;
        if (!f.loadFileAsData(b)) throw std::runtime_error("Не удалось прочитать файл.");
        auto* d = static_cast<const uint8_t*>(b.getData());
        auto file = readMidi(std::vector<uint8_t>(d, d + b.getSize()));
        for (auto& t : file.tracks) if (!t.notes.empty()) { proc.insertMelody(t.notes, f.getFileName(), roll.editCounter); return true; }
        throw std::runtime_error("В MIDI-файле нет нот.");
    } catch (const std::exception& e) { refuse(ru(e.what())); return false; }
}
void FugueEditor::refuse(const String& why) {
    proc.say(why, true);
    roll.notice = why; roll.repaint();
    noticeUntil = Time::getMillisecondCounter() + 9000;
}
void FugueEditor::pasteMelody() {
    roll.notice.clear(); roll.repaint();
    if (const File f = clipboardFile(); f != File()) { importMidi(f); return; }
    const auto text = readClipboard().trim();
    if (text.isEmpty()) { refuse(ru("В буфере нет ни MIDI-файла, ни нот текстом. Ноты, скопированные в самом Live, сюда не попадают: нажмите «● Запись» и запустите клип.")); return; }
    // A path, for example from "Copy as path" in Explorer.
    if (const auto path = text.unquoted(); path.length() < 1000 && File::isAbsolutePath(path) && File(path).hasFileExtension("mid;midi")) { importMidi(File(path)); return; }
    Notes n;
    if (notesFromClipboard(text.toStdString(), n)) { roll.paste(n); return; }
    if (text.startsWithChar('{')) {
        try { proc.loadText(text, true); proc.say(ru("Проект вставлен из буфера обмена.")); }
        catch (const std::exception& e) { refuse(ru(e.what())); }
        return;
    }
    try { bool skipped = false; auto notes = parseMelodyText(text.toStdString(), &skipped); proc.insertMelody(std::move(notes), skipped ? ru("из текста, лишнее пропущено") : ru("из текста"), roll.editCounter); }
    catch (const std::exception& e) {
        refuse(ru("В буфере текст, который не похож на ноты. ") + ru(e.what()) + ru("\nНоты, скопированные в самом Live, сюда не попадают: нажмите «● Запись» и запустите клип."));
    }
}
void FugueEditor::insertMenu() {
    PopupMenu m;
    m.addItem(1, tr("Из буфера обмена (Ctrl+V)")); m.addItem(2, tr("Из MIDI-файла…"));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(insert), [safe = SafePointer<FugueEditor>(this)](int id) {
        if (!safe) return;
        if (id == 1) safe->pasteMelody();
        if (id == 2) safe->openFile(true);
    });
}
bool FugueEditor::isInterestedInFileDrag(const StringArray& files) {
    for (auto& f : files) if (f.endsWithIgnoreCase(".mid") || f.endsWithIgnoreCase(".midi")) return true;
    return false;
}
void FugueEditor::filesDropped(const StringArray& files, int, int) {
    hover(false);
    for (auto& f : files) if (File(f).hasFileExtension("mid;midi")) { importMidi(File(f)); return; }
}
void FugueEditor::saveFile(bool midi) {
    if (midi && !proc.current().result) { proc.say(ru("Сначала сгенерируйте фугу.")); return; }
    auto start = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(midi ? "Fugue.mid" : "Fugue.fugue.json");
    chooser = std::make_unique<FileChooser>(midi ? tr("Экспорт MIDI") : tr("Сохранить проект"), start, midi ? "*.mid" : "*.fugue.json");
    chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe = SafePointer<FugueEditor>(this), midi](const FileChooser& c) {
            auto f = c.getResult();
            if (!safe || f == File()) return;
            if (midi && !f.hasFileExtension("mid;midi")) f = f.withFileExtension("mid");
            const bool ok = midi ? [&] { auto b = safe->proc.midiData(); return f.replaceWithData(b.getData(), b.getSize()); }() : f.replaceWithText(safe->proc.saveText(), false, false, "\n");
            safe->proc.say(ok ? ru("Сохранено: ") + f.getFullPathName() : ru("Не удалось записать файл: ") + f.getFullPathName(), !ok);
        });
}
File FugueEditor::writeMidiForDrag() {
    auto b = proc.midiData();
    if (b.isEmpty()) { proc.say(ru("Сначала сгенерируйте фугу.")); return {}; }
    if (dragFolder == File()) dragFolder = File::getSpecialLocation(File::tempDirectory).getChildFile("FugueForge-" + Uuid().toString());
    dragFolder.createDirectory();
    auto f = dragFolder.getChildFile("Fugue.mid");
    if (!f.replaceWithData(b.getData(), b.getSize())) { proc.say(ru("Не удалось создать временный MIDI-файл."), true); return {}; }
    return f;
}
