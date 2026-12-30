#include "FugueView.h"
using namespace juce;
using namespace fugue;

FugueView::FugueView(FugueProcessor& p) : proc(p) {
    help(*this, "Готовая фуга. Щелчок по ноте показывает её источник в теме и формулу, двойной щелчок фиксирует ноту. Ctrl + колесо — масштаб, протягивание — прокрутка, щелчок по линейке — позиция воспроизведения.");
    for (int i = 0; i < kMaxVoices; ++i) {
        const String n(i + 1);
        auto* m = mute.add(new TextButton("M")); auto* s = solo.add(new TextButton("S")); auto* v = volume.add(new NumBox(-60, 6, 0.1));
        for (auto* b : {m, s}) { b->setClickingTogglesState(true); addChildComponent(b); }
        s->getProperties().set("tint", (int64) style::blue.getARGB());
        addChildComponent(v);
        help(*m, "Заглушить голос."); help(*s, "Слушать только голоса с включённым Solo."); help(*v, "Громкость голоса, дБ.");
        links.add(new AudioProcessorValueTreeState::ButtonAttachment(proc.params, "mute" + n, *m));
        links.add(new AudioProcessorValueTreeState::ButtonAttachment(proc.params, "solo" + n, *s));
        volumeLinks.add(new AudioProcessorValueTreeState::SliderAttachment(proc.params, "vol" + n, *v));
        v->textFromValueFunction = [](double x) { return x <= -59.9 ? ru("−∞") : String(x, 1); };
        v->updateText();
        for (auto* b : {m, s}) b->onStateChange = [this] { repaint(); };
    }
    modelChanged();
}
bool FugueView::audible(int v) const {
    bool any = false;
    for (int i = 0; i < lanes(); ++i) any |= solo[i]->getToggleState();
    return any ? solo[v]->getToggleState() : !mute[v]->getToggleState();
}
void FugueView::modelChanged() {
    auto r = proc.current().result;
    const bool changed = r != result, refit = r && (!result || result->length != r->length || result->voices != r->voices);
    auto old = result;
    result = r;
    if (changed) {
        badTick = -1;
        // Keep the picked note while it still exists (e.g. after it has just been locked).
        auto noteOf = [&](const std::shared_ptr<const FugueResult>& x) -> const Note* {
            if (!x || pickModule < 0 || pickModule >= (int) x->modules.size() || pickNote >= (int) x->modules[(size_t) pickModule].notes.size()) return nullptr;
            return &x->modules[(size_t) pickModule].notes[(size_t) pickNote];
        };
        auto *a = noteOf(result), *b = noteOf(old);
        if (!a || !b || a->pitch != b->pitch || a->start != b->start) { pickModule = pickNote = -1; if (onThemeNote) onThemeNote(-1); }
        spans.assign((size_t) lanes(), {127, 0});
        if (result) for (auto& m : result->modules) for (auto& n : m.notes) {
            auto& s = spans[(size_t) m.voice];
            s.first = jmin(s.first, n.pitch); s.second = jmax(s.second, n.pitch);
        }
    }
    if (refit) zoomToFit();
    resized();
    repaint();
}
Rectangle<int> FugueView::lane(int v) const {
    const int n = jmax(1, lanes()), h = getHeight() - kRuler;
    return {0, kRuler + h * v / n, getWidth(), h * (v + 1) / n - h * v / n};
}
void FugueView::resized() {
    for (int i = 0; i < kMaxVoices; ++i) {
        const bool on = i < lanes();
        mute[i]->setVisible(on); solo[i]->setVisible(on); volume[i]->setVisible(on);
        if (!on) continue;
        auto r = lane(i).withWidth(kHead).reduced(4, 3).withTrimmedTop(15);
        auto row = r.removeFromTop(16);
        mute[i]->setBounds(row.removeFromLeft(row.getWidth() / 2 - 1)); row.removeFromLeft(2); solo[i]->setBounds(row);
        r.removeFromTop(2);
        volume[i]->setVisible(r.getHeight() >= 15);
        volume[i]->setBounds(r.removeFromTop(16));
    }
    if (autoFit) zoomToFit();
    clampScroll();
}
void FugueView::zoomToFit() {
    autoFit = true;
    if (result && result->length > 0 && getWidth() > kHead + 20) { pxPerTick = (getWidth() - kHead - 6) / (double) result->length; scrollX = 0; }
    repaint();
}
void FugueView::clampScroll() {
    if (!result) return;
    pxPerTick = jlimit(jmin(0.4, jmax(0.001, (getWidth() - kHead - 6) / (double) jmax(1, result->length))), 0.6, pxPerTick);
    scrollX = jlimit(0.0, jmax(0.0, result->length * pxPerTick - (getWidth() - kHead - 6)), scrollX);
}
Rectangle<float> FugueView::noteRect(int v, const Note& n) const {
    Rectangle<float> a; int lo, hi;
    if (overlay) {
        a = getLocalBounds().withTrimmedTop(kRuler).toFloat().reduced(0, 6);
        lo = 127; hi = 0;
        for (auto& s : spans) { lo = jmin(lo, s.first); hi = jmax(hi, s.second); }
    } else {
        a = lane(v).toFloat().withTrimmedTop(15).withTrimmedBottom(3);
        lo = spans[(size_t) v].first; hi = spans[(size_t) v].second;
    }
    const int rows = jmax(12, hi - lo + 1);
    const float h = a.getHeight() / (float) rows;
    return {xOf(n.start), a.getBottom() - (float) (n.pitch - lo + 1) * h, jmax(2.0f, (float) (n.dur * pxPerTick) - 0.6f), jmax(2.0f, h)};
}

void FugueView::paint(Graphics& g) {
    g.fillAll(style::well);
    const int right = getWidth();
    g.setColour(style::panel); g.fillRect(0, 0, right, kRuler);
    if (!result) {
        g.setColour(style::dim); g.setFont(style::font(13.0f));
        g.drawFittedText(proc.isGenerating() ? tr("Сочиняю…") : tr("Здесь появится фуга.\nНажмите «Сгенерировать»."), getLocalBounds().withTrimmedLeft(kHead), Justification::centred, 2);
    } else {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(kHead, 0, right - kHead, getHeight());
        const bool showBeats = kPpq * pxPerTick > 9;
        int every = 1;
        while (every * kBar * pxPerTick < 26) every *= 2;
        g.setFont(style::font(10.0f));
        for (int t = 0; t <= result->length; t += kPpq) {
            const float x = xOf(t);
            const bool bar = t % kBar == 0;
            if ((!bar && !showBeats) || x < kHead - 1 || x > (float) right) continue;
            g.setColour(bar ? style::gridBeat : style::gridFine); g.fillRect(x, (float) kRuler, 1.0f, (float) getHeight());
            if (bar && t / kBar % every == 0) { g.setColour(style::text); g.drawText(String(t / kBar + 1), (int) x + 3, 3, 30, kRuler - 4, Justification::centredLeft, false); g.setColour(style::gridBar); g.fillRect(x, 8.0f, 1.0f, 12.0f); }
        }
        if (!overlay) for (int v = 1; v < lanes(); ++v) { g.setColour(style::line); g.fillRect(kHead, lane(v).getY() - 1, right, 2); }

        for (int pass = 0; pass < 2; ++pass)        // the theme is drawn above the free voices
            for (int mi = 0; mi < (int) result->modules.size(); ++mi) {
                auto& m = result->modules[(size_t) mi];
                const bool main = m.entry >= 0 || m.kind == ModuleKind::Crab;
                if (main != (pass == 1) || m.notes.empty()) continue;
                auto c = overlay ? style::voiceColour(m.voice).withMultipliedSaturation(main ? 1.0f : 0.55f) : style::moduleColour(m.kind);
                if (!audible(m.voice)) c = c.withAlpha(0.22f);
                const float x0 = xOf(m.notes.front().start), x1 = xOf(lineEnd(m.notes));
                if (x1 < kHead || x0 > (float) right) continue;
                if (labels && m.label.size() && !overlay && m.kind != ModuleKind::Free) {
                    auto strip = Rectangle<float>(x0, (float) lane(m.voice).getY() + 2, x1 - x0 - 1, 12.0f);
                    g.setColour(c.withMultipliedAlpha(0.22f)); g.fillRect(strip);
                    g.setColour(c); g.fillRect(strip.withWidth(2.0f));
                    g.setFont(style::font(9.5f, true));
                    if (strip.getWidth() > 12) g.drawText(ru(m.label), strip.withTrimmedLeft(5).toNearestInt(), Justification::centredLeft, true);
                }
                for (int i = 0; i < (int) m.notes.size(); ++i) {
                    auto r = noteRect(m.voice, m.notes[(size_t) i]);
                    if (r.getRight() < kHead || r.getX() > (float) right) continue;
                    const bool now = playhead >= m.notes[(size_t) i].start && playhead < m.notes[(size_t) i].end();
                    g.setColour(now ? c.brighter(0.8f) : c); g.fillRect(r);
                    if (m.notes[(size_t) i].locked) { g.setColour(Colours::white); g.fillRect(r.withWidth(2.5f)); }
                    if (mi == pickModule && i == pickNote) { g.setColour(Colours::white); g.drawRect(r.expanded(1.5f), 1.5f); }
                    else if (mi == pickModule) { g.setColour(Colours::white.withAlpha(0.35f)); g.drawRect(r, 1.0f); }
                }
            }
        if (overlay && labels)
            for (auto& m : result->modules) if (m.entry >= 0 && !m.notes.empty()) {
                auto r = noteRect(m.voice, m.notes.front());
                g.setColour(style::voiceColour(m.voice)); g.setFont(style::font(9.5f, true));
                g.drawText(ru(m.label), (int) r.getX(), (int) r.getY() - 13, 80, 12, Justification::centredLeft, false);
            }
        if (result->crab) {
            // Mirror axis and guides between the note pairs that correspond to each other.
            const float x = xOf(result->crabAxis);
            g.setColour(style::blue);
            const float dash[] = {5.0f, 4.0f};
            g.drawDashedLine({x, (float) kRuler, x, (float) getHeight()}, dash, 2, 1.5f);
            g.setFont(style::font(10.0f, true)); g.drawText(tr("ось симметрии"), (int) x + 5, getHeight() - 16, 100, 14, Justification::centredLeft, false);
            auto& a = result->modules[0]; auto& b = result->modules[1];
            for (auto& n : a.notes) for (auto& k : b.notes) if (n.src == k.src) {
                const bool on = pickModule >= 0 && pickNote >= 0 && result->modules[(size_t) pickModule].notes[(size_t) pickNote].src == n.src;
                g.setColour(style::blue.withAlpha(on ? 0.95f : 0.2f));
                g.drawLine({noteRect(a.voice, n).getCentre(), noteRect(b.voice, k).getCentre()}, on ? 1.6f : 0.8f);
            }
        }
        for (auto& v : result->violations) {
            const float x = xOf(v.tick);
            Path t; t.addTriangle(x - 5, 8, x + 5, 8, x, 18);
            g.setColour(style::bad); g.fillPath(t);
            for (int k = 0; k < 2; ++k) {
                const int vo = k ? v.voiceB : v.voiceA;
                if (vo < 0) continue;
                for (auto& m : result->modules) if (m.voice == vo) for (auto& n : m.notes) if (n.start <= v.tick && v.tick < n.end()) g.drawRect(noteRect(vo, n).expanded(1.0f), v.tick == badTick ? 2.5f : 1.3f);
            }
        }
        if (playhead >= 0) { g.setColour(style::text); g.fillRect(xOf(playhead), (float) kRuler, 1.0f, (float) getHeight()); }
        if (hasPick()) {
            const auto text = pickText();
            g.setFont(style::font());
            GlyphArrangement ga; ga.addJustifiedText(style::font(), text, 0, 0, 330, Justification::left);
            auto size = ga.getBoundingBox(0, -1, true);
            Rectangle<float> box(0, 0, size.getWidth() + 16, size.getHeight() + 10);
            box.setPosition(jlimit((float) kHead + 2, jmax((float) kHead + 2, (float) right - box.getWidth() - 4), (float) pickPos.x + 12),
                            jlimit((float) kRuler + 2, jmax((float) kRuler + 2, (float) getHeight() - box.getHeight() - 4), (float) pickPos.y + 14));
            g.setColour(style::header); g.fillRect(box); g.setColour(style::dim); g.drawRect(box);
            g.setColour(style::text); g.drawFittedText(text, box.reduced(8, 5).toNearestInt(), Justification::centredLeft, 5, 1.0f);
        }
    }
    // Track heads.
    static const char* names[6][5] = {{}, {}, {"Сопрано", "Тенор"}, {"Сопрано", "Альт", "Бас"}, {"Сопрано", "Альт", "Тенор", "Бас"}, {"Сопрано 1", "Сопрано 2", "Альт", "Тенор", "Бас"}};
    for (int v = 0; v < lanes(); ++v) {
        auto r = lane(v).withWidth(kHead);
        g.setColour(style::panel); g.fillRect(r);
        g.setColour(overlay ? style::voiceColour(v) : style::dim); g.fillRect(r.withWidth(3).withTrimmedBottom(2));
        g.setColour(style::text); g.setFont(style::font(10.5f));
        g.drawText(String(v + 1) + " " + tr(names[lanes()][v]), r.withTrimmedLeft(6).withHeight(17), Justification::centredLeft, true);
        g.setColour(style::line); g.fillRect(0, r.getBottom() - 1, kHead, 1);
    }
    g.setColour(style::line); g.fillRect(kHead - 1, 0, 1, getHeight()); g.fillRect(0, kRuler - 1, right, 1);
}

String FugueView::pickText() const {
    if (!hasPick() || !result) return {};
    auto& m = result->modules[(size_t) pickModule];
    auto& n = m.notes[(size_t) pickNote];
    String s = tr(ru("Голос ") + String(m.voice + 1)) + ": " + tr(m.formula.empty() || m.formula == "user" ? moduleKindRu(m.kind) : m.formula.c_str());
    if (m.formula != moduleKindRu(m.kind)) s << " (" << tr(moduleKindRu(m.kind)) << ")";
    s << "\n" << tr(ru(pitchName(n.pitch)) + ru(", такт ") + style::beatText(n.start) + ru(", длина ") + String(n.dur / (double) kPpq, 2) + ru(" дол."));
    auto p = proc.current().project;
    if (n.src >= 0 && n.src < (int) p->subject.size())
        s << "\n" << tr(ru("Нота темы №") + String(n.src + 1)) << ": " << ru(pitchName(p->subject[(size_t) n.src].pitch)) << ru(" → ") << ru(pitchName(n.pitch));
    if (n.locked) s << "\n" << tr("Зафиксирована: двойной щелчок снимет фиксацию");
    return s;
}
void FugueView::mouseDown(const MouseEvent& e) {
    panFrom = scrollX;
    if (!result || e.x < kHead) return;
    const double t = (e.x - kHead + scrollX) / pxPerTick;
    if (e.y < kRuler) { proc.localPos = jlimit(0.0, (double) result->length, std::floor(t / kPpq) * kPpq); proc.playTheme = false; proc.localPlay = true; return; }
    pickModule = pickNote = -1;
    for (int pass = 1; pass >= 0 && pickModule < 0; --pass)
        for (int mi = 0; mi < (int) result->modules.size() && pickModule < 0; ++mi) {
            auto& m = result->modules[(size_t) mi];
            if ((m.entry >= 0) != (pass == 1)) continue;
            for (int i = 0; i < (int) m.notes.size(); ++i)
                if (noteRect(m.voice, m.notes[(size_t) i]).expanded(1.0f).contains(e.position)) { pickModule = mi; pickNote = i; break; }
        }
    pickPos = e.getPosition();
    if (pickModule >= 0) { auto& n = result->modules[(size_t) pickModule].notes[(size_t) pickNote]; proc.preview(n.pitch, n.velocity); }
    if (onThemeNote) onThemeNote(pickModule >= 0 ? result->modules[(size_t) pickModule].notes[(size_t) pickNote].src : -1);
    repaint();
}
void FugueView::mouseDrag(const MouseEvent& e) { if (e.y >= kRuler || e.getDistanceFromDragStart() > 4) { autoFit = false; scrollX = panFrom - e.getDistanceFromDragStartX(); clampScroll(); repaint(); } }
void FugueView::mouseDoubleClick(const MouseEvent&) { toggleLock(); }
bool FugueView::toggleLock() {
    if (!hasPick() || !result) return false;
    auto m = result->modules[(size_t) pickModule];
    const int idx = pickNote;
    const Note n = m.notes[(size_t) idx];
    // The visible fugue keeps its shape: only the flag changes, both in the project and in the result.
    proc.edit([&](Project& p) {
        auto same = [&](const LockedNote& l) { return l.voice == m.voice && l.note.start == n.start && l.note.pitch == n.pitch; };
        auto it = std::find_if(p.locked.begin(), p.locked.end(), same);
        if (it != p.locked.end()) p.locked.erase(it);
        else { LockedNote l{m.voice, n}; l.note.locked = true; l.note.src = -1; p.locked.push_back(l); }
    }, false);
    proc.setNoteLocked(pickModule, idx, !n.locked);
    proc.say(n.locked ? ru("Фиксация снята: при пересчёте нота может измениться.") : ru("Нота зафиксирована и сохранится при пересчёте."));
    return true;
}
void FugueView::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    if (!result) return;
    autoFit = false;
    if (e.mods.isCommandDown()) { const double t = (e.x - kHead + scrollX) / pxPerTick; pxPerTick *= std::exp(w.deltaY); clampScroll(); scrollX = t * pxPerTick - (e.x - kHead); }
    else scrollX -= (w.deltaY + w.deltaX) * 300;
    clampScroll();
    repaint();
}
void FugueView::setPlayhead(double t) {
    if (std::abs(t - playhead) < 0.5) return;
    playhead = t;
    if (t >= 0 && result) {        // follow the playback page by page
        const float x = xOf(t);
        if (x > (float) getWidth() - 10 || x < kHead) { scrollX = t * pxPerTick - 20; clampScroll(); }
    }
    repaint();
}
void FugueView::showTick(int t) { scrollX = t * pxPerTick - (getWidth() - kHead) / 2.0; clampScroll(); repaint(); }
void FugueView::focusViolation(const Violation& v) { autoFit = false; pxPerTick = jmax(pxPerTick, 0.08); badTick = v.tick; showTick(v.tick); }
