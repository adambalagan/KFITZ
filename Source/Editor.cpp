#include "Editor.h"
using namespace juce;

#define C(x) Colour (0xff000000u | x)
const Theme themes[4] {
    { "Teal",      C(0xc0c0c0), C(0xdfdfdf), C(0xffffff), C(0x808080), C(0x000000), C(0x000000), C(0x000080), C(0x1084d0), C(0xffffff), C(0x008080), C(0xffffff), C(0x000000), C(0x2bff2b), C(0x064f06), C(0xffff00), C(0x008080), C(0xff00ff), C(0xdfdfdf), C(0x000000) },
    { "Hot sauce", C(0xd81414), C(0xf04a3a), C(0xff9a80), C(0x8a0000), C(0x2a0000), C(0xffffff), C(0x000000), C(0x000000), C(0xffe100), C(0xffd800), C(0xffffff), C(0x000000), C(0xffe100), C(0x5a2a00), C(0xffe100), C(0xc22000), C(0xffffff), C(0xffe100), C(0x2a0000) },
    { "Plum",      C(0xb9a6c4), C(0xd3c5db), C(0xf3ebf7), C(0x745f82), C(0x22102e), C(0x22102e), C(0x4a1466), C(0xc25ad8), C(0xffffff), C(0x3d1c55), C(0xffffff), C(0x000000), C(0xff8af0), C(0x4a1f55), C(0xff8af0), C(0x6a2f9a), C(0x7dffea), C(0xe2d8e8), C(0x22102e) },
    { "Night",     C(0x262826), C(0x3a3d3a), C(0x6b706b), C(0x0e0f0e), C(0x000000), C(0x9dff8a), C(0x0a5a1c), C(0x12a034), C(0xeaffea), C(0x050805), C(0x000000), C(0x9dff8a), C(0x2bff2b), C(0x0d3a0d), C(0x2bff2b), C(0x0c6a22), C(0xff3b30), C(0x0a5a1c), C(0xeaffea) },
};
#undef C

Font uiFont (float size, bool bold)
{
   #if JUCE_LINUX
    const char* face = "Liberation Sans";
   #else
    const char* face = "Tahoma";
   #endif
    return Font (FontOptions (face, size + 1.5f, bold ? Font::bold : Font::plain));
}

void bevel (Graphics& g, Rectangle<int> r, const Theme& t, bool sunken)
{
    auto edge = [&] (Colour tl, Colour br)
    {
        g.setColour (tl); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1); g.fillRect (r.getX(), r.getY(), 1, r.getHeight());
        g.setColour (br); g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1); g.fillRect (r.getRight() - 1, r.getY(), 1, r.getHeight());
        r = r.reduced (1);
    };
    if (sunken) { edge (t.lo, t.hi); edge (t.dk, t.lt); } else { edge (t.hi, t.dk); edge (t.lt, t.lo); }
}
static void button (Graphics& g, Rectangle<int> r, const Theme& t, bool on)
{
    g.setColour (on ? t.onBg : t.face); g.fillRect (r); bevel (g, r, t, on);
    g.setColour (on ? t.onTx : t.tx); g.setFont (uiFont (14, on));
}
static void frame (Graphics& g, Rectangle<int> r, const Theme& t) { g.setColour (t.t1); g.drawRect (r, 2); }

// 11 x 13 pixel padlock with an outline, so it reads on any background
void padlock (Graphics& g, int x, int y, const Theme& t)
{
    g.setColour (Colours::black); g.fillRect (x, y + 5, 11, 8); g.fillRect (x + 1, y + 1, 9, 5); g.fillRect (x + 2, y, 7, 1);
    g.setColour (Colour (0xffffd800)); g.fillRect (x + 1, y + 6, 9, 6); g.fillRect (x + 2, y + 1, 7, 2); g.fillRect (x + 2, y + 2, 2, 4); g.fillRect (x + 7, y + 2, 2, 4);
    g.setColour (t.face); g.fillRect (x + 4, y + 3, 3, 2);
    g.setColour (Colours::black); g.fillRect (x + 5, y + 8, 1, 3);
}

// ------------------------------------------------------------------ menus
void Look::drawPopupMenuBackground (Graphics& g, int w, int h) { g.fillAll (t->face); bevel (g, { 0, 0, w, h }, *t, false); }
void Look::getIdealPopupMenuItemSize (const String& s, bool sep, int, int& w, int& h) { h = sep ? 8 : 25; w = GlyphArrangement::getStringWidthInt (uiFont(), s) + 56; }
void Look::drawPopupMenuItem (Graphics& g, const Rectangle<int>& r, bool sep, bool active, bool hot, bool ticked, bool, const String& text, const String&, const Drawable*, const Colour*)
{
    if (sep) { g.setColour (t->lo); g.fillRect (r.getX() + 3, r.getCentreY(), r.getWidth() - 6, 1); g.setColour (t->hi); g.fillRect (r.getX() + 3, r.getCentreY() + 1, r.getWidth() - 6, 1); return; }
    if (hot && active) { g.setColour (t->t1); g.fillRect (r); }
    g.setColour (active ? (hot ? t->tt : t->tx) : t->lo); g.setFont (uiFont());
    if (ticked) { Path p; const float x = (float) r.getX() + 8, y = (float) r.getCentreY(); p.startNewSubPath (x, y); p.lineTo (x + 4, y + 4); p.lineTo (x + 11, y - 5); g.strokePath (p, PathStrokeType (2)); }
    g.drawText (text, r.withTrimmedLeft (28), Justification::centredLeft);
}

// ------------------------------------------------------------------ controls
Control::Control (Main& mm, const char* i) : m (mm), id (i), par (*mm.p.apvts.getParameter (i)), att (par, [this] (float) { repaint(); }) {}
bool Control::locked() const { return m.p.isLocked (id); }
float Control::value() const { return par.convertFrom0to1 (par.getValue()); }
void Control::mouseDown (const MouseEvent& e)
{
    // isCommandDown is Cmd on a Mac and Ctrl on Windows
    ignoring = e.mods.isCommandDown() || e.mods.isPopupMenu();
    if (e.mods.isCommandDown()) m.toggleLock (idAt (e.getPosition()));
    else if (! ignoring) press (e);
}
void Control::mouseEnter (const MouseEvent&) { m.hint = Main::lockKey() + (locked() ? " to unlock " : " to lock ") + m.nameOf (id); m.refresh(); }
void Control::mouseExit (const MouseEvent&) { m.hint = {}; m.refresh(); }

String Knob::text() const
{
    return par.getCurrentValueAsText();
}
void Knob::paint (Graphics& g)
{
    const auto& t = m.t(); const float cx = (float) getWidth() / 2, r = 22.0f, cy = r + 10;
    g.setColour (t.tx);
    for (int i = 0; i <= 10; ++i) { const float a = degreesToRadians (-135.0f + 27.0f * (float) i), s = std::sin (a), c = -std::cos (a); g.drawLine (cx + s * (r + 4), cy + c * (r + 4), cx + s * (r + 9), cy + c * (r + 9), 1.6f); }
    g.setColour (t.lo); g.fillEllipse (cx - r + 1, cy - r + 1, r * 2 + 2, r * 2 + 2);
    g.setColour (t.dk); g.fillEllipse (cx - r - 1, cy - r - 1, r * 2 + 2, r * 2 + 2);
    g.setGradientFill (ColourGradient (t.hi, cx - r * 0.7f, cy - r * 0.7f, t.lo, cx + r * 0.7f, cy + r * 0.7f, false)); g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (t.face); g.fillEllipse (cx - r + 2, cy - r + 2, r * 2 - 4, r * 2 - 4);
    const float a = degreesToRadians (-135.0f + 270.0f * norm()), s = std::sin (a), c = -std::cos (a);
    g.setColour (t.tx); g.drawLine (cx + s * r * 0.28f, cy + c * r * 0.28f, cx + s * r * 0.82f, cy + c * r * 0.82f, 3);

    const int y = (int) (cy + r + 9);
    g.setFont (uiFont()); g.drawText (label, 0, y, getWidth(), 17, Justification::centred);
    Rectangle<int> box (getWidth() / 2 - 34, y + 18, 68, 21);
    g.setColour (locked() ? t.t1 : t.fd); g.fillRect (box); bevel (g, box, t, true);
    g.setColour (locked() ? t.tt : t.ft); g.setFont (uiFont (13, locked())); g.drawText (text(), box, Justification::centred);
    if (locked()) padlock (g, (int) (cx + r) - 1, 1, t);
}
void Knob::press (const MouseEvent& e) { at = norm(); last = e.position; dragging = true; att.beginGesture(); }
void Knob::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    at = jlimit (0.0f, 1.0f, at + ((last.y - e.position.y) + (e.position.x - last.x)) / (e.mods.isShiftDown() ? 900.0f : 200.0f)); last = e.position;
    att.setValueAsPartOfGesture (par.convertFrom0to1 (at));
}
void Knob::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); } }
void Knob::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) att.setValueAsCompleteGesture (par.convertFrom0to1 (par.getDefaultValue())); }
void Control::scrollChoice (float d)
{
    if ((d > 0) != (scrollSum > 0)) scrollSum = 0;
    scrollSum += d;
    if (std::abs (scrollSum) < 0.1f) return;       // a mouse notch is about 0.2, trackpads send many tiny steps
    const int n = par.getNumSteps() - 1, now = roundToInt (value()), next = jlimit (0, n, now + (scrollSum > 0 ? 1 : -1)); scrollSum = 0;
    if (next != now) { att.setValueAsCompleteGesture ((float) next); m.refresh(); }
}
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = scrolled (w);
    if (dragging || d == 0) return;
    att.setValueAsCompleteGesture (par.convertFrom0to1 (jlimit (0.0f, 1.0f, norm() + d * (e.mods.isShiftDown() ? 0.03f : 0.15f))));
}
void Seg::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { scrollChoice (scrolled (w)); }
// over the graphs: scroll moves the first setting, Shift + scroll the second
static void nudge (RangedAudioParameter& q, float d) { q.beginChangeGesture(); q.setValueNotifyingHost (jlimit (0.0f, 1.0f, q.getValue() + d)); q.endChangeGesture(); }
// Small picture of an operator routing. Filled squares are heard, outlined ones shape the square below.
static void routingIcon (Graphics& g, int alg, Rectangle<int> r, Colour c)
{
    static constexpr float at[8][4][2] { { {0,0},{0,1},{0,2},{0,3} }, { {0,0},{0,1},{-.6f,2},{.6f,2} }, { {0,0},{-.6f,1},{-.6f,2},{.6f,1} }, { {0,0},{-.6f,1},{.6f,1},{.6f,2} },
                                         { {-.6f,0},{-.6f,1},{.6f,0},{.6f,1} }, { {-1.2f,0},{0,0},{1.2f,0},{0,1} }, { {-1.2f,0},{0,0},{1.2f,0},{1.2f,1} }, { {-1.65f,0},{-.55f,0},{.55f,0},{1.65f,0} } };
    const auto& al = kfitz::algs[alg]; const float cx = (float) r.getCentreX(), step = 8, top = alg == 0 ? 3.0f : alg < 4 ? 2.0f : alg < 7 ? 1.0f : 0.0f, base = (float) r.getCentreY() + top * step / 2;
    auto p = [&] (int i) { return Point<float> (std::round (cx + at[alg][i][0] * 9), std::round (base - at[alg][i][1] * step)); };
    g.setColour (c);
    for (int i = 0; i < 4; ++i) for (int j = i + 1; j < 4; ++j) if (al.from[i] >> j & 1) g.drawLine ({ p (i), p (j) }, 1.2f);
    for (int i = 0; i < 4; ++i) { const auto q = Rectangle<float> (5, 5).withCentre (p (i)); if (al.out >> i & 1) g.fillRect (q); else { g.fillRect (q); g.setColour (c.contrasting (0.85f)); g.fillRect (q.reduced (1.3f)); g.setColour (c); } }
}
static Path wavePath (int w, Rectangle<float> r)
{
    const auto& t = kfitz::Waves::get().t[(size_t) w]; Path p; const float mid = w == 0 || w == 1 || w == 4 || w == 5 ? 0.5f : 1.0f;
    for (int i = 0; i <= 48; ++i) { const float v = t[(size_t) (i * 4096 / 48)]; const Point<float> q (r.getX() + (float) i / 48 * r.getWidth(), r.getY() + (mid - v * mid) * r.getHeight()); i == 0 ? p.startNewSubPath (q) : p.lineTo (q); }
    return p;
}
void Seg::paint (Graphics& g)
{
    const auto& t = m.t(); const int sel = (int) value(); int x = 0;
    for (int i = 0; i < labels.size(); ++i)
    {
        Rectangle<int> r (x, 3, w[(size_t) i], getHeight() - 6); button (g, r, t, i == sel);
        if (icons == routing) routingIcon (g, i, r, i == sel ? t.onTx : t.tx);
        else g.drawText (labels[i], r, Justification::centred);
        x += r.getWidth() + 3;
    }
    if (locked()) { frame (g, { 0, 1, x - 1, getHeight() - 2 }, t); padlock (g, x + 1, 0, t); }
}
void Seg::press (const MouseEvent& e)
{
    int x = 0;
    for (size_t i = 0; i < w.size(); ++i) { if (e.x >= x && e.x < x + w[i] + 3) { att.setValueAsCompleteGesture ((float) i); m.refresh(); return; } x += w[i] + 3; }
}
void Cell::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); const bool lock = locked(); g.setColour (lock ? t.t1 : t.fd); g.fillRect (r); bevel (g, r, t, true);
    g.setColour (lock ? t.tt : t.ft);
    if (id[0] == 'w') g.strokePath (wavePath ((int) value(), r.toFloat().withSizeKeepingCentre (40, 16)), PathStrokeType (2));
    else { g.setFont (uiFont (14, lock)); g.drawText (par.getCurrentValueAsText(), r, Justification::centred); }
    if (lock) padlock (g, r.getRight() - 14, 3, t);
}
void Cell::press (const MouseEvent& e) { at = norm(); last = e.position; dragging = true; att.beginGesture(); }
void Cell::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    at = jlimit (0.0f, 1.0f, at + ((last.y - e.position.y) + (e.position.x - last.x)) / (e.mods.isShiftDown() ? 900.0f : 200.0f)); last = e.position;
    att.setValueAsPartOfGesture (par.convertFrom0to1 (at));
}
void Cell::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); } }
void Cell::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) att.setValueAsCompleteGesture (par.convertFrom0to1 (par.getDefaultValue())); }
void Cell::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = scrolled (w); if (dragging || d == 0) return;
    if (id[0] == 'w' || id[0] == 'r') return scrollChoice (d);
    att.setValueAsCompleteGesture (par.convertFrom0to1 (jlimit (0.0f, 1.0f, norm() + d * (e.mods.isShiftDown() ? 0.03f : 0.12f))));
}
void OpTag::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); const bool heard = kfitz::algs[(int) m.p.value ("alg")].out >> op & 1;
    g.setColour (heard ? t.tx : t.face); g.fillRect (r); g.setColour (t.tx); g.drawRect (r, 2); g.setColour (heard ? t.face : t.tx); g.setFont (uiFont (14, true)); g.drawText (String (op + 1), r, Justification::centred);
}
void Toggle::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); button (g, r, t, value() > 0.5f);
    if (big) g.setFont (uiFont (18, true));
    g.drawText (label, locked() ? r.withTrimmedLeft (16) : r, Justification::centred);
    if (locked()) { frame (g, r, t); padlock (g, 6, getHeight() / 2 - 7, t); }
}
void Toggle::press (const MouseEvent&) { att.setValueAsCompleteGesture (value() > 0.5f ? 0.0f : 1.0f); m.refresh(); }

void Push::paint (Graphics& g)
{
    button (g, getLocalBounds(), m.t(), down || lit);
    if (big) g.setFont (uiFont (20, true));
    g.drawText (label, getLocalBounds(), Justification::centred);
}

// ------------------------------------------------------------------ screens
static void padlockNote (Graphics& g, Rectangle<int> r, const Theme& t, bool a, bool b, const String& an, const String& bn)
{
    if (! a && ! b) return;
    padlock (g, r.getRight() - 16, r.getY() + 4, t); g.setColour (Colours::white); g.setFont (uiFont (12));
    g.drawText (a && b ? an + ", " + bn : a ? an : bn, r.getRight() - 150, r.getY() + 4, 129, 14, Justification::centredRight);
}
static void handle (Graphics& g, int cx, int cy, const Theme& t)
{
    g.setColour (Colours::white); g.fillRect (cx - 9, cy - 9, 18, 18); g.setColour (Colours::black); g.fillRect (cx - 7, cy - 7, 16, 16); g.setColour (t.ed); g.fillRect (cx - 7, cy - 7, 14, 14);
}

// Always shows four waves of the note, however low it is, and always starts at the same point of the cycle so it stands still.
void Scope::paint (Graphics& g)
{
    const auto& t = m.t(); auto all = getLocalBounds(); g.fillAll (Colours::black); bevel (g, all, t, true); auto r = all.reduced (3); g.reduceClipRegion (r);
    g.setColour (t.grid); for (int x = r.getX() + 20; x < r.getRight(); x += 20) g.fillRect (x, r.getY(), 1, r.getHeight()); for (int y = r.getCentreY() % 20; y < r.getBottom(); y += 20) g.fillRect (r.getX(), y, r.getWidth(), 1);
    constexpr int N = KfitzProcessor::scopeSize; const int span = jlimit (8, N / 2 - 4, (int) (4 * m.p.scopeRate / jlimit (12.0f, 2000.0f, m.p.hz.load()))), pos = m.p.scopePos;
    auto wave = [&] (int i) { return m.p.wave[(size_t) ((pos + i) & (N - 1))].load (std::memory_order_relaxed); }; auto turn = [&] (int i) { return m.p.turn[(size_t) ((pos + i) & (N - 1))].load (std::memory_order_relaxed); };
    int o = N - span - 2; for (int i = o; i > 1 && i > o - span - 8; --i) if (turn (i) < turn (i - 1) - 0.5f) { o = i; break; }
    float peak = 0; for (int i = 0; i < span; i += 2) peak = jmax (peak, std::abs (wave (o + i)));
    Path p; for (int x = 0; x <= r.getWidth(); ++x) { const float v = peak > 0.002f ? wave (o + x * span / r.getWidth()) : 0; const Point<float> q ((float) (r.getX() + x), (float) r.getCentreY() - v * (float) r.getHeight() * 0.72f); x == 0 ? p.startNewSubPath (q) : p.lineTo (q); }
    g.setColour (t.scr); g.strokePath (p, PathStrokeType (2));
}

// ---- screens with a frequency scale
static constexpr double fLo = 20, fHi = 12000;
float FreqView::xOf (double hz, Rectangle<int> r) { return (float) r.getX() + (float) r.getWidth() * (float) (std::log (hz / fLo) / std::log (fHi / fLo)); }
double FreqView::hzOf (float x, Rectangle<int> r) { return fLo * std::pow (fHi / fLo, (x - (float) r.getX()) / (float) r.getWidth()); }
RangedAudioParameter& FreqView::other (const char* i) const { return *m.p.apvts.getParameter (i); }
void FreqView::pull (RangedAudioParameter& q, double plain) { const auto& a = q.getNormalisableRange(); q.setValueNotifyingHost (q.convertTo0to1 ((float) jlimit ((double) a.start, (double) a.end, plain))); }
void FreqView::screen (Graphics& g, Rectangle<int> r)
{
    const auto& t = m.t(); g.setColour (t.grid); for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) g.fillRect ((int) xOf (f, r), r.getY(), 1, r.getHeight()); for (int i = 1; i < 4; ++i) g.fillRect (r.getX(), r.getY() + r.getHeight() * i / 4, r.getWidth(), 1);
    constexpr int N = KfitzProcessor::scopeSize, F = 8192; const double sr = m.p.scopeRate; const float X = (float) r.getX(), w = (float) r.getWidth(), h = (float) r.getHeight(), Y = (float) r.getY();
    data.fill (0); const int pos = m.p.scopePos;
    for (int i = 0; i < F; ++i) data[(size_t) i] = m.p.wave[(size_t) ((pos + N - F + i) & (N - 1))].load (std::memory_order_relaxed) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / F));
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    for (size_t i = 0; i < level.size(); ++i) level[i] = jmax (jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (data[i] / (F / 4)) + 72) / 72), level[i] * 0.86f);
    g.setColour (t.ef);
    for (float x = 0; x < w; x += 5)
    {
        const double a = hzOf (X + x, r) / sr * F, b = hzOf (X + x + 5, r) / sr * F; float v = 0;
        if (b - a < 1) { const int i = (int) ((a + b) / 2); const float q = (float) ((a + b) / 2 - i); v = level[(size_t) i] * (1 - q) + level[(size_t) i + 1] * q; }
        else for (int i = (int) a; i <= jmin (F / 2 - 1, (int) b); ++i) v = jmax (v, level[(size_t) i]);
        if (v > 0.01f) g.fillRect (X + x, Y + h - v * h * 0.92f, 4.0f, v * h * 0.92f);
    }
}
void FreqView::scale (Graphics& g, Rectangle<int> r)
{
    g.setColour (Colours::white); g.setFont (uiFont (12)); for (auto [f, s] : { std::pair<double, const char*> { 50, "50" }, { 200, "200" }, { 1000, "1k" }, { 5000, "5k" } }) g.drawText (s, (int) xOf (f, r) + 3, r.getBottom() - 16, 40, 15, Justification::centredLeft);
}
static void sharedCurve (Graphics& g, Rectangle<int> r, const Theme& t, const std::function<float (float)>& y)
{
    const float X = (float) r.getX(), w = (float) r.getWidth(), low = (float) r.getBottom() + 8; Path p;
    for (float x = 0; x <= w; x += 2) { const Point<float> q (X + x, jmin (low, y (X + x))); x == 0 ? p.startNewSubPath (q) : p.lineTo (q); }
    g.setColour (t.ec); g.strokePath (p, PathStrokeType (2.5f)); p.lineTo (X + w, low); p.lineTo (X, low); p.closeSubPath(); g.setColour (t.ec.withAlpha (0.16f)); g.fillPath (p);
}

// ---- filter
static constexpr double dTop = 26, dBot = -36;
static double resPeak (double res) { return res / 100 * 20; }
static double baseHz (const KfitzProcessor& p) { return p.note < 0 ? 65.4 : 440 * std::exp2 ((p.note + 12 * (p.value ("octave") - 2) - 69) / 12); }
FilterView::FilterView (Main& mm) : FreqView (mm, "cut"), resPar (other ("res")) { setMouseCursor (MouseCursor::CrosshairCursor); }
void FilterView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); auto r = getLocalBounds().reduced (3); g.reduceClipRegion (r); screen (g, r);
    const double res = m.p.value ("res"), cut = value() * baseHz (m.p), hp = m.p.value ("hpHz"); const int mode = (int) m.p.value ("hpMode"), slope = (int) m.p.value ("hpSlope");
    auto fy = [&] (double d) { return (float) r.getY() + (float) r.getHeight() * (float) ((dTop - d) / (dTop - dBot)); };
    sharedCurve (g, r, t, [&] (float x) { const double f = hzOf (x, r); double d = kfitz::Ladder::curve (res, f / (kfitz::openUp (value()) * baseHz (m.p))); if (mode > 0) d += kfitz::db (kfitz::hpGain (f / hp, slope)); return fy (d); });
    if (mode > 0) { g.setColour (t.ec.withAlpha (0.6f)); for (int y = r.getY(); y < r.getBottom(); y += 6) g.fillRect ((int) xOf (hp, r), y, 1, 3); }
    scale (g, r); handle (g, jlimit (r.getX() + 9, r.getRight() - 9, (int) xOf (cut, r)), jmax (r.getY() + 9, (int) fy (resPeak (res))), t);
    padlockNote (g, r, t, locked(), m.p.isLocked ("res"), "Cutoff", "Resonance");
}
void FilterView::press (const MouseEvent& e) { dragging = true; att.beginGesture(); resPar.beginChangeGesture(); move (e); }
void FilterView::move (const MouseEvent& e)
{
    const auto r = getLocalBounds().reduced (3); pull (par, e.position.x > (float) r.getRight() - 12 ? 256 : hzOf (e.position.x, r) / baseHz (m.p));
    pull (resPar, (dTop - (e.position.y - (float) r.getY()) / (float) r.getHeight() * (dTop - dBot)) / 20 * 100);
}
void FilterView::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); resPar.endChangeGesture(); } }
void FilterView::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) for (auto* q : { &par, &resPar }) nudge (*q, q->getDefaultValue() - q->getValue()); }
void FilterView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const float d = scrolled (w) * 0.15f; if (! dragging && d != 0) nudge (e.mods.isShiftDown() ? resPar : par, d); }

// ---- saturation EQ
static constexpr const char* toneIds[3][2] { { "tLo", "tLoHz" }, { "tMid", "tMidHz" }, { "tHi", "tHiHz" } };
static float toneY (double decibels, Rectangle<int> r) { return (float) r.getBottom() - 12 - (float) (decibels / 18) * (float) (r.getHeight() - 24); }
ToneView::ToneView (Main& mm) : FreqView (mm, "tMid") { setMouseCursor (MouseCursor::CrosshairCursor); }
int ToneView::nearest (Point<int> q) const
{
    const auto r = getLocalBounds().reduced (3); int best = 0; float d = 1e9f;
    for (int i = 0; i < 3; ++i) if (const float x = std::abs (xOf (m.p.value (toneIds[i][1]), r) - (float) q.x); x < d) { d = x; best = i; }
    return best;
}
String ToneView::idAt (Point<int> q) const { return toneIds[nearest (q)][0]; }
void ToneView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); auto r = getLocalBounds().reduced (3); g.reduceClipRegion (r); screen (g, r);
    std::array<kfitz::Band, 3> b; for (int i = 0; i < 3; ++i) { b[(size_t) i].kind = i; b[(size_t) i].set (m.p.value (toneIds[i][0]), m.p.value (toneIds[i][1]), 0); } const double mix = m.p.value ("tMix") / 100;
    sharedCurve (g, r, t, [&] (float x) { double a = 1, c = 0; for (auto& q : b) { double re, im; q.at (hzOf (x, r), re, im); a += re * mix; c += im * mix; } return toneY (kfitz::db (std::hypot (a, c)), r); });
    scale (g, r); String locks;
    for (int i = 0; i < 3; ++i) { handle (g, (int) xOf (m.p.value (toneIds[i][1]), r), (int) toneY (m.p.value (toneIds[i][0]), r), t); if (m.p.isLocked (toneIds[i][0])) locks << (locks.isEmpty() ? "" : ", ") << (i == 0 ? "Low" : i == 1 ? "Mid" : "High"); }
    padlockNote (g, r, t, locks.isNotEmpty(), false, locks, {});
}
void ToneView::press (const MouseEvent& e) { band = nearest (e.getPosition()); dragging = true; for (auto* i : toneIds[band]) other (i).beginChangeGesture(); move (e); }
void ToneView::move (const MouseEvent& e)
{
    const auto r = getLocalBounds().reduced (3); pull (other (toneIds[band][1]), hzOf (e.position.x, r)); pull (other (toneIds[band][0]), ((float) r.getBottom() - 12 - e.position.y) / (float) (r.getHeight() - 24) * 18);
}
void ToneView::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; for (auto* i : toneIds[band]) other (i).endChangeGesture(); } }
void ToneView::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) for (auto* i : toneIds[nearest (e.getPosition())]) { auto& q = other (i); nudge (q, q.getDefaultValue() - q.getValue()); } }
void ToneView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const float d = scrolled (w) * 0.15f; if (! dragging && d != 0) nudge (other (toneIds[nearest (e.getPosition())][e.mods.isShiftDown() ? 1 : 0]), d); }

// ---- compressor
static constexpr const char* splitIds[2] { "xLo", "xHi" };
CompView::CompView (Main& mm) : FreqView (mm, "xLo") { setMouseCursor (MouseCursor::LeftRightResizeCursor); }
String CompView::idAt (Point<int> q) const { const auto r = getLocalBounds().reduced (3); return splitIds[std::abs (xOf (m.p.value ("xHi"), r) - (float) q.x) < std::abs (xOf (m.p.value ("xLo"), r) - (float) q.x) ? 1 : 0]; }
void CompView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); auto r = getLocalBounds().reduced (3); g.reduceClipRegion (r); screen (g, r);
    const int a = (int) xOf (m.p.value ("xLo"), r), b = (int) xOf (m.p.value ("xHi"), r), edge[4] { r.getX(), a, b, r.getRight() }; const bool on = m.p.value ("comp") > 0.5f; static constexpr const char* names[3] { "Low", "Mid", "High" };
    for (int i = 0; i < 3; ++i)
    {
        auto& v = shown[(size_t) i]; v += (m.p.squeeze[(size_t) i].load() - v) * 0.5f; const Rectangle<int> z (edge[i] + 2, r.getY(), edge[i + 1] - edge[i] - 4, r.getHeight()); const int h = roundToInt (jmin (1.0f, v / 20) * (float) r.getHeight());
        g.setColour (t.ec.withAlpha (0.45f)); g.fillRect (z.withHeight (h)); g.setColour (t.ec); g.fillRect (z.withHeight (2).translated (0, jmax (0, h - 2)));
        g.setColour (Colours::white); g.setFont (uiFont (13, true)); g.drawText (names[i], z.withTrimmedTop (r.getHeight() / 2 - 16).withHeight (16), Justification::centred);
        g.setFont (uiFont (12)); g.drawText (! on ? String ("off") : v < 0.05f ? String ("0 dB") : "-" + String (v, 1) + " dB", z.withTrimmedTop (r.getHeight() / 2).withHeight (16), Justification::centred);
    }
    for (int x : { a, b }) { g.setColour (Colours::white); g.fillRect (x - 1, r.getY(), 2, r.getHeight()); handle (g, x, r.getBottom() - 13, t); }
    padlockNote (g, r, t, m.p.isLocked ("xLo"), m.p.isLocked ("xHi"), "Low split", "High split");
}
void CompView::press (const MouseEvent& e) { line = idAt (e.getPosition()) == "xHi" ? 1 : 0; dragging = true; other (splitIds[line]).beginChangeGesture(); move (e); }
void CompView::move (const MouseEvent& e) { pull (other (splitIds[line]), hzOf (e.position.x, getLocalBounds().reduced (3))); }
void CompView::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; other (splitIds[line]).endChangeGesture(); } }
void CompView::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) { auto& q = *m.p.apvts.getParameter (idAt (e.getPosition())); nudge (q, q.getDefaultValue() - q.getValue()); } }
void CompView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const float d = scrolled (w) * 0.15f; if (! dragging && d != 0) nudge (*m.p.apvts.getParameter (idAt (e.getPosition())), d); }

// ---- pitch envelope. Up and down is the amount, left and right the time.
// Small amounts get more room than large ones.
static double amtY (double st) { return std::copysign (std::pow (std::abs (st) / 48, 0.6), st); }
static double timeX (double ms) { return std::sqrt (jlimit (0.0, 1.0, ms / 1000)); }
PitchView::PitchView (Main& mm) : Control (mm, "pAmt"), timePar (*mm.p.apvts.getParameter ("pTime")) { setMouseCursor (MouseCursor::CrosshairCursor); }
void PitchView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); auto r = getLocalBounds().reduced (3); g.reduceClipRegion (r);
    const auto in = r.reduced (11, 11).toFloat();
    auto px = [&] (double ms) { return in.getX() + in.getWidth() * (float) timeX (ms); }; auto py = [&] (double st) { return in.getCentreY() - in.getHeight() / 2 * (float) amtY (st); };
    g.setColour (t.grid); for (double ms : { 0., 10., 50., 100., 250., 500., 1000. }) g.fillRect ((int) px (ms), r.getY(), 1, r.getHeight()); for (int st = -48; st <= 48; st += 12) g.fillRect (r.getX(), (int) py (st), r.getWidth(), st == 0 ? 2 : 1);
    const double amt = value(), time = m.p.value ("pTime"), k = kfitz::curveK (m.p.value ("pCurve"));
    Path p; p.startNewSubPath (px (0), py (amt)); for (int i = 1; i <= 120; ++i) { const double x = (double) i / 120 * (double) i / 120; p.lineTo (px (x * time), py (amt * kfitz::fall (x, k))); } p.lineTo ((float) r.getRight(), py (0));
    Path f (p); f.lineTo ((float) r.getRight(), py (0)); f.lineTo (px (0), py (0)); f.closeSubPath(); g.setColour (t.ec.withAlpha (0.16f)); g.fillPath (f);
    g.setColour (t.ec); g.strokePath (p, PathStrokeType (2.5f));
    g.setColour (t.ec.withAlpha (0.5f)); for (float x = px (0); x < px (time); x += 6) g.fillRect (x, py (amt), 3.0f, 1.0f); for (float y = jmin (py (0), py (amt)); y < jmax (py (0), py (amt)); y += 6) g.fillRect (px (time), y, 1.0f, 3.0f);
    g.setColour (Colours::white); g.setFont (uiFont (12)); for (int ms : { 50, 250, 500 }) g.drawText (String (ms) + " ms", (int) px (ms) + 4, r.getBottom() - 17, 60, 15, Justification::centredLeft);
    handle (g, (int) px (time), (int) py (amt), t);
    padlockNote (g, r, t, locked(), m.p.isLocked ("pTime"), "Amount", "Time");
}
void PitchView::press (const MouseEvent& e) { dragging = true; att.beginGesture(); timePar.beginChangeGesture(); move (e); }
void PitchView::move (const MouseEvent& e)
{
    const auto in = getLocalBounds().reduced (14).toFloat(); const double x = jlimit (0.0f, 1.0f, (e.position.x - in.getX()) / in.getWidth());
    const double up = (in.getCentreY() - e.position.y) / (in.getHeight() / 2); double st = std::copysign (std::pow (std::abs (up), 1 / 0.6) * 48, up); if (! e.mods.isShiftDown()) st = std::round (st);   // whole semitones, Shift for in between
    att.setValueAsPartOfGesture ((float) jlimit (-48.0, 48.0, st)); timePar.setValueNotifyingHost (timePar.convertTo0to1 ((float) jlimit (5.0, 1000.0, x * x * 1000)));
}
void PitchView::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); timePar.endChangeGesture(); } }
void PitchView::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) for (auto* q : { &par, &timePar }) nudge (*q, q->getDefaultValue() - q->getValue()); }
void PitchView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const float d = scrolled (w) * 0.15f; if (! dragging && d != 0) nudge (e.mods.isShiftDown() ? timePar : par, d); }

// ------------------------------------------------------------------ the keyboard
static bool isBlack (int n) { return MidiMessage::isMidiNoteBlack (n); }
static int whiteIndex (int n) { int c = 0; for (int i = Keys::lowest; i < n; ++i) c += ! isBlack (i); return c; }
Rectangle<int> Keys::area (int n) const
{
    const double w = (double) getWidth() / whites; const int i = whiteIndex (n), x = roundToInt (i * w);
    if (isBlack (n)) return { x - 8, 0, 16, getHeight() * 3 / 5 };
    return { x, 0, roundToInt ((i + 1) * w) - x, getHeight() };
}
int Keys::keyAt (Point<int> q) const
{
    for (int black = 1; black >= 0; --black) for (int n = lowest; n <= lowest + 36; ++n) if (isBlack (n) == (black == 1) && area (n).contains (q)) return n;
    return -1;
}
void Keys::play (int n) { if (n == now) return; const int was = now; now = n; if (n >= 0) m.p.keyState.noteOn (1, n, 100 / 127.0f); if (was >= 0) m.p.keyState.noteOff (1, was, 0); check(); }
void Keys::check() { uint64 v = 0; for (int i = 0; i <= 36; ++i) if (m.p.keyState.isNoteOnForChannels (0xffff, lowest + i)) v |= (uint64) 1 << i; if (v != shown) { shown = v; repaint(); } }
void Keys::paint (Graphics& g)
{
    const auto& t = m.t(); const Colour lit = t.t2 == Colours::black ? t.onBg : t.t2, litText = t.t2 == Colours::black ? t.onTx : t.tt;
    for (int black = 0; black < 2; ++black) for (int i = 0; i <= 36; ++i)
    {
        const int n = lowest + i; if (isBlack (n) != (black == 1)) continue;
        const auto r = area (n); const bool dn = (shown >> i) & 1;
        g.setColour (Colours::black); g.fillRect (black ? r : r.withWidth (r.getWidth() + 1)); g.setColour (dn ? lit : black ? Colours::black : Colours::white); g.fillRect (r.reduced (1));
        if (black && ! dn) { g.setColour (Colour (0xff808080)); g.fillRect (r.getX() + 2, r.getY() + 1, 2, r.getHeight() - 7); }
        if (! black && n % 12 == 0) { g.setColour (dn ? litText : Colours::black); g.setFont (uiFont (11)); g.drawText (kfitz::noteText (n), r.withTrimmedTop (r.getHeight() - 17), Justification::centred); }
    }
}

// ------------------------------------------------------------------ the window
enum { soundTab, filterTab, toneTab, compTab, pitchTab, playTab, patchTab, tabCount };
static const char* tabNames[] { "Sound", "Filter", "Tone", "Compressor", "Pitch", "Playing", "Patches" };
static const Rectangle<int> tabArea[] { { 15, 386, 68, 40 }, { 83, 386, 60, 40 }, { 143, 386, 60, 40 }, { 203, 386, 108, 40 }, { 311, 386, 62, 40 }, { 373, 386, 76, 40 }, { 449, 386, 80, 40 } };
static const char* menuNames[] { "Patches", "Colors", "Keyboard", "Locks" };
static const Rectangle<int> menuArea[] { { 5, 31, 72, 26 }, { 77, 31, 62, 26 }, { 139, 31, 80, 26 }, { 219, 31, 60, 26 } };

static PropertiesFile::Options prefs() { PropertiesFile::Options o; o.applicationName = "KFITZ"; o.filenameSuffix = ".settings"; o.folderName = "KFITZ"; o.osxLibrarySubFolder = "Application Support"; return o; }

int savedColour() { return jlimit (0, 3, PropertiesFile (prefs()).getIntValue ("colour", 0)); }

String Main::lockKey()
{
   #if JUCE_MAC
    return "Cmd-click";
   #else
    return "Ctrl-click";
   #endif
}

void Main::Page::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (t.face); bevel (g, getLocalBounds(), t, false);
    g.setColour (t.tx); g.setFont (uiFont()); for (auto& [r, s] : labels) g.drawText (s, r, Justification::centredLeft);
}
void Main::Name::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); g.setColour (t.fd); g.fillRect (r); bevel (g, r, t, true); g.setColour (t.ft); g.setFont (uiFont (18, true));
    g.drawText (String (kfitz::patches()[(size_t) m.p.patch].name) + (m.edited ? " (edited)" : ""), r, Justification::centred);
    Path a; const float x = (float) r.getRight() - 20, y = (float) r.getCentreY(); a.addTriangle (x - 5, y - 2, x + 5, y - 2, x, y + 4); g.fillPath (a);
}
void Main::Name::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const float d = Control::scrolled (w); if ((d > 0) != (sum > 0)) sum = 0; sum += d;
    if (std::abs (sum) >= 0.1f) { m.stepPatch (sum > 0 ? -1 : 1); sum = 0; }
}
void Main::stepPatch (int by) { const int n = (int) kfitz::patches().size(); p.loadPatch ((p.patch + by + n) % n); refresh(); }

Main::Main (KfitzProcessor& pr) : p (pr)
{
    setSize (W, height()); look.t = &t(); setLookAndFeel (&look);
    scopeV = add<Scope> (*this, { 15, 66, 570, 104 });
    add<Push> (*this, { 15, 178, 40, 36 }, "<")->onClick = [this] { stepPatch (-1); };
    add<Name> (*this, { 58, 178, 484, 36 });
    add<Push> (*this, { 545, 178, 40, 36 }, ">")->onClick = [this] { stepPatch (1); };

    int x = 13;
    for (auto [id, name] : { std::pair<const char*, const char*> { "attack", "Attack" }, { "decay", "Decay" }, { "sustain", "Sustain" }, { "release", "Release" }, { "glide", "Glide" }, { "drive", "Drive" }, { "vol", "Volume" } })
        { add<Knob> (*this, { x, 222, 80, 104 }, id, name); x += 82; }
    add<Seg> (*this, { 15, 329, 454, 50 }, "driveType", StringArray { "Soft", "Valve", "Tape", "Diode", "Fold", "Crush" }, std::vector<int> (6, 72));
    add<Push> (*this, { 475, 332, 110, 44 }, "Reset")->onClick = [this] { p.resetSound(); refresh(); };

    for (auto& pg : pages) { pg = std::make_unique<Page> (*this); pg->setBounds (15, 426, 570, 262); addChildComponent (*pg); }
    using Names = std::vector<std::pair<const char*, const char*>>;
    auto knobs = [this] (Component& pg, int x0, int y, int step, int w, const Names& n) { std::vector<Component*> made; for (auto& [id, name] : n) { made.push_back (add<Knob> (pg, { x0, y, w, 104 }, id, name)); x0 += step; } return made; };

    {
        auto& pg = *pages[soundTab]; add<Seg> (pg, { 12, 9, 160, 44 }, "engine", StringArray { "FM", "Analog" }, std::vector<int> { 62, 78 });
        fmOnly.push_back (add<Seg> (pg, { 180, 9, 380, 44 }, "alg", StringArray { "", "", "", "", "", "", "", "" }, std::vector<int> (8, 44), Seg::routing));
        static constexpr const char* ids[4][5] { { "w1", "r1", "l1", "d1", "h1" }, { "w2", "r2", "l2", "d2", "h2" }, { "w3", "r3", "l3", "d3", "h3" }, { "w4", "r4", "l4", "d4", "h4" } };
        for (int o = 0; o < 4; ++o) { const int y = 78 + o * 44; fmOnly.push_back (add<OpTag> (pg, { 14, y + 7, 24, 24 }, o)); for (int c = 0; c < 5; ++c) fmOnly.push_back (add<Cell> (pg, { 46 + c * 82, y, 78, 38 }, ids[o][c])); }
        for (auto* k : knobs (pg, 462, 51, 0, 98, { { "bright", "Bright" } })) fmOnly.push_back (k);
        for (auto* k : knobs (pg, 462, 157, 0, 98, { { "fb", "Feedback" } })) fmOnly.push_back (k);
        for (auto* k : knobs (pg, 14, 51, 92, 84, { { "saw", "Saw" }, { "pulse", "Pulse" }, { "sub", "Sub" }, { "noise", "Noise" } })) analogOnly.push_back (k);
        for (auto* k : knobs (pg, 14, 157, 92, 84, { { "width", "Width" }, { "pwm", "Movement" }, { "pwmHz", "Speed" } })) analogOnly.push_back (k);
        analogOnly.push_back (add<Seg> (pg, { 384, 85, 182, 44 }, "subType", StringArray { "-1", "-2", "-2 pulse" }, std::vector<int> { 48, 48, 72 }));
    }
    {
        auto& pg = *pages[filterTab]; add<FilterView> (pg, { 12, 12, 546, 98 }); knobs (pg, 14, 157, 108, 100, { { "cut", "Cutoff" }, { "res", "Resonance" }, { "fEnv", "Envelope" }, { "fDec", "Env decay" }, { "hpHz", "High pass" } });
        pg.labels = { { { 14, 116, 80, 38 }, "High pass" }, { { 366, 116, 44, 38 }, "Slope" } };
        add<Seg> (pg, { 88, 113, 262, 44 }, "hpMode", StringArray { "Off", "Normal", "Linear phase" }, std::vector<int> { 50, 76, 114 }); add<Seg> (pg, { 412, 113, 152, 44 }, "hpSlope", StringArray { "12", "24", "48" }, std::vector<int> (3, 44));
    }
    {
        auto& pg = *pages[toneTab]; add<ToneView> (pg, { 12, 12, 546, 98 }); add<Seg> (pg, { 12, 113, 556, 44 }, "tType", StringArray { "Tube", "Warm", "Solid", "Tape", "Diode", "Clean" }, std::vector<int> (6, 88));
        knobs (pg, 10, 157, 79, 76, { { "tLo", "Low" }, { "tLoHz", "Low freq" }, { "tMid", "Mid" }, { "tMidHz", "Mid freq" }, { "tHi", "High" }, { "tHiHz", "High freq" }, { "tMix", "Mix" } });
    }
    {
        auto& pg = *pages[compTab]; add<CompView> (pg, { 12, 12, 546, 98 }); add<Toggle> (pg, { 12, 116, 268, 36 }, "comp", "Compressor"); pg.labels = { { { 294, 116, 270, 36 }, "Low, Mid and High set the tightness." } };
        knobs (pg, 14, 157, 91, 88, { { "cLo", "Low" }, { "cMid", "Mid" }, { "cHi", "High" }, { "xLo", "Low split" }, { "xHi", "High split" }, { "cMix", "Mix" } });
    }
    {
        auto& pg = *pages[pitchTab]; add<PitchView> (pg, { 12, 12, 546, 134 }); knobs (pg, 14, 152, 100, 84, { { "pAmt", "Amount" }, { "pTime", "Time" }, { "pCurve", "Curve" } });
        pg.labels = { { { 330, 172, 230, 18 }, "Up starts high and drops." }, { { 330, 192, 230, 18 }, "Down starts low and rises." }, { { 330, 212, 230, 18 }, "Drag the square, or scroll." } };
    }
    {
        auto& pg = *pages[playTab]; pg.labels = { { { 14, 104, 220, 18 }, "Glide on" }, { { 14, 180, 220, 18 }, "Octave" } };
        add<Toggle> (pg, { 14, 12, 289, 40 }, "hit", "Extra attack");
        add<Seg> (pg, { 14, 53, 310, 44 }, "hitType", StringArray { "Click", "Knock", "Snap", "Thump" }, std::vector<int> (4, 70));
        add<Seg> (pg, { 14, 122, 310, 44 }, "glideOn", StringArray { "Overlapping notes", "Every note" }, std::vector<int> { 160, 126 });
        add<Seg> (pg, { 14, 198, 310, 44 }, "octave", StringArray { "-2", "-1", "0", "+1", "+2" }, std::vector<int> (5, 55));
        knobs (pg, 354, 12, 106, 100, { { "hitAmt", "Attack amount" }, { "velo", "Velocity" } }); knobs (pg, 354, 134, 106, 100, { { "bend", "Bend range" } });
    }
    for (int i = 0; i < (int) kfitz::patches().size(); ++i)
    {
        auto* b = add<Push> (*pages[patchTab], { 12 + i % 3 * 183, 9 + i / 3 * 31, 180, 29 }, kfitz::patches()[(size_t) i].name);
        b->onClick = [this, i] { p.loadPatch (i); refresh(); }; patchBtns.push_back (b);
    }
    keys = add<Keys> (*this, { 14, 722, 572, 92 }); keys->setVisible (p.keyboard);
    showTab (0); refresh(); startTimerHz (40);
}
Main::~Main() { setLookAndFeel (nullptr); }

void Main::paint (Graphics& g)
{
    const auto& th = t(); g.fillAll (th.face); bevel (g, getLocalBounds(), th, false);
    g.setGradientFill (ColourGradient (th.t1, 3, 0, th.t2, (float) W - 3, 0, false)); g.fillRect (3, 3, W - 6, 26);
    g.setColour (th.tt); g.setFont (uiFont (14, true)); g.drawText ("KFITZ", 11, 3, 300, 26, Justification::centredLeft);
    for (int i = 0; i < 3; ++i)
    {
        Rectangle<int> r (W - 77 + i * 24, 6, 22, 20); g.setColour (th.face); g.fillRect (r); bevel (g, r, th, false); g.setColour (th.tx);
        if (i == 0) g.fillRect (r.getX() + 5, r.getBottom() - 7, 8, 2);
        if (i == 1) { g.drawRect (r.getX() + 5, r.getY() + 4, 11, 10); g.fillRect (r.getX() + 5, r.getY() + 5, 11, 1); }
        if (i == 2) { g.drawLine ((float) r.getX() + 6, (float) r.getY() + 5, (float) r.getX() + 15, (float) r.getY() + 14, 2); g.drawLine ((float) r.getX() + 15, (float) r.getY() + 5, (float) r.getX() + 6, (float) r.getY() + 14, 2); }
    }
    const auto count = (int) p.lockedIds().size();
    for (int i = 0; i < 4; ++i)
    {
        const bool hot = menuHover == i, pressed = i == 2 && p.keyboard && ! hot; auto r = menuArea[i];
        if (hot) { g.setColour (th.t1); g.fillRect (r); }
        if (pressed) { g.setColour (th.onBg); g.fillRect (r.reduced (1, 2)); bevel (g, r.reduced (1, 2), th, true); }
        g.setColour (hot ? th.tt : pressed ? th.onTx : th.tx); g.setFont (uiFont());
        g.drawText (String (menuNames[i]) + (i == 3 && count > 0 ? " (" + String (count) + ")" : String()), r.withWidth (i == 3 ? 90 : r.getWidth()).withTrimmedLeft (8), Justification::centredLeft);
    }
    for (int k = 0; k < 2; ++k) for (int i = 0; i < tabCount; ++i)
    {
        if ((i == tab) != (k == 1)) continue;
        auto r = i == tab ? tabArea[i].expanded (2, 0).withTrimmedBottom (-2) : tabArea[i].withTrimmedTop (4);
        g.setColour (th.face); g.fillRect (r); g.setColour (th.hi); g.fillRect (r.getX(), r.getY() + 2, 1, r.getHeight() - 2); g.fillRect (r.getX() + 2, r.getY(), r.getWidth() - 4, 1); g.fillRect (r.getX() + 1, r.getY() + 1, 1, 1);
        g.setColour (th.dk); g.fillRect (r.getRight() - 1, r.getY() + 2, 1, r.getHeight() - 2); g.setColour (th.lo); g.fillRect (r.getRight() - 2, r.getY() + 1, 1, r.getHeight() - 1);
        g.setColour (th.tx); g.setFont (uiFont (14, i == tab)); g.drawText (tabNames[i], r, Justification::centred);
    }
    auto cell = [&] (Rectangle<int> r, const String& s) { g.setColour (th.lo); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1); g.fillRect (r.getX(), r.getY(), 1, r.getHeight()); g.setColour (th.hi); g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1); g.fillRect (r.getRight() - 1, r.getY(), 1, r.getHeight()); g.setColour (th.tx); g.setFont (uiFont()); g.drawText (s, r.reduced (8, 0), Justification::centredLeft); };
    cell ({ 5, 692, 390, 23 }, hint.isNotEmpty() ? hint : "Patch: " + String (kfitz::patches()[(size_t) p.patch].name) + (edited ? " (edited)" : ""));
    cell ({ 398, 692, 197, 23 }, lastNote);
}
void Main::mouseMove (const MouseEvent& e) { int h = -1; for (int i = 0; i < 4; ++i) if (menuArea[i].contains (e.getPosition())) h = i; if (h != menuHover) { menuHover = h; repaint (0, 28, W, 32); } }
void Main::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < tabCount; ++i) if (tabArea[i].contains (e.getPosition())) return showTab (i);
    for (int i = 0; i < 4; ++i) if (menuArea[i].contains (e.getPosition())) return i == 2 ? setKeyboard (! p.keyboard) : openMenu (i);
}
void Main::showTab (int i) { tab = i; for (int k = 0; k < tabCount; ++k) pages[(size_t) k]->setVisible (k == i); refresh(); }
void Main::setKeyboard (bool on) { p.keyboard = on; keys->setVisible (on); setSize (W, height()); if (onHeight) onHeight(); menuHover = -1; repaint(); }

void Main::openMenu (int which)
{
    PopupMenu menu; const auto ids = std::vector<String> (p.lockedIds().begin(), p.lockedIds().end());
    if (which == 0) for (int i = 0; i < (int) kfitz::patches().size(); ++i) { if (i == 12) menu.addColumnBreak(); menu.addItem (i + 1, kfitz::patches()[(size_t) i].name, true, i == p.patch); }
    if (which == 1) for (int i = 0; i < 4; ++i) menu.addItem (i + 1, themes[i].name, true, i == p.colour);
    if (which == 3)
    {
        if (ids.empty()) menu.addItem (900, lockKey() + " a control to lock it", false);
        for (int i = 0; i < (int) ids.size(); ++i) menu.addItem (i + 1, nameOf (ids[(size_t) i]), true, true);
        menu.addSeparator(); menu.addItem (901, "Unlock all", ! ids.empty());
    }
    menuHover = which; repaint();
    menu.setLookAndFeel (&look);
    menu.showMenuAsync (PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (menuArea[which])),
        [safe = SafePointer<Main> (this), which, ids] (int r)
        {
            if (safe == nullptr) return;
            safe->menuHover = -1;
            if (r > 0 && which == 0) safe->p.loadPatch (r - 1);
            if (r > 0 && which == 1) safe->setColour (r - 1);
            if (r > 0 && which == 3) { if (r == 901) safe->p.unlockAll(); else if (r <= (int) ids.size()) safe->p.setLocked (ids[(size_t) r - 1], false); }
            safe->refresh();
        });
}
void Main::setColour (int c)
{
    p.colour = c; look.t = &t();
    PropertiesFile f (prefs()); f.setValue ("colour", c); f.saveIfNeeded();   // new copies open in your last color
    refresh();
}
void Main::toggleLock (const String& id) { p.setLocked (id, ! p.isLocked (id)); hint = nameOf (id) + (p.isLocked (id) ? " is locked. Patches won't change it." : " is unlocked."); refresh(); }
void Main::refresh()
{
    edited = p.patchEdited(); for (int i = 0; i < (int) patchBtns.size(); ++i) patchBtns[(size_t) i]->lit = i == p.patch;
    if (const int now = (int) p.value ("engine"); now != source) { source = now; for (auto* c : fmOnly) c->setVisible (now == 0); for (auto* c : analogOnly) c->setVisible (now == 1); pages[soundTab]->labels = {};
        if (now == 0) { int x = 46; for (auto* l : { "Wave", "Ratio", "Level", "Decay", "Hold" }) { pages[soundTab]->labels.push_back ({ { x + 2, 58, 76, 18 }, l }); x += 82; } } else pages[soundTab]->labels.push_back ({ { 386, 65, 170, 18 }, "Sub wave, octaves down" }); }
    lastNote = p.nowPlaying(); repaint();
}
void Main::timerCallback()
{
    scopeV->repaint(); keys->check();
    if (tab == filterTab || tab == toneTab || tab == compTab || (tab == pitchTab && ticks % 4 == 0)) pages[(size_t) tab]->getChildComponent (0)->repaint();
    if ((int) p.value ("engine") != source) refresh();
    if (const auto s = p.nowPlaying(); s != lastNote) { lastNote = s; repaint (398, 692, 197, 23); }
    if (++ticks % 12 == 0 && p.patchEdited() != edited) refresh();
}

KfitzEditor::KfitzEditor (KfitzProcessor& pr) : AudioProcessorEditor (pr), main (pr), p (pr)
{
    addAndMakeVisible (main); setConstrainer (&limits); setResizable (true, true);
    main.onHeight = [this] { fit (getWidth()); };
    fit (p.width);
}
void KfitzEditor::fit (int w)
{
    const double shape = (double) Main::W / main.height(); w = jlimit (420, 1200, w);
    limits.setFixedAspectRatio (shape); limits.setSizeLimits (420, roundToInt (420 / shape), 1200, roundToInt (1200 / shape));
    setSize (w, roundToInt (w / shape));
}
void KfitzEditor::resized() { main.setTransform (AffineTransform::scale ((float) getWidth() / Main::W, (float) getHeight() / (float) main.height())); p.width = getWidth(); }
