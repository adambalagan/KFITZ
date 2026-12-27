#pragma once
#include "Processor.h"
#include <juce_dsp/juce_dsp.h>

struct Theme { const char* name; juce::Colour face, lt, hi, lo, dk, tx, t1, t2, tt, desk, fd, ft, scr, grid, ec, ef, ed, onBg, onTx; };
extern const Theme themes[4];

// Classic raised and sunken edges
void bevel (juce::Graphics&, juce::Rectangle<int>, const Theme&, bool sunken);
void padlock (juce::Graphics&, int x, int y, const Theme&);
int savedColour();   // the color picked last, for new copies
juce::Font uiFont (float size = 14, bool bold = false);

class Look : public juce::LookAndFeel_V4
{
public:
    const Theme* t = &themes[0];
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    void getIdealPopupMenuItemSize (const juce::String&, bool, int, int&, int&) override;
    juce::Font getPopupMenuFont() override { return uiFont(); }
    int getPopupMenuBorderSize() override { return 4; }
};

class Main;

// Base for anything tied to a parameter: Ctrl-click (Cmd-click on Mac) locks it
class Control : public juce::Component
{
public:
    Control (Main&, const char* id);
    void mouseDown (const juce::MouseEvent&) final;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    virtual void press (const juce::MouseEvent&) {}
    bool locked() const;
    float value() const;                       // plain value
    float norm() const { return par.getValue(); }
    Main& m; juce::String id; juce::RangedAudioParameter& par; juce::ParameterAttachment att;
    virtual juce::String idAt (juce::Point<int>) const { return id; }      // what Ctrl-click locks there
    bool ignoring = false;
    // scroll distance, the same way up on every mouse and trackpad
    static float scrolled (const juce::MouseWheelDetails& w) { return (std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY) * (w.isReversed ? -1.0f : 1.0f); }
    void scrollChoice (float d);               // moves a list of choices one step at a time
    float scrollSum = 0;
};

class Knob : public Control
{
public:
    Knob (Main& mm, const char* i, juce::String l) : Control (mm, i), label (l) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String text() const;
private:
    juce::String label; bool dragging = false; float at = 0; juce::Point<float> last;
};

// A row of buttons for a choice
class Seg : public Control
{
public:
    enum Icons { none, routing };
    Seg (Main& mm, const char* i, juce::StringArray l, std::vector<int> widths, Icons ic = none) : Control (mm, i), labels (l), w (std::move (widths)), icons (ic) {}
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::StringArray labels; std::vector<int> w; Icons icons;
};

// A small box for one operator setting: drag up and down, or scroll
class Cell : public Control
{
public:
    Cell (Main& mm, const char* i) : Control (mm, i) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    bool dragging = false; float at = 0; juce::Point<float> last;
};

// Operator number. Filled in when you hear that operator directly, outlined when it shapes another one.
class OpTag : public juce::Component { public: OpTag (Main& mm, int i) : m (mm), op (i) { setInterceptsMouseClicks (false, false); } void paint (juce::Graphics&) override; Main& m; int op; };

class Toggle : public Control
{
public:
    Toggle (Main& mm, const char* i, juce::String l) : Control (mm, i), label (l) {}
    bool big = false;
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
private:
    juce::String label;
};

class Push : public juce::Component
{
public:
    Push (Main& mm, juce::String l) : m (mm), label (l) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onDown) onDown(); }
    void mouseUp (const juce::MouseEvent& e) override { down = false; repaint(); if (onUp) onUp(); if (onClick && getLocalBounds().contains (e.getPosition())) onClick(); }
    std::function<void()> onDown, onUp, onClick;
    Main& m; juce::String label; bool down = false, lit = false, big = false;
};

class Scope : public juce::Component { public: explicit Scope (Main& mm) : m (mm) {} void paint (juce::Graphics&) override; Main& m; };

// Black screen with a frequency scale and the live spectrum behind it
class FreqView : public Control
{
protected:
    using Control::Control;
    void screen (juce::Graphics&, juce::Rectangle<int>);          // background, grid and spectrum
    void scale (juce::Graphics&, juce::Rectangle<int>);           // the numbers along the bottom
    static float xOf (double hz, juce::Rectangle<int> r);
    static double hzOf (float x, juce::Rectangle<int> r);
    juce::RangedAudioParameter& other (const char* i) const;
    void pull (juce::RangedAudioParameter&, double plain);
    juce::dsp::FFT fft { 13 }; std::array<float, 16384> data {}; std::array<float, 4096> level {}; bool dragging = false;
};

class FilterView : public FreqView
{
public:
    explicit FilterView (Main&);
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) move (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void move (const juce::MouseEvent&);
    juce::RangedAudioParameter& resPar;
};

// The saturation EQ: one square per band, up for more, sideways for where
class ToneView : public FreqView
{
public:
    explicit ToneView (Main&);
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) move (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String idAt (juce::Point<int>) const override;
private:
    int nearest (juce::Point<int>) const;
    void move (const juce::MouseEvent&);
    int band = 1;
};

// The compressor: drag the two lines to split the bands. The blocks hanging from the top show how hard each band is held.
class CompView : public FreqView
{
public:
    explicit CompView (Main&);
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) move (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String idAt (juce::Point<int>) const override;
private:
    void move (const juce::MouseEvent&);
    int line = 0; std::array<float, 3> shown {};
};

class PitchView : public Control
{
public:
    explicit PitchView (Main&);
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) move (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void move (const juce::MouseEvent&);
    juce::RangedAudioParameter& timePar; bool dragging = false;
};

// Three octaves for trying sounds. It also shows the notes coming from your track.
class Keys : public juce::Component
{
public:
    explicit Keys (Main& mm) : m (mm) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) play (keyAt (e.getPosition())); }
    void mouseDrag (const juce::MouseEvent& e) override { if (now >= 0) if (const int n = keyAt (e.getPosition()); n >= 0) play (n); }
    void mouseUp (const juce::MouseEvent&) override { play (-1); }
    ~Keys() override { play (-1); }
    void check();                              // repaint if the held notes changed
    static constexpr int lowest = 24, whites = 22;      // C0 to C3
private:
    juce::Rectangle<int> area (int note) const;
    int keyAt (juce::Point<int>) const;
    void play (int note);
    Main& m; int now = -1; juce::uint64 shown = 0;
};

class Main : public juce::Component, private juce::Timer
{
public:
    explicit Main (KfitzProcessor&);
    ~Main() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { menuHover = -1; repaint (0, 28, W, 32); }
    const Theme& t() const { return themes[p.colour]; }
    void setColour (int);
    void setKeyboard (bool);
    void showTab (int);
    void toggleLock (const juce::String& id);
    void openMenu (int);
    void stepPatch (int by);
    void refresh();
    juce::String nameOf (const juce::String& id) const { return p.apvts.getParameter (id)->getName (64); }
    static juce::String lockKey();
    static constexpr int W = 600, H = 720, keysH = 104;
    int height() const { return H + (p.keyboard ? keysH : 0); }
    std::function<void()> onHeight;
    KfitzProcessor& p; juce::String hint;
private:
    void timerCallback() override;
    struct Page : juce::Component { Page (Main& mm) : m (mm) {} void paint (juce::Graphics&) override; Main& m; std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels; };
    // The patch name between the arrows. Click for the list, scroll to step through.
    struct Name : juce::Component { Name (Main& mm) : m (mm) {} void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { m.openMenu (0); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; Main& m; float sum = 0; };
    template <class C, class... A> C* add (juce::Component& parent, juce::Rectangle<int> r, A&&... a) { auto c = std::make_unique<C> (*this, std::forward<A> (a)...); auto* raw = c.get(); raw->setBounds (r); parent.addAndMakeVisible (raw); kids.push_back (std::move (c)); return raw; }
    Look look; std::vector<std::unique_ptr<juce::Component>> kids; std::array<std::unique_ptr<Page>, 7> pages; std::vector<juce::Component*> fmOnly, analogOnly;
    Scope* scopeV = nullptr; Keys* keys = nullptr; std::vector<Push*> patchBtns;
    int tab = 0, menuHover = -1, ticks = 0, source = -1; bool edited = false; juce::String lastNote;
};

class KfitzEditor : public juce::AudioProcessorEditor
{
public:
    explicit KfitzEditor (KfitzProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    Main main;
private:
    void fit (int width);
    KfitzProcessor& p; juce::ComponentBoundsConstrainer limits;
};
