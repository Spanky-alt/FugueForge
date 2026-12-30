#include "ControlStrip.h"
using namespace juce;
using namespace fugue;

namespace {
const std::pair<int, const char*> kIntervals[] = {{0, "унисон"}, {7, "+ квинта"}, {5, "+ кварта"}, {12, "+ октава"}, {-5, "− кварта"}, {-7, "− квинта"}, {-12, "− октава"}, {-24, "− 2 октавы"}};
struct RangeEditor : Component {
    OwnedArray<NumBox> lo, hi;
    TextButton reset{tr("По умолчанию")};
    FugueProcessor& proc;
    explicit RangeEditor(FugueProcessor& p) : proc(p) {
        auto s = proc.current().project->settings;
        auto r = s.ranges.empty() ? defaultRanges(s.voices) : s.ranges;
        for (size_t i = 0; i < r.size(); ++i) {
            for (int k = 0; k < 2; ++k) {
                auto* b = (k ? hi : lo).add(new NumBox(24, 96));
                b->textFromValueFunction = [](double v) { return ru(pitchName((int) v)); };
                b->set(k ? r[i].hi : r[i].lo); b->updateText();
                const auto usual = defaultRanges(s.voices)[i];
                b->setDoubleClickReturnValue(true, k ? usual.hi : usual.lo);
                b->onDragStart = [this] { proc.endGesture(); };
                b->onValueChange = [this] { store(); };
                addAndMakeVisible(b);
            }
        }
        reset.onClick = [this] {
            proc.edit([](Project& x) { x.settings.ranges.clear(); });
            auto d = defaultRanges(lo.size());
            for (int i = 0; i < lo.size(); ++i) { lo[i]->set(d[(size_t) i].lo); hi[i]->set(d[(size_t) i].hi); }
        };
        addAndMakeVisible(reset);
        setSize(230, 30 + (int) r.size() * 24 + 28);
    }
    void store() {
        std::vector<VoiceRange> r;
        for (int i = 0; i < lo.size(); ++i) {
            VoiceRange v{(int) lo[i]->getValue(), (int) hi[i]->getValue()};
            if (v.hi - v.lo < 12) { proc.say(ru("Диапазон голоса должен быть не меньше октавы.")); return; }
            r.push_back(v);
        }
        proc.edit([&](Project& p) { if ((int) r.size() == p.settings.voices) p.settings.ranges = r; }, true, "ranges");
    }
    void resized() override {
        for (int i = 0; i < lo.size(); ++i) { lo[i]->setBounds(76, 26 + i * 24, 66, 20); hi[i]->setBounds(148, 26 + i * 24, 66, 20); }
        reset.setBounds(76, getHeight() - 26, 138, 20);
    }
    void paint(Graphics& g) override {
        g.setColour(style::text); g.setFont(style::font());
        g.drawText(tr("от"), 76, 4, 66, 18, Justification::centred); g.drawText(tr("до"), 148, 4, 66, 18, Justification::centred);
        for (int i = 0; i < lo.size(); ++i) g.drawText(tr(ru("Голос ") + String(i + 1)), 8, 26 + i * 24, 64, 20, Justification::centredLeft);
    }
};
}

ControlStrip::ControlStrip(FugueProcessor& p) : proc(p) {
    int x = 0;
    for (auto& s : std::initializer_list<std::pair<const char*, int>>{{"Форма", 330}, {"Письмо", 214}, {"Стретто и педаль", 186}, {"Крабий канон", 186}, {"Изоморфизмы", 300}}) {
        sections.push_back({ru(s.first), x, s.second - 4}); x += s.second;
    }
    static const char* keys[] = {"C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"};
    for (int i = 0; i < 12; ++i) tonic.addItem(ru(keys[i]), i + 1);
    for (int i = 0; i < kNumModes; ++i) mode.addItem(ru(modeNameRu((Mode) i)), i + 1);
    plan.setEditableText(true);
    for (auto* t : {"P S", "D P S T", "P SP S", "D S", "S P", "P DP SP S"}) plan.addItem(t, plan.getNumItems() + 1);
    strettoT.addItem(ru("авто"), 100); crabInterval.addItem(ru("авто"), 100);
    for (auto& i : kIntervals) {
        strettoT.addItem(ru(i.second), i.first + 50); crabInterval.addItem(ru(i.second), i.first + 50);
    }
    for (auto* t : {"× 1", "× 2", "× 3/2", "÷ 2"}) timeScale.addItem(ru(t), timeScale.getNumItems() + 1);
    seed.setSliderStyle(Slider::LinearBar);

    add(0, 0, "Голоса", voices, "Число голосов фуги.");
    add(0, 1, "Лад", tonic, "Тоника темы.", 0, 62);
    add(0, 1, "", mode, "Лад темы.", 66, 0);
    add(0, 2, "Ответ", answer, "Тональный ответ меняет в начале темы V ступень на I. Реальный — точный перенос на квинту.");
    add(0, 3, "План", plan, "Проведения средней части: T — тоника, D — доминанта, S — субдоминанта, P — параллельная тональность, DP и SP — её доминанта и субдоминанта. Можно ввести свой ряд через пробел.");
    add(0, 4, "Эпизоды", episodes, "Длина эпизода между проведениями в тактах, 0 — без эпизодов.", 0, 62);
    add(0, 4, "", autoRegen, "Пересчитывать фугу сразу после каждой правки темы и настроек.", 74, 0);
    add(1, 0, "Правила", strict, "Строго — все жёсткие правила обязательны. Свободно — часть правил превращается в пожелания.");
    add(1, 1, "", rules, "Включить или выключить отдельные правила контрапункта.");
    add(1, 2, "", ranges, "Диапазоны голосов.");
    add(1, 3, "Ритм", density, "Плотность ритма свободных голосов: 0 — половинные, 100 — почти сплошные шестнадцатые.");
    add(1, 4, "Seed", seed, "Номер варианта от 1 до 100. Один и тот же номер при тех же настройках всегда даёт одну и ту же фугу.");
    add(2, 0, "", stretto, "Перед заключением тема вступает, не дождавшись конца предыдущего проведения.");
    add(2, 1, "Сдвиг", strettoOffset, "Через сколько долей вступает второй голос стретто. Если сдвиг невозможен без нарушений, берётся ближайший подходящий.");
    add(2, 2, "Интервал", strettoT, "Интервал второго голоса стретто.");
    add(2, 4, "", pedal, "Выдержанный бас на доминанте под последним проведением.");
    add(3, 0, "", crab, "Вместо фуги — канон из двух голосов: второй играет вашу линию от конца к началу.");
    add(3, 1, "Сдвиг", crabOffset, "Вступление второго голоса в долях. 0 — оба голоса начинают одновременно и идут навстречу.");
    add(3, 2, "Интервал", crabInterval, "Транспозиция второго голоса. «Авто» выбирает вариант с наименьшим числом нарушений.");
    add(4, 0, "Для", target, "Голос или отдельное проведение, которому назначается преобразование темы. Назначение для проведения важнее назначения для голоса.");
    add(4, 1, "Операции", opR, "Ракоход: тема от конца к началу.", 0, 34);
    add(4, 1, "", opI, "Инверсия: интервалы вверх и вниз меняются местами.", 38, 34);
    add(4, 1, "", transposeBy, "Транспозиция: полутоны, в диатоническом режиме — ступени лада.", 76, 58);
    add(4, 1, "", timeScale, "Увеличение или уменьшение длительностей.", 138, 0);
    add(4, 2, "Точность", octaveMode, "Хроматически — сохраняются полутоны, диатонически — ступени лада, контур — только направление движения.");
    add(4, 3, "Формула", formulaText, "Порядок чтения — справа налево.");
    add(4, 4, "", toTheme, "Применить это преобразование к самой теме в секвенсоре.", 0, 116);
    add(4, 4, "", clearAll, "Снять преобразования со всех голосов и проведений.", 120, 0);
    formulaText.setColour(Label::textColourId, style::accent);

    voices.onPick = [this](int i) { set([i](Settings& s) { s.voices = i + 2; s.ranges.clear(); std::erase_if(s.voiceTransforms, [&](auto& t) { return t.first >= s.voices; }); }); };
    tonic.onChange = [this] { set([this](Settings& s) { s.key.tonic = tonic.getSelectedId() - 1; }); };
    mode.onChange = [this] { set([this](Settings& s) { s.key.mode = (Mode) (mode.getSelectedId() - 1); }); };
    answer.onPick = [this](int i) { set([i](Settings& s) { s.answer = (AnswerType) i; }); };
    plan.onChange = [this] {
        if (updating) return;
        auto t = plan.getText().toUpperCase().trim().toStdString();
        std::vector<Area> a; std::string e;
        if (!parsePlan(t, a, e)) { proc.say(ru(e), true); return; }
        set([&](Settings& s) { s.plan = t; });
    };
    episodes.onValueChange = [this] { set([this](Settings& s) { s.episodeBars = (int) episodes.getValue(); }, "episodes"); };
    strict.onPick = [this](int i) { set([i](Settings& s) { s.strict = i == 0; auto leap = s.rules.maxLeap; s.rules = i == 0 ? RuleSet::strict() : RuleSet::free(); s.rules.maxLeap = leap; }); };
    rules.onClick = [this] { showRules(); };
    ranges.onClick = [this] { showRanges(); };
    density.onValueChange = [this] { set([this](Settings& s) { s.density = (int) density.getValue(); }, "density"); };
    seed.onValueChange = [this] { set([this](Settings& s) { s.seed = (int64_t) seed.getValue(); }, "seed"); };
    stretto.onClick = [this] { set([this](Settings& s) { s.stretto = stretto.getToggleState(); }); };
    strettoOffset.onValueChange = [this] { set([this](Settings& s) { s.strettoOffset = (int) std::lround(strettoOffset.getValue() * kPpq); }, "strOff"); };
    strettoT.onChange = [this] { set([this](Settings& s) { s.strettoTranspose = strettoT.getSelectedId() == 100 ? 99 : strettoT.getSelectedId() - 50; }); };
    pedal.onClick = [this] { set([this](Settings& s) { s.pedal = pedal.getToggleState(); }); };
    crab.onClick = [this] { set([this](Settings& s) { s.crabMode = crab.getToggleState(); }); };
    crabOffset.onValueChange = [this] { set([this](Settings& s) { s.crabOffset = (int) crabOffset.getValue() * kPpq; }, "crabOff"); };
    crabInterval.onChange = [this] { set([this](Settings& s) { s.crabInterval = crabInterval.getSelectedId() == 100 ? 99 : crabInterval.getSelectedId() - 50; }); };
    autoRegen.onClick = [this] { proc.autoRegenerate = autoRegen.getToggleState(); };
    for (auto* b : {&opR, &opI}) { b->setClickingTogglesState(true); b->onClick = [this] { pushTransform(); }; }
    transposeBy.onValueChange = [this] { pushTransform(); };
    transposeBy.textFromValueFunction = [](double v) { return "T " + String((int) v); };
    timeScale.onChange = [this] { pushTransform(); };
    octaveMode.onPick = [this](int) { pushTransform(); };
    target.onChange = [this] { if (!updating) { updating = true; loadTransform(); updating = false; } };
    toTheme.onClick = [this] { if (onApplyToTheme && !uiTransform().isIdentity()) onApplyToTheme(uiTransform()); };
    clearAll.onClick = [this] { set([](Settings& s) { s.voiceTransforms.clear(); s.entryTransforms.clear(); }); };
    for (auto* b : std::initializer_list<NumBox*>{&strettoOffset, &crabOffset}) b->textFromValueFunction = [](double v) { return tr(String(v, v == std::floor(v) ? 0 : 2) + ru(" дол.")); };
    episodes.textFromValueFunction = [](double v) { return tr(String((int) v) + ru(" такт.")); };
    density.textFromValueFunction = [](double v) { return String((int) v) + " %"; };
    for (auto* b : std::initializer_list<NumBox*>{&strettoOffset, &crabOffset, &episodes, &density, &transposeBy}) b->updateText();
    const Settings initial;
    for (auto& d : std::initializer_list<std::pair<NumBox*, double>>{{&density, initial.density}, {&episodes, initial.episodeBars}, {&seed, (double) initial.seed},
             {&strettoOffset, initial.strettoOffset / (double) kPpq}, {&crabOffset, initial.crabOffset / (double) kPpq}, {&transposeBy, 0.0}}) {
        d.first->setDoubleClickReturnValue(true, d.second);
        d.first->onDragStart = [this] { proc.endGesture(); };       // every drag and reset is an undo step of its own
    }
    setSize(kWidth, kHeight);
    modelChanged();
}

void ControlStrip::add(int section, int row, const char* label, Component& c, const char* t, int x, int w) {
    addAndMakeVisible(c);
    help(c, t);
    c.getProperties().set("title", ru(*label ? label : t));
    c.setTitle(tr(*label ? label : t));
    rows.push_back({ru(label), &c, section, row, x, w});
}
void ControlStrip::set(const std::function<void(Settings&)>& fn, const String& group, bool affects) {
    if (updating) return;
    proc.edit([&](Project& p) { fn(p.settings); }, affects, group);
}

Transformation ControlStrip::uiTransform() const {
    Transformation t;
    t.mode = (PitchMode) octaveMode.get();
    if (opI.getToggleState()) t.ops.push_back({OpKind::I});
    if (opR.getToggleState()) t.ops.push_back({OpKind::R});
    if (int v = (int) transposeBy.getValue()) t.ops.push_back({OpKind::T, v, 1});
    static const int sc[4][2] = {{1, 1}, {2, 1}, {3, 2}, {1, 2}};
    if (int i = timeScale.getSelectedItemIndex(); i > 0) t.ops.push_back({OpKind::Scale, sc[i][0], sc[i][1]});
    return t;
}
void ControlStrip::pushTransform() {
    if (updating) return;
    const auto t = uiTransform();
    const int id = target.getSelectedId();
    formulaText.setText(tr(formula(t)), dontSendNotification);
    set([&](Settings& s) {
        auto& m = id >= 100 ? s.entryTransforms : s.voiceTransforms;
        const int k = id >= 100 ? id - 100 : id - 1;
        // For an entry the identity is meaningful: it overrides the transformation of its voice.
        if (t.isIdentity() && (id < 100 || s.voiceTransforms.empty())) m.erase(k); else m[k] = t;
    }, "iso" + String(id));
}
void ControlStrip::loadTransform() {
    auto s = proc.current().project->settings;
    const int id = target.getSelectedId();
    auto& m = id >= 100 ? s.entryTransforms : s.voiceTransforms;
    auto it = m.find(id >= 100 ? id - 100 : id - 1);
    const Transformation t = it == m.end() ? Transformation{} : it->second;
    bool r = false, i = false; int steps = 0, sc = 0;
    for (auto& o : t.ops) {
        if (o.kind == OpKind::R) r = true;
        if (o.kind == OpKind::I) i = true;
        if (o.kind == OpKind::T) steps = o.a;
        if (o.kind == OpKind::Scale) sc = o.a == 2 ? 1 : o.a == 3 ? 2 : 3;
    }
    opR.setToggleState(r, dontSendNotification); opI.setToggleState(i, dontSendNotification);
    transposeBy.set(steps); timeScale.setSelectedItemIndex(sc, dontSendNotification);
    if (!t.isIdentity()) octaveMode.set((int) t.mode);
    formulaText.setText(tr(formula(t)), dontSendNotification);
}
void ControlStrip::refreshTargets() {
    auto snap = proc.current();
    auto& s = snap.project->settings;
    const int keep = jmax(1, target.getSelectedId());
    target.clear(dontSendNotification);
    auto mark = [](bool on) { return on ? ru("● ") : String(); };
    for (int v = 0; v < s.voices; ++v) target.addItem(mark(s.voiceTransforms.count(v) > 0) + tr(ru("Голос ") + String(v + 1) + ru(" — все проведения")), v + 1);
    target.addSeparator();
    if (snap.result && !snap.result->crab)
        for (auto& m : snap.result->modules) if (m.entry >= 0 && m.kind != ModuleKind::Stretto)
            target.addItem(mark(s.entryTransforms.count(m.entry) > 0) + tr(ru("Проведение ") + String(m.entry + 1) + ru(": голос ") + String(m.voice + 1) + ru(", такт ") + String(m.start / kBar + 1) + " (" + ru(m.formula) + ")"), 100 + m.entry);
    target.setSelectedId(keep, dontSendNotification);
    if (target.getSelectedId() == 0) target.setSelectedId(1, dontSendNotification);
}

void ControlStrip::languageChanged() {
    for (int i = 0; i < kNumModes; ++i) mode.changeItemText(i + 1, tr(modeNameRu((Mode) i)));
    for (auto* c : {&strettoT, &crabInterval}) {
        c->changeItemText(100, tr("авто"));
        for (auto& i : kIntervals) c->changeItemText(i.first + 50, tr(i.second));
    }
    modelChanged();     // shows the renamed items and rebuilds the list of entries
}
void ControlStrip::modelChanged() {
    const ScopedValueSetter<bool> guard(updating, true);
    auto s = proc.current().project->settings;
    voices.set(s.voices - 2); tonic.setSelectedId(s.key.tonic + 1, dontSendNotification); mode.setSelectedId((int) s.key.mode + 1, dontSendNotification);
    answer.set((int) s.answer);
    if (!plan.hasKeyboardFocus(true)) plan.setText(ru(s.plan), dontSendNotification);
    episodes.set(s.episodeBars); strict.set(s.strict ? 0 : 1); density.set(s.density); 
    seed.setRange(jmin(1.0, (double) s.seed), jmax((double) kSeeds, (double) s.seed), 1);      // an older project keeps its seed
    seed.set((double) s.seed);
    stretto.setToggleState(s.stretto, dontSendNotification); pedal.setToggleState(s.pedal, dontSendNotification);
    strettoOffset.set(s.strettoOffset / (double) kPpq); strettoT.setSelectedId(s.strettoTranspose == 99 ? 100 : s.strettoTranspose + 50, dontSendNotification);
    crab.setToggleState(s.crabMode, dontSendNotification); crabOffset.set(s.crabOffset / (double) kPpq);
    crabInterval.setSelectedId(s.crabInterval == 99 ? 100 : s.crabInterval + 50, dontSendNotification);
    autoRegen.setToggleState(proc.autoRegenerate, dontSendNotification);
    strettoOffset.setEnabled(s.stretto); strettoT.setEnabled(s.stretto);
    crabOffset.setEnabled(s.crabMode); crabInterval.setEnabled(s.crabMode);
    for (auto* c : std::initializer_list<Component*>{&voices, &answer, &plan, &episodes, &stretto, &pedal, &density, &target, &opR, &opI, &transposeBy, &timeScale, &octaveMode}) c->setEnabled(!s.crabMode);
    if (s.crabMode) { strettoOffset.setEnabled(false); strettoT.setEnabled(false); }
    refreshTargets();
    loadTransform();
    repaint();
}
void ControlStrip::showRules() {
    PopupMenu m;
    auto s = proc.current().project->settings;
    for (int i = 0; i < kNumRules; ++i)
        m.addItem(PopupMenu::Item(tr(ruleNameRu((Rule) i))).setID(i + 1).setTicked(s.rules.on[i]));
    m.addSeparator();
    m.addItem(PopupMenu::Item(tr("Разрешить ход на тритон")).setID(50).setTicked(s.rules.allowTritoneLeap));
    PopupMenu leap;
    for (int v : {5, 7, 9, 12}) leap.addItem(PopupMenu::Item(tr(String(v) + ru(" полутонов"))).setID(100 + v).setTicked(s.rules.maxLeap == v));
    m.addSubMenu(tr("Наибольший скачок"), leap);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(rules), [safe = SafePointer<ControlStrip>(this)](int id) {
        if (!safe || id == 0) return;
        safe->set([id](Settings& s2) {
            if (id == 50) s2.rules.allowTritoneLeap = !s2.rules.allowTritoneLeap;
            else if (id > 100) s2.rules.maxLeap = id - 100;
            else s2.rules.on[id - 1] = !s2.rules.on[id - 1];
        });
    });
}
void ControlStrip::showRanges() {
    CallOutBox::launchAsynchronously(std::make_unique<RangeEditor>(proc), getTopLevelComponent()->getLocalArea(this, ranges.getBounds()), getTopLevelComponent());
}

void ControlStrip::paint(Graphics& g) {
    g.fillAll(style::back);
    for (auto& s : sections) {
        Rectangle<int> r(s.x, 0, s.w, getHeight());
        g.setColour(style::panel); g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(style::header); g.fillRoundedRectangle(r.removeFromTop(19).toFloat(), 3.0f);
        g.setColour(style::text); g.setFont(style::font(11.0f, true)); g.drawText(tr(s.title), s.x + 8, 0, s.w - 10, 19, Justification::centredLeft, false);
    }
    g.setFont(style::font(11.0f)); g.setColour(style::dim);
    for (auto& r : rows) if (r.label.isNotEmpty())
        g.drawText(tr(r.label), sections[(size_t) r.section].x + 8, 24 + r.row * 25, 62, 20, Justification::centredLeft, true);
}
void ControlStrip::resized() {
    for (auto& r : rows) {
        auto& s = sections[(size_t) r.section];
        bool labelled = false;
        for (auto& o : rows) labelled |= o.section == r.section && o.row == r.row && o.label.isNotEmpty();
        const int left = s.x + (labelled ? 72 : 8) + r.x, right = s.x + s.w - 8;
        r.c->setBounds(left, 24 + r.row * 25, r.w > 0 ? r.w : right - left, 20);
    }
}
