#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

// The whole sound: one mono voice (4-operator FM or 101-style analog), filter, drive, saturation EQ,
// three-band compressor and a high pass that can be linear phase.
//
// Why every note is equally loud: everything in the voice follows the note, so all notes share one waveform. That waveform is
// rendered in advance ("probe"), measured and scaled to a fixed level. The EQ and compressor sit at fixed frequencies, so for them
// the level of each note is worked out from the waveform's harmonics and evened out too.
namespace kfitz
{
constexpr double pi = 3.14159265358979323846;
enum { fm, analog };
enum { click, knock, snap, thump };
enum { soft, valve, tape, diode, fold, crush };
enum { tube, warm, solid, reel, bite, clean };
enum { hpOff, hpNormal, hpLinear };
constexpr std::array<double, 22> ratios { 0.5, 1, 1.41, 1.73, 2, 2.82, 3, 3.46, 4, 4.24, 5, 5.65, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };

// Everything that shapes the waveform. Floats only, so two of them can be compared byte by byte.
struct Timbre
{
    struct Op { float ratio = 1, wave = 0, level = 0, decay = 1000, hold = 100; };      // ratio and wave are list positions, level 0-99, ms, %
    float engine = fm, alg = 0, subType = 0, driveType = soft; std::array<Op, 4> op;
    float fb = 0, bright = 100, saw = 100, pulse = 0, sub = 0, noise = 0, width = 50, pwm = 0, pwmHz = 0.6f;
    float cut = 256, res = 0, fEnv = 0, fDec = 300, drive = 0;                          // times the note, %, octaves, ms, %
    bool sameKind (const Timbre& o) const
    {
        for (size_t i = 0; i < 4; ++i) if (op[i].ratio != o.op[i].ratio || op[i].wave != o.op[i].wave) return false;
        return engine == o.engine && alg == o.alg && subType == o.subType && driveType == o.driveType;
    }
};
template <class T> bool same (const T& a, const T& b) { return std::memcmp (&a, &b, sizeof (T)) == 0; }

struct Mix        // the saturation EQ and the compressor
{
    float tLo = 0, tMid = 0, tHi = 0, tLoHz = 90, tMidHz = 700, tHiHz = 3000, tMix = 100, tType = tube;      // dB, Hz, %
    float comp = 0, cLo = 40, cMid = 40, cHi = 40, xLo = 150, xHi = 1500, cMix = 100;                        // %, Hz
};

struct Settings
{
    float attack = 1, decay = 800, sustain = 100, release = 80, glide = 60, vol = 70, velo = 0;
    float pAmt = 0, pTime = 60, pCurve = 60, hitAmt = 50, bend = 2, hpHz = 90;
    int hitType = click, octave = 2, hpMode = hpOff, hpSlope = 1; bool hit = false, glideAll = false;
    Timbre t; Mix m;
};

// One list that ties every setting to its name. The plugin and the browser page both use it.
template <class F> void link (Settings& s, F f)
{
    f ("attack", s.attack); f ("decay", s.decay); f ("sustain", s.sustain); f ("release", s.release); f ("glide", s.glide); f ("vol", s.vol); f ("velo", s.velo);
    f ("pAmt", s.pAmt); f ("pTime", s.pTime); f ("pCurve", s.pCurve); f ("hit", s.hit); f ("hitType", s.hitType); f ("hitAmt", s.hitAmt); f ("bend", s.bend); f ("octave", s.octave); f ("glideOn", s.glideAll);
    f ("hpMode", s.hpMode); f ("hpSlope", s.hpSlope); f ("hpHz", s.hpHz);
    auto& t = s.t; f ("engine", t.engine); f ("alg", t.alg); f ("fb", t.fb); f ("bright", t.bright); f ("drive", t.drive); f ("driveType", t.driveType);
    static constexpr const char* names[4][5] { { "r1", "w1", "l1", "d1", "h1" }, { "r2", "w2", "l2", "d2", "h2" }, { "r3", "w3", "l3", "d3", "h3" }, { "r4", "w4", "l4", "d4", "h4" } };
    for (size_t i = 0; i < 4; ++i) { auto& o = t.op[i]; auto& n = names[i]; f (n[0], o.ratio); f (n[1], o.wave); f (n[2], o.level); f (n[3], o.decay); f (n[4], o.hold); }
    f ("saw", t.saw); f ("pulse", t.pulse); f ("sub", t.sub); f ("noise", t.noise); f ("subType", t.subType); f ("width", t.width); f ("pwm", t.pwm); f ("pwmHz", t.pwmHz);
    f ("cut", t.cut); f ("res", t.res); f ("fEnv", t.fEnv); f ("fDec", t.fDec);
    auto& m = s.m; f ("tLo", m.tLo); f ("tMid", m.tMid); f ("tHi", m.tHi); f ("tLoHz", m.tLoHz); f ("tMidHz", m.tMidHz); f ("tHiHz", m.tHiHz); f ("tMix", m.tMix); f ("tType", m.tType);
    f ("comp", m.comp); f ("cLo", m.cLo); f ("cMid", m.cMid); f ("cHi", m.cHi); f ("xLo", m.xLo); f ("xHi", m.xHi); f ("cMix", m.cMix);
}

inline double db (double x) { return 20 * std::log10 (x + 1e-12); }
inline double gain (double d) { return std::pow (10.0, d / 20); }
// Falls from 1 to exactly 0 as x goes 0 to 1. Higher k drops faster at first.
inline double fall (double x, double k) { return x >= 1 ? 0 : k < 0.02 ? 1 - x : (std::exp (-k * x) - std::exp (-k)) / (1 - std::exp (-k)); }
inline double curveK (double percent) { return percent / 100 * 8; }

// ------------------------------------------------------------------ small tools
struct Fft
{
    int n; std::vector<float> c, s; std::vector<int> rev;
    explicit Fft (int size) : n (size), c ((size_t) size / 2), s ((size_t) size / 2), rev ((size_t) size)
    {
        for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2 * pi * i / n); s[(size_t) i] = (float) -std::sin (2 * pi * i / n); }
        for (int i = 0, j = 0; i < n; ++i) { rev[(size_t) i] = j; int b = n >> 1; while (b && (j & b)) { j ^= b; b >>= 1; } j |= b; }
    }
    void run (float* re, float* im) const       // for the inverse, swap re and im and divide by n
    {
        for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int h = len / 2, st = n / len;
            for (int a = 0; a < n; a += len) for (int k = 0; k < h; ++k)
            {
                const float wr = c[(size_t) (k * st)], wi = s[(size_t) (k * st)], xr = re[a + k + h], xi = im[a + k + h], tr = xr * wr - xi * wi, ti = xr * wi + xi * wr;
                re[a + k + h] = re[a + k] - tr; im[a + k + h] = im[a + k] - ti; re[a + k] += tr; im[a + k] += ti;
            }
        }
    }
};

struct Svf         // state variable filter; lp, bp and hp come out together
{
    double a1 = 0, a2 = 0, a3 = 0, k = 1, z1 = 0, z2 = 0, lp = 0, bp = 0, hp = 0;
    void set (double f, double kk) { const double g = std::tan (pi * std::min (f, 0.49)); k = kk; a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void run (double x) { const double v = x - z2; bp = a1 * z1 + a2 * v; lp = z2 + a2 * z1 + a3 * v; z1 = 2 * bp - z1; z2 = 2 * lp - z2; hp = x - k * bp - lp; }
    void clear() { z1 = z2 = 0; }
};
struct Smooth { double v = 0, k = 1; void time (double sec, double sr) { k = 1 - std::exp (-1 / (sec * sr)); } double to (double x) { return v += (x - v) * k; } };

// ------------------------------------------------------------------ FM tables
// The eight wave shapes of the 80s 4-operator boxes
struct Waves
{
    static constexpr int size = 4096; std::array<std::array<float, size + 1>, 8> t;
    Waves()
    {
        for (int i = 0; i <= size; ++i)
        {
            const double x = (double) i / size, a = std::sin (2 * pi * x), b = x < 0.5 ? std::sin (4 * pi * x) : 0; const auto n = (size_t) i;
            t[0][n] = (float) a; t[1][n] = (float) (a * std::abs (a)); t[2][n] = (float) std::max (0.0, a); t[3][n] = (float) (std::max (0.0, a) * std::max (0.0, a));
            t[4][n] = (float) b; t[5][n] = (float) (b * std::abs (b)); t[6][n] = (float) std::abs (b); t[7][n] = (float) (b * b);
        }
    }
    static const Waves& get() { static const Waves w; return w; }
    float at (int w, double ph) const { const double p = (ph - std::floor (ph)) * size; const int i = std::min ((int) p, size - 1); const float f = (float) (p - i); const auto& a = t[(size_t) w]; return a[(size_t) i] + (a[(size_t) i + 1] - a[(size_t) i]) * f; }
};
// Which operators play into which. Bit j of from[i] means operator j+1 modulates operator i+1. Operator 4 also feeds itself.
struct Alg { int from[4], out; };
constexpr Alg algs[8] {
    { { 2, 4, 8, 0 }, 1 }, { { 2, 12, 0, 0 }, 1 }, { { 10, 4, 0, 0 }, 1 }, { { 6, 0, 8, 0 }, 1 },
    { { 2, 0, 8, 0 }, 5 }, { { 8, 8, 8, 0 }, 7 }, { { 0, 0, 8, 0 }, 7 }, { { 0, 0, 0, 0 }, 15 } };

// ------------------------------------------------------------------ filter: four-pole low pass, the note stays in tune with it
inline double ladderK (double res) { return 3.75 * res / 100; }
struct Ladder
{
    double s[4] {};
    double run (double x, double g, double k)
    {
        const double q = 1 / (1 + g), G = g * q, G2 = G * G, u = (x * (1 + k) - k * q * (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3])) / (1 + k * G2 * G2); double y = u;
        for (auto& z : s) { const double v = (y - z) * G; y = v + z; z = y + v; }
        return y;
    }
    static double curve (double res, double x)     // dB, x = frequency divided by the cutoff
    {
        const double k = ladderK (res), a = 1 - x * x, b = 2 * x, r = a * a - b * b + k, i = 2 * a * b; return db ((1 + k) / std::hypot (r, i));
    }
};
inline double openUp (double cut) { return cut > 200 ? cut * (1 + (cut - 200) / 56 * 9) : cut; }     // the top of the knob opens the filter fully

// ------------------------------------------------------------------ drive
struct Shaper
{
    int type = soft; double p = 0, g = 0.004, b = 0, b0 = 0, lp = 0, held = 0, clock = 1;
    void set (int t, double percent)
    {
        if (t == type && percent == made) return;
        type = t; made = percent; p = percent / 100; g = 0.004 + (t == diode ? 9 : t == fold ? 5.2 : 11) * std::pow (p, 1.5);
        b = t == valve ? 0.75 * g / (1 + g) : 0; b0 = std::tanh (b);
        double e = 0, m = 0; for (int i = 0; i < 16; ++i) { const double y = bend (std::sin (2 * pi * (i + 0.5) / 16)); e += y * y; m += y; }      // turning the knob keeps a sine at the same strength
        even = t == crush ? 1 : std::sqrt (0.5 / (e / 16 - m * m / 256));
    }
    double run (double x, double inc)          // inc = part of a wave per sample
    {
        if (type == tape) { lp += (bend (x) * even - lp) * (1 - std::exp (-2 * pi * (170 - 125 * p) * inc)); return lp; }
        if (type != crush) return bend (x) * even;
        const double keep = std::pow (1 - p, 3); clock += inc * (10 + 246 * keep);      // steps per wave, so it sounds the same on every note
        if (clock >= 1) { clock -= std::floor (clock); const double n = std::exp2 (0.8 + 7 * std::pow (1 - p, 1.3)); held = std::floor (std::clamp (x, -1.6, 1.6) * n + 0.5) / n; }
        return x + (held - x) * std::min (1.0, p * 10);
    }
private:
    double even = 1, made = -1;
    double bend (double x) const
    {
        const double u = x * g;
        switch (type)
        {
            case valve: return std::tanh (u + b) - b0;
            case tape:  return u / std::sqrt (1 + u * u);
            case diode: return u > 0 ? 1 - std::exp (-u) : (std::exp (2.4 * u) - 1) / 2.4;
            case fold:  return std::sin (u);
            default:    return std::tanh (u);
        }
    }
};

// ------------------------------------------------------------------ the oscillators
// What the envelopes say right now
struct Frame { double a[4] {}, g = 1, k = 0; };

struct Core
{
    double ph[4] {}, y4 = 0, p = 0, sp = 0, np = 0, n0 = 0, n1 = 0; unsigned seed = 7; Ladder lad;

    static double blep (double t, double d) { if (t < d) { t /= d; return t + t - t * t - 1; } if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; } return 0; }
    static double sq (double t, double w, double d) { double e = t + 1 - w; e -= std::floor (e); return (t < w ? 1.0 : -1.0) + blep (t, d) - blep (e, d) - (2 * w - 1); }
    double run (const Timbre& t, const Frame& f, double inc, double fb, double pw)
    {
        double y = 0;
        if (t.engine == fm)
        {
            const auto& W = Waves::get(); const auto& al = algs[(int) t.alg]; double o[4];
            for (int i = 3; i >= 0; --i)
            {
                double m = i == 3 ? fb * y4 : 0;
                for (int j = i + 1; j < 4; ++j) if (al.from[i] >> j & 1) m += 4 * o[j];
                o[i] = f.a[i] * W.at ((int) t.op[(size_t) i].wave, ph[i] + m);
                ph[i] += inc * ratios[(size_t) t.op[(size_t) i].ratio]; ph[i] -= std::floor (ph[i]);
                if (al.out >> i & 1) y += o[i];
            }
            y4 += (o[3] - y4) * std::min (1.0, inc * ratios[(size_t) t.op[3].ratio] * 60);        // softened in step with the note, so the bite is the same on every key
        }
        else
        {
            const double d = std::min (inc, 0.2); double s = p + 0.5; if (s >= 1) s -= 1;
            if (t.saw > 0) y += t.saw * 0.01 * (2 * s - 1 - blep (s, d));
            if (t.pulse > 0) y += t.pulse * 0.008 * sq (p, pw, d);
            if (t.sub > 0) { const bool one = t.subType == 0; double q = sp * (one ? 2 : 1); q -= std::floor (q); y += t.sub * 0.01 * sq (q, t.subType == 2 ? 0.25 : 0.5, d * (one ? 0.5 : 0.25)); }
            if (t.noise > 0)
            {
                np += inc * 256; if (np >= 1) { np -= std::floor (np); n0 = n1; seed = seed * 1664525u + 1013904223u; n1 = (double) (int) seed / 2147483648.0; }
                y += t.noise * 0.012 * (n0 + (n1 - n0) * np);        // starts from the same seed and follows the note
            }
            p += inc; p -= std::floor (p);
        }
        sp += inc / 4; sp -= std::floor (sp);                        // one turn every four waves; the display locks to it
        return lad.run (y, f.g, f.k);
    }
};

// envelopes and knobs to operator levels and filter setting, at a time after the note started
inline Frame frameAt (const Timbre& t, double ms, double inc)
{
    Frame f; const auto& al = algs[(int) t.alg];
    if (t.engine == fm) for (size_t i = 0; i < 4; ++i)
    {
        const auto& o = t.op[i]; const double lv = o.level < 1 ? o.level * std::exp2 (-98 / 8.0) : std::exp2 ((o.level - 99) / 8.0), h = o.hold / 100.0;
        f.a[i] = lv * (h + (1 - h) * fall (ms / o.decay, 5)) * (al.out >> i & 1 ? 1.0 : t.bright / 100.0);
    }
    const double c = openUp (t.cut * std::exp2 (t.fEnv * fall (ms / t.fDec, 5)));
    f.g = std::tan (pi * std::clamp (c * inc, 1e-5, 0.45)); f.k = ladderK (t.res); return f;
}
// How far operator 4 pushes itself, in turns. Kept below the point where it breaks up into noise.
inline double feedback (const Timbre& t, double a4) { const double f = 2 * (std::exp2 (7 * t.fb / 100.0) - 1) / 127; return a4 * f > 0.36 ? 0.36 / a4 : f; }
inline double widthAt (const Timbre& t, double ms) { return std::clamp (t.width / 100.0 + t.pwm / 100.0 * 0.42 * std::sin (2 * pi * t.pwmHz * ms / 1000), 0.04, 0.96); }

// ------------------------------------------------------------------ the probe: renders the waveform ahead of time and measures it
struct Probe
{
    static constexpr int per = 256, N = 1024;                        // samples per wave; four waves, so octave-down sounds fit
    double pre = 1, post = 1; struct Look { std::array<float, N> re {}, im {}; }; std::array<Look, 2> look;      // the finished waveform as harmonics, j/4 times the note: early on, and settled
    static constexpr double when[2] { 60, 500 };                     // ms
    static const Fft& tool() { static const Fft f (N); return f; }
    void make (const Timbre& t, double attack, double decay, double sustain)
    {
        static thread_local std::array<float, N> w[4]; const double inc = 1.0 / per, at[4] { 8, when[0], 180, when[1] }; double e = 0, all = 0, wt[4];
        for (int k = 0; k < 4; ++k)
        {
            Core c; const Frame f = frameAt (t, at[k], inc); const double fbk = feedback (t, f.a[3]), pw = widthAt (t, at[k]); double m = 0, q = 0;
            for (int i = 0; i < 2 * per; ++i) c.run (t, f, inc, fbk, pw);
            for (auto& v : w[k]) { v = (float) c.run (t, f, inc, fbk, pw); m += v; }
            m /= N; for (auto& v : w[k]) { v -= (float) m; q += v * v; }
            const double loud = at[k] < attack ? at[k] / attack : sustain + (1 - sustain) * fall ((at[k] - attack) / decay, 5); wt[k] = k == 3 ? 0 : loud * loud + 0.03; all += wt[k]; e += wt[k] * q / N;
        }
        pre = std::sqrt (0.5 / std::max (1e-3, e / all)); e = 0;
        for (int k = 0; k < 4; ++k)
        {
            Shaper s; s.set ((int) t.driveType, t.drive); double m = 0, q = 0;
            for (int i = N - per; i < N; ++i) s.run (w[k][(size_t) i] * pre, inc);
            for (auto& v : w[k]) { v = (float) s.run (v * pre, inc); m += v; }
            m /= N; for (auto& v : w[k]) { v -= (float) m; q += v * v; }
            e += wt[k] * q / N;
        }
        post = std::sqrt (0.5 / std::max (1e-7, e / all));
        for (size_t k = 0; k < 2; ++k) { auto& l = look[k]; for (size_t i = 0; i < N; ++i) l.re[i] = w[k ? 3 : 1][i] * (float) post; l.im.fill (0); tool().run (l.re.data(), l.im.data()); }
    }
};

// ------------------------------------------------------------------ saturation EQ
// Works on the difference: each band takes only what the EQ would add, saturates that and puts it on top of the untouched sound.
struct Band
{
    int kind = 0; double A = 1, f = 100, k = 1, m0 = 0, m1 = 0, m2 = 0, fc = 100; Svf s;
    void set (double decibels, double hz, double rate)
    {
        A = std::pow (10.0, decibels / 40); f = hz; const double q = kind == 1 ? 0.8 : 0.707;
        fc = kind == 0 ? hz / std::sqrt (A) : kind == 2 ? hz * std::sqrt (A) : hz; k = kind == 1 ? 1 / (q * A) : 1 / q;
        m0 = kind == 2 ? A * A - 1 : 0; m1 = kind == 0 ? k * (A - 1) : kind == 1 ? k * (A * A - 1) : k * (1 - A) * A; m2 = kind == 0 ? A * A - 1 : kind == 1 ? 0 : 1 - A * A;
        if (rate > 0) s.set (fc / rate, k);
    }
    double run (double x) { s.run (x); return m0 * x + m1 * s.bp + m2 * s.lp; }
    void at (double hz, double& re, double& im) const        // the difference at one frequency
    {
        const double x = hz / fc, r = 1 - x * x, i = k * x, n = 1 / (r * r + i * i); re = m0 + (m1 * x * i + m2 * r) * n; im = (m1 * x * r - m2 * i) * n;
    }
};
inline double saturate (int type, double x)
{
    switch (type)
    {
        case tube:  return (std::tanh (1.5 * x + 0.5) - 0.46211716) / 1.1796;
        case warm:  return (std::tanh (0.8 * x + 0.35) - 0.33637554) / 0.70948;
        case solid: { const double y = 1.3 * x; return y / std::sqrt (std::sqrt (1 + y * y * y * y)) / 1.3; }
        case reel:  return x / std::sqrt (1 + 1.4 * x * x);
        case bite:  return x > 0 ? (1 - std::exp (-2.2 * x)) / 2.2 : (std::exp (5 * x) - 1) / 5;
        default:    return x;
    }
}

// ------------------------------------------------------------------ high pass
constexpr double hpQ[3][4] { { 0.70711, 0, 0, 0 }, { 0.54120, 1.30656, 0, 0 }, { 0.50980, 0.60134, 0.89998, 2.56292 } };
constexpr int hpPairs[3] { 1, 2, 4 };
inline double hpGain (double x, int slope) { const double p = std::pow (x, 4 * hpPairs[slope]); return std::sqrt (p / (1 + p)); }    // x = frequency / corner

// Every frequency is delayed by the same time, so nothing shifts against your sub. Costs a fixed delay that the DAW evens out.
class LinearHp
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; const int s = scale (sr); M = 4096 * s; B = 128 * s; P = M / B;
        ffts.clear(); ffts.emplace_back (M); ffts.emplace_back (2 * B);
        for (auto& h : H) for (auto& v : h) v.assign ((size_t) (P * 2 * B), 0.0f);
        for (auto& v : X) v.assign ((size_t) (P * 2 * B), 0.0f);
        for (auto* v : { &re, &im }) v->assign ((size_t) M, 0.0f);
        for (auto* v : { &ar, &ai }) v->assign ((size_t) (2 * B), 0.0f);
        for (auto* v : { &in, &out, &prev }) v->assign ((size_t) B, 0.0f);
        clear(); madeHz = 0;
    }
    void clear() { for (auto& v : X) std::fill (v.begin(), v.end(), 0.0f); for (auto* v : { &in, &out, &prev }) std::fill (v->begin(), v->end(), 0.0f); pos = head = 0; }
    static int latency (double rate) { return (2048 + 128) * scale (rate); }
    double run (double x, double hz, int slope)
    {
        const double y = out[(size_t) pos]; in[(size_t) pos] = (float) x;
        if (++pos == B) { pos = 0; block (hz, slope); }
        return y;
    }
private:
    static int scale (double rate) { return rate > 140000 ? 4 : rate > 70000 ? 2 : 1; }
    void design (int to, double hz, int slope)
    {
        // the low pass that is left over, as a symmetric impulse, taken away from a single spike
        for (int i = 0; i < M; ++i) { re[(size_t) i] = (float) (1 - hpGain (std::min (i, M - i) * sr / M / hz, slope)); im[(size_t) i] = 0; }
        ffts[0].run (im.data(), re.data()); double sum = 0;
        for (int i = 0; i < M; ++i) { const int d = std::min (i, M - i); const double u = (double) d / (M / 2), win = 0.42 + 0.5 * std::cos (pi * u) + 0.08 * std::cos (2 * pi * u); re[(size_t) i] *= (float) win; sum += re[(size_t) i]; }
        const int N = 2 * B;
        for (int p = 0; p < P; ++p)
        {
            float* r = H[to][0].data() + p * N; float* q = H[to][1].data() + p * N;
            for (int i = 0; i < N; ++i) { r[i] = q[i] = 0; if (i < B) { const int n = p * B + i, j = (n - M / 2 + M) % M; r[i] = (float) ((n == M / 2 ? 1.0 : 0.0) - re[(size_t) j] / sum); } }
            ffts[1].run (r, q);
        }
    }
    void convolve (int which)
    {
        const int N = 2 * B; std::fill (ar.begin(), ar.end(), 0.0f); std::fill (ai.begin(), ai.end(), 0.0f);
        for (int p = 0; p < P; ++p)
        {
            const size_t a = (size_t) (((head - p + P) % P) * N), b = (size_t) (p * N); const float *xr = X[0].data() + a, *xi = X[1].data() + a, *hr = H[which][0].data() + b, *hi = H[which][1].data() + b;
            for (int i = 0; i < N; ++i) { ar[(size_t) i] += xr[i] * hr[i] - xi[i] * hi[i]; ai[(size_t) i] += xr[i] * hi[i] + xi[i] * hr[i]; }
        }
        ffts[1].run (ai.data(), ar.data());
    }
    void block (double hz, int slope)
    {
        const int N = 2 * B; head = (head + 1) % P; float* r = X[0].data() + head * N; float* q = X[1].data() + head * N;
        for (int i = 0; i < B; ++i) { r[i] = prev[(size_t) i]; r[B + i] = prev[(size_t) i] = in[(size_t) i]; q[i] = q[B + i] = 0; }
        ffts[1].run (r, q);
        const bool turned = hz != madeHz || slope != madeSlope, first = madeHz == 0;
        convolve (now); for (int i = 0; i < B; ++i) out[(size_t) i] = ar[(size_t) (B + i)] / (float) N;
        if (! turned) return;
        design (now ^ 1, hz, slope); now ^= 1; madeHz = hz; madeSlope = slope; convolve (now);      // fade from the old setting to the new one
        for (int i = 0; i < B; ++i) { const float f = first ? 1.0f : (float) (i + 1) / (float) B; out[(size_t) i] += (ar[(size_t) (B + i)] / (float) N - out[(size_t) i]) * f; }
    }
    double sr = 48000, madeHz = 0; int M = 0, B = 1, P = 1, pos = 0, head = 0, now = 0, madeSlope = -1;
    std::vector<Fft> ffts; std::vector<float> H[2][2], X[2], re, im, ar, ai, in, out, prev;
};

// ------------------------------------------------------------------ down from the high internal rate
class Decimator
{
public:
    int factor = 4;
    void prepare (double sr)
    {
        factor = sr > 140000 ? 1 : sr > 70000 ? 2 : 4; clear();
        make (a, 9, 6.5); make (b, 31, 8.5);
    }
    void clear() { xa.fill (0); xb.fill (0); ia = ib = 0; }
    int latency() const { return factor == 4 ? 17 : factor == 2 ? 15 : 0; }
    double run (const double* x)
    {
        if (factor == 1) return x[0];
        if (factor == 2) return half (b, 31, xb, ib, x[0], x[1]);
        const double p = half (a, 9, xa, ia, x[0], x[1]), q = half (a, 9, xa, ia, x[2], x[3]); return half (b, 31, xb, ib, p, q);
    }
private:
    using Line = std::array<double, 128>;
    std::array<double, 63> a {}, b {}; Line xa {}, xb {}; int ia = 0, ib = 0;
    static double bessel (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= x / (2 * k); s += t * t; } return s; }
    static void make (std::array<double, 63>& h, int c, double beta)
    {
        double sum = 0; for (int i = 0; i <= 2 * c; ++i) { const int d = i - c; const double r = (double) d / (c + 1), w = bessel (beta * std::sqrt (1 - r * r)) / bessel (beta); h[(size_t) i] = w * (d == 0 ? 0.5 : std::sin (pi * d / 2) / (pi * d)); sum += h[(size_t) i]; }
        for (int i = 0; i <= 2 * c; ++i) h[(size_t) i] /= sum;
    }
    static double half (const std::array<double, 63>& h, int c, Line& x, int& i, double p, double q)
    {
        x[(size_t) i] = p; x[(size_t) i + 64] = p; i = (i + 1) & 63; x[(size_t) i] = q; x[(size_t) i + 64] = q; i = (i + 1) & 63;
        const double* e = x.data() + i + 63; double y = 0; for (int k = 0; k <= 2 * c; ++k) y += h[(size_t) k] * e[-k]; return y;
    }
};

// ------------------------------------------------------------------ envelopes
struct Voice
{
    bool on = false, held = false, cutting = false; double age = 0, rel = 0, relFrom = 0, lvl = 0, vel = 1, cutGain = 1, ease = 0, in = 1, was = 0;
    Timbre t; Frame f, df; double pre = 1, post = 1, dPre = 0, dPost = 0, fbk = 0, pw = 0.5, drive = 0; Core core; Shaper shape; double x1 = 0, y1 = 0, x2 = 0, y2 = 0;

    void start (double velocity) { *this = {}; on = held = true; vel = velocity; }
    void letGo() { if (held) { held = false; rel = 0; relFrom = lvl + ease; ease = 0; } }
    double env (const Settings& s, double ms, double sr, bool turned)     // ms = length of one sample, turned = an envelope knob just moved
    {
        const double before = lvl + ease;
        if (held)
        {
            const double a = std::max (0.5, (double) s.attack), sus = s.sustain / 100.0;
            if (age < a) { const double x = age / a; lvl = x * x * (3 - 2 * x); }
            else lvl = sus + (1 - sus) * fall ((age - a) / std::max (5.0f, s.decay), 5);
        }
        else { lvl = relFrom * fall (rel, 5); rel += ms / std::max (5.0, (double) s.release); if (rel >= 1) on = false; }
        age += ms;
        if (turned) ease = before - lvl;                     // slide over to the new shape instead of jumping
        else if (ease != 0) { ease *= 1 - 1 / (0.012 * sr); if (std::abs (ease) < 1e-5) ease = 0; }
        if (in < 1) in = std::min (1.0, in + 1 / (0.005 * sr));
        if (cutting && (cutGain -= 1 / (0.005 * sr)) <= 0) { on = false; cutGain = 0; }     // making way for the next note
        return (lvl + ease) * vel * cutGain * cutGain * (3 - 2 * cutGain) * in * in * (3 - 2 * in);
    }
    double sample (double inc, double hold)     // one sample at the high rate, before the envelope. hold sets the offset remover
    {
        auto settle = [hold] (double x, double& x0, double& y0) { y0 = hold * (y0 + x - x0); x0 = x; return y0; };
        const double v = settle (core.run (t, f, inc, fbk, pw), x1, y1) * pre;
        return settle (shape.run (v, inc), x2, y2) * post;
    }
};

// The extra attack: a short hit that sounds the same whatever the note
struct Hit
{
    int type = 0; double t = 1e9, ph = 0, y1 = 0, y2 = 0; unsigned seed = 1;
    void start (int k) { *this = {}; type = k; t = 0; }
    double run (double sr)
    {
        if (t > 0.25) return 0;
        const double in = std::min (1.0, t / 0.0003); double y = 0, hz = 0, tau = 0;
        if (type == click) { hz = 1700; tau = 0.0022; }
        if (type == knock) { hz = 130 + 420 * std::exp (-t / 0.006); tau = 0.013; }
        if (type == thump) { hz = 85 + 170 * std::exp (-t / 0.018); tau = 0.030; }
        if (type == snap)
        {
            seed = seed * 1664525u + 1013904223u; const double n = (double) (int) seed / 2147483648.0;    // the same noise every time
            const double f = 2 * std::sin (pi * 2600 / std::max (sr, 32000.0)); y2 += f * y1; y1 += f * (n - y2 - 0.9 * y1); y = 1.5 * y1; tau = 0.005;
        }
        else { ph += hz / sr; y = std::sin (2 * pi * ph); }
        y *= in * std::exp (-t / tau); t += 1 / sr; return y;
    }
};

// ------------------------------------------------------------------ compressor
// Three bands. Tightness sets how deep a band is held. The threshold sits a fixed distance under the band's own level for the
// note being played, so every note is squeezed the same, and what is taken off is given back.
struct Comp
{
    static constexpr double ratio = 6;
    struct Split { Svf a, l, h; void set (double f) { for (auto* s : { &a, &l, &h }) s->set (f, 1.41421356); } void run (double x, double& lo, double& hi) { a.run (x); l.run (a.lp); h.run (a.hp); lo = l.lp; hi = h.hp; } };
    Split s1, s2; Svf ap; double e[3] {}, cut[3] {}, expect[3] { 1, 1, 1 }, f1 = 0, f2 = 0, on = 0;
    void clear() { *this = {}; }
    static double depth (double tight) { return 0.16 * tight; }                              // dB below the band's level, 16 at 100%
    static double held (double over) { return over <= -3 ? 0 : (over < 3 ? (over + 3) * (over + 3) / 12 : over) * (1 - 1 / ratio); }
    double run (double x, const Mix& m, double sr, double hz, double fade)
    {
        const double want = m.comp > 0.5f ? 1 : 0; on += std::clamp (want - on, -fade, fade); if (on <= 0) { cut[0] = cut[1] = cut[2] = 0; return x; }
        if (m.xLo != f1 || m.xHi != f2) { f1 = m.xLo; f2 = m.xHi; s1.set (f1 / sr); s2.set (f2 / sr); ap.set (f2 / sr, 1.41421356); }
        double b[3], r; s1.run (x, b[0], r); s2.run (r, b[1], b[2]); ap.run (b[0]); b[0] -= 2 * 1.41421356 * ap.bp;
        const double look = 1 - std::exp (-1 / (sr * std::max (0.005, 0.9 / hz))), tight[3] { m.cLo, m.cMid, m.cHi }; double y = 0;
        for (int i = 0; i < 3; ++i)
        {
            e[i] += (b[i] * b[i] - e[i]) * look; const double d = depth (tight[i]), over = 10 * std::log10 (e[i] / expect[i] + 1e-9) + d, to = d < 0.01 ? 0 : held (over);
            static constexpr double up[3] { 0.004, 0.002, 0.001 }, down[3] { 0.070, 0.050, 0.035 };
            cut[i] += (to - cut[i]) * (1 - std::exp (-1 / (sr * (to > cut[i] ? up[i] : down[i]))));
            y += b[i] * (1 + m.cMix / 100.0 * (gain ((d < 0.01 ? 0 : held (d)) - cut[i]) - 1));
        }
        return on >= 1 ? y : x + (y - x) * on;
    }
};

// ------------------------------------------------------------------ engine
class Engine
{
public:
    Settings s;
    std::array<double, 3> squeeze {};                        // for the display, dB taken off per band
    void prepare (double sampleRate)
    {
        sr = sampleRate; down.prepare (sr); os = down.factor; osr = sr * os; lin.prepare (sr); Waves::get();
        sVol.time (0.01, sr); sHit.time (0.01, sr); sEven.time (0.012, sr); sBend.time (0.004, sr);
        clear(); sVol.v = volume(); sHit.v = s.hitAmt / 100; nowMix = s.m; hpAt = s.hpMode; hpFrom = hpAt; hpFade = 1; hpHz = s.hpHz; known = false; measure(); levels(); sEven.v = even;
    }
    void clear()
    {
        for (auto& v : voices) v = {};
        for (auto& b : bands) b.s.clear();
        for (auto& q : hp) q.clear();
        hit = {}; nNotes = 0; cur = 0; sBend.v = 0; bendTo = 0; tick = 0; down.clear(); comp.clear(); lin.clear();
        levelHz = 0;
    }
    static int latency (double rate, int hpMode) { Decimator d; d.factor = rate > 140000 ? 1 : rate > 70000 ? 2 : 4; return d.latency() + (hpMode == hpLinear ? LinearHp::latency (rate) : 0); }

    void noteOn (int n, int vel)
    {
        drop (n); const bool slide = nNotes > 0 && voices[(size_t) cur].held;
        if (nNotes == (int) notes.size()) { for (int i = 1; i < nNotes; ++i) notes[(size_t) i - 1] = notes[(size_t) i]; --nNotes; }
        notes[(size_t) nNotes++] = n;
        go (n, slide || (s.glideAll && last >= 0));
        if (slide) return;                                   // overlapping notes slide without a new attack
        auto& old = voices[(size_t) cur]; const bool quiet = ! old.on; if (old.on) old.cutting = true;
        cur ^= 1; auto& v = voices[(size_t) cur]; v.start (1 - s.velo / 100.0 * (1 - vel / 127.0)); pAge = 0; tick = 0;
        if (! known || ! same (made, s.t)) measure();
        v.t = s.t; levels(); if (quiet) sEven.v = even; fresh (v);
        if (s.hit) hit.start (s.hitType);
    }
    void noteOff (int n)
    {
        const int before = nNotes; drop (n); if (before == nNotes) return;
        if (nNotes == 0) voices[(size_t) cur].letGo(); else if (notes[(size_t) nNotes - 1] != last) go (notes[(size_t) nNotes - 1], true);
    }
    void releaseAll() { nNotes = 0; voices[(size_t) cur].letGo(); }
    void pitchWheel (double x) { bendTo = x; }               // -1 to 1

    // out is mono; turn (optional) is where in a group of four waves the note is, for a steady display
    void process (float* out, float* turn, int num)
    {
        const double ms = 1000 / sr;
        bool turned = was.attack != s.attack || was.decay != s.decay || was.sustain != s.sustain || was.release != s.release; was = s;
        for (int i = 0; i < num; ++i)
        {
            if (gx < 1) { gx = std::min (1.0, gx + ms / std::max (0.01, gLen)); semis = from + (to - from) * gx; }
            const double bend = sBend.to (bendTo) * s.bend, p = s.pAmt == 0 ? 0 : s.pAmt * fall (pAge / s.pTime, curveK (s.pCurve)); pAge += ms;
            hz = std::min (440 * std::exp2 ((semis + p + bend + 12 * (s.octave - 2) - 69) / 12), sr * 0.4); const double inc = hz / osr;
            if (tick == 0) control (inc);
            tick = (tick + 1) & (block - 1);
            double x[4] {}; const double hold = 1 - 2 * pi * 0.08 * inc;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const double e = v.env (s, ms, sr, turned), e0 = v.was, de = (e - e0) / os; v.was = e;
                for (int k = 0; k < 4; ++k) v.f.a[k] += v.df.a[k];
                v.f.g += v.df.g; v.pre += v.dPre; v.post += v.dPost;
                for (int o = 0; o < os; ++o) x[o] += v.sample (inc, hold) * (e0 + de * (o + 1));
            }
            turned = false;
            if (busy) for (int o = 0; o < os; ++o)
            {
                double add = 0; for (auto& b : bands) add += saturate ((int) nowMix.tType, b.run (x[o]));       // kept running at 0 dB, so a boost can fade in
                x[o] += add * nowMix.tMix * 0.01;
            }
            double y = comp.run (down.run (x), nowMix, sr, std::max (20.0, ref), 1 / (0.01 * sr)) * sEven.to (even);
            y += hit.run (sr) * sHit.to (s.hitAmt / 100) * 1.1; y = highPass (y);
            out[i] = (float) limit (y * sVol.to (volume()) * 0.7); if (turn) turn[i] = (float) voices[(size_t) cur].core.sp;
        }
        for (size_t i = 0; i < 3; ++i) squeeze[i] = comp.cut[i];
    }
    double hzNow() const { return hz; }                      // with the pitch envelope, glide and bend
    int lastNote() const { return last; }
    bool sounding() const { return voices[0].on || voices[1].on; }

private:
    static constexpr int block = 16;
    double sr = 44100, osr = 176400, semis = 36, from = 36, to = 36, gx = 1, gLen = 1, pAge = 1e9, hz = 65, bendTo = 0, ref = 65, even = 1, hpHz = 90, hpFade = 1, sinceMade = 1e9, sinceLevel = 0, levelHz = 0;
    int os = 4, tick = 0, nNotes = 0, last = -1, cur = 0, hpAt = 0, hpFrom = 0; bool known = false, busy = false;
    std::array<int, 32> notes {}; std::array<Voice, 2> voices; Hit hit; Smooth sVol, sHit, sBend, sEven; Settings was; Timbre made; float madeEnv[3] {};
    std::array<float, Probe::N> wr {}, wi {}, dr {}, di {}; Probe probe; Mix nowMix, levelMix; std::array<Band, 3> bands; std::array<std::array<double, 3>, 2> expect {}; double flat[2] { 1, 1 }; Decimator down; Comp comp; std::array<Svf, 4> hp; LinearHp lin;

    double volume() const { return s.vol / 100.0 * s.vol / 100.0; }
    void drop (int n) { int j = 0; for (int i = 0; i < nNotes; ++i) if (notes[(size_t) i] != n) notes[(size_t) j++] = notes[(size_t) i]; nNotes = j; }
    void go (int n, bool slide)
    {
        last = n; to = n;
        if (slide && s.glide >= 1) { from = semis; gx = 0; gLen = s.glide; } else { semis = from = to; gx = 1; }
    }
    void measure()
    {
        probe.make (s.t, std::max (0.5, (double) s.attack), std::max (5.0f, s.decay), s.sustain / 100.0); made = s.t; madeEnv[0] = s.attack; madeEnv[1] = s.decay; madeEnv[2] = s.sustain; known = true; sinceMade = 0; levelHz = 0;
    }
    // Runs one round of the waveform through the EQ on paper: how loud does this note come out, and how much lands in each compressor band?
    void levels (bool now = true)
    {
        ref = 440 * std::exp2 ((to + 12 * (s.octave - 2) - 69) / 12); if (ref == levelHz && same (levelMix, nowMix)) return;
        if (! now && ref == levelHz && sinceLevel < 6) return;       // knobs on the move
        sinceLevel = 0; levelHz = ref; levelMix = nowMix; const auto& m = nowMix; constexpr int N = Probe::N; const auto& fft = Probe::tool(); const double top = sr * 0.45;
        std::array<Band, 3> b; for (size_t i = 0; i < 3; ++i) b[i].kind = (int) i;
        b[0].set (m.tLo, m.tLoHz, 0); b[1].set (m.tMid, m.tMidHz, 0); b[2].set (m.tHi, m.tHiHz, 0);
        for (size_t when = 0; when < 2; ++when)
        {
        const auto& in = probe.look[when]; wr = in.re; wi = in.im;
        if (m.tMix > 0) for (auto& d : b) if (d.A > 1.0001)
        {
            dr.fill (0); di.fill (0);
            for (int j = 1; j < N / 2; ++j) { const auto a = (size_t) j, z = (size_t) (N - j); double r, q; d.at (j * ref / 4, r, q); dr[a] = dr[z] = (float) (in.re[a] * r - in.im[a] * q); di[a] = (float) (in.re[a] * q + in.im[a] * r); di[z] = -di[a]; }
            fft.run (di.data(), dr.data()); for (size_t i = 0; i < N; ++i) { dr[i] = (float) saturate ((int) m.tType, dr[i] / N); di[i] = 0; }
            fft.run (dr.data(), di.data()); for (size_t i = 0; i < N; ++i) { wr[i] += dr[i] * m.tMix * 0.01f; wi[i] += di[i] * m.tMix * 0.01f; }
        }
        double sum = 0, before = 0; auto& ex = expect[when]; ex = { 0, 0, 0 };
        for (int j = 1; j < N / 2; ++j)
        {
            const auto a = (size_t) j; const double f = j * ref / 4, p = 2.0 * (wr[a] * wr[a] + wi[a] * wi[a]) / ((double) N * N); if (f >= top) break; before += 2.0 * (in.re[a] * in.re[a] + in.im[a] * in.im[a]) / ((double) N * N); if (p < 1e-9) continue;
            double u = f / m.xLo, v = f / m.xHi; u *= u; u *= u; v *= v; v *= v; const double l = 1 / (1 + u), h = u * l, lo = 1 / (1 + v), hi = v * lo;
            sum += p; ex[0] += p * l * l; ex[1] += p * h * h * lo * lo; ex[2] += p * h * h * hi * hi;
        }
        for (auto& e : ex) e = std::max (e, 1e-5);
        flat[when] = std::sqrt (std::max (1e-4, before) / std::max (1e-4, sum));
        }
        settle();
    }
    void settle()       // slide from the early measurement to the settled one as the note goes on
    {
        const double age = voices[(size_t) cur].age, x = std::clamp (std::log (std::max (1.0, age) / Probe::when[0]) / std::log (Probe::when[1] / Probe::when[0]), 0.0, 1.0);
        even = flat[0] + (flat[1] - flat[0]) * x; for (size_t i = 0; i < 3; ++i) comp.expect[i] = expect[0][i] * std::pow (expect[1][i] / expect[0][i], x);
    }
    void fresh (Voice& v)       // a new note starts right on its settings
    {
        v.f = frameAt (v.t, 0, 440 * std::exp2 ((semis + (s.pAmt == 0 ? 0 : s.pAmt) + 12 * (s.octave - 2) - 69) / 12) / osr);
        v.pre = probe.pre; v.post = probe.post; v.drive = v.t.drive; v.shape.set ((int) v.t.driveType, v.drive); v.df = {}; v.df.g = 0;
    }
    void control (double inc)      // every 16 samples
    {
        const double ms = 1000 / sr; sinceMade += block * ms; sinceLevel += block * ms;
        const bool envMoved = madeEnv[0] != s.attack || madeEnv[1] != s.decay || madeEnv[2] != s.sustain;
        if ((! same (made, s.t) || envMoved) && sinceMade > 8) measure();
        // the EQ and compressor knobs glide
        auto& m = nowMix; const auto& w = s.m; auto near = [] (float& a, float b, float by) { a = std::abs (a - b) < by ? b : a + (b - a) * 0.12f; };
        near (m.tLo, w.tLo, .01f); near (m.tMid, w.tMid, .01f); near (m.tHi, w.tHi, .01f); near (m.tMix, w.tMix, .05f); near (m.tLoHz, w.tLoHz, .1f); near (m.tMidHz, w.tMidHz, .5f); near (m.tHiHz, w.tHiHz, 2);
        near (m.xLo, w.xLo, .1f); near (m.xHi, w.xHi, 1); near (m.cLo, w.cLo, .05f); near (m.cMid, w.cMid, .05f); near (m.cHi, w.cHi, .05f); near (m.cMix, w.cMix, .05f); m.tType = w.tType; m.comp = w.comp;
        for (size_t i = 0; i < 3; ++i) bands[i].kind = (int) i;
        bands[0].set (m.tLo, m.tLoHz, osr); bands[1].set (m.tMid, m.tMidHz, osr); bands[2].set (m.tHi, m.tHiHz, osr); busy = sounding() || busy; if (! sounding()) for (auto& b : bands) busy = busy && std::abs (b.s.z1) + std::abs (b.s.z2) > 1e-6;
        levels (false); settle();
        // A different kind of sound on a held note: hand over to a second voice that carries on from the same place
        if (auto& v = voices[(size_t) cur]; v.on && ! v.cutting && ! v.t.sameKind (s.t) && ! voices[(size_t) (cur ^ 1)].on && same (made, s.t))
        {
            auto& n = voices[(size_t) (cur ^ 1)]; n = v; v.cutting = true; v.held = false; v.relFrom = v.lvl + v.ease; v.ease = 0; cur ^= 1;
            n.t = s.t; n.in = 0; n.was = 0; n.core = {}; n.core.sp = v.core.sp; n.shape = {}; n.x1 = n.y1 = n.x2 = n.y2 = 0; n.pre = probe.pre; n.post = probe.post; n.drive = s.t.drive; n.f = frameAt (n.t, n.age, inc);
        }
        for (auto& v : voices) if (v.on)
        {
            if (! v.cutting && v.t.sameKind (s.t)) v.t = s.t;
            const double next = v.age + block * ms; const Frame f = frameAt (v.t, next, inc);
            for (int k = 0; k < 4; ++k) v.df.a[k] = (f.a[k] - v.f.a[k]) / block;
            v.df.g = (f.g - v.f.g) / block; v.f.k += (f.k - v.f.k) * (v.age < 1 ? 1 : 0.25); v.fbk = feedback (v.t, v.f.a[3]); v.pw = widthAt (v.t, v.age);
            v.drive += (v.t.drive - v.drive) * 0.12; if (std::abs (v.t.drive - v.drive) < 0.01) v.drive = v.t.drive; v.shape.set ((int) v.t.driveType, v.drive);
            const bool mine = ! v.cutting && v.t.sameKind (made); v.dPre = mine ? (probe.pre - v.pre) * 0.12 / block : 0; v.dPost = mine ? (probe.post - v.post) * 0.12 / block : 0;
        }
    }
    double highPass (double x)
    {
        if (hpFade >= 1 && hpAt != s.hpMode) { hpFrom = hpAt; hpAt = s.hpMode; hpFade = 0; if (hpAt == hpLinear) lin.clear(); if (hpAt == hpNormal) for (auto& q : hp) q.clear(); }
        if (hpAt == hpOff && hpFade >= 1) return x;
        const int n = hpPairs[s.hpSlope]; hpHz += (s.hpHz - hpHz) * 0.002; if (std::abs (hpHz - s.hpHz) < 0.02) hpHz = s.hpHz;
        auto through = [&] (int mode)
        {
            if (mode == hpOff) return x;
            if (mode == hpLinear) return lin.run (x, hpHz, s.hpSlope);
            double y = x; for (int i = 0; i < n; ++i) { auto& q = hp[(size_t) i]; if (tick == 1) q.set (hpHz / sr, 1 / hpQ[s.hpSlope][i]); if (q.a1 == 0) q.set (hpHz / sr, 1 / hpQ[s.hpSlope][i]); q.run (y); y = q.hp; } return y;
        };
        const double y = through (hpAt); if (hpFade >= 1) return y;
        const double o = through (hpFrom); hpFade = std::min (1.0, hpFade + 1 / (0.012 * sr)); return o + (y - o) * hpFade;
    }
    static double limit (double x) { const double a = std::abs (x); return a < 0.8 ? x : std::copysign (0.8 + 0.19 * std::tanh ((a - 0.8) / 0.19), x); }
};
} // namespace kfitz
