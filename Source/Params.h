#pragma once
#include "Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

// Every parameter and all 24 patches live here. To add a patch, copy a line in patches().
namespace kfitz
{
using APVTS = juce::AudioProcessorValueTreeState;

inline juce::String pcText (float v) { return juce::String (juce::roundToInt (v)) + "%"; }
inline juce::String msText (float v) { return v < 9.95f ? juce::String (v, 1) + " ms" : v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000, 2) + " s"; }
inline juce::String glideText (float v) { return v < 1 ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " ms"; }
inline juce::String stText (float v) { return (v > 0.04f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " st"; }
inline juce::String bendText (float v) { return juce::String (juce::roundToInt (v)) + " st"; }
inline juce::String timesText (float v) { return v > 250 ? juce::String ("Open") : juce::String (v, v < 99.95f ? 1 : 0) + "x"; }
inline juce::String octText (float v) { return juce::String (v, 1) + " oct"; }
inline juce::String dbText (float v) { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
inline juce::String hzText (float v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000, 2) + " k"; }
inline juce::String lfoText (float v) { return juce::String (v, 1) + " Hz"; }
inline juce::String numText (float v) { return juce::String (juce::roundToInt (v)); }
// C3 = note 60, the way Ableton counts
inline juce::String noteText (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }

inline APVTS::ParameterLayout createLayout()
{
    APVTS::ParameterLayout l;
    using namespace juce;
    enum { lin, log, sqr };
    auto num = [&l] (const char* id, const char* name, float lo, float hi, float def, int curve, String (*text) (float))
    {
        auto range = curve == log ? NormalisableRange<float> (lo, hi,
                               [] (float a, float b, float n) { return a * std::pow (b / a, n); },
                               [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); })
                   : curve == sqr ? NormalisableRange<float> (lo, hi,
                               [] (float a, float b, float n) { return a + (b - a) * n * n; },
                               [] (float a, float b, float v) { return std::sqrt ((v - a) / (b - a)); })
                         : NormalisableRange<float> (lo, hi);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    };
    auto pick = [&l] (const char* id, const char* name, StringArray s, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, s, def)); };

    num ("attack", "Attack", 0.5, 2000, 1, log, msText);
    num ("decay", "Decay", 10, 8000, 800, log, msText);
    num ("sustain", "Sustain", 0, 100, 100, lin, pcText);
    num ("release", "Release", 5, 5000, 80, log, msText);
    num ("glide", "Glide", 0, 1000, 60, sqr, glideText);
    num ("drive", "Drive", 0, 100, 0, lin, pcText);
    num ("vol", "Volume", 0, 100, 70, lin, pcText);
    pick ("driveType", "Drive type", { "Soft", "Valve", "Tape", "Diode", "Fold", "Crush" }, 0);

    pick ("engine", "Sound source", { "FM", "Analog" }, 0);
    pick ("alg", "Operator routing", { "1", "2", "3", "4", "5", "6", "7", "8" }, 0);
    num ("fb", "Feedback", 0, 100, 0, lin, pcText);
    num ("bright", "Bright", 0, 200, 100, lin, pcText);
    const StringArray ratio { "0.5", "1", "1.41", "1.73", "2", "2.82", "3", "3.46", "4", "4.24", "5", "5.65", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };
    const StringArray wave { "Sine", "Sharp", "Half", "Sharp half", "Double", "Sharp double", "Hump", "Sharp hump" };
    for (const auto* n : { "1", "2", "3", "4" })
    {
        const String i (n), op ("Op " + i + " "); const bool first = i == "1";
        pick (("r" + i).toRawUTF8(), (op + "ratio").toRawUTF8(), ratio, 1);
        pick (("w" + i).toRawUTF8(), (op + "wave").toRawUTF8(), wave, 0);
        num (("l" + i).toRawUTF8(), (op + "level").toRawUTF8(), 0, 99, first ? 99.0f : 0.0f, lin, numText);
        num (("d" + i).toRawUTF8(), (op + "decay").toRawUTF8(), 10, 8000, 500, log, msText);
        num (("h" + i).toRawUTF8(), (op + "hold").toRawUTF8(), 0, 100, first ? 100.0f : 0.0f, lin, pcText);
    }
    num ("saw", "Saw", 0, 100, 100, lin, pcText);
    num ("pulse", "Pulse", 0, 100, 0, lin, pcText);
    num ("sub", "Sub", 0, 100, 0, lin, pcText);
    num ("noise", "Noise", 0, 100, 0, lin, pcText);
    pick ("subType", "Sub wave", { "-1 square", "-2 square", "-2 pulse" }, 0);
    num ("width", "Pulse width", 10, 90, 50, lin, pcText);
    num ("pwm", "Width movement", 0, 100, 0, lin, pcText);
    num ("pwmHz", "Movement speed", 0.1, 12, 0.6, log, lfoText);

    num ("cut", "Cutoff", 1, 256, 256, log, timesText);
    num ("res", "Resonance", 0, 100, 0, lin, pcText);
    num ("fEnv", "Filter envelope", 0, 6, 0, lin, octText);
    num ("fDec", "Filter decay", 10, 4000, 300, log, msText);
    pick ("hpMode", "High pass", { "Off", "Normal", "Linear phase" }, 0);
    pick ("hpSlope", "High pass slope", { "12", "24", "48" }, 1);
    num ("hpHz", "High pass frequency", 20, 400, 90, log, hzText);

    num ("tLo", "Low boost", 0, 18, 0, lin, dbText);
    num ("tMid", "Mid boost", 0, 18, 0, lin, dbText);
    num ("tHi", "High boost", 0, 18, 0, lin, dbText);
    num ("tLoHz", "Low frequency", 40, 400, 90, log, hzText);
    num ("tMidHz", "Mid frequency", 150, 3000, 700, log, hzText);
    num ("tHiHz", "High frequency", 1000, 10000, 3000, log, hzText);
    num ("tMix", "Tone mix", 0, 100, 100, lin, pcText);
    pick ("tType", "Tone color", { "Tube", "Warm", "Solid", "Tape", "Diode", "Clean" }, 0);

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "comp", 1 }, "Compressor", false));
    num ("cLo", "Low tightness", 0, 100, 40, lin, pcText);
    num ("cMid", "Mid tightness", 0, 100, 40, lin, pcText);
    num ("cHi", "High tightness", 0, 100, 40, lin, pcText);
    num ("xLo", "Low split", 50, 500, 150, log, hzText);
    num ("xHi", "High split", 600, 6000, 1500, log, hzText);
    num ("cMix", "Compressor mix", 0, 100, 100, lin, pcText);

    num ("pAmt", "Pitch envelope amount", -48, 48, 0, lin, stText);
    num ("pTime", "Pitch envelope time", 5, 1000, 60, log, msText);
    num ("pCurve", "Pitch envelope curve", 0, 100, 60, lin, pcText);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hit", 1 }, "Extra attack", false));
    pick ("hitType", "Extra attack sound", { "Click", "Knock", "Snap", "Thump" }, 0);
    num ("hitAmt", "Extra attack amount", 0, 100, 50, lin, pcText);
    pick ("glideOn", "Glide on", { "Overlapping notes", "Every note" }, 0);
    pick ("octave", "Octave", { "-2", "-1", "0", "+1", "+2" }, 2);
    num ("velo", "Velocity", 0, 100, 0, lin, pcText);
    num ("bend", "Pitch bend range", 0, 24, 2, lin, bendText);
    return l;
}

// A patch never touches these: how you play, and what you set for your mix.
constexpr const char* kept[] { "vol", "velo", "octave", "bend", "glideOn", "hit", "hpMode", "hpHz", "hpSlope" };
inline bool keptByPatches (const juce::String& id) { for (auto* k : kept) if (id == k) return true; return false; }

// Operator ratios are written as numbers in the patches; the parameter counts positions in the list.
inline float patchNumber (const juce::String& id, float v)
{
    if (id.length() != 2 || id[0] != 'r') return v;
    size_t best = 0; for (size_t i = 0; i < ratios.size(); ++i) if (std::abs (ratios[i] - v) < std::abs (ratios[best] - v)) best = i;
    return (float) best;
}

struct Patch { const char* name; std::vector<std::pair<const char*, float>> v; };

// Per operator: r ratio, w wave (0-7), l level (0-99), d decay ms, h hold %. Operator 1 is always heard.
inline const std::vector<Patch>& patches()
{
    static const std::vector<Patch> p {
        // the TX81Z factory patch C15, from its own data and checked against an emulation of the chip, as it sounds at full velocity.
        // Set an octave higher than on the hardware, so the note you play is the note you hear. Bright at 200% is every operator wide open.
        { "Lately bass",  { {"alg",1},{"fb",100},{"r1",1},{"r2",1},{"l2",67},{"d2",3100},{"r3",2},{"w3",4},{"l3",64},{"d3",220},{"r4",2},{"l4",74},{"d4",325},{"h4",1.6f},{"decay",3300},{"sustain",0},{"release",220},{"glide",50},{"hitType",click} } },
        { "Solid FM",     { {"alg",0},{"fb",45},{"r2",1},{"l2",75},{"d2",700},{"h2",35},{"r3",1},{"l3",58},{"d3",220},{"h3",10},{"r4",3},{"l4",66},{"d4",90},{"decay",2500},{"sustain",40},{"drive",12},{"hitType",knock} } },
        { "Garage organ", { {"alg",7},{"l1",99},{"r2",2},{"l2",96},{"h2",60},{"d2",500},{"r3",3},{"l3",92},{"h3",35},{"d3",320},{"r4",6},{"l4",89},{"d4",110},{"decay",450},{"sustain",55},{"release",60},{"glide",0},{"drive",22},{"driveType",valve},{"hitType",click} } },
        { "Bumper",       { {"alg",4},{"fb",60},{"r2",1},{"l2",82},{"d2",320},{"h2",12},{"r3",2},{"l3",92},{"d3",400},{"h3",15},{"r4",2},{"l4",80},{"d4",160},{"decay",900},{"sustain",35},{"release",60},{"glide",70},{"comp",1},{"cLo",35},{"cMid",55},{"drive",18},{"hitType",knock} } },
        { "2-step pluck", { {"alg",3},{"r2",2},{"l2",84},{"d2",190},{"r3",1},{"l3",78},{"d3",260},{"r4",7},{"l4",72},{"d4",70},{"decay",650},{"sustain",0},{"release",90},{"glide",0},{"tHi",5},{"tHiHz",3500},{"hitType",snap} } },
        { "Speed garage", { {"alg",0},{"fb",70},{"r2",1},{"l2",80},{"d2",2500},{"h2",65},{"r3",.5f},{"l3",60},{"h3",80},{"r4",2},{"l4",62},{"h4",60},{"cut",22},{"res",25},{"fEnv",1.5f},{"fDec",500},{"glide",170},{"pAmt",-5},{"pTime",130},{"drive",45},{"driveType",diode},{"hitType",thump} } },
        { "Bassline",     { {"alg",2},{"fb",35},{"r2",1},{"w2",1},{"l2",79},{"d2",900},{"h2",55},{"r3",2},{"l3",66},{"h3",70},{"r4",3},{"l4",64},{"d4",300},{"h4",40},{"glide",120},{"release",50},{"drive",35},{"driveType",valve},{"tMid",7},{"tMidHz",900},{"tType",solid},{"hitType",click} } },
        { "Donk",         { {"alg",1},{"r2",1.41f},{"l2",92},{"d2",140},{"h2",10},{"r3",3.46f},{"l3",76},{"d3",70},{"r4",1},{"l4",60},{"d4",80},{"decay",500},{"sustain",0},{"release",80},{"pAmt",12},{"pTime",35},{"glide",0},{"drive",20},{"comp",1},{"cMid",60},{"hitType",knock} } },
        { "Deep house",   { {"alg",6},{"r2",2},{"l2",82},{"d2",500},{"h2",30},{"r3",1},{"l3",90},{"h3",70},{"r4",1},{"l4",62},{"d4",420},{"h4",25},{"attack",3},{"decay",1400},{"sustain",60},{"release",140},{"cut",14},{"tLo",4},{"tLoHz",80},{"tType",warm},{"hitType",thump} } },
        { "Wood",         { {"alg",4},{"r2",3},{"l2",80},{"d2",110},{"h2",4},{"r3",1},{"w3",1},{"l3",91},{"d3",700},{"h3",20},{"r4",5},{"l4",75},{"d4",60},{"decay",800},{"sustain",0},{"release",70},{"glide",0},{"tMid",6},{"tMidHz",420},{"tType",reel},{"hitType",knock} } },
        { "Rubber",       { {"alg",0},{"r1",.5f},{"r2",1},{"l2",81},{"d2",380},{"h2",8},{"r3",.5f},{"l3",76},{"d3",260},{"h3",10},{"pAmt",-7},{"pTime",55},{"pCurve",35},{"decay",900},{"sustain",25},{"glide",80},{"drive",14},{"hitType",thump} } },
        { "Glass",        { {"alg",4},{"r2",7},{"l2",73},{"d2",380},{"h2",12},{"r3",2},{"l3",86},{"d3",900},{"h3",10},{"r4",14},{"l4",67},{"d4",220},{"decay",1600},{"sustain",10},{"release",260},{"glide",0},{"hitType",click} } },
        // drawbars 1, 2, 3 and 6 held for as long as the key is, with a key click on top. Garage organ is the short, plucked one
        { "House organ",  { {"alg",6},{"l1",99},{"r2",3},{"l2",95},{"d2",900},{"h2",85},{"r3",2},{"l3",98},{"h3",100},{"r4",4},{"l4",72},{"d4",140},{"h4",45},{"decay",1500},{"sustain",90},{"release",70},{"glide",0},{"drive",14},{"driveType",valve},{"hitType",click} } },
        { "Metal tube",   { {"alg",5},{"fb",20},{"r2",2},{"l2",91},{"d2",300},{"h2",20},{"r3",3},{"l3",86},{"d3",200},{"r4",3.46f},{"l4",79},{"d4",240},{"h4",20},{"decay",900},{"sustain",20},{"release",90},{"glide",30},{"drive",25},{"driveType",tape},{"hitType",snap} } },
        // the analog side: one saw, one pulse, a divided-down sub and a four-pole filter, like the SH-101
        { "101 saw",      { {"engine",analog},{"saw",100},{"sub",40},{"cut",7},{"res",28},{"fEnv",2.6f},{"fDec",260},{"decay",900},{"sustain",70},{"release",40},{"glide",40},{"hitType",click} } },
        { "101 square",   { {"engine",analog},{"saw",0},{"pulse",100},{"sub",45},{"cut",6},{"res",20},{"fEnv",2},{"fDec",180},{"decay",500},{"sustain",60},{"release",40},{"glide",0},{"hitType",knock} } },
        { "101 sub",      { {"engine",analog},{"saw",0},{"pulse",45},{"sub",100},{"subType",0},{"cut",2.6f},{"res",12},{"fEnv",.8f},{"fDec",140},{"release",60},{"glide",60},{"drive",10},{"hitType",thump} } },
        { "101 acid",     { {"engine",analog},{"saw",100},{"sub",35},{"cut",3},{"res",74},{"fEnv",4},{"fDec",210},{"decay",600},{"sustain",50},{"release",25},{"glide",60},{"drive",30},{"driveType",diode},{"hitType",snap} } },
        { "101 PWM",      { {"engine",analog},{"saw",50},{"pulse",100},{"sub",60},{"noise",6},{"width",35},{"pwm",55},{"pwmHz",.8f},{"cut",14},{"res",22},{"fEnv",1},{"fDec",700},{"release",120},{"glide",70},{"hitType",thump} } },
        { "101 pluck",    { {"engine",analog},{"saw",70},{"pulse",60},{"sub",45},{"subType",1},{"cut",2.5f},{"res",40},{"fEnv",5},{"fDec",190},{"decay",520},{"sustain",0},{"release",60},{"glide",0},{"comp",1},{"cMid",50},{"hitType",click} } },
        { "Chicago",      { {"engine",analog},{"saw",0},{"pulse",100},{"cut",4},{"res",60},{"fEnv",3},{"fDec",330},{"decay",1200},{"sustain",30},{"release",20},{"glide",80},{"drive",50},{"driveType",valve},{"hitType",click} } },
        { "Warp saw",     { {"engine",analog},{"saw",100},{"pulse",70},{"width",30},{"pwm",80},{"pwmHz",3.2f},{"sub",40},{"cut",16},{"res",30},{"fEnv",1.2f},{"fDec",900},{"glide",190},{"drive",40},{"driveType",soft},{"tMid",6},{"tMidHz",600},{"comp",1},{"hitType",snap} } },
        { "Round house",  { {"engine",analog},{"saw",35},{"pulse",25},{"sub",30},{"cut",2},{"res",8},{"fEnv",1.4f},{"fDec",110},{"decay",1100},{"sustain",65},{"release",110},{"glide",50},{"tLo",5},{"tLoHz",70},{"tType",reel},{"hitType",thump} } },
        { "Bit garage",   { {"engine",analog},{"saw",60},{"pulse",80},{"sub",50},{"cut",12},{"res",15},{"fEnv",2},{"fDec",200},{"decay",700},{"sustain",45},{"release",40},{"glide",0},{"drive",55},{"driveType",crush},{"hitType",snap} } },
    };
    return p;
}
} // namespace kfitz
