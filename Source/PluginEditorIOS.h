#pragma once

#include "PluginEditor.h"

//==============================================================================
//  String Theory -- iPad edition
//
//  The desktop editor is an 800 x 1250 sheet laid out for a mouse: 26 px
//  strips, 18 px toggles, a fixed page height. This one is the same instrument
//  on a surface you touch. The visual language is unchanged (ivory plate,
//  hairlines, letterspaced caps), but the geometry is rebuilt around three
//  facts:
//
//    1. a fingertip is ~44 pt wide, so every control is at least that tall;
//    2. the plate is the instrument, so it gets the largest square the screen
//       can give it -- not a fixed 740 px;
//    3. there is no mouse-over, so state is carried by fill and position.
//
//  Everything is computed from the actual bounds, so the same build fills an
//  iPad mini and a 13" Pro without a second layout.
//==============================================================================

class VoiceCardIOS : public juce::Component
{
public:
    VoiceCardIOS (StringTheoryModel&, int voiceIndex);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (int)> onDelete;

private:
    StringTheoryModel& proc;
    int index = 0;

    bool chordVoice = false;
    juce::String chordShown;
    juce::Rectangle<int> headerArea, chordCell;

    ChoiceBox  timbreBox { "TIMBRE" };
    ChoiceBox  octaveBox { "OCT" };
    ChoiceBox  channelBox { "MIDI CH" };
    ParamStrip rateStrip { "RATE", 0, (double) (st::kNumRates - 1), 0 };
    MiniButton randButton { "R", true };
    ParamStrip probStrip { "PROB", 0, 100, 0, "%" };
    ParamStrip volStrip  { "VOL", 0, 100, 0, "%" };
    MiniButton chordButton { "CHORD", true };
    MiniButton muteButton { "M", true };
    MiniButton soloButton { "S", true };
    MiniButton delButton  { "" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceCardIOS)
};

//==============================================================================
class StringTheoryEditorIOS : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit StringTheoryEditorIOS (StringTheoryModel&);
    ~StringTheoryEditorIOS() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    //  Offscreen layout preview: the desktop build can render this editor at an
    //  exact iPad size without a simulator, which is how the layout is checked
    //  while iterating. No effect on the real iOS app, which reads the display.
    void setSafeInsets (int top, int bottom);

private:
    void timerCallback() override;
    void refreshAll();
    void rebuildPager();
    void setPage (int p);
    void buildMidiMenu (juce::StringArray& items, juce::StringArray& ids, int& selected) const;
    void drawMasthead (juce::Graphics&, juce::Rectangle<int>);

    StringTheoryModel& proc;
    StageView stage;

    DragValue  bpmBox { "BPM", 40, 180, 1, 0 };
    MiniButton playButton { "PLAY" };

    ChoiceBox progressionBox { "PROG" };
    ChoiceBox paceBox { "PACE" };
    ParamStrip tensionStrip { "TENSION", 0, 100, 0, "%" };

    ParamStrip reverbStrip { "REVERB", 0, 90, 0, "%" };
    ParamStrip delayStrip  { "DELAY", 0, 70, 0, "%" };
    ParamStrip fbStrip     { "FEEDBACK", 0, 80, 0, "%" };
    ParamStrip divStrip    { "DIV", 0, 4, 0 };
    ParamStrip outStrip    { "OUT", 0, 100, 0, "%" };
    MiniButton synthButton { "SYNTH", true };

    ChoiceBox midiOutBox { "MIDI" };
    MiniButton retuneButton { "RETUNE" };
    ChoiceBox retuneBarsBox { "EVERY" };
    MiniButton addButton { "ADD" };
    MiniButton pageUpButton { "" };
    MiniButton pageDownButton { "" };

    std::array<std::unique_ptr<VoiceCardIOS>, st::kMaxVoices> cards;

    //  Four cards per page: the default instrument is four voices, and 2 x 2
    //  is the density a hand can hit without aiming.
    static constexpr int kPageSize = 4;

    int page = 0;
    int tick = 0;
    int lastVoiceCount = -1;


    int safeTop = 0, safeBottom = 0;
    juce::Rectangle<int> headerRule, pageRect;

    //  Cached text for the masthead's "now playing" line.
    juce::String chordShown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StringTheoryEditorIOS)
};
