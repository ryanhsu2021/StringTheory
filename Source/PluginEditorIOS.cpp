#include "PluginEditorIOS.h"

//==============================================================================
namespace
{
    //  Same popup styling as the desktop plate: the menus are part of the
    //  paper, not a system sheet dropped on top of it.
    class PadLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        PadLookAndFeel()
        {
            setColour (juce::PopupMenu::backgroundColourId,            stui::card());
            setColour (juce::PopupMenu::textColourId,                  stui::ink());
            setColour (juce::PopupMenu::headerTextColourId,            stui::ink3());
            setColour (juce::PopupMenu::highlightedBackgroundColourId, stui::ink());
            setColour (juce::PopupMenu::highlightedTextColourId,       stui::paper());
        }

        juce::Font getPopupMenuFont() override { return stui::sans (17.0f); }

        void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
        {
            g.fillAll (stui::card());
            g.setColour (stui::hair());
            g.drawRect (0, 0, width, height, 1);
        }
    };

    PadLookAndFeel& padLaf()
    {
        static PadLookAndFeel laf;
        return laf;
    }

    constexpr int kPad     = 20;   // page margin
    constexpr int kGap     = 8;
    constexpr float kRadius = 10.0f;
}

//==============================================================================
VoiceCardIOS::VoiceCardIOS (StringTheoryModel& p, int voiceIndex)
    : proc (p), index (voiceIndex)
{
    juce::StringArray octs { "-2", "-1", "0", "+1", "+2" };
    octaveBox.setItems (octs, {}, 2);
    octaveBox.setCaption ("OCT");
    octaveBox.setInlineCaption (true);
    octaveBox.setTouchCompact (true);

    juce::StringArray chans;
    for (int c = 1; c <= 16; ++c) chans.add (juce::String (c).paddedLeft ('0', 2));
    channelBox.setItems (chans, {}, 0);
    channelBox.setCaption ("CH");
    channelBox.setInlineCaption (true);
    channelBox.setTouchCompact (true);

    //  Same patch names as the desktop card, with the duration tag: the
    //  family is shown as the trailing tag (LOW / MID / HIGH), as on the PC.
    //  The closed box shows the short name only -- " · L / · S" lives in the
    //  menu, so every card's value is one word at one size, never re-fitted.
    juce::StringArray patches;
    for (int i = 0; i < st::timbreCount(); ++i)
        patches.add (juce::String (st::timbreAt (i).name) + " · " + st::timbreDurTag (i));
    timbreBox.setItems (patches, {}, 0);
    timbreBox.displayOf = [] (const juce::String& s)
                         { return s.upToFirstOccurrenceOf (" · ", false, false); };
    timbreBox.setCaption ("TIMBRE");
    timbreBox.setInlineCaption (true);
    timbreBox.groupOf = [] (int i) { return juce::String (st::timbreFamily (i)); };

    delButton.setGlyph (MiniButton::Glyph::cross);
    muteButton.setCompact (true);
    soloButton.setCompact (true);
    randButton.setCompact (true);

    rateStrip.setTicks ({ "1/1", "1/2", "1/4", "1/8", "1/16" });
    rateStrip.setFramed (false);
    probStrip.setFramed (false);
    volStrip.setFramed (false);

    juce::Component* kids[] = { &timbreBox, &octaveBox, &channelBox,
                                &rateStrip, &randButton, &probStrip, &volStrip,
                                &chordButton, &muteButton, &soloButton, &delButton };
    for (auto* c : kids) addAndMakeVisible (c);

    timbreBox.onChange  = [this] { proc.setVoiceTimbre (index, timbreBox.getSelectedIndex()); };
    octaveBox.onChange  = [this] { proc.setVoiceOctave (index, octaveBox.getSelectedIndex() - 2); };
    channelBox.onChange = [this] { proc.setVoiceChannel (index, channelBox.getSelectedIndex() + 1); };
    rateStrip.onChange  = [this] (double v) { proc.setVoiceRate (index, (int) std::lround (v)); };
    randButton.onClick  = [this] { proc.setVoiceRandomRate (index, randButton.isOn()); };
    probStrip.onChange  = [this] (double v) { proc.setVoiceRand (index, v / 100.0); };
    volStrip.onChange   = [this] (double v) { proc.setVoiceGain (index, v / 100.0); };
    chordButton.onClick = [this] { proc.setVoiceFollow (index, chordButton.isOn()); };
    //  Card row-grid: these sit beside the OCT / CH boxes, so their plates
    //  share the boxes' exact edge -- no inset, no half-height look.
    chordButton.setFlushFace (true);
    muteButton.setFlushFace (true);
    soloButton.setFlushFace (true);
    delButton.setFlushFace (true);
    muteButton.onClick  = [this] { proc.setVoiceMute (index, muteButton.isOn()); };
    soloButton.onClick  = [this] { proc.setVoiceSolo (index, soloButton.isOn()); };
    delButton.onClick   = [this] { if (! chordVoice && onDelete) onDelete (index); };

    chordVoice = st::StrumWorld::isChordVoice (voiceIndex);
    if (chordVoice)
    {
        probStrip.setVisible (false);
        randButton.setVisible (false);
        delButton.setVisible (false);
        chordButton.setVisible (false);
        rateStrip.setCaption ("ROLL");
        chordShown = proc.world.currentChordText();
    }
}

void VoiceCardIOS::refresh()
{
    const juce::SpinLock::ScopedTryLockType sl (proc.world.lock);
    if (! sl.isLocked()) return;
    if (index >= proc.world.voiceCount) return;

    if (chordVoice)
    {
        const auto ch = proc.world.currentChordText();
        if (ch != chordShown) { chordShown = ch; repaint(); }
    }

    const auto& b = proc.world.balls[(size_t) index];
    const int tIdx = juce::jlimit (0, st::timbreCount() - 1, b.timbre);
    timbreBox.setSelectedIndex (tIdx);
    timbreBox.setTrailingText (st::timbreFamily (tIdx));
    octaveBox.setSelectedIndex (b.octave + 2);
    channelBox.setSelectedIndex (juce::jlimit (0, 15, b.channel - 1));
    rateStrip.setValue (b.rate);
    randButton.setOn (b.randomRate);
    probStrip.setValue (b.rand * 100.0);
    volStrip.setValue (b.gain * 100.0);
    chordButton.setOn (b.follow);
    muteButton.setOn (b.mute);
    soloButton.setOn (b.solo);
}

void VoiceCardIOS::resized()
{

    //  Same three bands as the desktop card: identity + patch, the three
    //  performance strips, then the plumbing row. Every band keeps a 44 pt
    //  touch height; the card itself grows to hold them.
    auto b = getLocalBounds().reduced (10, 5);

    auto a = b.removeFromTop (40);
    a.removeFromLeft (chordVoice ? 96 : 30);
    a.removeFromLeft (4);
    if (chordVoice)
    {
        timbreBox.setBounds (a);
    }
    else
    {
        //  Delete lives in the card's top-right corner: a 40 pt touch target
        //  that is always visible, instead of the last 34 px of a plumbing
        //  row that a narrow card could not hold (the ✕ used to fall off the
        //  right edge on the mini). The timbre box gives up the room.
        delButton.setBounds (a.removeFromRight (40));
        a.removeFromRight (4);
        timbreBox.setBounds (a);
    }

    b.removeFromTop (2);
    auto s = b.removeFromTop (40);
    if (chordVoice)
    {
        chordCell = s.removeFromRight ((int) (s.getWidth() * 0.27f));
        s.removeFromRight (14);
        volStrip.setBounds (s.removeFromRight ((int) (s.getWidth() * 0.44f)));
        s.removeFromRight (14);
        rateStrip.setBounds (s);
    }
    else
    {
        //  RATE needs room for its widest stop ("1/16"): at a 30 % cell the
        //  readout cap (half the strip) clipped the last digit. PROB and VOL
        //  give the difference back -- their values are short percentages.
        auto rateCell = s.removeFromLeft ((int) (s.getWidth() * 0.36f));
        randButton.setBounds (rateCell.removeFromRight (36).withSizeKeepingCentre (36, 40));
        rateCell.removeFromRight (4);
        rateStrip.setBounds (rateCell);
        s.removeFromLeft (14);
        probStrip.setBounds (s.removeFromLeft ((int) (s.getWidth() * 0.40f)));
        s.removeFromLeft (14);
        volStrip.setBounds (s);
    }

    b.removeFromTop (2);
    auto c = b.removeFromTop (40);
    octaveBox.setBounds (c.removeFromLeft (78));
    c.removeFromLeft (3);

    if (chordVoice)
    {
        //  No delete and no follow toggle on the fixed chord voice, so the
        //  channel cell runs wide up to the mute/solo pair at the right edge:
        //  a short cell beside a long empty gap read as a missing control.
        soloButton.setBounds (c.removeFromRight (40));
        c.removeFromRight (4);
        muteButton.setBounds (c.removeFromRight (40));
        c.removeFromRight (4);
        channelBox.setBounds (c);
        return;
    }

    channelBox.setBounds (c.removeFromLeft (108));
    c.removeFromLeft (4);
    const bool narrow = c.getWidth() < 360;
    if (narrow)
    {
        //  Narrow cards (iPad mini): without the ✕ this run still overflowed
        //  by ~4 px, nudging M/S off the edge. Compress just enough to fit.
        chordButton.setBounds (c.removeFromLeft (60));
        c.removeFromLeft (3);
        muteButton.setBounds (c.removeFromLeft (32));
        c.removeFromLeft (2);
        soloButton.setBounds (c.removeFromLeft (32));
    }
    else
    {
        chordButton.setBounds (c.removeFromLeft (64));
        c.removeFromLeft (4);
        muteButton.setBounds (c.removeFromLeft (34));
        c.removeFromLeft (3);
        soloButton.setBounds (c.removeFromLeft (34));
    }
}

void VoiceCardIOS::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    g.setColour (stui::card());
    g.fillRoundedRectangle (b, kRadius);

    //  A whisper of the voice colour, then the spine: card, spine and ball
    //  read as one object, exactly as on the desktop sheet. Both are clipped
    //  to the card's rounded outline -- a straight rect pokes past a 10 px
    //  corner, which read as the bar escaping the card.
    juce::Path cardPath;
    cardPath.addRoundedRectangle (b, kRadius);
    g.setColour (stui::ball (index).withAlpha (0.030f));
    g.fillRoundedRectangle (b, kRadius);
    {
        g.saveState();
        g.reduceClipRegion (cardPath);
        g.setColour (stui::ball (index));
        g.fillRoundedRectangle (b.getX() + 1.0f, b.getY() + 1.0f, 3.0f,
                                juce::jmax (0.0f, b.getHeight() - 2.0f), 1.5f);
        g.restoreState();
    }
    const auto col = stui::ball (index);

    g.setColour (stui::hair().withAlpha (0.9f));
    g.drawRoundedRectangle (b.reduced (0.5f), kRadius, 1.0f);

    // ---- identity: V-number, and CHORD for the fixed voice -------------------
    g.setColour (col);
    auto vFont = stui::capsFont (12.0f, 0.08f, true);
    stui::drawSnappedLine (g, "V" + juce::String (index + 1), vFont, col,
                           juce::Rectangle<float> (12, 7, 24, 32),
                           juce::Justification::centredLeft);

    if (chordVoice)
    {
        g.setColour (col);
        stui::drawSnappedLine (g, "CHORD", stui::capsFont (9.0f, 0.14f, true), col,
                               juce::Rectangle<float> (37, 7, 58, 32),
                               juce::Justification::centredLeft);
    }

    // ---- hairline dividers between the performance cells --------------------
    g.setColour (stui::hair());
    if (chordVoice)
    {
        const auto vol = volStrip.getBounds();
        g.drawVerticalLine (vol.getX() - 4, (float) vol.getY() - 1.0f,
                            (float) vol.getBottom() + 1.0f);
        const auto rd = chordCell.getX();
        g.drawVerticalLine (rd - 4, (float) rateStrip.getY() - 1.0f,
                            (float) rateStrip.getBottom() + 1.0f);
    }
    else
    {
        for (const auto* cell : { &probStrip, &volStrip })
            g.drawVerticalLine (cell->getX() - 4, (float) cell->getY() - 1.0f,
                                (float) cell->getBottom() + 1.0f);
    }

    // ---- the chord read-out sits where a ball card carries PROB --------------
    if (chordVoice && ! chordCell.isEmpty())
    {
        auto c = chordCell;
        stui::drawCaps (g, "PLAYING", c.removeFromTop (13), stui::ink3(),
                        juce::Justification::centredLeft, 8.0f, 0.15f);
        //  serif chord name: shrink a point if tight -- the glyphs never narrow
        float h    = 17.0f;
        auto  font = stui::serif (h);
        while (h > 12.0f && stui::textWidth (font, chordShown) > c.getWidth())
        {
            h -= 0.5f;
            font = stui::serif (h);
        }
        if (stui::textWidth (font, chordShown) <= c.getWidth())
            stui::drawSnappedLine (g, chordShown, font, stui::ink(), c.toFloat(),
                                   juce::Justification::centredLeft);
        else
        {
            g.setColour (stui::ink());
            g.setFont (font);
            g.drawFittedText (chordShown, c, juce::Justification::centredLeft, 1, 1.0f);
        }
    }
}

//==============================================================================
StringTheoryEditorIOS::StringTheoryEditorIOS (StringTheoryModel& p)
    : juce::AudioProcessorEditor (static_cast<juce::AudioProcessor*> (p.pluginWrapper)), proc (p), stage (p)
{
    //  iPad reading distance: every caption under 18 pt grows (see stui::touchAdjusted).
    stui::setTouchScale (1.30f);

    setLookAndFeel (&padLaf());
    setResizable (false, false);


    addAndMakeVisible (stage);
    juce::Component* fixed[] = { &bpmBox, &playButton,
                                 &progressionBox, &paceBox, &tensionStrip,
                                 &reverbStrip, &delayStrip, &fbStrip, &divStrip, &outStrip,
                                 &synthButton, &midiOutBox, &retuneButton, &retuneBarsBox,
                                 &addButton, &pageUpButton, &pageDownButton };
    for (auto* c : fixed) addAndMakeVisible (c);

    midiOutBox.menuBuilder = [this] (juce::StringArray& items,
                                     juce::StringArray& ids, int& sel)
    {
        buildMidiMenu (items, ids, sel);
    };
    {
        juce::StringArray items, ids;
        int sel = 0;
        buildMidiMenu (items, ids, sel);
        midiOutBox.setItems (items, ids, sel);
    }

    juce::StringArray progs;
    for (auto& pr : st::progressions()) progs.add (pr.label);
    progressionBox.setItems (progs, {}, juce::jlimit (0, progs.size() - 1, proc.world.progression.load()));
    progressionBox.groupOf = [] (int i)
    {
        const auto& p = st::progressions();
        if (! juce::isPositiveAndBelow (i, (int) p.size())) return juce::String();
        return juce::String (p[(size_t) i].family);
    };

    retuneBarsBox.setItems ({ "HOLD", "2 BAR", "4 BAR", "8 BAR", "16 BAR" }, {}, 0);
    //  The closed box shows the bare number -- the menu spells out "16 BAR",
    //  the same box-short / menu-full split the timbre picker uses.
    retuneBarsBox.displayOf = [] (const juce::String& s)
        { return s == "HOLD" ? s : s.upToFirstOccurrenceOf (" ", false, false); };
    //  The progression box drops the "C - " key prefix on its face: the root
    //  is already on the stage's chord plate and in every chord name, and the
    //  face needs the room for the four step names. The menu keeps the full
    //  "C - Isus2-IV-Isus4-IV" label.
    progressionBox.displayOf = [] (const juce::String& s)
        { return s.contains (" - ") ? s.fromFirstOccurrenceOf (" - ", false, false) : s; };
    //  (No face inset: the row-grid makes buttons flush with boxes, so every
    //  plate shares the same outer edge -- and the caption stays inside it.)
    midiOutBox.setTouchCompact (true);  // "HOST BUS" fits without moving the box
    paceBox.setItems ({ "HOLD", "1 BAR", "2 BAR", "4 BAR", "8 BAR" }, {}, 1);
    divStrip.setTicks ({ "1/16", "1/8", "1/8 D", "1/4", "1/2" });
    tensionStrip.setDetent (50.0);

    playButton.setGlyph (MiniButton::Glyph::play);
    addButton.setGlyph (MiniButton::Glyph::plus);
    pageUpButton.setGlyph (MiniButton::Glyph::up);
    pageDownButton.setGlyph (MiniButton::Glyph::down);
    pageUpButton.setCompact (true);
    pageDownButton.setCompact (true);

    bpmBox.onChange = [this] (double v) { proc.world.bpm.store (v); };
    playButton.onClick = [this] { proc.setPlaying (! proc.isRunning()); refreshAll(); };
    //  Row-grid discipline: these buttons sit between framed boxes, so their
    //  plates share the boxes' outer edge. Their word centres in the full
    //  height -- a button has no caption to sit under, and a centred word
    //  reads as the plate's own label (the way SYNTH sits on its slab).
    playButton.setFlushFace (true);
    retuneButton.setFlushFace (true);
    //  ADD closes the page grid: flush face so its right edge lands on the
    //  same vertical line as the voice cards below, not 4 pt inside it.
    addButton.setFlushFace (true);
    //  SYNTH is a solid slab: centre its word in the full height instead of
    //  the value band -- an empty caption zone on a filled plate reads as a
    //  misprint, and a centred label is how a master switch sits.
    synthButton.setFlushFace (true);
    progressionBox.onChange = [this] { proc.world.progression.store (progressionBox.getSelectedIndex()); };
    paceBox.onChange = [this]
    {
        static const int bars[5] = { 0, 1, 2, 4, 8 };
        proc.world.paceBars.store (bars[juce::jlimit (0, 4, paceBox.getSelectedIndex())]);
        refreshAll();
    };
    tensionStrip.onChange = [this] (double v) { proc.world.tension.store ((float) (v / 100.0)); };
    retuneButton.onClick = [this] { proc.retuneStrings(); };
    retuneBarsBox.onChange = [this]
    {
        static const int bars[5] = { 0, 2, 4, 8, 16 };
        proc.setRetuneBars (bars[juce::jlimit (0, 4, retuneBarsBox.getSelectedIndex())]);
        refreshAll();
        stage.repaint();
    };
    reverbStrip.onChange = [this] (double v) { proc.reverbMix.store ((float) (v / 100.0)); };
    delayStrip.onChange  = [this] (double v) { proc.delayMix.store ((float) (v / 100.0)); };
    fbStrip.onChange     = [this] (double v) { proc.delayFb.store ((float) (v / 100.0)); };
    outStrip.onChange    = [this] (double v) { proc.master.store ((float) (v / 100.0)); };
    divStrip.onChange    = [this] (double v) { proc.delayDiv.store ((int) std::lround (v)); };
    synthButton.onClick  = [this] { proc.world.internalSynth.store (synthButton.isOn()); };
    addButton.onClick = [this]
    {
        if (proc.voiceCount() < st::kMaxVoices)
        {
            proc.addVoice();
            rebuildPager();
            setPage ((proc.voiceCount() - 1) / kPageSize);
        }
    };
    pageUpButton.onClick   = [this] { setPage (page - 1); };
    pageDownButton.onClick = [this] { setPage (page + 1); };

    midiOutBox.onChange = [this] { proc.setMidiRoute (midiOutBox.getSelectedId()); };

    for (int i = 0; i < st::kMaxVoices; ++i)
    {
        auto card = std::make_unique<VoiceCardIOS> (proc, i);
        card->onDelete = [this] (int idx)
        {
            proc.removeVoice (idx);
            setPage (juce::jmin (page, juce::jmax (0, (proc.voiceCount() - 1) / kPageSize)));
            rebuildPager();
        };
        addAndMakeVisible (*card);
        card->setVisible (false);
        cards[(size_t) i] = std::move (card);
    }

    bpmBox.setValue (proc.world.bpm.load());
    reverbStrip.setValue (proc.reverbMix.load() * 100.0);
    delayStrip.setValue (proc.delayMix.load() * 100.0);
    fbStrip.setValue (proc.delayFb.load() * 100.0);
    outStrip.setValue (proc.master.load() * 100.0);
    divStrip.setValue ((double) proc.delayDiv.load());
    synthButton.setOn (proc.world.internalSynth.load());
    tensionStrip.setValue (proc.world.tension.load() * 100.0);

    //  The app fills the display; the safe area is avoided by layout rather
    //  than by insetting the whole window, so the paper still runs under the
    //  status bar.
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        safeTop    = d->safeAreaInsets.getTop();
        safeBottom = d->safeAreaInsets.getBottom();
        setSize (juce::roundToInt (d->userBounds.getWidth()),
                 juce::roundToInt (d->userBounds.getHeight()));
    }
    else
    {
        setSize (834, 1194);
    }

    rebuildPager();
    setPage (0);
    refreshAll();
    startTimerHz (30);
}

StringTheoryEditorIOS::~StringTheoryEditorIOS()
{
    stui::setTouchScale (1.0f);   // never leak into a desktop editor

    stopTimer();
    setLookAndFeel (nullptr);
}

void StringTheoryEditorIOS::setSafeInsets (int top, int bottom)
{
    safeTop    = juce::jmax (0, top);
    safeBottom = juce::jmax (0, bottom);
    resized();
}

//==============================================================================
void StringTheoryEditorIOS::buildMidiMenu (juce::StringArray& items,
                                           juce::StringArray& ids, int& selected) const
{
    items.clear();
    ids.clear();

    items.add ("OFF");      ids.add ("OFF");
    items.add ("HOST BUS"); ids.add ("HOST");

    proc.enumerateMidiPorts (items, ids);

    selected = juce::jmax (0, ids.indexOf (proc.getMidiRoute()));
}

void StringTheoryEditorIOS::rebuildPager()
{
    const int voices = proc.voiceCount();
    const int pages = juce::jmax (1, (voices + kPageSize - 1) / kPageSize);
    page = juce::jlimit (0, pages - 1, page);

    addButton.setEnabled (voices < st::kMaxVoices);
    const bool multi = pages > 1;
    pageUpButton.setVisible (multi);
    pageDownButton.setVisible (multi);

    resized();
    repaint();
}

void StringTheoryEditorIOS::setPage (int p)
{
    const int voices = proc.voiceCount();
    const int pages = juce::jmax (1, (voices + kPageSize - 1) / kPageSize);
    page = juce::jlimit (0, pages - 1, p);

    for (int i = 0; i < st::kMaxVoices; ++i)
    {
        const bool visible = i >= page * kPageSize
                          && i < juce::jmin (voices, (page + 1) * kPageSize);
        cards[(size_t) i]->setVisible (visible);
    }

    pageUpButton.setEnabled (page > 0);
    pageDownButton.setEnabled (page < pages - 1);

    resized();
    repaint();
}

void StringTheoryEditorIOS::refreshAll()
{
    const bool running = proc.isRunning();
    playButton.setActiveFace (running);
    playButton.setGlyph (running ? MiniButton::Glyph::stop : MiniButton::Glyph::play);
    playButton.setText (running ? "STOP" : "PLAY");

    bpmBox.setValue (proc.world.bpm.load());
    tensionStrip.setValue (proc.world.tension.load() * 100.0);

    reverbStrip.setValue (proc.reverbMix.load() * 100.0);
    delayStrip.setValue (proc.delayMix.load() * 100.0);
    fbStrip.setValue (proc.delayFb.load() * 100.0);
    outStrip.setValue (proc.master.load() * 100.0);
    divStrip.setValue ((double) juce::jlimit (0, 4, proc.delayDiv.load()));
    synthButton.setOn (proc.world.internalSynth.load());
    progressionBox.setSelectedIndex (juce::jlimit (0, st::progressionCount() - 1,
                                                   proc.world.progression.load()));

    {
        static const int bars[5] = { 0, 1, 2, 4, 8 };
        const int pace = juce::jlimit (0, 8, proc.world.paceBars.load());
        int idx = 1;
        for (int i = 0; i < 5; ++i) if (bars[i] == pace) idx = i;
        paceBox.setSelectedIndex (idx);
    }
    {
        static const int bars[5] = { 0, 2, 4, 8, 16 };
        const int every = juce::jlimit (0, 16, proc.world.retuneBars.load());
        int idx = 0;
        for (int i = 0; i < 5; ++i) if (bars[i] == every) idx = i;
        retuneBarsBox.setSelectedIndex (idx);
        retuneButton.setArmed (every > 0);
    }

    for (auto& c : cards) c->refresh();
}

void StringTheoryEditorIOS::timerCallback()
{
    const double dt = 1.0 / 30.0;


    if (stage.tick (dt)) stage.repaint();

    if (++tick % 3 == 0)
        for (auto& c : cards)
            if (c->isVisible()) c->refresh();

    if (proc.voiceCount() != lastVoiceCount)
    {
        lastVoiceCount = proc.voiceCount();
        rebuildPager();
    }
}

//==============================================================================
void StringTheoryEditorIOS::drawMasthead (juce::Graphics& g, juce::Rectangle<int> header)
{
    //  The masthead is the desktop sheet's title block: the editorial serif
    //  wordmark, the letterspaced deck, and a hairline rule. Nothing else.
    auto r = header.reduced (kPad, 0);
    g.setColour (stui::ink());
    //  The wordmark carries letterspacing, so its glyphs land on fractional
    //  advances; drawn glyph-snapped the serif hairlines stay crisp.
    stui::drawSnappedLine (g, "STRING THEORY", stui::serif (26.0f).withExtraKerningFactor (0.18f),
                           stui::ink(), r.removeFromTop (34).toFloat(),
                           juce::Justification::bottomLeft);

    g.setColour (stui::ink3());
    stui::drawCaps (g, "STRUM ATMOSPHERE GENERATOR", r.removeFromTop (16),
                    stui::ink3(), juce::Justification::topLeft, 9.0f, 0.24f);
}

void StringTheoryEditorIOS::paint (juce::Graphics& g)
{
    g.fillAll (stui::paper());

    auto header = getLocalBounds();
    header.removeFromTop (safeTop);
    header = header.removeFromTop (66);
    drawMasthead (g, header);

    g.setColour (stui::hair());
    g.fillRect (headerRule);

    if (! pageRect.isEmpty())
    {
        //  A local copy: removeFromLeft on the member would walk the heading
        //  a little further right on every repaint.
        auto pr = pageRect;
        g.setColour (stui::ink());
        auto headingFont = stui::capsFont (9.0f, 0.18f, true);
        stui::drawSnappedLine (g, "VOICES", headingFont, stui::ink(),
                               pr.removeFromLeft (84).toFloat(),
                               juce::Justification::centredLeft);

        const int voices = proc.voiceCount();
        const int pages  = juce::jmax (1, (voices + kPageSize - 1) / kPageSize);
        g.setColour (stui::ink3());
        //  With one page there is nothing to page through, so the pager arrows
        //  are hidden and the counter drops to the plain voice count -- "1/1 · 4"
        //  beside a heading that already says VOICES was saying it twice.
        const auto counter = pages > 1
                               ? juce::String (page + 1) + "/" + juce::String (pages)
                                   + "   ·   " + juce::String (voices)
                               : juce::String (voices);
        auto counterFont = stui::capsFont (9.0f, 0.16f);
        auto counterArea = pr.removeFromLeft (160);
        //  shrink a point, never squeeze a glyph
        float h = 9.0f;
        while (h > 6.5f && stui::textWidth (counterFont, counter) > counterArea.getWidth())
        {
            h -= 0.5f;
            counterFont = stui::capsFont (h, 0.16f);
        }
        stui::drawSnappedLine (g, counter, counterFont, stui::ink3(),
                               counterArea.toFloat(), juce::Justification::centredLeft);
    }
}

void StringTheoryEditorIOS::resized()
{
    if (getWidth() <= 0 || getHeight() <= 0) return;

#if ! ST_IOS_UI_PREVIEW
    //  Re-read the safe area on every layout: the editor is created before the
    //  window exists on iOS, and a rotation or a status-bar change updates the
    //  insets later than construction.
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        safeTop    = d->safeAreaInsets.getTop();
        safeBottom = d->safeAreaInsets.getBottom();
    }
#endif

    auto area = getLocalBounds();
    area.removeFromTop (safeTop);
    area.removeFromBottom (safeBottom);
    area.reduce (kPad, 0);

    // ---- masthead: wordmark left, SYNTH + MIDI OUT right, hairline under ---
    //  SYNTH is a master switch, not an effect: it shares the masthead's
    //  utility row with MIDI OUT (same 44 pt band, flush top and bottom),
    //  which also gives the five effect cells of row 2 their room back.
    auto header = area.removeFromTop (66);
    {
        auto h = header.reduced (0, 11);            // 44 pt touch target
        midiOutBox.setBounds (h.removeFromRight (juce::jmin (190, getWidth() / 3)));
        h.removeFromRight (kGap);
        synthButton.setBounds (h.removeFromRight (86));
    }
    headerRule = { kPad, header.getBottom(), getWidth() - 2 * kPad, 1 };
    area.removeFromTop (8);

    // ---- bottom-up: voices, two control rows, stage -------------------------
    //  The cards keep the desktop's three bands (patch / performance / register)
    //  but every band is a 40 pt touch target, so a card is taller here.
    const int cardH = 134, cardGap = 8, voicesHead = 40;
    const int voicesH = voicesHead + cardH * 2 + cardGap + 2;
    auto voices = area.removeFromBottom (voicesH);

    area.removeFromBottom (8);
    auto row2 = area.removeFromBottom (60);        // effects (SYNTH now in masthead)
    area.removeFromBottom (6);
    auto row1 = area.removeFromBottom (60);        // transport / harmony
    area.removeFromBottom (8);

    // ---- stage: the whole remaining square ----------------------------------
    auto stageArea = area;
    const int side = juce::jmax (180, juce::jmin (stageArea.getWidth(), stageArea.getHeight()));
    stage.setBounds (stageArea.getCentreX() - side / 2,
                     stageArea.getY() + (stageArea.getHeight() - side) / 2,
                     side, side);

    // ---- row 1: BPM | PLAY | PROGRESSION | PACE | RETUNE | EVERY | TENSION ---
    //  SYNC was a host-clock switch with no meaning in a standalone app.
    //  TENSION needs 112: below that the readout eats the track and the knob
    //  floats as a bare dot with nowhere to travel. PLAY / RETUNE / EVERY
    //  give back the width -- their words and short values fit the smaller
    //  cells, so the progression box keeps its size.
    {
        auto r = row1;
        tensionStrip.setBounds (r.removeFromRight (112));
        r.removeFromRight (kGap);
        retuneBarsBox.setBounds (r.removeFromRight (86));
        r.removeFromRight (kGap);
        retuneButton.setBounds (r.removeFromRight (72));
        r.removeFromRight (kGap);
        paceBox.setBounds (r.removeFromRight (92));
        r.removeFromRight (kGap);
        const int bpmW = getWidth() < 780 ? 58 : 66;
        progressionBox.setBounds (r.removeFromRight (juce::jmax (120, r.getWidth() - bpmW - 72 - 2 * kGap)));
        r.removeFromRight (kGap);
        playButton.setBounds (r.removeFromRight (72));
        r.removeFromRight (kGap);
        bpmBox.setBounds (r);
    }

    // ---- row 2: five effect cells (SYNTH moved up to the masthead) ---------
    {
        auto r = row2;
        const int n = 5;
        const int w = (r.getWidth() - (n - 1) * kGap) / n;
        //  The integer division leaves a few points over; they go to the last
        //  cell so its right edge stays on the page margin like every other
        //  row, instead of stopping 2 pt short of it.
        const int leftover = r.getWidth() - (n - 1) * kGap - w * n;
        juce::Component* fx[n] = { &reverbStrip, &delayStrip, &fbStrip, &divStrip, &outStrip };
        int x = r.getX();
        for (int i = 0; i < n; ++i)
        {
            const int ww = w + (i == n - 1 ? leftover : 0);
            fx[i]->setBounds (x, r.getY(), ww, r.getHeight());
            x += ww + kGap;
        }
    }

    // ---- voices header + 2 x 2 grid ----------------------------------------
    {
        auto v = voices;
        auto vh = v.removeFromTop (voicesHead);

        //  ADD is the row's own end-stop: it sits flush with the cards' right
        //  edge, the page arrows step in one place to its left.
        addButton.setBounds (vh.removeFromRight (120));
        vh.removeFromRight (kGap);
        pageDownButton.setBounds (vh.removeFromRight (36));
        vh.removeFromRight (4);
        pageUpButton.setBounds (vh.removeFromRight (36));
        vh.removeFromRight (kGap);

        pageRect = vh.withWidth (juce::jmax (0, vh.getWidth() - 8));

        const int cw = (v.getWidth() - 8) / 2;
        for (int i = 0; i < st::kMaxVoices; ++i)
        {
            const int local = i % kPageSize;
            const int col = local % 2;
            const int row = local / 2;
            cards[(size_t) i]->setBounds (v.getX() + col * (cw + 8),
                                          v.getY() + row * (cardH + cardGap),
                                          cw, cardH);
        }
    }
}
