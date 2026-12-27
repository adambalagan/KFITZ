// The same engine as the plugin, compiled for the browser page.
#include "../Source/Engine.h"
extern "C" void* __cxa_allocate_exception (unsigned long) { __builtin_trap(); }        // no exceptions on the page
extern "C" void __cxa_throw (void*, void*, void*) { __builtin_trap(); }
static kfitz::Engine e; static float out[4096], turn[4096];
#define X(name) extern "C" __attribute__ ((export_name (#name)))
X(init) void init (double sr) { e.prepare (sr); }
X(set) void set (int index, float v) { int i = 0; kfitz::link (e.s, [&] (const char*, auto& x) { if (i++ == index) x = (std::decay_t<decltype (x)>) v; }); }
X(name) const char* name (int index) { const char* n = ""; int i = 0; kfitz::link (e.s, [&] (const char* s, auto&) { if (i++ == index) n = s; }); return n; }
X(on) void on (int n, int v) { e.noteOn (n, v); }
X(off) void off (int n) { e.noteOff (n); }
X(stop) void stop() { e.clear(); }
X(run) void run (int n) { e.process (out, turn, n); }
X(wave) float* wave() { return out; }
X(turns) float* turns() { return turn; }
X(hz) double hz() { return e.hzNow(); }
X(squeeze) double squeeze (int i) { return e.squeeze[(size_t) i]; }
X(fall) double fall (double x, double curve) { return kfitz::fall (x, kfitz::curveK (curve)); }
// curves for the graphs, in dB
X(filterDb) double filterDb (double res, double cut, double f) { return kfitz::Ladder::curve (res, f / kfitz::openUp (cut)); }        // f in times the note
X(hpDb) double hpDb (double x, int slope) { return kfitz::db (kfitz::hpGain (x, slope)); }
X(toneDb) double toneDb (double f, double mix)
{
    const auto& m = e.s.m; kfitz::Band b[3]; double a = 1, c = 0; for (int i = 0; i < 3; ++i) { b[i].kind = i; b[i].set (i == 0 ? m.tLo : i == 1 ? m.tMid : m.tHi, i == 0 ? m.tLoHz : i == 1 ? m.tMidHz : m.tHiHz, 0); double r, q; b[i].at (f, r, q); a += r * mix; c += q * mix; }
    return kfitz::db (std::hypot (a, c));
}
X(wavePoint) double wavePoint (int w, double x) { return kfitz::Waves::get().at (w, x); }
