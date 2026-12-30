#include "ThemeRoll.h"
using namespace juce;
using namespace fugue;

ThemeRoll::ThemeRoll(FugueProcessor& p) : proc(p) {
    setWantsKeyboardFocus(true);
    project = proc.current().project;
    help(*this, "Сетка темы. Карандаш: протяните по пустому месту — новая нота. Щелчок выделяет, двойной щелчок удаляет, края меняют длину. Shift — добавить к выделению, правая кнопка — рамка, Ctrl + колесо — масштаб.");
}
void ThemeRoll::modelChanged() {
    auto p = proc.current().project;
    if (p == project) return;
    const bool lengthChanged = p->subjectLength != project->subjectLength;
    project = p;
    for (int i = selected.size(); --i >= 0;) if (selected[i] >= (int) notes().size()) selected.remove(i);
    if (lengthChanged) zoomToFit();
    repaint();
}
void ThemeRoll::change(const std::function<void(Notes&)>& fn, const String& group) {
    proc.edit([&](Project& p) { fn(editCounter ? p.countersubject : p.subject); }, true, group);
    modelChanged();
    repaint();
}
void ThemeRoll::resized() { if (autoFit) zoomToFit(); clampScroll(); }
void ThemeRoll::zoomToFit() {
    autoFit = true;
    if (getWidth() <= kKeys + 20) return;
    pxPerTick = (getWidth() - kKeys - 8) / (double) (project->subjectLength + kPpq / 2);
    scrollX = 0;
    int lo = 60, hi = 72;
    if (!project->subject.empty()) { lo = 127; hi = 0; for (auto& n : project->subject) { lo = jmin(lo, n.pitch); hi = jmax(hi, n.pitch); } }
    scrollY = (float) (kHigh - (lo + hi) / 2) * rowH - (float) area().getHeight() / 2;
    clampScroll();
    repaint();
}
void ThemeRoll::clampScroll() {
    const double w = (project->subjectLength + 4 * kBar) * pxPerTick;
    scrollX = jlimit(0.0, jmax(0.0, w - area().getWidth()), scrollX);
    scrollY = jlimit(0.0f, jmax(0.0f, (float) (kHigh - kLow + 1) * rowH - (float) area().getHeight()), scrollY);
}
Rectangle<float> ThemeRoll::noteRect(const Note& n) const {
    return {xOf(n.start), yOf(n.pitch), jmax(3.0f, (float) (n.dur * pxPerTick)), rowH};
}
void ThemeRoll::setPlayhead(double t) {
    if (std::abs(t - playhead) < 0.5) return;
    auto strip = [this](double v) { return Rectangle<int>((int) xOf(v) - 2, 0, 5, getHeight()); };
    int before = playing;
    playing = -1;
    if (t >= 0) for (int i = 0; i < (int) notes().size(); ++i) if (notes()[(size_t) i].start <= t && t < notes()[(size_t) i].end()) playing = i;
    if (before != playing) repaint();
    else { if (playhead >= 0) repaint(strip(playhead)); if (t >= 0) repaint(strip(t)); }
    playhead = t;
}

void ThemeRoll::paint(Graphics& g) {
    g.fillAll(style::well);
    const auto a = area();
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(a);
        static const bool black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        for (int p = kLow; p <= kHigh; ++p) {
            const float y = yOf(p);
            if (y > (float) getHeight() || y + rowH < kRuler) continue;
            if (black[p % 12]) { g.setColour(style::blackRow); g.fillRect((float) kKeys, y, (float) a.getWidth(), rowH); }
            if (p % 12 == 0 || p % 12 == 5) { g.setColour(p % 12 == 0 ? style::gridBeat : style::gridFine); g.fillRect((float) kKeys, y + rowH - 1, (float) a.getWidth(), 1.0f); }
        }
        const int step = grid() * pxPerTick >= 6 ? grid() : kPpq;
        for (int t = snapFloor(tickAt(kKeys)); xOf(t) < (float) getWidth(); t += step) {
            g.setColour(t % kBar == 0 ? style::gridBar : t % kPpq == 0 ? style::gridBeat : style::gridFine);
            g.fillRect(xOf(t), (float) kRuler, 1.0f, (float) a.getHeight());
        }
        // Outside the subject window.
        const float end = xOf(project->subjectLength);
        g.setColour(Colours::black.withAlpha(0.38f)); g.fillRect(end, (float) kRuler, (float) getWidth(), (float) a.getHeight());
        g.setColour(style::dim); g.fillRect(end, (float) kRuler, 1.0f, (float) a.getHeight());
        // The other layer stays visible as a ghost.
        g.setColour(style::dim.withAlpha(0.28f));
        for (auto& n : editCounter ? project->subject : project->countersubject) g.fillRect(noteRect(n).reduced(0.5f));
        const auto colour = style::moduleColour(editCounter ? ModuleKind::Countersubject : ModuleKind::Subject);
        for (int i = 0; i < (int) notes().size(); ++i) {
            const auto& n = notes()[(size_t) i];
            auto r = noteRect(n).reduced(0.5f);
            const bool sel = selected.contains(i), lit = i == playing || (!editCounter && i == highlight);
            g.setColour(lit ? colour.brighter(0.7f) : colour.withMultipliedBrightness(0.7f + 0.3f * (float) n.velocity / 127.0f)); g.fillRoundedRectangle(r, 1.5f);
            g.setColour(sel ? Colours::white : style::line); g.drawRoundedRectangle(r, 1.5f, sel ? 1.6f : 1.0f);
            if (r.getWidth() > 26 && rowH >= 10) { g.setColour(style::accentText); g.setFont(style::font(9.5f)); g.drawText(ru(pitchName(n.pitch)), r.toNearestInt().withTrimmedLeft(3), Justification::centredLeft, false); }
        }
        if (drag == Drag::Band) { g.setColour(style::blue.withAlpha(0.2f)); g.fillRect(band); g.setColour(style::blue); g.drawRect(band); }
        if (playhead >= 0) { g.setColour(style::text); g.fillRect(xOf(playhead), (float) kRuler, 1.0f, (float) a.getHeight()); }
        if (project->subject.empty() && !editCounter) {
            g.setColour(style::dim); g.setFont(style::font(13.0f));
            g.drawFittedText(tr("Нарисуйте тему: протяните мышью по сетке.\nИли перетащите сюда MIDI-файл, нажмите «Вставить» или выберите готовую в «Примерах»."), a.reduced(20), Justification::centred, 3);
        }
    }
    // Keys.
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(0, kRuler, kKeys, a.getHeight());
        static const bool black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        for (int p = kLow; p <= kHigh; ++p) {
            Rectangle<float> r(0, yOf(p), kKeys - 1, rowH);
            g.setColour(p == lastPitch ? style::accent : black[p % 12] ? Colour(0xff2a2a2a) : Colour(0xffc9c9c9)); g.fillRect(r.withTrimmedBottom(0.8f));
            if (p % 12 == 0) { g.setColour(style::accentText); g.setFont(style::font(9.5f)); g.drawText(ru(pitchName(p)), r.toNearestInt().withTrimmedRight(4), Justification::centredRight, false); }
        }
    }
    // Ruler with the loop brace.
    g.setColour(style::panel); g.fillRect(0, 0, getWidth(), kRuler);
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(kKeys, 0, getWidth() - kKeys, kRuler);
        if (proc.loopEnd > proc.loopStart) {
            g.setColour(proc.loopOn ? style::accent : style::dim.withAlpha(0.6f));
            g.fillRect(xOf(proc.loopStart), 0.0f, (float) ((proc.loopEnd - proc.loopStart) * pxPerTick), 5.0f);
        }
        g.setFont(style::font(10.0f));
        for (int t = 0; xOf(t) < (float) getWidth(); t += kPpq) {
            const bool bar = t % kBar == 0;
            if (!bar && kPpq * pxPerTick < 34) continue;
            g.setColour(bar ? style::text : style::dim);
            g.drawText(bar ? String(t / kBar + 1) : style::beatText(t), (int) xOf(t) + 3, 4, 40, kRuler - 4, Justification::centredLeft, false);
            g.setColour(style::gridBar); g.fillRect(xOf(t), bar ? 6.0f : 12.0f, 1.0f, (float) kRuler);
        }
    }
    g.setColour(style::line); g.fillRect(0, kRuler - 1, getWidth(), 1);
    if (notice.isNotEmpty()) {
        auto box = a.reduced(12).withHeight(jmin(84, a.getHeight() - 24));
        g.setColour(style::panel); g.fillRect(box);
        g.setColour(style::bad); g.drawRect(box, 1);
        g.setColour(style::text); g.setFont(style::font(12.5f)); g.drawFittedText(tr(notice), box.reduced(10, 6), Justification::centred, 4, 0.85f);
    }
    if (dropHover) {
        g.setColour(style::accent.withAlpha(0.12f)); g.fillRect(a);
        g.setColour(style::accent); g.drawRect(a, 2);
        g.setFont(style::font(14.0f, true)); g.drawText(editCounter ? tr("Вставить как противосложение") : tr("Вставить как тему"), a, Justification::centred, false);
    }
}

int ThemeRoll::hit(Point<int> p, Drag* part) const {
    if (!area().contains(p)) return -1;
    for (int i = (int) notes().size(); --i >= 0;) {
        auto r = noteRect(notes()[(size_t) i]);
        if (!r.expanded(2.0f, 0).contains(p.toFloat())) continue;
        const float edge = jmin(6.0f, r.getWidth() / 3);
        if (part) *part = (float) p.x < r.getX() + edge ? Drag::Left : (float) p.x > r.getRight() - edge ? Drag::Right : Drag::Move;
        return i;
    }
    return -1;
}
void ThemeRoll::mouseMove(const MouseEvent& e) {
    Drag part = Drag::None;
    const int i = hit(e.getPosition(), &part);
    setMouseCursor(i >= 0 ? (part == Drag::Move ? MouseCursor::DraggingHandCursor : MouseCursor::LeftRightResizeCursor)
                          : e.y < kRuler ? MouseCursor::IBeamCursor : pencil ? MouseCursor::CrosshairCursor : MouseCursor::NormalCursor);
    const int p = area().contains(e.getPosition()) || e.x < kKeys ? pitchAt(e.y) : -1;
    if (p != lastPitch) { lastPitch = p; repaint(0, 0, kKeys, getHeight()); }
}
void ThemeRoll::mouseDown(const MouseEvent& e) {
    grabKeyboardFocus();
    proc.endGesture();
    origin = e.getPosition();
    original = notes();
    drag = Drag::None;
    if (e.x >= kKeys && e.y < kRuler) { drag = Drag::Loop; anchorTick = snapNear(tickAt(e.x)); return; }
    if (e.x < kKeys) { proc.preview(jlimit(0, 127, pitchAt(e.y)), 90); return; }
    if (e.mods.isMiddleButtonDown()) { drag = Drag::Pan; anchorTick = (int) scrollX; anchorPitch = (int) scrollY; return; }
    Drag part = Drag::None;
    const int i = hit(e.getPosition(), &part);
    if (i >= 0 && !e.mods.isPopupMenu()) {
        if (e.mods.isShiftDown()) { if (selected.contains(i)) selected.removeValue(i); else selected.add(i); repaint(); return; }
        if (!selected.contains(i)) { selected.clear(); selected.add(i); }
        drag = part; originalSelection = selected; lastPreview = 0;
        anchorTick = notes()[(size_t) i].start; anchorPitch = notes()[(size_t) i].pitch;
        proc.preview(anchorPitch, notes()[(size_t) i].velocity);
        repaint();
        return;
    }
    if (!e.mods.isShiftDown()) selected.clear();
    if (pencil && !e.mods.isPopupMenu() && !e.mods.isShiftDown()) {
        const int t = snapFloor(tickAt(e.x)), p = pitchAt(e.y);
        if (p < kLow || p > kHigh || t >= 16 * kBar) return;
        drag = Drag::Draw; anchorTick = t; anchorPitch = p;
        Note n; n.pitch = p; n.start = t; n.dur = grid(); n.velocity = 96;
        change([&](Notes& v) { v.push_back(n); sortNotes(v); }, "gesture");
        selectOnly({n});
        proc.preview(p, 96);
        return;
    }
    drag = Drag::Band; band = {};
    repaint();
}
void ThemeRoll::selectOnly(const Notes& which) {
    selected.clear();
    for (int i = 0; i < (int) notes().size(); ++i)
        for (auto& w : which) if (notes()[(size_t) i].start == w.start && notes()[(size_t) i].pitch == w.pitch && notes()[(size_t) i].dur == w.dur) selected.add(i);
    repaint();
}
void ThemeRoll::mouseDrag(const MouseEvent& e) {
    const auto d = e.getPosition() - origin;
    switch (drag) {
        case Drag::None: return;
        case Drag::Pan: autoFit = false; scrollX = anchorTick - d.x; scrollY = (float) (anchorPitch - d.y); clampScroll(); repaint(); return;
        case Drag::Loop: {
            const int t = jmax(0, snapNear(tickAt(e.x)));
            proc.loopStart = jmin(t, anchorTick); proc.loopEnd = jmax(t, anchorTick);
            if (proc.loopEnd > proc.loopStart) proc.loopOn = true;
            if (onViewChange) onViewChange();
            repaint();
            return;
        }
        case Drag::Band:
            band = Rectangle<int>(origin, e.getPosition());
            if (!e.mods.isShiftDown()) selected.clear();
            for (int i = 0; i < (int) notes().size(); ++i) if (noteRect(notes()[(size_t) i]).toNearestInt().intersects(band)) selected.add(i);
            repaint();
            return;
        case Drag::Draw: {
            Note n; n.pitch = anchorPitch; n.start = anchorTick; n.velocity = 96;
            n.dur = jmax(grid(), snapFloor(tickAt(e.x)) + grid() - anchorTick);
            change([&](Notes& v) { v = original; v.push_back(n); sortNotes(v); }, "gesture");
            selectOnly({n});
            return;
        }
        default: break;
    }
    if (std::abs(d.x) < 3 && std::abs(d.y) < 3) return;
    if (original.size() != notes().size()) return;
    int dt = snapNear(d.x / pxPerTick), dp = drag == Drag::Move ? -roundToInt((float) d.y / rowH) : 0;
    // Selection indices refer to `original`; recompute from there on every move so nothing accumulates.
    Notes moved;
    std::vector<int> idx;
    for (int i = 0; i < (int) original.size(); ++i) if (originalSelection.contains(i)) idx.push_back(i);
    if (idx.empty()) return;
    for (int i : idx) {
        auto& n = original[(size_t) i];
        if (drag == Drag::Right) dt = jmax(dt, grid() - n.dur);
        else { dt = jmax(dt, -n.start); if (drag == Drag::Left) dt = jmin(dt, n.dur - grid()); }
        dp = jlimit(kLow - n.pitch, kHigh - n.pitch, dp);
    }
    Notes result = original;
    for (int i : idx) {
        auto& n = result[(size_t) i];
        if (drag == Drag::Move) { n.start += dt; n.pitch += dp; }
        if (drag == Drag::Right) n.dur = jmax(grid(), n.dur + dt);
        if (drag == Drag::Left) { n.start += dt; n.dur = jmax(grid(), n.dur - dt); }
        moved.push_back(n);
    }
    sortNotes(result);
    if (drag == Drag::Move && dp != lastPreview) { lastPreview = dp; proc.preview(moved.front().pitch, 90); }
    change([&](Notes& v) { v = result; }, "gesture");
    selectOnly(moved);
}
void ThemeRoll::mouseUp(const MouseEvent& e) {
    if (drag == Drag::Loop && std::abs(e.x - origin.x) < 3) { proc.loopOn = !proc.loopOn; if (onViewChange) onViewChange(); }
    if (drag == Drag::Band) band = {};
    drag = Drag::None;
    proc.endGesture();
    repaint();
}
void ThemeRoll::mouseDoubleClick(const MouseEvent& e) {
    const int i = hit(e.getPosition());
    if (i >= 0) { change([&](Notes& v) { v.erase(v.begin() + i); }); selected.clear(); return; }
    if (!pencil && area().contains(e.getPosition())) {
        Note n; n.pitch = jlimit(kLow, kHigh, pitchAt(e.y)); n.start = snapFloor(tickAt(e.x)); n.dur = grid(); n.velocity = 96;
        change([&](Notes& v) { v.push_back(n); sortNotes(v); });
        selectOnly({n});
    }
}
void ThemeRoll::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    autoFit = false;
    if (e.mods.isCommandDown()) {
        if (e.x < kKeys) { const int p = pitchAt(e.y); rowH = jlimit(6.0f, 24.0f, rowH * (1.0f + w.deltaY)); scrollY = (float) (kHigh - p) * rowH - (float) (e.y - kRuler); }
        else { const double t = tickAt(e.x); pxPerTick = jlimit(0.01, 1.0, pxPerTick * std::exp(w.deltaY)); scrollX = t * pxPerTick - (e.x - kKeys); }
    } else if (e.mods.isShiftDown()) scrollX -= w.deltaY * 300;
    else { scrollY -= w.deltaY * 200; scrollX -= w.deltaX * 300; }
    clampScroll();
    repaint();
}
void ThemeRoll::mouseMagnify(const MouseEvent& e, float f) { autoFit = false; const double t = tickAt(e.x); pxPerTick = jlimit(0.01, 1.0, pxPerTick * f); scrollX = t * pxPerTick - (e.x - kKeys); clampScroll(); repaint(); }

void ThemeRoll::remove() {
    if (selected.isEmpty()) return;
    auto sel = selected;
    selected.clear();
    change([&](Notes& v) { for (int i = sel.size(); --i >= 0;) if (sel[i] < (int) v.size()) v.erase(v.begin() + sel[i]); });
}
void ThemeRoll::nudge(int dt, int dp) {
    Notes moved;
    for (int i : selected) {
        auto n = notes()[(size_t) i];
        n.start += dt; n.pitch += dp;
        if (n.start < 0 || n.pitch < kLow || n.pitch > kHigh) return;
        moved.push_back(n);
    }
    if (moved.empty()) return;
    auto sel = selected;
    change([&](Notes& v) { for (int k = 0; k < sel.size(); ++k) v[(size_t) sel[k]] = moved[(size_t) k]; sortNotes(v); });
    selectOnly(moved);
}
void ThemeRoll::paste(const Notes& src, int at) {
    if (src.empty()) return;
    Notes add = src;
    const int first = src.front().start;
    for (auto& n : add) n.start += at - first;
    change([&](Notes& v) { v.insert(v.end(), add.begin(), add.end()); sortNotes(v); });
    selectOnly(add);
}
void ThemeRoll::paste(const Notes& src) {
    int at = selected.isEmpty() ? fugue::ceilTo(lineEnd(notes()), grid()) : 0;
    for (int i : selected) at = jmax(at, notes()[(size_t) i].end());
    paste(src, at);
}
void ThemeRoll::stepNote(int pitch, int velocity) {
    const int at = lineEnd(notes());
    if (at >= project->subjectLength) { proc.say(ru("Тема заполнена: увеличьте длину, чтобы продолжить пошаговый ввод.")); return; }
    Note n; n.pitch = jlimit(kLow, kHigh, pitch); n.start = fugue::ceilTo(at, grid()); n.dur = grid(); n.velocity = velocity;
    change([&](Notes& v) { v.push_back(n); });
    selectOnly({n});
}
void ThemeRoll::transformSelection(const std::function<Notes(const Notes&, TransformContext&)>& fn) {
    if (notes().empty()) return;
    TransformContext c;
    c.key = project->settings.key; c.length = project->subjectLength; c.grid = grid();
    Notes in, keep;
    const bool part = selected.size() > 0 && selected.size() < (int) notes().size();
    for (int i = 0; i < (int) notes().size(); ++i) (part && !selected.contains(i) ? keep : in).push_back(notes()[(size_t) i]);
    int origin0 = 0;
    if (part) { origin0 = in.front().start; for (auto& n : in) n.start -= origin0; c.length = lineEnd(in); }
    const int oldLength = c.length;
    Notes out = fn(in, c);
    for (auto& n : out) {
        n.start += origin0;
        if (n.pitch < 0 || n.pitch > 127 || n.start < 0) { proc.say(ru("Преобразование выводит ноты за пределы MIDI-диапазона."), true); return; }
    }
    if (!part && (c.length < kPpq || c.length > 16 * kBar)) { proc.say(ru("Преобразование не выполнено: тема должна длиться от 1 доли до 16 тактов."), true); return; }
    Notes result = keep;
    result.insert(result.end(), out.begin(), out.end());
    sortNotes(result);
    proc.edit([&](Project& p) {
        (editCounter ? p.countersubject : p.subject) = result;
        if (!part && !editCounter && c.length != oldLength) p.subjectLength = c.length;
    });
    modelChanged();
    if (part) selectOnly(out); else selected.clear();
}
bool ThemeRoll::handleKey(const KeyPress& k) {
    const auto m = k.getModifiers();
    const int code = k.getKeyCode();
    if (m.isCommandDown()) {
        // Compare key codes, not characters, so that the shortcuts work in the Russian layout too.
        if (code == 'A') { selected.clear(); for (int i = 0; i < (int) notes().size(); ++i) selected.add(i); repaint(); return true; }
        if (code == 'C' || code == 'X') { Notes c; for (int i : selected) c.push_back(notes()[(size_t) i]); if (!c.empty() && onCopy) onCopy(c); if (code == 'X') remove(); return true; }
        if (code == 'V') { if (onPaste) onPaste(); return true; }
        if (code == 'D') { Notes s; for (int i : selected) s.push_back(notes()[(size_t) i]); if (!s.empty()) paste(s, lineEnd(s)); return true; }
        return false;
    }
    if (code == KeyPress::deleteKey || code == KeyPress::backspaceKey) { remove(); return true; }
    if (code == 'B') { pencil = !pencil; if (onViewChange) onViewChange(); return true; }
    if (selected.isEmpty()) return false;
    if (code == KeyPress::upKey) { nudge(0, m.isShiftDown() ? 12 : 1); return true; }
    if (code == KeyPress::downKey) { nudge(0, m.isShiftDown() ? -12 : -1); return true; }
    if (code == KeyPress::leftKey) { nudge(-grid(), 0); return true; }
    if (code == KeyPress::rightKey) { nudge(grid(), 0); return true; }
    return false;
}
