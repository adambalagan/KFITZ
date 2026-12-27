#include "Processor.h"
#include "Editor.h"
using namespace juce;

KfitzProcessor::KfitzProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KFITZ", kfitz::createLayout())
{
    colour = savedColour();
    kfitz::link (engine.s, [this] (const char* id, auto&) { values.push_back (apvts.getRawParameterValue (id)); jassert (values.back() != nullptr); });
    apvts.addParameterListener ("hpMode", this);
    applyPatch (0);
}
KfitzProcessor::~KfitzProcessor() { cancelPendingUpdate(); apvts.removeParameterListener ("hpMode", this); }

bool KfitzProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono();
}
String KfitzProcessor::nowPlaying() const
{
    const int n = note; return n < 0 ? "Ready" : kfitz::noteText (n) + "   " + String (hz.load(), 1) + " Hz";
}

void KfitzProcessor::prepareToPlay (double sr, int block)
{
    spare.setSize (2, jmax (block, 64)); rate = sr; scopeRate = sr > 140000 ? sr / 4 : sr > 70000 ? sr / 2 : sr;
    readParams(); engine.prepare (sr); handleAsyncUpdate();
}

void KfitzProcessor::readParams()
{
    size_t i = 0;
    kfitz::link (engine.s, [&] (const char*, auto& v) { const float x = values[i++]->load (std::memory_order_relaxed); if constexpr (std::is_same_v<std::decay_t<decltype (v)>, bool>) v = x > 0.5f; else v = (std::decay_t<decltype (v)>) x; });
    engine.s.bend = std::round (engine.s.bend);
}

void KfitzProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), channels = buffer.getNumChannels();
    readParams();
    if (flush.exchange (false)) { engine.clear(); keyState.reset(); }
    keyState.processNextMidiBuffer (midi, 0, n, true);

    if (spare.getNumSamples() < n) spare.setSize (2, n, false, false, true);
    auto* L = spare.getWritePointer (0); auto* T = spare.getWritePointer (1);
    int at = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage(); const int t = jlimit (at, n, meta.samplePosition);
        engine.process (L + at, T + at, t - at); at = t;
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchWheel ((m.getPitchWheelValue() - 8192) / (m.getPitchWheelValue() > 8192 ? 8191.0 : 8192.0));
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.releaseAll();
    }
    engine.process (L + at, T + at, n - at);
    midi.clear();

    int p = scopePos; const int step = roundToInt (rate / scopeRate.load());
    for (int i = 0; i < n; ++i) { if (++skip < step) continue; skip = 0; wave[(size_t) p].store (L[i], std::memory_order_relaxed); turn[(size_t) p].store (T[i], std::memory_order_relaxed); p = (p + 1) & (scopeSize - 1); }
    scopePos = p; hz = (float) engine.hzNow(); note = engine.lastNote(); for (size_t i = 0; i < 3; ++i) squeeze[i] = (float) engine.squeeze[i];
    for (int c = 0; c < channels; ++c) { if (c < 2) buffer.copyFrom (c, 0, L, n); else buffer.clear (c, 0, n); }     // mono: the same on both sides
}

// ------------------------------------------------------------------ patches and locks
static float patchValue (int index, const String& id, const RangedAudioParameter& p)
{
    for (auto& [k, v] : kfitz::patches()[(size_t) index].v) if (id == k) return p.convertTo0to1 (kfitz::patchNumber (id, v));
    return p.getDefaultValue();
}
void KfitzProcessor::applyPatch (int index)
{
    for (auto* base : getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (base))
        {
            const auto id = p->getParameterID();
            if (kfitz::keptByPatches (id) || isLocked (id)) continue;
            const float v = patchValue (index, id, *p);
            if (std::abs (v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
        }
    patch = index; saveExtras();
}
void KfitzProcessor::loadPatch (int i) { applyPatch (jlimit (0, (int) kfitz::patches().size() - 1, i)); }
void KfitzProcessor::resetSound()
{
    for (auto* id : kfitz::kept)
        if (! isLocked (id)) { auto* p = apvts.getParameter (id); p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    applyPatch (0); flush = true;
}
bool KfitzProcessor::patchEdited() const
{
    for (auto* base : getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (base))
            if (const auto id = p->getParameterID(); ! kfitz::keptByPatches (id) && std::abs (patchValue (patch, id, *p) - p->getValue()) > 0.002f) return true;
    return false;
}
void KfitzProcessor::setLocked (const String& id, bool on) { if (on) locks.insert (id); else locks.erase (id); saveExtras(); }
void KfitzProcessor::unlockAll() { locks.clear(); saveExtras(); }

// ------------------------------------------------------------------ saving with the project
void KfitzProcessor::saveExtras()
{
    StringArray l; for (auto& id : locks) l.add (id);
    apvts.state.setProperty ("locks", l.joinIntoString (","), nullptr);
    apvts.state.setProperty ("patch", patch, nullptr);
}
void KfitzProcessor::getStateInformation (MemoryBlock& out)
{
    saveExtras();
    auto st = apvts.copyState(); st.setProperty ("colour", colour, nullptr); st.setProperty ("width", width, nullptr); st.setProperty ("keyboard", keyboard, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, out);
}
void KfitzProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (ValueTree::fromXml (*xml));
    patch = jlimit (0, (int) kfitz::patches().size() - 1, (int) apvts.state.getProperty ("patch", 0));
    colour = apvts.state.getProperty ("colour", 0); width = apvts.state.getProperty ("width", 600); keyboard = apvts.state.getProperty ("keyboard", true);
    locks.clear();
    for (auto& id : StringArray::fromTokens (apvts.state.getProperty ("locks").toString(), ",", "")) if (apvts.getParameter (id) != nullptr) locks.insert (id);
}

AudioProcessorEditor* KfitzProcessor::createEditor() { return new KfitzEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KfitzProcessor(); }
