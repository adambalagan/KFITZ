// Renders sounds, checks them, saves pictures of the window and loads the finished VST3.
// kfitztest [part] [path to the VST3]. Parts: level, sound, stable, window, host. No part runs all of them.
#include "../Source/Editor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <mutex>
#include <thread>
using namespace juce;
static int fails = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; if (! ok) ++fails; }
using Buf = std::vector<float>;
struct Out { Buf l, r; };
static const int count = (int) kfitz::patches().size();

struct Rig
{
    KfitzProcessor p; double sr; int bs;
    Rig (double r = 48000, int b = 256) : sr (r), bs (b) { p.enableAllBuses(); p.setRateAndBufferSizeDetails (sr, bs); fresh = ! p.patchEdited() && p.patch == 0 && get ("l2") > 60; for (auto* q : p.getParameters()) q->setValueNotifyingHost (q->getDefaultValue()); p.prepareToPlay (sr, bs); }
    bool fresh = false;
    void set (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    float get (const char* id) { return p.value (id); }
    Out run (double sec, std::vector<std::pair<double, MidiMessage>> ev = {})
    {
        Out o; const int total = (int) (sec * sr);
        for (int at = 0; at < total; at += bs)
        {
            const int n = jmin (bs, total - at); AudioBuffer<float> b (2, n); MidiBuffer m;
            for (auto& [t, msg] : ev) { const int s = (int) (t * sr); if (s >= at && s < at + n) m.addEvent (msg, s - at); }
            p.processBlock (b, m); o.l.insert (o.l.end(), b.getReadPointer (0), b.getReadPointer (0) + n); o.r.insert (o.r.end(), b.getReadPointer (1), b.getReadPointer (1) + n);
        }
        return o;
    }
};
static float peak (const Buf& v, size_t a = 0, size_t b = SIZE_MAX) { float m = 0; for (size_t i = a; i < jmin (b, v.size()); ++i) { if (! std::isfinite (v[i])) return 999; m = jmax (m, std::abs (v[i])); } return m; }
static double noteHz (double n) { return 440 * std::exp2 ((n - 69) / 12); }
// loudness over a whole number of waves, in dB
static double rms (const Buf& v, double at, double hz, double sr, int waves) { const size_t a = (size_t) (at * sr), n = (size_t) std::lround (waves * sr / hz); double e = 0; for (size_t i = a; i < a + n; ++i) e += v[i] * v[i]; return 10 * std::log10 (e / (double) n + 1e-20); }
static double tone (const Buf& v, double at, double hz, double sr, int waves, double* phase = nullptr) { const size_t a = (size_t) (at * sr), n = (size_t) std::lround (waves * sr / hz); double c = 0, s = 0; for (size_t i = 0; i < n; ++i) { const double w = 2 * kfitz::pi * hz * (double) i / sr; c += v[a + i] * std::cos (w); s += v[a + i] * std::sin (w); } if (phase) *phase = std::atan2 (c, s) * 180 / kfitz::pi; return 2 * std::hypot (c, s) / (double) n; }
// pitch from upward zero crossings around a time
static double hzAt (const Buf& v, double t, double sr) { double a = -1; for (size_t i = (size_t) (t * sr); i + 1 < v.size(); ++i) if (v[i] <= 0 && v[i + 1] > 0) { const double x = (double) i + v[i] / (v[i] - v[i + 1]); if (a >= 0) return sr / (x - a); a = x; } return 0; }
static auto on (int n, int v = 100) { return MidiMessage::noteOn (1, n, (uint8) v); }
static auto off (int n) { return MidiMessage::noteOff (1, n); }
static void shot (KfitzEditor& e, const File& f) { f.deleteFile(); PNGImageFormat png; FileOutputStream o (f); png.writeImageToStream (e.createComponentSnapshot (e.getLocalBounds()), o); }
static bool close (double a, double b, double by) { return std::abs (a - b) <= by; }

static Buf cut (const Buf& v, double a, double b, double sr = 48000) { return Buf (v.begin() + (long) (a * sr), v.begin() + (long) (b * sr)); }
static float step (const Buf& v) { float w = 0; for (size_t i = 1; i < v.size(); ++i) w = jmax (w, std::abs (v[i] - v[i - 1])); return w; }
static void steady (Rig& r) { r.set ("sustain", 100); r.set ("pAmt", 0); r.set ("attack", 1); r.set ("pwm", 0); }

// ---- the same volume on every note
static void level()
{
    double lo = 99, hi = -99, worst = 0; String s, bad;
    for (int i = 0; i < count; ++i)
    {
        double a = 99, b = -99;
        { Rig r; r.p.loadPatch (i); const double d = rms (r.run (.2, { { 0.0, on (36) } }).l, .012, noteHz (36), 48000, 4); lo = jmin (lo, d); hi = jmax (hi, d); s << kfitz::patches()[(size_t) i].name << " " << String (d, 1) << ", "; }
        for (int n = 24; n <= 60; n += 6) { Rig r; r.p.loadPatch (i); steady (r); const double f = noteHz (n), d = rms (r.run (.75, { { 0.0, on (n) } }).l, .25, f, 48000, 4 * jmax (1, roundToInt (.4 * f / 4))); a = jmin (a, d); b = jmax (b, d); }
        if (b - a > worst) { worst = b - a; bad = kfitz::patches()[(size_t) i].name; }
    }
    check (worst < .6, "C0 to C3 stay within " + String (worst, 2) + " dB of each other in every patch, worst " + bad); check (hi - lo < 6, "the hit (first 70 ms) of all patches within " + String (hi - lo, 2) + " dB: " + s);
    {   double a = 99, b = -99; for (int v : { 1, 30, 100, 127 }) { Rig r; const double d = rms (r.run (1, { { 0.0, on (36, v) } }).l, .3, noteHz (36), 48000, 8); a = jmin (a, d); b = jmax (b, d); } Rig r; r.set ("velo", 100); const double q = rms (r.run (1, { { 0.0, on (36, 64) } }).l, .3, noteHz (36), 48000, 8);
        check (b - a < .01 && q < a - 4, "velocity changes nothing at 0%, and does at 100% (" + String (q - a, 1) + " dB at 64)"); }
    for (int t = 0; t < 6; ++t) { double a = 99, b = -99, h = 0; for (float d : { 0.f, 10.f, 30.f, 60.f, 100.f }) { Rig r; r.set ("driveType", (float) t); r.set ("drive", d); auto o = r.run (1, { { 0.0, on (36) } }).l; const double f = noteHz (36), x = rms (o, .3, f, 48000, 20); a = jmin (a, x); b = jmax (b, x); h = 0; for (int k = 2; k < 12; ++k) h = jmax (h, tone (o, .3, f * k, 48000, 20 * k) / tone (o, .3, f, 48000, 20)); if (d == 0) check (h < .002, "drive type " + String (t) + " is clean at 0% (" + String (20 * std::log10 (h + 1e-9), 0) + " dB)"); } check (b - a < .2 && h > .1, "drive type " + String (t) + ": 0 to 100% changes loudness by " + String (b - a, 2) + " dB and adds harmonics"); }
}

static void sound()
{
    const double f = noteHz (36);
    {   Rig r; auto o = r.run (1, { { 0.0, on (36) } }); check (o.l == o.r, "mono: both sides are the same"); Rig q; auto a = q.run (1, { { 0.1, on (36) }, { .4, off (36) }, { .7, on (36) } }).l; float d = 0; for (int i = 0; i < 9600; ++i) d = jmax (d, std::abs (a[(size_t) (4800 + i)] - a[(size_t) (33600 + i)])); check (d < 1e-3f, "every hit of a note is the same, difference " + String (d, 6)); }
    // two known FM answers: with modulation index b the sidebands follow the Bessel functions
    {   Rig r; r.set ("r2", 10); r.set ("h2", 100); r.set ("l2", 99 + 8 * std::log2 (1.0f / (8 * (float) kfitz::pi))); auto o = r.run (1, { { 0.0, on (36) } }).l; const double c = tone (o, .3, f, 48000, 20), s = tone (o, .3, f * 6, 48000, 120); check (close (s / c, .4400 / .7652, .01), "operator 2 at index 1 gives the textbook sideband, " + String (s / c, 3) + " against 0.575"); }
    // Lately bass against the original patch data played through ymfm's YM2414 (the TX81Z chip). Harmonics 1-8 in dB of the whole
    {   Rig r; r.p.loadPatch (0); auto o = r.run (.6, { { 0.0, on (36) } }).l; String s; double worst = 0; for (auto [t, want] : { std::pair<double, std::array<double, 8>> { .06, { -13, -1, -33, -10, -31, -15, -31, -20 } }, { .1, { -9, -1, -21, -13, -25, -22, -30, -31 } }, { .25, { -2, -4, -17, -28, -40, -61, -53, -59 } } })
        { double h[24], all = 0; for (int k = 0; k < 24; ++k) { h[k] = tone (o, t, f * (k + 1), 48000, 2 * (k + 1)); all += h[k] * h[k]; } for (size_t k = 0; k < 8; ++k) if (want[k] > -26) worst = jmax (worst, std::abs (20 * std::log10 (h[k] / std::sqrt (all)) - want[k])); }
        check (worst < 3, "Lately bass matches the TX81Z chip, every strong harmonic within " + String (worst, 1) + " dB"); }
    // aliasing: a loud high note, nothing may show up between the harmonics
    {   Rig r; r.set ("engine", 1); auto o = r.run (1.2, { { 0.0, on (72) } }).l; const double g = noteHz (72); double w = 0; for (double x = 1.5; x < 12; x += 1) w = jmax (w, tone (o, .2, g * x, 48000, (int) (400 * x))); check (w / tone (o, .2, g, 48000, 400) < .003, "saw stays clean at C4, stray tones at " + String (20 * std::log10 (w / tone (o, .2, g, 48000, 400)), 0) + " dB"); }
    // ---- filter follows the note
    {   double a[2]; int k = 0; for (int n : { 24, 48 }) { Rig r; r.set ("engine", 1); r.set ("cut", 4); r.set ("res", 50); auto o = r.run (1, { { 0.0, on (n) } }).l; const double g = noteHz (n); a[k++] = tone (o, .4, g * 4, 48000, 40) / tone (o, .4, g, 48000, 10); } check (close (a[0] / a[1], 1, .02), "the filter gives low and high notes the same shape"); }
    // ---- high pass
    for (int mode : { 1, 2 }) for (int slope = 0; slope < 3; ++slope)
    {
        String s; bool ok = true; for (int n : { 24, 36, 43, 60 }) { double lv[2], ph[2]; int k = 0; for (int m : { 0, mode }) { Rig r; r.set ("hpHz", 100); r.set ("hpSlope", (float) slope); r.set ("hpMode", (float) m); r.p.prepareToPlay (48000, 256); const int lag = r.p.getLatencySamples(); auto o = r.run (1.3, { { 0.0, on (n) } }).l; o.erase (o.begin(), o.begin() + lag); lv[k] = tone (o, .4, noteHz (n), 48000, 16, &ph[k]); ++k; }
            const double g = 20 * std::log10 (lv[1] / lv[0]), want = kfitz::db (kfitz::hpGain (noteHz (n) / 100, slope)), turn = std::remainder (ph[1] - ph[0], 360); ok &= mode == 1 ? close (g, want, .3) : (want < -24 ? g < -20 : close (g, want, 2.5)); if (mode == 2 && want > -30) ok &= std::abs (turn) < 1.5; s << String (g, 1) << " dB " << String (turn, 1) << "deg, "; }
        check (ok, String (mode == 2 ? "linear phase" : "normal") + " high pass, slope " + String (slope) + ": " + s);
    }
    {   Rig r; r.set ("hpMode", 0); r.p.prepareToPlay (48000, 256); const int a = r.p.getLatencySamples(); r.set ("hpMode", 2); r.p.prepareToPlay (48000, 256); check (a == 17 && r.p.getLatencySamples() == 17 + 2176, "latency reported to the DAW: " + String (a) + " samples, " + String (r.p.getLatencySamples()) + " with linear phase"); }
    {   Rig r; auto o = r.run (.1, { { 0.0, on (36) } }).l; int first = 0; while (std::abs (o[(size_t) first]) < 1e-6f) ++first; check (first <= 20, "sound starts " + String (first) + " samples in"); }
    // ---- saturation EQ
    {   auto h = [&] (int type, float boost) { Rig r; r.set ("tMid", boost); r.set ("tMidHz", 130); r.set ("tType", (float) type); return r.run (1, { { 0.0, on (36) } }).l; }; auto flat = h (0, 0), c = h (5, 12); double cl = 0, tb = 0; auto w = h (0, 12); for (int k = 2; k < 8; ++k) { cl = jmax (cl, tone (c, .3, f * k, 48000, 20 * k)); tb = jmax (tb, tone (w, .3, f * k, 48000, 20 * k)); }
        check (cl < 2e-4 && tb > .01, "Clean only boosts, Tube adds harmonics, " + String (cl, 6) + " " + String (tb, 3)); check (close (rms (flat, .3, f, 48000, 20), rms (w, .3, f, 48000, 20), .15), "the boost is evened out in level"); }
    // ---- compressor
    {
        auto play = [&] (float on1, float tight, int n) { Rig r; r.set ("engine", 1); r.set ("cut", 12); r.set ("comp", on1); for (auto* i : { "cLo", "cMid", "cHi" }) r.set (i, tight); r.set ("decay", 600); r.set ("sustain", 25); auto o = r.run (1.4, { { 0.0, on (n) } }).l; const double g = noteHz (n); return std::pair<double, double> { rms (o, .1, g, 48000, 4), rms (o, 1.1, g, 48000, 8) }; };
        auto a = play (0, 0, 36), b = play (1, 100, 36), c = play (1, 0, 36), d = play (1, 100, 48); const double r0 = a.first - a.second, r1 = b.first - b.second, r2 = d.first - d.second;
        check (r0 > 5 && r1 < r0 - 5 && close (c.first - c.second, r0, .4), "Tightness narrows a " + String (r0, 1) + " dB drop to " + String (r1, 1) + " dB, and 0% leaves it alone"); check (close (r1, r2, .8), "the same on another note, " + String (r2, 1) + " dB");
    }
    // ---- mono, glide
    {   Rig r; r.set ("glide", 100); auto o = r.run (1, { { 0.0, on (36) }, { .4, on (48) }, { .45, off (36) } }); const double a = hzAt (o.l, .3, 48000), m = hzAt (o.l, .43, 48000), b = hzAt (o.l, .7, 48000); check (close (a, noteHz (36), .1) && m > a * 1.1 && m < b * .9 && close (b, noteHz (48), .2), "overlapping notes glide " + String (a, 1) + " > " + String (m, 1) + " > " + String (b, 1) + " Hz");
        check (close (rms (o.l, .2, noteHz (36), 48000, 8), rms (o.l, .7, noteHz (48), 48000, 16), .05), "same volume after the glide, one note at a time"); }
    {   Rig r; r.set ("glide", 100); auto o = r.run (1, { { 0.0, on (36) }, { .3, on (48) }, { .5, off (48) } }); check (close (hzAt (o.l, .8, 48000), noteHz (36), .1), "letting go of the top note goes back to the held one"); }
    {   Rig r; r.set ("glide", 200); auto o = r.run (1, { { 0.0, on (36) }, { .3, off (36) }, { .5, on (48) } }); Rig q; q.set ("glide", 200); q.set ("glideOn", 1); auto w = q.run (1, { { 0.0, on (36) }, { .3, off (36) }, { .5, on (48) } }); check (close (hzAt (o.l, .52, 48000), noteHz (48), 1) && hzAt (w.l, .52, 48000) < 100, "separate notes glide only with Every note"); }
    // ---- pitch envelope
    {   Rig r; r.set ("pAmt", 24); r.set ("pTime", 200); auto o = r.run (1, { { 0.0, on (36) } }); const double a = hzAt (o.l, .001, 48000), b = hzAt (o.l, .05, 48000), c = hzAt (o.l, .21, 48000); check (a > 180 && b < a && b > c && close (c, noteHz (36), .1), "pitch envelope falls " + String (a, 0) + " > " + String (b, 0) + " > " + String (c, 1) + " Hz and lands on the note"); }
    {   Rig r; r.set ("pAmt", -12); r.set ("pTime", 300); auto o = r.run (1, { { 0.0, on (36) } }); check (hzAt (o.l, .01, 48000) < 50 && close (hzAt (o.l, .4, 48000), noteHz (36), .1), "negative amount rises to the note"); }
    {   Rig r; r.set ("bend", 12); r.run (.2, { { 0.0, on (36) } }); auto o = r.run (.5, { { 0.0, MidiMessage::pitchWheel (1, 16383) } }); check (close (hzAt (o.l, .2, 48000), noteHz (48), .2), "pitch bend"); }
    // ---- ADSR
    {
        Rig r; r.set ("attack", 200); r.set ("decay", 300); r.set ("sustain", 50); r.set ("release", 400); auto o = r.run (2, { { 0.0, on (48) }, { 1.0, off (48) } }); auto lv = [&] (double t) { return peak (o.l, (size_t) (t * 48000), (size_t) ((t + .009) * 48000)); }; const float top = lv (.198);
        check (lv (.05) < top * .4f && lv (.1) < top * .7f && close (lv (.7) / top, .5, .02) && close (lv (.95) / top, .5, .02) && lv (1.1) < top * .4f && lv (1.41) < 1e-5f, "ADSR shape: " + String (lv (.05) / top, 2) + " " + String (lv (.1) / top, 2) + " 1 " + String (lv (.7) / top, 2) + " " + String (lv (1.1) / top, 2) + " " + String (lv (1.41) / top, 2));
    }
    // ---- extra attack: the same on every note, off by default
    {
        String s; bool ok = true;
        for (int t = 0; t < 4; ++t) { double lo = 99, hi = -99; for (int n : { 28, 36, 48 }) { Rig a, b; for (auto* q : { &a, &b }) { q->set ("hitType", (float) t); q->set ("hitAmt", 100); } a.set ("hit", 1); auto x = a.run (.3, { { 0.0, on (n) } }), y = b.run (.3, { { 0.0, on (n) } }); for (size_t i = 0; i < x.l.size(); ++i) x.l[i] -= y.l[i]; const double e = peak (x.l); lo = jmin (lo, e); hi = jmax (hi, e); } ok &= lo > .1 && hi - lo < .1 * hi; s << String (lo, 2) << "-" << String (hi, 2) << " "; }
        check (ok, "extra attack is equally strong on low and high notes: " + s);
    }
}

static void stable()
{
    std::vector<std::thread> jobs; std::mutex lock; std::vector<std::pair<bool, String>> found;
    for (double sr : { 44100., 48000., 96000., 192000. }) jobs.emplace_back ([&, sr]
    {
        for (int bs : { 1, 37, 512, 2048 })
        {
            if (bs == 1 && sr > 50000) continue;
            float worst = 0, least = 9; Rig r (sr, bs); for (int i = 0; i < count; ++i) { r.p.loadPatch (i); r.set ("hpMode", (float) (i % 3)); r.set ("vol", 100); r.set ("hit", 1); r.set ("hitAmt", 100); r.set ("octave", (float) (i % 5)); const float q = peak (r.run (.2, { { 0.0, on (12 + 4 * i, 127) }, { .1, on (110 - 4 * i) }, { .15, off (12 + 4 * i) }, { .18, off (110 - 4 * i) } }).l); worst = jmax (worst, q); least = jmin (least, q); }
            const std::lock_guard<std::mutex> g (lock); found.push_back ({ worst < 1 && least > .02f, "full volume stays under 0 dB at " + String (sr) + " / " + String (bs) + ": " + String (least, 3) + " to " + String (worst, 3) });
        }
    });
    // every knob thrown around at random while notes play
    for (int seed = 1; seed <= 3; ++seed) jobs.emplace_back ([&, seed]
    {
        Rig r (48000, 128); Random rnd (seed); float worst = 0; bool alive = true; auto& ps = r.p.getParameters();
        for (int i = 0; i < 300; ++i) { for (int k = 0; k < 4; ++k) ps[rnd.nextInt (ps.size())]->setValueNotifyingHost (rnd.nextFloat()); const int n = 20 + rnd.nextInt (70); worst = jmax (worst, peak (r.run (.06, { { 0.0, on (n) }, { .04, off (n) } }).l)); }
        r.set ("vol", 70); r.set ("hpMode", 0); r.set ("sustain", 100); r.set ("attack", 1); r.set ("engine", 0); r.set ("l1", 99); r.set ("h1", 100); r.set ("octave", 2); r.run (.1); alive = peak (r.run (.5, { { 0.0, on (36) } }).l) > .05f;
        const std::lock_guard<std::mutex> g (lock); found.push_back ({ worst <= 1 && alive, "300 rounds of random settings, seed " + String (seed) + ", peak " + String (worst, 2) });
    });
    for (auto& j : jobs) j.join();
    for (auto& [ok, s] : found) check (ok, s);
    // ---- the same result whatever the buffer size
    {   Rig a (48000, 64), b (48000, 777); for (auto* r : { &a, &b }) { r->p.loadPatch (5); r->set ("hpMode", 2); } auto x = a.run (.6, { { .01, on (33) }, { .3, on (40) } }).l, y = b.run (.6, { { .01, on (33) }, { .3, on (40) } }).l; float d = 0; for (size_t i = 0; i < x.size(); ++i) d = jmax (d, std::abs (x[i] - y[i])); check (d < 1e-4f, "buffer size makes no difference, " + String (d, 6)); }
    // ---- clicks. A 65 Hz sine at this level moves about 0.003 per sample
    {   float worst = 0; for (double t : { .3001, .3037, .3077, .3113 }) { Rig r; r.set ("glide", 0); worst = jmax (worst, step (r.run (.6, { { 0.0, on (36) }, { t, off (36) }, { t, on (43) }, { t + .1, on (36) }, { t + .15, off (43) }, { t + .2, off (36) } }).l)); } check (worst < .012f, "no clicks between notes, biggest step " + String (worst, 4)); }
    {   String s; bool ok = true; for (auto [a, b] : { std::pair<int, int> { 8, 16 }, { 16, 2 }, { 10, 9 } }) { Rig r; r.p.loadPatch (a); steady (r); const float before = step (r.run (.3, { { 0.0, on (36) } }).l); r.p.loadPatch (b); steady (r); const float during = step (r.run (.03).l), after = step (r.run (.3).l); ok &= during < jmax (before, after) * 1.7f + .004f; s << String (before, 3) << " " << String (during, 3) << " " << String (after, 3) << ", "; } check (ok, "no click when a patch changes on a held note: " + s); }
    {   Rig r; r.run (.3, { { 0.0, on (36) } }); String s; bool ok = true; float before = .003f;       // the biggest step while changing, against the steady sound before and after
        for (auto [id, v] : { std::pair<const char*, float> { "hpMode", 1 }, { "hpHz", 40 }, { "comp", 1 }, { "tMid", 12 }, { "cut", 3 }, { "drive", 60 }, { "bright", 0 }, { "engine", 1 }, { "res", 60 }, { "comp", 0 }, { "driveType", 4 }, { "tMid", 0 }, { "hpMode", 0 } })
        { r.set (id, v); const float now = step (r.run (.06).l); r.run (.1); const float after = step (r.run (.06).l); ok &= now < jmax (before, after) * 1.5f + .003f; s << id << " " << String (before, 3) << ">" << String (now, 3) << ">" << String (after, 3) << ", "; before = after; }
        check (ok, "no clicks from switching or moving controls on a held note: " + s); }
    {   for (int i : { 5, 12, 21 }) { Rig r (48000, 64); r.p.loadPatch (i); r.set ("hpMode", 2); r.set ("comp", 1); r.set ("tMid", 6); const double t0 = Time::getMillisecondCounterHiRes(); r.run (6, { { 0.0, on (36) } }); std::cout << "      CPU " << String ((Time::getMillisecondCounterHiRes() - t0) / 60, 1) << "% of one core, everything on" << std::endl; } }
    // ---- locks and saving
    {
        Rig r; check (r.fresh, "a new copy opens on Lately bass"); r.p.loadPatch (0); r.set ("drive", 77); r.p.setLocked ("drive", true); r.set ("hit", 1); r.set ("hpMode", 2); r.p.loadPatch (7);
        check (close (r.get ("drive"), 77, .1) && close (r.get ("pAmt"), 12, .1) && r.get ("hit") == 1 && r.get ("hpMode") == 2, "locked Drive survives a patch change, pitch envelope follows, high pass and Extra attack stay"); check (close (kfitz::ratios[(size_t) r.get ("r3")], 3.46, .001), "operator ratios load");
        r.p.keyboard = false; MemoryBlock b; r.p.getStateInformation (b); Rig q; q.p.setStateInformation (b.getData(), (int) b.getSize());
        check (q.p.isLocked ("drive") && close (q.get ("drive"), 77, .1) && q.p.patch == 7 && ! q.p.keyboard && close (q.get ("l2"), 92, .1), "patch, locks, values and the hidden keyboard are saved with the project");
        r.p.resetSound(); check (close (r.get ("drive"), 77, .1) && r.get ("hit") == 0 && r.get ("hpMode") == 0 && r.p.patch == 0, "Reset leaves locked controls alone");
        for (int i = 0; i < count; ++i) for (auto& [k, v] : kfitz::patches()[(size_t) i].v) { auto* p = r.p.apvts.getParameter (k); if (p == nullptr) { check (false, String (kfitz::patches()[(size_t) i].name) + " uses unknown " + k); continue; } const float x = kfitz::patchNumber (k, v), back = p->convertFrom0to1 (p->convertTo0to1 (x)); if (! close (back, x, .01 * std::abs (x) + .01)) check (false, String (kfitz::patches()[(size_t) i].name) + ": " + k + " is out of range"); }
    }
}

static void window()
{
    const File dir = File::getCurrentWorkingDirectory(); Rig r;
    auto draw = [&] (const char* name, int patch, int tab, int colour, bool keys, std::function<void()> also = {})
    {
        r.p.unlockAll(); r.p.loadPatch (patch); r.p.colour = colour; r.p.keyboard = keys; if (also) also();
        KfitzEditor e (r.p); e.main.showTab (tab); r.run (.4, { { 0.0, on (33) } }); if (auto* k = dynamic_cast<Keys*> (e.main.getComponentAt (Point<int> (300, 780)))) k->check(); e.main.refresh();
        for (int i = 0; i < 4; ++i) e.createComponentSnapshot (e.getLocalBounds()); shot (e, dir.getChildFile (String ("win-") + name + ".png")); r.run (.3, { { 0.0, off (33) } });
    };
    draw ("sound", 0, 0, 0, true); draw ("analog", 17, 0, 1, true, [&] { r.p.setLocked ("sub", true); }); draw ("filter", 17, 1, 0, true, [&] { r.set ("hpMode", 2); r.p.setLocked ("cut", true); }); r.set ("hpMode", 0);
    draw ("tone", 6, 2, 2, true, [&] { r.set ("tLo", 5); r.set ("tHi", 9); r.p.setLocked ("tMid", true); }); draw ("comp", 12, 3, 3, false); draw ("pitch", 7, 4, 1, true); draw ("playing", 3, 5, 2, true, [&] { r.set ("hit", 1); }); draw ("patches", 14, 6, 0, true); r.set ("hit", 0);
    r.p.unlockAll(); r.p.colour = 0; r.p.keyboard = true; r.p.loadPatch (0); KfitzEditor e (r.p); e.main.showTab (4);
    auto ev = [] (Component* k, Point<int> at, int mods) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at.toFloat(), ModifierKeys (mods), 1, 0, 0, 0, 0, k, k, Time(), at.toFloat(), Time(), 1, false); };
    const int left = ModifierKeys::leftButtonModifier, cmd = ModifierKeys::commandModifier | left;
    auto click1 = [&] (Point<int> at, int mods) { auto* k = e.main.getComponentAt (at); const auto q = k->getLocalPoint (&e.main, at); k->mouseDown (ev (k, q, mods)); k->mouseUp (ev (k, q, mods)); };
    auto wheel = [&] (Point<int> at, float d, int mods) { auto* w = e.main.getComponentAt (at); MouseWheelDetails x {}; x.deltaY = d; w->mouseWheelMove (ev (w, w->getLocalPoint (&e.main, at), mods), x); };
    click1 ({ 460, 260 }, cmd); check (r.p.isLocked ("drive"), "Ctrl-click locks Drive"); r.p.unlockAll();
    const float a0 = r.get ("attack"); wheel ({ 50, 260 }, .2f, 0); wheel ({ 300, 500 }, .4f, 0); check (r.get ("attack") > a0 && r.get ("pAmt") > 1, "scroll moves a knob and the pitch graph");
    click1 ({ 270, 354 }, left); check (r.get ("driveType") == 3, "clicking Diode picks it"); wheel ({ 270, 354 }, .2f, 0); check (r.get ("driveType") == 4, "and scroll moves to the next drive type");
    e.main.showTab (1); r.set ("cut", 20); const float c0 = r.get ("cut"); wheel ({ 300, 480 }, -.2f, 0); wheel ({ 300, 480 }, .2f, ModifierKeys::shiftModifier); check (r.get ("cut") < c0 && r.get ("res") > 0, "scroll on the filter graph moves cutoff, Shift + scroll resonance");
    e.main.showTab (2); wheel ({ 540, 480 }, .2f, 0); click1 ({ 40, 480 }, cmd); check (r.get ("tHi") > .4f && r.get ("tMid") == 0 && r.p.isLocked ("tLo"), "the tone graph moves and locks the nearest band"); click1 ({ 300, 460 }, left); check (r.get ("tMid") > 5, "clicking the tone graph pulls the band there"); r.p.unlockAll();
    e.main.showTab (3); click1 ({ 300, 480 }, left); check (r.get ("xLo") > 300 || r.get ("xHi") < 1000, "clicking the compressor graph moves a split"); click1 ({ 100, 560 }, left); check (r.get ("comp") == 1, "Compressor button");
    e.main.showTab (0); const float w0 = r.get ("w2"); wheel ({ 100, 572 }, .2f, 0); check (r.get ("w2") == w0 + 1, "scroll on an operator box moves one step"); click1 ({ 130, 455 }, left); check (r.get ("engine") == 1, "Analog button");
    wheel ({ 300, 196 }, -.2f, 0); check (r.p.patch == 1, "scroll on the name steps through patches"); r.p.loadPatch (1); steady (r);
    auto* key = e.main.getComponentAt (Point<int> (20, 800)); key->mouseDown (ev (key, { 5, 80 }, left)); check (peak (r.run (.2).l) > .1f && r.p.note == 24, "clicking the first key plays C0"); key->mouseUp (ev (key, { 5, 80 }, left)); r.run (1); check (peak (r.run (.1).l) < 1e-4f, "and it stops");
    const int h = e.getHeight(); e.main.mouseDown (ev (&e.main, { 170, 44 }, left)); const int h2 = e.getHeight(); e.main.mouseDown (ev (&e.main, { 170, 44 }, left)); check (h2 == h - Main::keysH && e.getHeight() == h && e.getWidth() == 600, "the Keyboard menu hides and shows the keyboard");
}
static void host (const String& path)
{
    AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> d; fm.getFormat (0)->findAllTypesForFile (d, path); String err;
    auto plug = d.isEmpty() ? nullptr : fm.createPluginInstance (*d[0], 48000, 256, err); check (plug != nullptr, "built VST3 loads in a host " + err);
    if (plug) { check (d[0]->isInstrument && plug->acceptsMidi(), "host sees an instrument with MIDI"); plug->prepareToPlay (48000, 256); float q = 0; for (int i = 0; i < 100; ++i) { AudioBuffer<float> b (2, 256); b.clear(); MidiBuffer m; if (i == 0) m.addEvent (on (36), 0); plug->processBlock (b, m); q = jmax (q, b.getMagnitude (0, 256)); } check (q > .05f, "host hears it, peak " + String (q, 2)); }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; String part = argc > 1 ? argv[1] : "", path = argc > 2 ? argv[2] : ""; if (part.contains (".vst3")) { path = part; part = {}; }
    for (auto [name, run] : { std::pair<const char*, void (*)()> { "level", level }, { "sound", sound }, { "stable", stable }, { "window", window } }) if (part.isEmpty() || part == name) run();
    if (path.isNotEmpty()) host (path);
    std::cout << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails;
}
