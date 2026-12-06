#include "PluginEditor.h"

//==============================================================================
namespace
{
    class PlateLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        PlateLookAndFeel()
        {
            setColour (juce::PopupMenu::backgroundColourId,             stui::card());
            setColour (juce::PopupMenu::textColourId,                   stui::ink());
            setColour (juce::PopupMenu::headerTextColourId,             stui::ink3());
            setColour (juce::PopupMenu::highlightedBackgroundColourId,  stui::ink());
            setColour (juce::PopupMenu::highlightedTextColourId,        stui::paper());
        }

        juce::Font getPopupMenuFont() override { return stui::sans (15.0f); }

        void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
        {
            g.fillAll (stui::card());
            g.setColour (stui::hair());
            g.drawRect (0, 0, width, height, 1);
        }
    };

    PlateLookAndFeel& plateLaf()
    {
        static PlateLookAndFeel laf;
        return laf;
    }

    juce::String formatValue (double v, int decimals, const juce::String& suffix)
    {
        juce::String s;
        if (decimals <= 0) s = juce::String ((juce::int64) std::llround (v));
        else               s = juce::String (v, decimals);
        return s + suffix;
    }

    constexpr float kFadeTime = 0.22f;   // page and chord transitions
}

//==============================================================================
ChoiceBox::ChoiceBox (juce::String captionText)
    : caption (std::move (captionText))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChoiceBox::setItems (const juce::StringArray& newItems, const juce::StringArray& newIds, int selectedIndex)
{
    items = newItems;
    ids   = newIds;
    sel   = items.isEmpty() ? 0 : juce::jlimit (0, items.size() - 1, selectedIndex);
    repaint();
}

void ChoiceBox::setSelectedIndex (int idx, bool notify)
{
    if (items.isEmpty())
    {
        if (sel != 0) { sel = 0; repaint(); }
        return;
    }
    idx = juce::jlimit (0, items.size() - 1, idx);
    if (idx == sel) return;
    sel = idx;
    repaint();
    if (notify && onChange) onChange();
}

juce::String ChoiceBox::getSelectedId() const
{
    if (ids.size() == items.size() && juce::isPositiveAndBelow (sel, ids.size()))
        return ids[sel];
    return juce::String (sel);
}

void ChoiceBox::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    const bool touch = stui::isTouch();
    const bool hot   = hover && ! touch;   // a finger leaves no mouse-over behind
    const bool hasCaption = caption.isNotEmpty();
    const juce::String rawText = items.isEmpty() ? juce::String ("--")
                                                 : items[juce::jlimit (0, items.size() - 1, sel)];
    const juce::String text = displayOf ? displayOf (rawText) : rawText;

    if (frameDrawn)
    {
        auto frame = b;
        if (faceInset > 0) frame = b.reduced (faceInset);
        g.setColour (hot ? stui::field() : stui::card());
        if (touch) g.fillRoundedRectangle (frame.toFloat(), 7.0f);
        else       g.fillRect (frame);
        g.setColour (hot ? stui::ink3() : stui::hair());
        if (touch) g.drawRoundedRectangle (frame.toFloat().reduced (0.5f), 7.0f, 1.0f);
        else       g.drawRect (frame, 1.0f);
    }

    const bool tightTouch = touch && touchCompact;
    auto inner = b.reduced (tightTouch ? 6 : (touch ? 12 : 10), 0);

    if (hasCaption && inlineCaption)
    {
        // caption in its own left column, value right after it: one line, so
        // the control fits a 24-30 px band inside a voice card
        //  Inside cards both end-texts step down one size together -- they are
        //  the same tier of information, and the room belongs to the value.
        const float sideSize = touch ? 8.0f : 9.0f;
        const auto capFont = stui::capsFont (sideSize, 0.15f);
        const int capW = stui::textWidth (capFont, caption)
                       + (tightTouch ? 4 : stui::touchGap (8.0f));
        //  A caption is allowed most of a narrow box: splitting it in half
        //  turned "OCT" into "OC" the moment the type grew for a tablet.
        auto cap = inner.removeFromLeft (juce::jmin (capW, inner.getWidth() * (tightTouch ? 3 : 2) / 4));
        stui::drawCaps (g, caption, cap, stui::ink3(), juce::Justification::centredLeft, sideSize, 0.15f);
        inner.removeFromLeft (2);
    }
    else if (hasCaption)
    {
        //  One caption rhythm page-wide: the band matches the ParamStrip
        //  cells, so every first-row label sits at the second row's distance
        //  from the border -- and on the same horizontal line as its
        //  neighbours, whatever kind of control it names.
        auto capBand = inner.removeFromTop (touch ? stui::touchGap (17.0f) : 16);
        const float capSize = 9.0f;
        stui::drawCaps (g, caption, capBand, stui::ink3(),
                        juce::Justification::centredLeft, capSize, 0.15f);
    }

    auto chev = inner.removeFromRight (tightTouch ? 10 : (touch ? 16 : 14));
    if (touch && ! tightTouch) inner.removeFromRight (2);   // value never touches the arrow

    if (trailing.isNotEmpty())
    {
        //  One scale for both ends of the row: the family tag matches the
        //  caption's size and tracking, so a card reads TIMBRE / MID as the
        //  same voice at both edges. Desktop keeps its original tag size.
        const float tagSize  = touch ? 8.0f : 8.2f;
        const float tagTrack = touch ? 0.15f : 0.20f;
        const auto tf = stui::capsFont (tagSize, tagTrack);
        const int tw = stui::textWidth (tf, trailing) + 4;
        auto tag = inner.removeFromRight (juce::jmin (tw, inner.getWidth() / 2));
        stui::drawCaps (g, trailing, tag, stui::ink3().withAlpha (0.85f),
                        juce::Justification::centredRight, tagSize, tagTrack);
        inner.removeFromRight (8);
    }

    g.setColour (stui::ink3());
    {
        const float x = (float) chev.getCentreX();
        const float y = (float) chev.getCentreY();
        const float s = touch ? 1.35f : 1.0f;
        juce::Path p;
        p.startNewSubPath (x - 4.2f * s, y - 2.2f * s);
        p.lineTo (x, y + 2.4f * s);
        p.lineTo (x + 4.2f * s, y - 2.2f * s);
        g.strokePath (p, juce::PathStrokeType (touch ? 1.7f : 1.3f));
    }

    g.setColour (stui::ink());
    if (touch)
    {
        //  Values are never squeezed sideways: a string that does not fit
        //  steps its point size down in halves until it does -- narrowed
        //  letters read as a printing fault. Drawn glyph-snapped so the
        //  type stays crisp on the device grid.
        auto val = inner;
        float h    = hasCaption && inlineCaption ? 11.0f : 12.8f;
        auto  font = stui::sans (h);
        while (h > 9.0f && stui::textWidth (font, text) > val.getWidth())
        {
            h -= 0.5f;
            font = stui::sans (h);
        }
        if (stui::textWidth (font, text) <= val.getWidth())
        {
            stui::drawSnappedLine (g, text, font, stui::ink(), val.toFloat(),
                                   juce::Justification::centredLeft);
        }
        else
        {
            g.setFont (font);
            g.drawFittedText (text, val, juce::Justification::centredLeft, 1, 1.0f);
        }
    }
    else
    {
        g.setFont (stui::sans (hasCaption ? 15.0f : 15.5f));
        auto v2 = inner;
        if (hasCaption) v2.reduce (0, 4);
        g.drawFittedText (text, v2,
                          juce::Justification::centredLeft, 1, 0.80f);
    }
}

void ChoiceBox::mouseDown (const juce::MouseEvent&)
{
    int selected = sel;
    if (menuBuilder)
        menuBuilder (items, ids, selected);

    if (items.isEmpty()) return;
    sel = juce::jlimit (0, items.size() - 1, selected);
    repaint();

    juce::PopupMenu menu;
    juce::String lastGroup;
    for (int i = 0; i < items.size(); ++i)
    {
        if (groupOf)
        {
            const auto grp = groupOf (i);
            if (grp.isNotEmpty() && grp != lastGroup)
            {
                menu.addSectionHeader (grp);
                lastGroup = grp;
            }
        }
        menu.addItem (i + 1, items[i], true, i == sel);
    }

    menu.setLookAndFeel (&plateLaf());

    auto opts = juce::PopupMenu::Options()
                    .withTargetComponent (this)
                    .withMinimumWidth (juce::jmax (getWidth(), 240));

    juce::Component::SafePointer<ChoiceBox> safe (this);
    menu.showMenuAsync (opts, [safe] (int result)
    {
        if (safe == nullptr || result <= 0) return;
        safe->setSelectedIndex (result - 1, true);
    });
}

void ChoiceBox::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void ChoiceBox::mouseExit  (const juce::MouseEvent&) { hover = false; repaint(); }

//==============================================================================
MiniButton::MiniButton (juce::String text, bool isToggle)
    : label (std::move (text)), toggle (isToggle)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void MiniButton::setOn (bool shouldBeOn, bool notify)
{
    if (on == shouldBeOn) return;
    on = shouldBeOn;
    repaint();
    if (notify && onClick) onClick();
}

void MiniButton::paint (juce::Graphics& g)
{
    //  On a tablet the hit target is 44 px wide; the plate it draws should
    //  still read as a button rather than a slab, so big targets inset their
    //  face and leave the extra area as touch slop.
    const bool touch = stui::isTouch();
    const bool hot   = hover && ! touch;
    //  flushFace: when a button sits in a row of framed boxes its plate must
    //  share their exact outer edge -- an inset face reads as a smaller,
    //  misaligned control even when the bounds are identical.
    const float faceInset = flushFace ? 0.5f
                          : (getWidth() >= 40 && getHeight() >= 40) ? (touch ? 4.0f : 3.0f)
                                                                    : 0.5f;
    auto b = getLocalBounds().toFloat().reduced (faceInset);
    const bool filled = (toggle && on) || solidFace;

    if (filled)
    {
        g.setColour (stui::ink());
        if (touch) g.fillRoundedRectangle (b, 7.0f);
        else       g.fillRect (b);
    }
    else
    {
        g.setColour (hot ? stui::field() : stui::card());
        if (touch) g.fillRoundedRectangle (b, 7.0f);
        else       g.fillRect (b);
        g.setColour (hot ? stui::ink3() : stui::hair());
        if (touch) g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);
        else       g.drawRect (b, 1.0f);
    }

    auto fg = filled ? stui::paper() : (hot ? stui::ink() : stui::ink2());
    if (! isEnabled()) fg = fg.withAlpha (0.30f);
    g.setColour (fg);

    auto area = getLocalBounds().reduced (touch ? 6 : 4, 0);
    //  Drop below the row's caption band so the button text lands on the same
    //  baseline as the values in the framed boxes beside it.
    if (textTopInset > 0)
        area = area.withTop (area.getY() + textTopInset);
    const float gh = (float) juce::jmin (getHeight() - textTopInset, touch ? 18 : 14);

    //  Icon and word are laid out as one measured group, hung on the font's
    //  ink box. Centring each piece in its own cell read as misalignment:
    //  fitted-text centring counts the trailing letterspacing as width, so
    //  RETUNE's word sat left of its plate centre, and PLAY's triangle lived
    //  in a fixed left cell while its word centred in what remained -- the
    //  group drifted and the plate read unbalanced.
    const bool  hasGlyph = glyph != Glyph::none;
    const bool  hasWord  = label.isNotEmpty();
    const auto  wordFont = stui::capsFont (touch ? 9.0f : 9.8f, 0.16f);
    juce::GlyphArrangement ga;
    if (hasWord) ga.addLineOfText (wordFont, label, 0.0f, 0.0f);
    const auto ink = ga.getNumGlyphs() > 0
                       ? ga.getBoundingBox (0, ga.getNumGlyphs(), true)
                       : juce::Rectangle<float>();
    const float glyphW  = hasGlyph ? juce::jmax (10.0f, gh - 3.0f) : 0.0f;
    const float wordGap = (hasGlyph && hasWord) ? 4.0f : 0.0f;
    const float total   = glyphW + wordGap + ink.getWidth();
    const float midY    = (float) area.getCentreY();

    //  Icon-only buttons skip the width test entirely: the glyph is a few
    //  pixels and has no shrink-to-fit fallback, so a narrow delete/arrow
    //  plate must still draw it instead of rendering as an empty box.
    if ((hasGlyph && ! hasWord)
        || (total <= (float) area.getWidth() && (ga.getNumGlyphs() > 0 || hasGlyph)))
    {
        float x = area.getX() + ((float) area.getWidth() - total) * 0.5f;

        if (hasGlyph)
        {
            const float gx = x + glyphW * 0.5f;
            if (touch)
            {
                g.saveState();
                g.addTransform (juce::AffineTransform::scale (1.28f, 1.28f, gx, midY));
            }
            juce::Path p;

            switch (glyph)
            {
                case Glyph::play:
                    p.addTriangle (gx - 3.2f, midY - 4.4f, gx - 3.2f, midY + 4.4f, gx + 4.4f, midY);
                    g.fillPath (p);
                    break;
                case Glyph::stop:
                    g.fillRect (juce::Rectangle<float> (gx - 3.4f, midY - 3.4f, 6.8f, 6.8f));
                    break;
                case Glyph::plus:
                    g.drawLine (gx - 4.0f, midY, gx + 4.0f, midY, 1.2f);
                    g.drawLine (gx, midY - 4.0f, gx, midY + 4.0f, 1.2f);
                    break;
                case Glyph::up:
                    p.addTriangle (gx, midY - 4.0f, gx - 4.2f, midY + 3.0f, gx + 4.2f, midY + 3.0f);
                    g.strokePath (p, juce::PathStrokeType (1.2f));
                    break;
                case Glyph::down:
                    p.addTriangle (gx, midY + 4.0f, gx - 4.2f, midY - 3.0f, gx + 4.2f, midY - 3.0f);
                    g.strokePath (p, juce::PathStrokeType (1.2f));
                    break;
                case Glyph::cross:
                    g.drawLine (gx - 3.6f, midY - 3.6f, gx + 3.6f, midY + 3.6f, 1.15f);
                    g.drawLine (gx - 3.6f, midY + 3.6f, gx + 3.6f, midY - 3.6f, 1.15f);
                    break;
                case Glyph::none:
                    break;
            }
            if (touch) g.restoreState();

            x += glyphW + wordGap;
        }

        //  Baseline chosen so the ink box (what the eye reads) centres on the
        //  plate, not the font's line box -- caps then sit dead centre. Both
        //  origin and every glyph land on the device grid (tracking advances
        //  are fractional; unsnapped runs read soft).
        if (ga.getNumGlyphs() > 0)
        {
            juce::GlyphArrangement placed;
            placed.addLineOfText (wordFont, label, stui::snapToPixel (x - ink.getX()),
                                  stui::snapToPixel (midY - ink.getCentreY()));
            for (int i = 0; i < placed.getNumGlyphs(); ++i)
            {
                auto& gl = placed.getGlyph (i);
                gl.moveBy (stui::snapToPixel (gl.getLeft()) - gl.getLeft(), 0.0f);
            }
            placed.draw (g, juce::AffineTransform());
        }
    }
    else if (hasWord)
    {
        //  Fallback for a word too wide for the plate: the point size gives,
        //  the glyphs never narrow -- a squeezed word reads as a fault.
        if (compact)
        {
            float h    = 12.5f;
            auto  font = stui::sans (h, true);
            while (h > 9.5f && stui::textWidth (font, label) > area.getWidth())
            {
                h -= 0.5f;
                font = stui::sans (h, true);
            }
            stui::drawSnappedLine (g, label, font, fg,
                                   area.toFloat(), juce::Justification::centred);
        }
        else
        {
            //  one caption tier: button words sit at the same size as the row
            //  labels, so PLAY and BPM read as one voice across the sheet
            float h    = touch ? 9.0f : 9.8f;
            auto  font = stui::capsFont (h, 0.16f);
            while (h > 6.5f && stui::textWidth (font, label) > area.getWidth())
            {
                h -= 0.5f;
                font = stui::capsFont (h, 0.16f);
            }
            stui::drawSnappedLine (g, label, font, fg,
                                   area.toFloat(), juce::Justification::centred);
        }
    }

    // armed: the button is being fired by the bar clock, not by a click
    if (armed)
    {
        g.setColour (stui::ball (0));
        const float d = touch ? 6.0f : 4.0f;
        g.fillEllipse ((float) getWidth() - d - 5.0f, 5.0f, d, d);
    }
}

void MiniButton::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void MiniButton::mouseExit  (const juce::MouseEvent&) { hover = false; down = false; repaint(); }

void MiniButton::mouseDown (const juce::MouseEvent&) { down = true; }

void MiniButton::mouseUp (const juce::MouseEvent& e)
{
    if (! down) return;
    down = false;
    if (! getLocalBounds().contains (e.getPosition())) return;

    if (toggle) on = ! on;
    repaint();
    if (onClick) onClick();
}

//==============================================================================
ParamStrip::ParamStrip (juce::String label, double lo_, double hi_, int decimals_, juce::String suffix_)
    : labelText (std::move (label)), suffix (std::move (suffix_)), lo (lo_), hi (hi_), value (lo_), decimals (decimals_)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void ParamStrip::setValue (double v, bool notify)
{
    v = juce::jlimit (lo, hi, v);
    if (std::abs (v - value) < 1.0e-9) return;
    value = v;
    repaint();
    if (notify && onChange) onChange (value);
}

void ParamStrip::setTicks (const juce::StringArray& labels)
{
    tickLabels = labels;
    repaint();
}

void ParamStrip::setDetent (double at)
{
    detent = juce::jlimit (lo, hi, at);
    hasDetent = true;
    repaint();
}

void ParamStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    const bool touch = stui::isTouch();
    const bool hot   = hover && ! touch;
    const bool stepped = ! tickLabels.isEmpty();

    juce::String shown = formatValue (value, decimals, suffix);
    if (stepped)
        shown = tickLabels[juce::jlimit (0, tickLabels.size() - 1, (int) std::lround (value))];

    juce::Rectangle<int> track;

    //  The readout reserve is measured on the WIDEST value the strip can ever
    //  print, not the current one. Sizing it on `shown` moved the track every
    //  time the value changed: dragging DIV through 1/1 → 1/8 D → 1/8 made
    //  the reserve breathe and every tick mark under it jump sideways.
    juce::String widest = shown;
    if (stepped)
    {
        for (const auto& t : tickLabels)
            if (stui::textWidth (stui::mono (13.0f), t) > stui::textWidth (stui::mono (13.0f), widest))
                widest = t;
    }
    else
    {
        const auto wl = formatValue (lo, decimals, suffix);
        const auto wh = formatValue (hi, decimals, suffix);
        widest = stui::textWidth (stui::mono (13.0f), wl) > stui::textWidth (stui::mono (13.0f), wh) ? wl : wh;
    }

    //  On a tablet the readout rides the caption line instead of the track
    //  line. The value is what a finger has to read, the track is what it has
    //  to hit: sharing one line starved the track on a card barely 330 pt
    //  wide, leaving 25 pt for five RATE positions.
    //  Only the unframed cells (the ones inside a voice card) adopt it: the
    //  framed cells of the effects row are narrow enough that a long caption
    //  and a value cannot share a line, and splitting them mid-word is worse
    //  than the shorter track they had before.
    const bool readoutOnTop = stui::isTouch() && ! framed;

    if (framed)
    {
        // every cell on the page shares one rhythm: caption on the top line,
        // readout + track on the bottom line
        if (frameDrawn)
        {
            g.setColour (hot ? stui::field() : stui::card());
            g.fillRect (b);
            g.setColour (hot ? stui::ink3() : stui::hair());
            g.drawRect (b, 1.0f);
        }
        //  10 px of side air on a 392 pt desktop card; on a 65 pt phone-width
        //  cell that was a third of the cell, so narrow cells get their space.
        b.reduce (touch ? (frameDrawn ? 12 : 14) : 10, 0);

        auto top = b.removeFromTop (stui::touchGap (17.0f));

        const float capSize = 9.0f;
        stui::drawCaps (g, labelText, top, stui::ink3(), juce::Justification::centredLeft,
                        capSize, 0.15f);

        //  Reserve what the readout measures, not a share of the cell: on a
        //  narrow card a percentage left the track with room and the value
        //  with none, so "100 %" became "100".
        const int need = stui::textWidth (stui::mono (13.0f), widest) + stui::touchGap (8.0f);
        auto val = b.removeFromRight (juce::jmin (b.getWidth() * 3 / 5,
                                                  juce::jmax (stui::touchGap (24.0f), need)));
        g.setColour (stui::ink2());
        stui::drawSnappedLine (g, shown, stui::mono (13.0f), stui::ink2(),
                               val.toFloat(), juce::Justification::centredRight);

        track = b.reduced (1, 0);
    }
    else
    {
        if (b.getHeight() >= 26)
        {
            // stacked, unframed: caption on the top line, track + readout on
            // the bottom line -- the same rhythm as a framed page cell, which
            // leaves the track enough room for five RATE ticks
            auto top = b.removeFromTop (readoutOnTop ? stui::touchGap (18.0f)
                                                     : juce::jmax (10, b.getHeight() - stui::touchGap (16.0f)));

            if (readoutOnTop)
            {
                const int need = stui::textWidth (stui::mono (13.0f), widest) + 4;
                auto val = top.removeFromRight (juce::jmin (b.getWidth() * 3 / 5,
                                                            juce::jmax (stui::touchGap (24.0f), need)));
                stui::drawCaps (g, labelText, top, stui::ink3(), juce::Justification::centredLeft, 8.0f, 0.15f);
                stui::drawSnappedLine (g, shown, stui::mono (13.0f), stui::ink2(),
                                       val.toFloat(), juce::Justification::centredRight);
            }
            else
            {
                stui::drawCaps (g, labelText, top, stui::ink3(), juce::Justification::centredLeft, 8.0f, 0.15f);

                const int need2 = stui::textWidth (stui::mono (10.5f), widest) + stui::touchGap (6.0f);
                auto val = b.removeFromRight (juce::jmin (b.getWidth() * 2 / 5,
                                                          juce::jmax (stui::touchGap (24.0f), need2)));
                stui::drawSnappedLine (g, shown, stui::mono (10.5f), stui::ink2(),
                                       val.toFloat(), juce::Justification::centredRight);

                b.removeFromRight (6);             // air between track and readout
            }

            track = b.reduced (1, 0);
        }
        else
        {
            auto left = b.removeFromLeft (juce::jmax (stui::touchGap (40.0f), b.getWidth() * 36 / 100));
            stui::drawCaps (g, labelText, left, stui::ink3(), juce::Justification::centredLeft, 8.0f, 0.15f);
            auto right = b.removeFromRight (juce::jmax (30, b.getWidth() * 30 / 100));
            stui::drawSnappedLine (g, shown, stui::mono (10.5f), stui::ink2(),
                                   right.toFloat(), juce::Justification::centredRight);
            b.removeFromRight (5);
            track = b.reduced (1, 0);
        }
    }

    // stepped strips keep the end ticks off the very edge, otherwise the dot
    // at 1/1 reads as an arrow head glued to the start of the track
    if (stepped) track = track.reduced (3, 0);

    //  A 100 % / 1/16 knob sits exactly on the end of the track. Without a
    //  pocket the outer half of the disc falls outside the component and is
    //  clipped by the card edge -- the "cut dot" in the level strips.
    const float kr = touch ? 5.6f : 3.4f;
    track = track.reduced ((int) std::ceil (kr + 1.0f), 0);

    trackArea = track;

    const float frac = (float) juce::jlimit (0.0, 1.0, (value - lo) / juce::jmax (1.0e-9, hi - lo));
    const float y = (float) track.getCentreY();
    const float x0 = (float) track.getX();
    const float x1 = (float) track.getRight();
    const float xv = x0 + frac * (x1 - x0);

    g.setColour (hot ? stui::hair() : stui::hairSoft());
    g.drawLine (x0, y, x1, y, touch ? 2.0f : 1.0f);

    const float xFrom = hasDetent
                          ? x0 + (float) juce::jlimit (0.0, 1.0, (detent - lo) / juce::jmax (1.0e-9, hi - lo)) * (x1 - x0)
                          : x0;

    g.setColour (stui::ink());
    g.drawLine (xFrom, y, xv, y, touch ? 3.0f : 1.9f);

    if (stepped)
    {
        const int n = tickLabels.size();
        const int cur = juce::jlimit (0, n - 1, (int) std::lround (value));
        for (int i = 0; i < n; ++i)
        {
            const float fx = x0 + (n > 1 ? (float) i / (float) (n - 1) : 0.5f) * (x1 - x0);
            g.setColour (i == cur ? stui::ink() : stui::hair());
            const float th = touch ? 6.0f : 4.0f;
            g.drawLine (fx, y - th, fx, y + th, i == cur ? (touch ? 2.0f : 1.4f) : 1.0f);
        }
    }
    else if (hasDetent)
    {
        // slack -- normal -- tight
        const float xd = xFrom;
        g.setColour (stui::ink3());
        g.drawLine (xd, y - 4.5f, xd, y + 4.5f, 1.2f);
        g.setColour (stui::hair());
        g.drawLine (x0, y - 2.5f, x0, y + 2.5f, 1.0f);
        g.drawLine (x1, y - 2.5f, x1, y + 2.5f, 1.0f);
    }

    g.setColour (stui::ink());
    g.fillEllipse (xv - kr, y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (stui::card());
    g.fillEllipse (xv - kr * 0.35f, y - kr * 0.35f, kr * 0.7f, kr * 0.7f);
}

void ParamStrip::applyX (int x)
{
    if (trackArea.getWidth() <= 1) return;
    const double frac = juce::jlimit (0.0, 1.0, (double) (x - trackArea.getX()) / (double) trackArea.getWidth());
    double v = lo + frac * (hi - lo);
    if (! tickLabels.isEmpty()) v = std::round (v);
    setValue (v, true);
}

void ParamStrip::mouseDown (const juce::MouseEvent& e) { applyX (e.getPosition().x); }
void ParamStrip::mouseDrag (const juce::MouseEvent& e) { applyX (e.getPosition().x); }

void ParamStrip::mouseDoubleClick (const juce::MouseEvent&)
{
    if (hasDetent) setValue (detent, true);
}

void ParamStrip::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void ParamStrip::mouseExit  (const juce::MouseEvent&) { hover = false; repaint(); }

void ParamStrip::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const double d = std::abs (w.deltaY) >= std::abs (w.deltaX) ? (double) w.deltaY : (double) w.deltaX;
    if (std::abs (d) < 1.0e-5) return;

    // one notch per event; a stepped strip moves one stop, a continuous one
    // moves 2 % of its travel -- fine enough to trim, coarse enough to feel
    const double notch = std::abs (d) > 1.0 ? std::abs (d) : 1.0;
    const double unit  = tickLabels.isEmpty() ? (hi - lo) / 50.0 : 1.0;
    double next = value + (d > 0.0 ? 1.0 : -1.0) * notch * unit;
    if (! tickLabels.isEmpty()) next = std::round (next);
    setValue (next, true);
}

//==============================================================================
DragValue::DragValue (juce::String cap, double lo_, double hi_, double step_, int decimals_)
    : caption (std::move (cap)), lo (lo_), hi (hi_), step (step_), value (lo_), decimals (decimals_)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void DragValue::setValue (double v, bool notify)
{
    v = juce::jlimit (lo, hi, v);
    if (std::abs (v - value) < 1.0e-9) return;
    value = v;
    repaint();
    if (notify && onChange) onChange (value);
}

void DragValue::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    const bool touch = stui::isTouch();
    const bool hot   = hover && ! touch;

    g.setColour (hot ? stui::field() : stui::card());
    if (touch) g.fillRoundedRectangle (b.toFloat(), 7.0f);
    else       g.fillRect (b);
    g.setColour (hot ? stui::ink3() : stui::hair());
    if (touch) g.drawRoundedRectangle (b.toFloat().reduced (0.5f), 7.0f, 1.0f);
    else       g.drawRect (b, 1.0f);

    b.reduce (touch ? 14 : 10, 0);
    //  Same caption band as the strips and pickers beside it (see ChoiceBox).
    auto top = b.removeFromTop (touch ? stui::touchGap (17.0f) : stui::touchGap (16.0f));
    stui::drawCaps (g, caption, top, stui::ink3(), juce::Justification::centredLeft, 9.0f, 0.18f);
    g.setColour (stui::ink());
    if (touch)
        stui::drawSnappedLine (g, formatValue (value, decimals, juce::String()),
                               stui::mono (19.0f, true), stui::ink(), b.toFloat(),
                               juce::Justification::centredLeft);
    else
    {
        g.setFont (stui::mono (22.0f, true));
        g.drawText (formatValue (value, decimals, juce::String()), b,
                    juce::Justification::centredLeft, false);
    }
}

void DragValue::mouseDown (const juce::MouseEvent& e)
{
    dragStart = value;
    dragY = e.getPosition().y;
}

void DragValue::mouseDrag (const juce::MouseEvent& e)
{
    const double dy = (double) (dragY - e.getPosition().y);
    const double raw = dragStart + dy * step * 0.45;
    setValue (step > 0.0 ? std::round (raw / step) * step : raw, true);
}

void DragValue::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void DragValue::mouseExit  (const juce::MouseEvent&) { hover = false; repaint(); }

void DragValue::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const double d = std::abs (w.deltaY) >= std::abs (w.deltaX) ? (double) w.deltaY : (double) w.deltaX;
    if (std::abs (d) < 1.0e-5 || step <= 0.0) return;

    const double notch = std::abs (d) > 1.0 ? std::abs (d) : 1.0;
    setValue (value + (d > 0.0 ? 1.0 : -1.0) * notch * step, true);
}

//==============================================================================
StageView::StageView (StringTheoryModel& p) : proc (p)
{
    setPaintingIsUnclipped (true);
    setOpaque (true);
}

void StageView::grab()
{
    const juce::SpinLock::ScopedTryLockType sl (proc.world.lock);
    if (! sl.isLocked()) return;

    frame.voiceCount = proc.world.voiceCount;
    frame.chordStep  = proc.world.chordStep.load();
    frame.nowSec     = (float) proc.world.currentNow();
    frame.rippleCount = juce::jlimit (0, st::kMaxRipples, proc.world.rippleCount);
    for (int i = 0; i < frame.rippleCount; ++i)
        frame.ripples[(size_t) i] = proc.world.ripples[(size_t) i];

    for (int i = 0; i < st::kNumStrings; ++i)
    {
        frame.flash[(size_t) i]      = proc.world.flash[(size_t) i];
        frame.flashVoice[(size_t) i] = proc.world.flashVoice[(size_t) i];
        frame.pitch[(size_t) i]      = proc.world.voicing[
            st::stringSlot (proc.world.stringMap.load(), i)];
    }

    for (int i = 0; i < st::kMaxVoices; ++i)
    {
        const auto& b = proc.world.balls[(size_t) i];
        auto& f = frame.balls[(size_t) i];
        //  The chord voice has no ball: it is the harmonic floor, not a
        //  traveller. Drawing one parked at the hub would read as a ball that
        //  had stalled, so the stage simply leaves it out -- its card says what
        //  it is and which chord it is sounding.
        f.active = b.active && i < proc.world.voiceCount && ! b.chordVoice;
        f.mute = b.mute;
        f.solo = b.solo;
        f.x = (float) b.x;
        f.y = (float) b.y;
        f.pulse = b.pulse;
        f.tc = b.trailCount;
        f.th = b.trailHead;
        for (int k = 0; k < st::BallState::kTrail; ++k)
        {
            f.tx[k] = b.trailX[(size_t) k];
            f.ty[k] = b.trailY[(size_t) k];
        }
    }
}

bool StageView::tick (double dt)
{
    const int pIdx = proc.world.progression.load();
    const int step = juce::jlimit (0, 3, proc.world.chordStep.load());

    const auto nameOf = [pIdx, step]
    {
        const auto& progs = st::progressions();
        const auto& prog = progs[(size_t) juce::jlimit (0, (int) progs.size() - 1, pIdx)];
        return st::chordName (prog.steps[(size_t) juce::jlimit (0, 3, step)]);
    };

    if (lastChordStep < 0 || lastProgression < 0)
    {
        chordNow = nameOf();
        lastChordStep = step;
        lastProgression = pIdx;
        chordFade = 1.0f;
    }
    else if (step != lastChordStep || pIdx != lastProgression)
    {
        chordPrev = chordNow;
        chordNow  = nameOf();
        lastChordStep = step;
        lastProgression = pIdx;
        chordFade = 0.0f;
    }

    if (chordFade < 1.0f)
        chordFade = juce::jmin (1.0f, chordFade + (float) (dt / 0.42));

    // ---- idle watchdog ------------------------------------------------------
    // The stage only changes while the balls move or a pluck is still ringing.
    // Once every pluck has rung out there is literally nothing to draw, so the
    // stage stops repainting and an idle instrument costs no GUI time at all.
    bool live = proc.isRunning() || chordFade < 1.0f;

    if (! live)
    {
        const juce::SpinLock::ScopedTryLockType sl (proc.world.lock);
        if (! sl.isLocked())
        {
            live = true;                       // can't tell -> keep drawing
        }
        else
        {
            const float t = (float) proc.world.currentNow();
            for (int i = 0; i < proc.world.rippleCount && ! live; ++i)
                if (t - proc.world.ripples[(size_t) i].birth <= st::kRippleLife) live = true;

            for (int i = 0; i < st::kNumStrings && ! live; ++i)
                if (proc.world.flash[(size_t) i] > 0.01f) live = true;
        }
    }

    if (live) frozenTicks = 0;
    else if (frozenTicks < 1000) ++frozenTicks;

    return frozenTicks < 6 || chordFade < 1.0f;
}

void StageView::paintStrings (juce::Graphics& g, juce::Point<float> c, float radius)
{
    constexpr int n = st::kSectors;
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    const float ten = juce::jlimit (0.0f, 1.0f, proc.world.tension.load());

    // A plucked string, not a ripple on water. The ball deflects a section of
    // the string; that section swings in and out around its rest position and
    // settles. TENSION decides how much it can move and how quickly it calms:
    // a tight string is stiff (small, quick), a slack one swings wide and long.
    const float soft = st::slackOf (ten);

    const float ampBase = 0.062f * (0.12f + 0.88f * soft);  // fraction of radius at full strength
    const float width   = 0.62f + 0.26f * soft;             // rad, half-width of the deflected span
    const float tauVis  = 0.95f - 0.28f * ten;              // seconds before it has settled
    const float hzBase  = 2.60f + 3.20f * ten;              // tighter string buzzes faster

    // the ring of sector angles is shared by all six strings
    float ca[n], sa[n];
    for (int s = 0; s < n; ++s)
    {
        const float a = -pi + twoPi * (float) s / (float) n;
        ca[s] = std::cos (a);
        sa[s] = std::sin (a);
    }

    juce::Path path;

    for (int i = 0; i < st::kNumStrings; ++i)
    {
        // the inner strings are shorter, so the same absolute swing would look
        // far more violent on them -- even it out, but never below 70 %
        static const std::array<float, st::kNumStrings> szK = []
        {
            std::array<float, st::kNumStrings> k { };
            for (int s = 0; s < st::kNumStrings; ++s)
                k[(size_t) s] = (float) std::pow ((double) st::kStringR[s]
                                                  / (double) st::kStringR[st::kNumStrings - 1], 0.80);
            return k;
        }();

        // Everything that depends on time only -- the decay, the swing rate,
        // the fade -- is evaluated once per pluck here instead of once per
        // sector. That is 96x fewer exp()/sin() calls per string per frame.
        struct Excitation { float angle, invWidth, k; };
        Excitation ex[8];
        int exCount = 0;

        for (int r = 0; r < frame.rippleCount && exCount < 8; ++r)
        {
            const auto& rp = frame.ripples[(size_t) r];
            if (rp.stringIdx != i) continue;

            const float age = frame.nowSec - rp.birth;
            if (age < 0.0f || age > st::kRippleLife) continue;

            const float hz  = hzBase + 0.28f * (float) i;
            const float ph  = twoPi * hz * age;
            const float osc = std::sin (ph) + 0.22f * std::sin (2.0f * ph + 0.9f);

            const float atk  = juce::jmin (1.0f, age / 0.035f);   // no pop on the way in
            const float tail = juce::jlimit (0.0f, 1.0f, 1.0f - age / st::kRippleLife);

            ex[exCount++] = { rp.angle, 1.0f / juce::jmax (1.0e-4f, width),
                              rp.strength * ampBase * szK[(size_t) i] * osc * atk
                              * (tail * tail) * std::exp (-age / tauVis) };
        }

        float pts[2 * n];
        for (int s = 0; s < n; ++s)
        {
            const float a = -pi + twoPi * (float) s / (float) n;

            float dr = 0.0f;
            for (int e = 0; e < exCount; ++e)
            {
                // angular distance to the pluck point, wrapped into [-pi, pi]
                float dth = a - ex[e].angle;
                if (dth >  pi) dth -= twoPi;
                if (dth < -pi) dth += twoPi;

                // the pluck point is pulled furthest; the rest of the string
                // follows in a soft straight-ish slope, exactly like a finger
                // lifting a string off its line
                const float u = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (dth) * ex[e].invWidth);
                dr += ex[e].k * (u * u * (3.0f - 2.0f * u));
            }

            // soft saturation instead of a hard clamp -- a clamp flattens the
            // crest and leaves a corner, which reads as a polygon rather than water
            constexpr float lim = 0.030f;
            const float shaped = lim * std::tanh (dr / lim);

            const float rr = radius * ((float) st::kStringR[i] + shaped);
            pts[2 * s]     = c.x + rr * ca[s];
            pts[2 * s + 1] = c.y + rr * sa[s];
        }

        // closed Catmull-Rom: smooth, water-like curve through every sector
        path.clear();
        path.startNewSubPath (pts[0], pts[1]);
        for (int s = 0; s < n; ++s)
        {
            const int i0 = ((s - 1 + n) % n) * 2;
            const int i1 = s * 2;
            const int i2 = ((s + 1) % n) * 2;
            const int i3 = ((s + 2) % n) * 2;

            const float c1x = pts[i1]     + (pts[i2] - pts[i0]) / 6.0f;
            const float c1y = pts[i1 + 1] + (pts[i2 + 1] - pts[i0 + 1]) / 6.0f;
            const float c2x = pts[i2]     - (pts[i3] - pts[i1]) / 6.0f;
            const float c2y = pts[i2 + 1] - (pts[i3 + 1] - pts[i1 + 1]) / 6.0f;

            path.cubicTo (c1x, c1y, c2x, c2y, pts[i2], pts[i2 + 1]);
        }
        path.closeSubPath();

        // one flat stroke: the struck string simply picks up the voice colour
        // for a moment, no halo, no second offset line
        const float fl = juce::jlimit (0.0f, 1.0f, frame.flash[(size_t) i]);
        juce::Colour col = stui::ink().withAlpha (0.72f);
        if (fl > 0.01f)
            col = col.interpolatedWith (stui::ball (frame.flashVoice[(size_t) i]), 0.20f * fl)
                     .withAlpha (0.72f + 0.22f * fl);

        g.setColour (col);
        const float sw = (stui::isTouch() ? 1.6f : 1.1f)
                       + (stui::isTouch() ? 1.0f : 0.9f) * fl;
        g.strokePath (path, juce::PathStrokeType (sw, juce::PathStrokeType::mitered,
                                                  juce::PathStrokeType::rounded));
    }
}

void StageView::paintBalls (juce::Graphics& g, juce::Point<float> c, float radius)
{
    const bool touch = stui::isTouch();
    const float k = radius / 358.0f;
    //  A fingertip cannot aim at a 9 pt disc. The visible ball is nearly a
    //  third larger on the tablet; the grab radius stays generous as well.
    const float br = touch ? juce::jmax (12.6f * k, 10.5f) : 9.2f * k;

    bool anySolo = false;
    for (int i = 0; i < frame.voiceCount; ++i)
        if (frame.balls[(size_t) i].solo && ! frame.balls[(size_t) i].mute)
            anySolo = true;

    for (int i = 0; i < frame.voiceCount; ++i)
    {
        const auto& f = frame.balls[(size_t) i];
        if (! f.active) continue;

        float alpha = 1.0f;
        if (f.mute) alpha = 0.28f;
        else if (anySolo && ! f.solo) alpha = 0.22f;

        const auto col = stui::ball (i);
        const float px = c.x + f.x / (float) st::kBoundaryR * radius;
        const float py = c.y + f.y / (float) st::kBoundaryR * radius;
        const float brad = br * (1.0f + 0.20f * juce::jlimit (0.0f, 1.0f, f.pulse));

        // flat: one solid disc per voice, no trail, no glow, no specular dot
        g.setColour (col.withAlpha (alpha));
        g.fillEllipse (px - brad, py - brad, brad * 2.0f, brad * 2.0f);
    }
}

void StageView::paintChordPlate (juce::Graphics& g)
{
    const float pw    = plateRect.getWidth();
    const float unit  = juce::jmin (pw / 178.0f, plateRect.getHeight() / 300.0f);
    const int   x0    = (int) plateRect.getX() + (int) (18.0f * unit);
    const int   y0    = (int) plateRect.getY() + (int) (16.0f * unit);

    stui::drawCaps (g, "CHORD", { x0, y0, (int) (150 * unit), (int) (15 * unit) }, stui::ink3(),
                    juce::Justification::centredLeft, 10.0f * unit, 0.20f);

    const auto nameRect = juce::Rectangle<int> (x0 - 2, y0 + (int) (14 * unit),
                                                (int) (170 * unit), (int) (56 * unit));

    // cross-fade: the old symbol slides up and out, the new one rises in
    const auto chordFont = stui::serif (42.0f * unit);
    const float f = juce::jlimit (0.0f, 1.0f, chordFade);

    if (f < 1.0f && chordPrev.isNotEmpty() && chordPrev != chordNow)
    {
        stui::drawSnappedLine (g, chordPrev, chordFont, stui::ink().withAlpha (1.0f - f),
                               nameRect.translated (0, (int) (-8.0f * f)).toFloat(),
                               juce::Justification::centredLeft);
    }

    stui::drawSnappedLine (g, chordNow, chordFont,
                           stui::ink().withAlpha (0.25f + 0.75f * f),
                           nameRect.translated (0, (int) (10.0f * (1.0f - f))).toFloat(),
                           juce::Justification::centredLeft);

    const int step = juce::jlimit (0, 3, frame.chordStep);
    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<float> dot ((float) x0 + 2.0f * unit + 20.0f * unit * (float) i,
                                          (float) y0 + 80.0f * unit, 6.0f * unit, 6.0f * unit);
        if (i == step) { g.setColour (stui::ink()); g.fillRect (dot); }
        else           { g.setColour (stui::hair()); g.drawRect (dot, 1.0f); }
    }

    stui::drawCaps (g, "STRINGS", { x0, y0 + (int) (102 * unit), (int) (150 * unit), (int) (13 * unit) },
                    stui::ink3(), juce::Justification::centredLeft, 9.2f * unit, 0.18f);

    const int stepH = (int) std::round (25.0f * unit);
    for (int i = 0; i < st::kNumStrings; ++i)
    {
        const int y = y0 + (int) (122 * unit) + i * stepH;
        g.setColour (stui::ink3());
        stui::drawSnappedLine (g, juce::String (st::kNumStrings - i), stui::mono (9.6f * unit),
                               stui::ink3(), juce::Rectangle<float> ((float) x0 - 6.0f, (float) y, 14.0f, 18.0f),
                               juce::Justification::centredRight);

        const float fl = juce::jlimit (0.0f, 1.0f, frame.flash[(size_t) i]);
        const auto noteCol = fl > 0.06f ? stui::ball (frame.flashVoice[(size_t) i]).withAlpha (0.55f + 0.45f * fl)
                                        : stui::ink().withAlpha (0.85f);
        stui::drawSnappedLine (g, juce::MidiMessage::getMidiNoteName (frame.pitch[(size_t) i], true, true, 4),
                               stui::mono (15.0f * unit), noteCol,
                               juce::Rectangle<float> ((float) x0 + 24.0f * unit, (float) y,
                                                       70.0f * unit, 18.0f),
                               juce::Justification::centredLeft);
    }
}

void StageView::paint (juce::Graphics& g)
{
    grab();

    auto b = getLocalBounds().toFloat();
    g.setColour (stui::paper());
    g.fillRect (b);

    cx = b.getCentreX();
    cy = b.getCentreY();
    radius = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 10.0f;

    //  The plate is sized from the disc, not from a constant: the same editor
    //  runs on an iPad mini and a 13" Pro. A fixed 178 x 288 sheet would cover
    //  half the strings once the disc is small.
    //  Keeping this branch-free is what preserves the iPad sheet's look.
    const float pw = juce::jlimit (132.0f, 196.0f, radius * 0.55f);
    const float ph = juce::jlimit (198.0f, 300.0f, radius * 0.94f);
    plateRect = { cx - radius * 0.86f, cy - ph * 0.5f, pw, ph };

    // hub
    g.setColour (stui::card());
    g.fillEllipse (cx - radius * 0.052f, cy - radius * 0.052f, radius * 0.104f, radius * 0.104f);
    g.setColour (stui::hair());
    g.drawEllipse (cx - radius * 0.052f, cy - radius * 0.052f, radius * 0.104f, radius * 0.104f, 1.0f);
    g.setColour (stui::ink3());
    g.fillEllipse (cx - 1.1f, cy - 1.1f, 2.2f, 2.2f);

    paintStrings (g, { cx, cy }, radius);

    // rim
    g.setColour (stui::ink());
    g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f,
                   stui::touchScale() > 1.0f ? 6.0f : 7.0f);

    //  The chord plate belongs on the instrument: it is the reading of the
    //  strings the ball is crossing, so it sits on the plate on iPad too, as
    //  it does on the desktop sheet. It is painted before the balls so the
    //  balls stay on top, and the paper ground keeps the strings off the type.
    {
        g.setColour (stui::card());
        g.fillRect (plateRect);
        g.setColour (stui::hair());
        g.drawRect (plateRect, 1.0f);

        paintChordPlate (g);
    }

    paintBalls (g, { cx, cy }, radius);

    //  A finger needs to know it landed. The halo is drawn last so it sits
    //  above the plate, and it is deliberately thin: this instrument is about
    //  the strings, not about the cursor.
    if (touching)
    {
        const float hr = juce::jmax (26.0f, radius * 0.055f);
        g.setColour (stui::ink().withAlpha (0.55f));
        g.drawEllipse (touchPt.x - hr, touchPt.y - hr, hr * 2.0f, hr * 2.0f, 1.2f);
        g.setColour (stui::ink3().withAlpha (0.30f));
        g.drawEllipse (touchPt.x - hr * 0.45f, touchPt.y - hr * 0.45f,
                       hr * 0.9f, hr * 0.9f, 1.0f);
    }
}

//==============================================================================
//  Touch play
//
//  The plate is a real surface here: a finger on a string plucks it, a finger
//  on a ball drags it. Both answer at once -- no quantise, no waiting for the
//  transport. This is the difference between a port and an iPad instrument.
//==============================================================================
StageView::Hit StageView::hitTest (juce::Point<float> local) const
{
    auto b = getLocalBounds().toFloat();
    const float rad = juce::jmax (1.0f, juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 10.0f);
    const float ccy = b.getCentreY();
    const float ccx = b.getCentreX();

    Hit h;
    h.n = { (local.x - ccx) / rad, (local.y - ccy) / rad };
    h.r = std::sqrt (h.n.x * h.n.x + h.n.y * h.n.y);
    h.angle = std::atan2 (h.n.y, h.n.x);
    h.inside = h.r <= 1.02f;
    return h;
}

int StageView::ballUnder (const Hit& h) const
{
    if (! h.inside) return -1;

    const juce::SpinLock::ScopedTryLockType sl (proc.world.lock);
    if (! sl.isLocked()) return -1;

    //  A ball is ~2 % of the plate across; a fingertip is far wider than that.
    //  The grab radius is deliberately generous, otherwise the gesture is a
    //  test of aim rather than an instrument.
    float best = 0.115f;
    int   found = -1;
    for (int i = 1; i < proc.world.voiceCount; ++i)
    {
        const auto& b = proc.world.balls[(size_t) i];
        if (! b.active || b.chordVoice) continue;
        const float dx = (float) b.x - h.n.x, dy = (float) b.y - h.n.y;
        const float d = std::sqrt (dx * dx + dy * dy);
        if (d < best) { best = d; found = i; }
    }
    return found;
}

int StageView::voiceNearest (float angle) const
{
    const juce::SpinLock::ScopedTryLockType sl (proc.world.lock);
    if (! sl.isLocked()) return 1;

    int   found = 1;
    float best = 1.0e9f;
    for (int i = 1; i < proc.world.voiceCount; ++i)
    {
        const auto& b = proc.world.balls[(size_t) i];
        if (! b.active || b.chordVoice) continue;
        float d = std::atan2 ((float) b.y, (float) b.x) - angle;
        while (d >  juce::MathConstants<float>::pi) d -= juce::MathConstants<float>::twoPi;
        while (d < -juce::MathConstants<float>::pi) d += juce::MathConstants<float>::twoPi;
        if (std::abs (d) < best) { best = std::abs (d); found = i; }
    }
    return found;
}

void StageView::pluckAt (const Hit& h)
{
    if (! h.inside) return;

    //  Nearest string, and how far the finger is from it: dead on the line is
    //  a full pluck, a finger's width away is a light one. Anything further
    //  than that still speaks, quietly -- aiming at six thin rings with a
    //  fingertip is not a reasonable thing to ask.
    int   idx  = 0;
    float best = 1.0e9f;
    for (int k = 0; k < st::kNumStrings; ++k)
    {
        const float d = (float) std::abs ((double) h.r - (double) st::kStringR[k]);
        if (d < best) { best = d; idx = k; }
    }

    const float near = juce::jlimit (0.0f, 1.0f, 1.0f - best / 0.16f);
    const float amp  = 0.30f + 0.42f * near;

    proc.world.requestPluck (idx, h.angle, amp, voiceNearest (h.angle));
    lastPluckString = idx;
}

void StageView::mouseDown (const juce::MouseEvent& e)
{
    //  One finger only. A second contact is ignored instead of being treated
    //  as a fresh pluck or a new ball grab -- the instrument has a single
    //  gesture at a time and never asks for a pinch or a two-finger trick.
    if (touching) return;

    touching = true;
    touchPt  = e.position;
    dragFrom = e.position;
    dragTime = juce::Time::getMillisecondCounterHiRes() * 0.001;

    const auto h = hitTest (e.position);
    dragVoice = ballUnder (h);

    if (dragVoice < 0 && h.inside)
        pluckAt (h);

    repaint();
}

void StageView::mouseDrag (const juce::MouseEvent& e)
{
    touchPt = e.position;
    const auto h = hitTest (e.position);

    if (dragVoice >= 0)
    {
        proc.world.moveBallTo (dragVoice, h.n.x, h.n.y);
    }
    else if (h.inside)
    {
        //  Sliding across the plate plays it like a glissando. A pluck fires
        //  only when the finger reaches a string it was not already on, so a
        //  drag does not machine-gun one ring.
        int idx = 0;
        float best = 1.0e9f;
        for (int k = 0; k < st::kNumStrings; ++k)
        {
            const float d = std::abs (h.r - st::kStringR[k]);
            if (d < best) { best = d; idx = k; }
        }
        if (best < 0.055f && idx != lastPluckString)
            pluckAt (h);
    }

    repaint();
}

void StageView::mouseUp (const juce::MouseEvent& e)
{
    if (dragVoice >= 0)
    {
        const auto h = hitTest (e.position);
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const double dt  = juce::jmax (0.008, now - dragTime);

        const float vx = (h.n.x - hitTest (dragFrom).n.x) / (float) dt;
        const float vy = (h.n.y - hitTest (dragFrom).n.y) / (float) dt;
        proc.world.aimBall (dragVoice, vx, vy);

        dragVoice = -1;
    }

    touching = false;
    lastPluckString = -1;
    repaint();
}

void StageView::mouseDoubleClick (const juce::MouseEvent& e)
{
    //  Two quick taps on the hub toggle the compact layout's enlarged disc.
    //  Each tap still plucks as usual (mouseDown already did that), so the
    //  instrument never feels unresponsive; the double-tap just adds a layer.
    //  On tablet no handler is assigned, so this is a harmless no-op.
    if (! onHubDoubleClick) return;
    const auto h = hitTest (e.position);
    if (h.inside && h.r < 0.16f) onHubDoubleClick();
}

//==============================================================================
VoiceCard::VoiceCard (StringTheoryModel& p, int voiceIndex)
    : proc (p), index (voiceIndex)
{
    juce::StringArray octs { "-2", "-1", "0", "+1", "+2" };
    octaveBox.setItems (octs, {}, 2);
    octaveBox.setInlineCaption (true);

    juce::StringArray chans;
    for (int c = 1; c <= 16; ++c) chans.add (juce::String (c).paddedLeft ('0', 2));
    channelBox.setItems (chans, {}, 0);
    channelBox.setInlineCaption (true);

    // one patch per voice -- the menu keeps the LOW / MID / HIGH families so a
    // colour is still found the way a patch library is browsed. Each name
    // carries its length (S / M / L) so "short pluck" and "long drone" can be
    // told apart before it is selected.
    juce::StringArray patches;
    for (int i = 0; i < st::timbreCount(); ++i)
        patches.add (juce::String (st::timbreAt (i).name) + " · " + st::timbreDurTag (i));
    timbreBox.setItems (patches, {}, 0);
    timbreBox.setInlineCaption (true);
    timbreBox.groupOf = [] (int i) { return juce::String (st::timbreFamily (i)); };

    delButton.setGlyph (MiniButton::Glyph::cross);
    muteButton.setCompact (true);
    soloButton.setCompact (true);

    rateStrip.setTicks ({ "1/1", "1/2", "1/4", "1/8", "1/16" });
    rateStrip.setFramed (false);
    probStrip.setFramed (false);
    volStrip.setFramed (false);

    addAndMakeVisible (timbreBox);
    addAndMakeVisible (octaveBox);
    addAndMakeVisible (channelBox);
    addAndMakeVisible (rateStrip);
    addAndMakeVisible (randButton);
    addAndMakeVisible (probStrip);
    addAndMakeVisible (volStrip);
    addAndMakeVisible (chordButton);
    addAndMakeVisible (muteButton);
    addAndMakeVisible (soloButton);
    addAndMakeVisible (delButton);

    timbreBox.onChange = [this] { proc.setVoiceTimbre (index, timbreBox.getSelectedIndex()); };
    octaveBox.onChange = [this] { proc.setVoiceOctave (index, octaveBox.getSelectedIndex() - 2); };
    channelBox.onChange = [this] { proc.setVoiceChannel (index, channelBox.getSelectedIndex() + 1); };
    rateStrip.onChange = [this] (double v) { proc.setVoiceRate (index, (int) std::lround (v)); };
    randButton.onClick = [this]
    {
        proc.setVoiceRandomRate (index, randButton.isOn());
    };
    probStrip.onChange  = [this] (double v) { proc.setVoiceRand (index, v / 100.0); };
    volStrip.onChange   = [this] (double v) { proc.setVoiceGain (index, v / 100.0); };
    chordButton.onClick = [this] { proc.setVoiceFollow (index, chordButton.isOn()); };
    muteButton.onClick  = [this] { proc.setVoiceMute (index, muteButton.isOn()); };
    soloButton.onClick  = [this] { proc.setVoiceSolo (index, soloButton.isOn()); };
    delButton.onClick   = [this] { if (! chordVoice && onDelete) onDelete (index); };

    // ---- the fixed chord voice (always voice 1) -----------------------------
    //  It has no ball, so there is no probability of a string being missed and
    //  no follow switch to turn off: it always walks the progression. What it
    //  keeps is ROLL -- the rate strip re-labelled, because for this voice the
    //  division says how often the whole chord is struck, not how fast a ball
    //  travels. The controls it gives up make room for a read-out of the chord
    //  it is sounding right now.
    chordVoice = st::StrumWorld::isChordVoice (voiceIndex);
    if (chordVoice)
    {
        probStrip.setVisible (false);
        randButton.setVisible (false);      // a roll is always on the division
        chordButton.setVisible (false);
        delButton.setVisible (false);

        rateStrip.setCaption ("ROLL");

        // print something on the very first frame, before the timer has run
        chordShown = proc.world.currentChordText();
    }
}

void VoiceCard::refresh()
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

void VoiceCard::resized()
{
    auto b = getLocalBounds();
    b.removeFromLeft (12);
    b.removeFromRight (12);
    b.removeFromTop (6);

    //  Landscape cards are a little taller than portrait's 96 pt. Spend the
    //  extra height on the three bands instead of leaving a dead strip at the
    //  foot. Both layouts use the same 2-column card width, so the narrow-card
    //  band layout applies to each and no type size is squeezed.
    const bool wide = getWidth() > 560;
    const int extra = juce::jmax (0, getHeight() - 96);
    const int bandA = 26 + extra / 3;
    const int bandB = 26 + (extra - extra / 3) / 2;
    const int bandC = getHeight() - 6 - bandA - bandB - 8;

    // band A -- identity + patch. The patch is the headline of a voice now, so
    // it gets the full remaining width instead of a caption in a global row
    auto a = b.removeFromTop (bandA);
    //  "V1" is painted, not a control. The chord voice needs room for a second
    //  word beside it -- a card that never draws a ball has to say what it is.
    a.removeFromLeft (chordVoice ? 62 : 22);
    a.removeFromLeft (8);
    timbreBox.setBounds (a);

    b.removeFromTop (4);

    // band B -- the three performance strips, stacked so every track keeps a
    // usable length. 26 px is the narrowest height at which ParamStrip still
    // prints its caption on a line of its own.
    auto s = b.removeFromTop (bandB);
    constexpr int gap = 12;
    const int w = s.getWidth();
    // the rate cell shares its slot with the R toggle: random-rate arming sits
    // right next to the division it re-rolls
    if (chordVoice)
    {
        //  Three cells: ROLL, level, and what the voice is playing. ROLL takes
        //  a little less width than RATE does on a ball card -- this strip has
        //  five stops, not a track to scrub -- which leaves the chord read-out
        //  enough room for an extended symbol.
        auto rollCell = s.removeFromLeft (w * 30 / 100);
        rateStrip.setBounds (rollCell);
        s.removeFromLeft (gap);
        volStrip.setBounds (s.removeFromLeft (w * 25 / 100));
        s.removeFromLeft (gap);
        chordCell = s;
    }
    else
    {
        auto rateCell = s.removeFromLeft (w * 33 / 100);
        rateStrip.setBounds (rateCell.removeFromLeft (rateCell.getWidth() - 22));
        rateCell.removeFromLeft (4);
        randButton.setBounds (rateCell.removeFromLeft (18));
        s.removeFromLeft (gap);
        const auto mid = s.removeFromLeft (w * 33 / 100);
        probStrip.setBounds (mid);
        s.removeFromLeft (gap);
        volStrip.setBounds (s);
    }

    b.removeFromTop (4);

    // band C -- plumbing: register, channel, chord follow, mute / solo / delete
    auto c = b.removeFromTop (bandC);
    octaveBox.setBounds (c.removeFromLeft (wide ? 104 : 88));
    c.removeFromLeft (8);
    channelBox.setBounds (c.removeFromLeft (wide ? 150 : 112));
    c.removeFromLeft (8);

    if (chordVoice)
    {
        // no delete, no follow switch: mute / solo anchor the right edge so the
        // band does not read as a row that ran out of controls
        soloButton.setBounds (c.removeFromRight (20));
        c.removeFromRight (6);
        muteButton.setBounds (c.removeFromRight (20));
        return;
    }

    chordButton.setBounds (c.removeFromLeft (wide ? 72 : 46));
    c.removeFromLeft (8);

    //  On a full-width card the three status buttons belong at the far edge,
    //  not bunched against CHORD with 300 pt of empty paper after them.
    if (wide)
    {
        //  Strip from the right edge in reverse reading order so the row reads
        //  M - S - X left to right, with the destructive action last.
        delButton.setBounds (c.removeFromRight (20));
        c.removeFromRight (6);
        soloButton.setBounds (c.removeFromRight (20));
        c.removeFromRight (6);
        muteButton.setBounds (c.removeFromRight (20));
        return;
    }

    muteButton.setBounds (c.removeFromLeft (20));
    c.removeFromLeft (6);
    soloButton.setBounds (c.removeFromLeft (20));
    c.removeFromLeft (6);
    delButton.setBounds (c.removeFromLeft (20));
}

void VoiceCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (stui::card());
    g.fillRect (b);

    // a whisper of the voice colour: card, spine and ball read as one object
    g.setColour (stui::ball (index).withAlpha (0.030f));
    g.fillRect (b);

    g.setColour (hover ? stui::ink3() : stui::hair());
    g.drawRect (b, 1.0f);

    // identity bar
    g.setColour (stui::ball (index));
    g.fillRect (juce::Rectangle<float> (1.0f, 1.0f, 4.0f, b.getHeight() - 2.0f));

    // hairline dividers keep RATE / PROB / VOL from reading as one long row
    {
        g.setColour (stui::hair());
        if (chordVoice)
        {
            const auto volCell = volStrip.getBounds();
            g.drawVerticalLine (volCell.getX() - 6, (float) volCell.getY() - 1.0f,
                                (float) volCell.getBottom() - 1.0f);
            g.drawVerticalLine (chordCell.getX() - 6, (float) chordCell.getY() - 1.0f,
                                (float) chordCell.getBottom() - 1.0f);
        }
        else
        {
            const auto firstCell = probStrip.getBounds();
            const auto volCell   = volStrip.getBounds();
            for (const auto* r : { &firstCell, &volCell })
                g.drawVerticalLine (r->getX() - 6, (float) r->getY() - 1.0f, (float) r->getBottom() - 1.0f);
        }
    }

    g.setColour (stui::ink().withAlpha (0.85f));
    g.setFont (stui::capsFont (11.0f, 0.08f, true));
    g.drawText ("V" + juce::String (index + 1), 13, 6, 22, 26, juce::Justification::centredLeft, false);

    if (chordVoice)
    {
        //  Name the part, not just the voice. V1 is the fixed chord voice --
        //  the harmonic floor -- and a ball-less card would otherwise read as
        //  a voice that failed to start.
        g.setColour (stui::ball (index));
        g.setFont (stui::capsFont (9.0f, 0.14f, true));
        g.drawText ("CHORD", 35, 6, 42, 26, juce::Justification::centredLeft, false);
    }

    // the chord voice prints the chord it is sounding where the other cards
    // carry their probability slider -- it is the one thing this voice *is*
    if (chordVoice && ! chordCell.isEmpty())
    {
        auto cell = chordCell;
        auto top = cell.removeFromTop (juce::jmax (10, cell.getHeight() - 16));
        stui::drawCaps (g, "PLAYING", top, stui::ink3(), juce::Justification::centredLeft, 8.0f, 0.15f);
        g.setColour (stui::ink());
        g.setFont (stui::serif (14.0f));
        g.drawText (chordShown, cell, juce::Justification::centredLeft, false);
    }
}

void VoiceCard::mouseEnter (const juce::MouseEvent&) { hover = true;  repaint(); }
void VoiceCard::mouseExit  (const juce::MouseEvent&) { hover = false; repaint(); }

//==============================================================================
#if ST_HAS_DESKTOP_EDITOR
#include <juce_audio_devices/juce_audio_devices.h>

StringTheoryEditor::StringTheoryEditor (StringTheoryModel& p)
    : juce::AudioProcessorEditor (static_cast<juce::AudioProcessor*> (p.pluginWrapper)), proc (p), stage (p)
{
    stui::setTouchScale (1.0f);   // desktop keeps the pointer-size type

    setLookAndFeel (&plateLaf());
    //  Hosts show a resize grip and we keep the canvas at one uniform scale.
    //  The constrainer locks the aspect ratio so a drag can never distort the
    //  dial; updateConstrainer() refreshes it whenever the layout changes.
    setResizable (true, true);
    setWantsKeyboardFocus (true);
    updateConstrainer();

    addAndMakeVisible (content);
    content.addAndMakeVisible (stage);
    content.addAndMakeVisible (bpmBox);
    content.addAndMakeVisible (playButton);
    content.addAndMakeVisible (syncButton);
    content.addAndMakeVisible (progressionBox);
    content.addAndMakeVisible (paceBox);
    content.addAndMakeVisible (retuneButton);
    content.addAndMakeVisible (retuneBarsBox);
    content.addAndMakeVisible (tensionStrip);
    content.addAndMakeVisible (reverbStrip);
    content.addAndMakeVisible (delayStrip);
    content.addAndMakeVisible (fbStrip);
    content.addAndMakeVisible (outStrip);
    content.addAndMakeVisible (divStrip);
    content.addAndMakeVisible (internalButton);
    content.addAndMakeVisible (midiOutBox);
    content.addAndMakeVisible (zoomBox);
    content.addAndMakeVisible (fullButton);
    content.addAndMakeVisible (addButton);
    content.addAndMakeVisible (pageUpButton);
    content.addAndMakeVisible (pageDownButton);

    midiOutBox.setCaption ("MIDI OUT");
    midiOutBox.menuBuilder = [this] (juce::StringArray& items, juce::StringArray& ids, int& sel)
    {
        buildMidiMenu (items, ids, sel);
    };
    {
        juce::StringArray items, ids;
        int sel = 0;
        buildMidiMenu (items, ids, sel);
        midiOutBox.setItems (items, ids, sel);
    }

    // --- content -------------------------------------------------------------
    juce::StringArray progs;
    for (auto& pr : st::progressions()) progs.add (pr.label);
    progressionBox.setItems (progs, {}, juce::jlimit (0, progs.size() - 1, proc.world.progression.load()));
    progressionBox.groupOf = [] (int i)
    {
        const auto& p = st::progressions();
        if (! juce::isPositiveAndBelow (i, (int) p.size())) return juce::String();
        return juce::String (p[(size_t) i].family);
    };

    //  Zoom presets mirror the PC build: 75%-125% in 5% steps, with 100%
    //  restoring the native canvas. Arbitrary ratios (including the very small
    //  ones that suit a short DAW window) are still reachable by edge-dragging.
    zoomBox.setItems ({ "75%", "80%", "85%", "90%", "95%", "100%",
                        "105%", "110%", "115%", "120%", "125%" }, {}, 5);

    // RETUNE: re-deal the six chord tones across the strings. EVERY decides how
    // often the deal is repeated -- HOLD means only on the button.
    retuneBarsBox.setItems ({ "HOLD", "2 BAR", "4 BAR", "8 BAR", "16 BAR" }, {}, 0);
    retuneButton.setCompact (false);

    // PACE: harmonic rhythm -- how many bars a chord holds before the
    // progression steps on. HOLD freezes the chord; the bar clock (and with
    // it EVERY) keeps ticking either way.
    paceBox.setItems ({ "HOLD", "1 BAR", "2 BAR", "4 BAR", "8 BAR" }, {}, 1);

    divStrip.setTicks ({ "1/16", "1/8", "1/8 D", "1/4", "1/2" });
    tensionStrip.setDetent (50.0);

    playButton.setGlyph (MiniButton::Glyph::play);
    addButton.setGlyph (MiniButton::Glyph::plus);
    pageUpButton.setGlyph (MiniButton::Glyph::up);
    pageDownButton.setGlyph (MiniButton::Glyph::down);
    pageUpButton.setCompact (true);
    pageDownButton.setCompact (true);

    //  Row-grid alignment: the transport/effect rows mix buttons with framed
    //  boxes. Without flushFace the button plate inset 3 pt while ChoiceBox
    //  and ParamStrip draw to the exact bounds, so the row read as ragged --
    //  short boxes, uneven gaps. Flush plates share the neighbours' edges.
    playButton.setFlushFace (true);
    syncButton.setFlushFace (true);
    retuneButton.setFlushFace (true);
    internalButton.setFlushFace (true);   // SYNTH in the effects row
    fullButton.setFlushFace (true);       // LANDSCAPE beside MIDI OUT
    addButton.setFlushFace (true);
    pageUpButton.setFlushFace (true);
    pageDownButton.setFlushFace (true);

    //  One plain plate button swaps between the two fixed layouts. Its label
    //  always names the view you would get by clicking it: LANDSCAPE in the
    //  standard portrait window, PORTRAIT once the wide view is showing.
    fullButton.setCompact (true);
    fullButton.setOn (false);
    fullButton.setText ("LANDSCAPE");

    // --- callbacks -----------------------------------------------------------
    bpmBox.onChange = [this] (double v) { proc.world.bpm.store (v); };
    playButton.onClick = [this] { proc.setPlaying (! proc.isRunning()); refreshAll(); };
    syncButton.onClick = [this] { proc.world.synced.store (syncButton.isOn()); };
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
    internalButton.onClick = [this] { proc.world.internalSynth.store (internalButton.isOn()); };
    addButton.onClick = [this]
    {
        if (proc.voiceCount() < st::kMaxVoices)
        {
            proc.addVoice();
            rebuildPager();
            setPage ((proc.voiceCount() - 1) / perPage());
            repaint();
        }
    };
    pageUpButton.onClick   = [this] { setPage (page - 1); };
    pageDownButton.onClick = [this] { setPage (page + 1); };

    fullButton.onClick = [this] { setFullView (! landscape); };

    zoomBox.onChange = [this]
    {
        //  Percentages are measured against the native canvas, not the current
        //  window, so picking 75% always lands on the same size.
        static const double steps[] = { 0.75, 0.80, 0.85, 0.90, 0.95,
                                        1.00, 1.05, 1.10, 1.15, 1.20, 1.25 };
        const int i = juce::jlimit (0, 10, zoomBox.getSelectedIndex());
        const int designW = landscape ? stui::kLandW : 800;
        const int designH = landscape ? stui::kLandH + stui::kTopShift + stui::kLandBottomAdj
                                      : contentBottom() + stui::kTopShift;
        //  Widen the constrainer FIRST: a preset above the current limit would
        //  otherwise be clipped. updateConstrainer() must precede setSize().
        updateConstrainer();
        setSize (juce::roundToInt ((double) designW * steps[i]),
                 juce::roundToInt ((double) designH * steps[i]));
        repaint();
    };

    midiOutBox.onChange = [this]
    {
        proc.setMidiRoute (midiOutBox.getSelectedId());
    };

    // --- voice cards ---------------------------------------------------------
    for (int i = 0; i < st::kMaxVoices; ++i)
    {
        cards[(size_t) i] = std::make_unique<VoiceCard> (proc, i);
        auto* c = cards[(size_t) i].get();
        c->onDelete = [this] (int idx)
        {
            proc.removeVoice (idx);
            setPage (juce::jmin (page, juce::jmax (0, (proc.voiceCount() - 1) / perPage())));
            rebuildPager();
        };
        content.addAndMakeVisible (c);
        c->setVisible (false);
    }

    // --- initial values ------------------------------------------------------
    bpmBox.setValue (proc.world.bpm.load());
    syncButton.setOn (proc.world.synced.load());
    internalButton.setOn (proc.world.internalSynth.load());
    reverbStrip.setValue (proc.reverbMix.load() * 100.0);
    delayStrip.setValue (proc.delayMix.load() * 100.0);
    fbStrip.setValue (proc.delayFb.load() * 100.0);
    outStrip.setValue (proc.master.load() * 100.0);
    divStrip.setValue ((double) proc.delayDiv.load());
    tensionStrip.setValue (proc.world.tension.load() * 100.0);

    applyCanvasSize();
    rebuildPager();
    setPage (0);
    refreshAll();

    startTimerHz (60);
}

StringTheoryEditor::~StringTheoryEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int StringTheoryEditor::perPage() const
{
    return st::kVoicePage;   // portrait 3 rows x 2, landscape 2 cols x 3
}

int StringTheoryEditor::contentBottom() const
{
    //  Size the canvas for a FULL page, not the current page: paging to a
    //  two-card last page must not shrink the window.
    const int voices = juce::jmin (proc.voiceCount(), perPage());
    const int rows = juce::jmax (1, (voices + 1) / 2);
    return stui::kCardY + rows * (stui::kCardH + stui::kCardGapY)
           - stui::kCardGapY + stui::kCardBotPad;
}

void StringTheoryEditor::updateConstrainer()
{
    const int designH = landscape ? stui::kLandH + stui::kTopShift + stui::kLandBottomAdj
                                  : contentBottom() + stui::kTopShift;
    const int designW = landscape ? stui::kLandW : 800;

    if (auto* c = getConstrainer())
    {
        //  One scale for both axes: a drag can resize but never distort the dial.
        c->setFixedAspectRatio ((double) designW / (double) designH);
        c->setSizeLimits (designW / 3, designH / 3, designW * 2, designH * 2);
    }
}

void StringTheoryEditor::applyCanvasSize()
{
    const int designH = landscape ? stui::kLandH + stui::kTopShift + stui::kLandBottomAdj
                                  : contentBottom() + stui::kTopShift;
    const int designW = landscape ? stui::kLandW : 800;
    setSize (designW, designH);
    updateConstrainer();
}

void StringTheoryEditor::rebuildPager()
{
    const int voices = proc.voiceCount();
    const int pages = juce::jmax (1, (voices + perPage() - 1) / perPage());
    page = juce::jlimit (0, pages - 1, page);

    addButton.setEnabled (voices < st::kMaxVoices);

    //  Sample the scale BEFORE resized() re-measures it against the OLD window.
    //  Otherwise adding a voice shrinks the canvas scale first, and that
    //  smaller value is then used to size the taller window (the 92% jump).
    const float keepScale = canvasScale > 0.0f ? canvasScale : 1.0f;

    resized();
    if (! landscape)
    {
        const int wantH = juce::roundToInt ((float) (contentBottom() + stui::kTopShift) * keepScale);
        if (getHeight() != wantH)
        {
            updateConstrainer();
            setSize (juce::roundToInt (800.0f * keepScale), wantH);
        }
    }
    repaint();
}

void StringTheoryEditor::setPage (int p)
{
    const int voices = proc.voiceCount();
    const int pages = juce::jmax (1, (voices + perPage() - 1) / perPage());
    page = juce::jlimit (0, pages - 1, p);

    for (int i = 0; i < st::kMaxVoices; ++i)
    {
        const bool visible = (i >= page * perPage()) && (i < juce::jmin (voices, (page + 1) * perPage()));
        cards[(size_t) i]->setVisible (visible);
    }

    const bool multi = pages > 1;
    pageUpButton.setVisible (multi);
    pageDownButton.setVisible (multi);
    pageUpButton.setEnabled (page > 0);
    pageDownButton.setEnabled (page < pages - 1);

    pageFade = 0.0f;                     // cards fade in on the new page

    //  Same as rebuildPager(): capture before resized() touches canvasScale.
    const float keepScale = canvasScale > 0.0f ? canvasScale : 1.0f;

    resized();
    if (! landscape)
    {
        const int wantH = juce::roundToInt ((float) (contentBottom() + stui::kTopShift) * keepScale);
        if (getHeight() != wantH)
        {
            updateConstrainer();
            setSize (juce::roundToInt (800.0f * keepScale), wantH);
        }
    }
    repaint();
}

void StringTheoryEditor::refreshAll()
{
    const bool running = proc.isRunning();
    playButton.setActiveFace (running);
    playButton.setGlyph (running ? MiniButton::Glyph::stop : MiniButton::Glyph::play);
    playButton.setText (running ? "STOP" : "PLAY");

    bpmBox.setValue (proc.world.bpm.load());
    syncButton.setOn (proc.world.synced.load());
    internalButton.setOn (proc.world.internalSynth.load());
    tensionStrip.setValue (proc.world.tension.load() * 100.0);

    reverbStrip.setValue (proc.reverbMix.load() * 100.0);
    delayStrip.setValue (proc.delayMix.load() * 100.0);
    fbStrip.setValue (proc.delayFb.load() * 100.0);
    outStrip.setValue (proc.master.load() * 100.0);
    divStrip.setValue ((double) juce::jlimit (0, 4, proc.delayDiv.load()));
    progressionBox.setSelectedIndex (juce::jlimit (0, st::progressionCount() - 1, proc.world.progression.load()));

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

    {
        const uint32_t map = proc.world.stringMap.load();
        if (map != lastMapShown)
        {
            lastMapShown = map;
            stage.repaint();
        }
    }

    if (midiOutBox.getSelectedId() != proc.getMidiRoute())
    {
        juce::StringArray items, ids;
        int sel = 0;
        buildMidiMenu (items, ids, sel);
        midiOutBox.setItems (items, ids, sel);
    }

    for (int i = 0; i < st::kMaxVoices; ++i)
        if (cards[(size_t) i]->isVisible())
            cards[(size_t) i]->refresh();

    if (proc.voiceCount() != lastVoiceCount)
    {
        lastVoiceCount = proc.voiceCount();
        rebuildPager();
        setPage (page);
        repaint();
    }
}

void StringTheoryEditor::buildMidiMenu (juce::StringArray& items, juce::StringArray& ids, int& selected) const
{
    items.clear();
    ids.clear();

    items.add ("OFF");      ids.add ("OFF");
    items.add ("HOST BUS"); ids.add ("HOST");

    proc.enumerateMidiPorts (items, ids);

    selected = juce::jmax (0, ids.indexOf (proc.getMidiRoute()));
}

void StringTheoryEditor::timerCallback()
{
    ++tick;
    proc.flushMidi();

    const bool stageLive = stage.tick (1.0 / 60.0);

    if (pageFade < 1.0f)
    {
        pageFade = juce::jmin (1.0f, pageFade + 1.0f / 60.0f / kFadeTime);
        for (auto& c : cards)
            c->setAlpha (0.35f + 0.65f * pageFade);
    }

    if (tick % 6 == 0) refreshAll();

    // a parked stage costs nothing: no plucks to draw, no repaint
    if (stageLive) stage.repaint();
}

bool StringTheoryEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        proc.setPlaying (! proc.isRunning());
        refreshAll();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && landscape)
    {
        setFullView (false);
        return true;
    }
    return false;
}

void StringTheoryEditor::setFullView (bool on)
{
    if (landscape == on) return;

    //  Anchor the first visible voice, then re-deal for the new layout so no
    //  voice vanishes when the two layouts have different page capacities.
    const int anchor = page * perPage();

    landscape = on;
    fullButton.setOn (on);
    fullButton.setText (on ? "PORTRAIT" : "LANDSCAPE");

    //  Two fixed canvases, no system full-screen. In a DAW the host owns the
    //  window, so asking it to go full-screen would hijack the DAW; we only
    //  resize this editor to the other layout, keeping the user's zoom.
    const float keepScale = canvasScale;
    const int newW = landscape ? stui::kLandW : 800;
    const int newH = landscape ? stui::kLandH + stui::kTopShift + stui::kLandBottomAdj
                               : contentBottom() + stui::kTopShift;
    updateConstrainer();
    setSize (juce::roundToInt ((float) newW * keepScale),
             juce::roundToInt ((float) newH * keepScale));

    setPage (anchor / perPage());
    repaint();
}

void StringTheoryEditor::paint (juce::Graphics& g)
{
    //  Publish the effective scale before anything measures type: children are
    //  painted after their parent, so every font factory sees the same scale.
    //  The canvas scale is folded in so snapFontSize() snaps to whole physical
    //  pixels at the ACTUAL drawn size -- otherwise a zoomed-out caption lands
    //  between pixels and reads soft.
    auto platform = 1.0f;
    if (auto* p = getPeer())
        platform = (float) p->getPlatformScaleFactor();
    stui::setUiScale (platform * canvasScale);

    g.fillAll (stui::paper());

    //  Paper fills the whole editor. The sheet is drawn in native canvas
    //  coordinates through the same transform the children use in resized(),
    //  so rules and title land exactly on the scaled controls. The extra
    //  translation matches the top inset baked into the content bounds.
    g.addTransform (juce::AffineTransform::translation (0.0f, (float) stui::kTopShift)
                        .followedBy (canvasTransform()));

    g.setColour (stui::ink());
    g.setFont (stui::serif (31.0f).withExtraKerningFactor (0.22f));
    g.drawText ("STRING THEORY", 30, 8, 460, 40, juce::Justification::centredLeft, false);

    stui::drawCaps (g, "STRUM ATMOSPHERE GENERATOR", { 31, 46, 380, 14 }, stui::ink3(),
                    juce::Justification::centredLeft, 9.0f, 0.26f);

    g.setColour (stui::hair());
    if (landscape)
    {
        g.fillRect (stui::kMargin, 66, stui::kLandW - 2 * stui::kMargin, 1);
        //  One sheet, one divider. The circle owns the left half; the tab and
        //  divider start at the same y so the two columns read as one grid.
        g.fillRect (stui::kLandRightX - 14, 84, 1, stui::kLandStage);

        //  Same rhythm as the right column: one gutter below the header row,
        //  with the rule under the caption and the cards one gutter below that.
        const int voicesY = 84 + 2 * (stui::kRowH + stui::kGutter);
        g.setColour (stui::hairSoft());
        g.fillRect (stui::kLandRightX, voicesY + 16, stui::kLandRightW, 1);
        stui::drawCaps (g, "VOICES  " + juce::String (proc.voiceCount()),
                        { stui::kLandRightX, voicesY, 300, 14 }, stui::ink3(),
                        juce::Justification::centredLeft, 9.4f, 0.18f);
    }
    else
    {
        g.fillRect (stui::kMargin, 66, stui::kContentW, 1);
        g.setColour (stui::hairSoft());
        g.fillRect (stui::kMargin, stui::kRuleY, stui::kContentW, 1);
        stui::drawCaps (g, "VOICES  " + juce::String (proc.voiceCount()),
                        { stui::kMargin, stui::kHeadY + 2, 200, 20 }, stui::ink3(),
                        juce::Justification::centredLeft, 9.4f, 0.18f);
    }
}

juce::AffineTransform StringTheoryEditor::canvasTransform() const
{
    //  Fit the fixed design canvas into the host window with ONE uniform
    //  scale, centred. JUCE applies the component transform to mouse hit-
    //  testing as well, so every control keeps working at any zoom.
    return juce::AffineTransform::scale (canvasScale)
                                .translated ((float) canvasX, (float) canvasY);
}

void StringTheoryEditor::resized()
{
    const int designW = landscape ? stui::kLandW : 800;
    const int innerH  = landscape ? stui::kLandH : contentBottom();
    const int designH = innerH + stui::kTopShift
                      + (landscape ? stui::kLandBottomAdj : 0);

    //  min() letterboxes when a host ignores the aspect-ratio constrainer.
    canvasScale = juce::jmin ((float) getWidth()  / (float) designW,
                              (float) getHeight() / (float) designH);
    canvasScale = juce::jmax (0.05f, canvasScale);
    const float scaledW = designW * canvasScale;
    const float scaledH = designH * canvasScale;
    canvasX = juce::roundToInt ((getWidth()  - scaledW) * 0.5f);
    canvasY = juce::roundToInt ((getHeight() - scaledH) * 0.5f);

    //  Children keep native design coordinates (already including the top
    //  inset); the component transform does the zoom and the centring.
    content.setBounds (0, stui::kTopShift, designW, innerH);
    content.setTransform (canvasTransform());

    if (landscape) layoutLandscape();
    else           layoutPortrait();

    //  Keep the zoom readout honest after a host-driven resize or a drag:
    //  show the actual scale, not the preset that was last picked.
    zoomBox.displayOf = [this] (const juce::String&)
    {
        return juce::String (juce::jmax (1, juce::roundToInt (canvasScale * 100.0f))) + "%";
    };
}

void StringTheoryEditor::layoutPortrait()
{
    const int M = stui::kMargin;
    const int W = stui::kContentW;

    stage.setBounds (M, stui::kStageY, W, stui::kStageH);

    bpmBox.setBounds (M, stui::kRow1Y, 60, stui::kRowH);
    playButton.setBounds (98, stui::kRow1Y, 56, stui::kRowH);
    syncButton.setBounds (162, stui::kRow1Y, 52, stui::kRowH);
    progressionBox.setBounds (222, stui::kRow1Y, 148, stui::kRowH);
    paceBox.setBounds (378, stui::kRow1Y, 80, stui::kRowH);
    retuneButton.setBounds (466, stui::kRow1Y, 80, stui::kRowH);
    retuneBarsBox.setBounds (554, stui::kRow1Y, 88, stui::kRowH);
    tensionStrip.setBounds (650, stui::kRow1Y, 120, stui::kRowH);

    int x = M;
    const int fxW[6] = { 116, 116, 116, 116, 116, 120 };
    juce::Component* fx[6] = { &reverbStrip, &delayStrip, &fbStrip, &divStrip, &outStrip, &internalButton };
    for (int i = 0; i < 6; ++i)
    {
        fx[i]->setBounds (x, stui::kRow2Y, fxW[i], stui::kRowH);
        x += fxW[i] + stui::kGutter;
    }

    const int cardW = 364, cardH = stui::kCardH, gapX = 12, gapY = stui::kCardGapY;
    if (cards[0] != nullptr)
    {
        for (int i = 0; i < st::kMaxVoices; ++i)
        {
            const int local = i % perPage();
            const int col = local % 2;
            const int row = local / 2;
            cards[(size_t) i]->setBounds (M + col * (cardW + gapX),
                                          stui::kCardY + row * (cardH + gapY), cardW, cardH);
        }
    }

    addButton.setBounds (M + W - 132, stui::kHeadY - 2, 132, 22);
    pageDownButton.setBounds (M + W - 132 - 12 - 22, stui::kHeadY - 1, 22, 20);
    pageUpButton.setBounds (M + W - 132 - 12 - 22 - 6 - 22, stui::kHeadY - 1, 22, 20);

    //  Header row: three boxes of one height, one gutter apart, right-aligned.
    const int hx = M + W;
    midiOutBox.setBounds (hx - 190, 10, 190, stui::kRowH + 2);
    zoomBox.setBounds (hx - 190 - 8 - 80, 10, 80, stui::kRowH + 2);
    fullButton.setBounds (hx - 190 - 8 - 80 - 8 - 108, 10, 108, stui::kRowH + 2);
}

void StringTheoryEditor::layoutLandscape()
{
    const int gap = stui::kGutter;
    const int rx  = stui::kLandRightX;
    const int rw  = stui::kLandRightW;
    const int right = rx + rw;

    //  Left column: one square stage, centred in its half so the gutters on
    //  either side of the divider match (28 pt margin / 28 pt to divider).
    stage.setBounds (stui::kLandStageX, 84, stui::kLandStage, stui::kLandStage);

    //  Header band: the two toggles sit on the same baseline as the title.
    //  Header row: three boxes of one height, one gutter apart, right-aligned.
    midiOutBox.setBounds (right - 190, 10, 190, stui::kRowH + 2);
    zoomBox.setBounds (right - 190 - gap - 80, 10, 80, stui::kRowH + 2);
    fullButton.setBounds (right - 190 - gap - 80 - gap - 108, 10, 108, stui::kRowH + 2);

    //  Right column, row 1: tempo / transport / harmony / tension. The widths
    //  plus seven 8 pt gutters fill the 770 pt column exactly.
    int x = rx;
    const int tw[8] = { 60, 56, 52, 180, 80, 80, 88, 118 };
    juce::Component* row1[8] = { &bpmBox, &playButton, &syncButton, &progressionBox,
                                 &paceBox, &retuneButton, &retuneBarsBox, &tensionStrip };
    for (int i = 0; i < 8; ++i)
    {
        row1[i]->setBounds (x, 84, tw[i], stui::kRowH);
        x += tw[i] + gap;
    }

    //  Row 2: six effects cells, evenly spread across the same column. The
    //  vertical gap matches the column gutter, so both rows read as one grid.
    x = rx;
    const int fw = (rw - 5 * gap) / 6;
    juce::Component* fx[6] = { &reverbStrip, &delayStrip, &fbStrip, &divStrip, &outStrip, &internalButton };
    const int row2Y = 84 + stui::kRowH + gap;
    for (int i = 0; i < 6; ++i)
    {
        fx[i]->setBounds (x, row2Y, fw, stui::kRowH);
        x += fw + gap;
    }

    //  Row 3: the voice-page controls share the VOICES header line. One gutter
    //  below row 2 keeps the whole right column on a single rhythm.
    const int headY = row2Y + stui::kRowH + gap;
    addButton.setBounds (right - 132, headY, 132, 24);
    pageDownButton.setBounds (right - 132 - 12 - 22, headY + 1, 22, 22);
    pageUpButton.setBounds (right - 132 - 12 - 22 - 6 - 22, headY + 1, 22, 22);

    //  Six voices in a 2 x 3 grid, same page size as portrait. The grid runs
    //  from under the VOICES rule down to the dial's bottom edge; the last row
    //  is empty when only four voices exist.
    if (cards[0] != nullptr)
    {
        const int voicesY = 84 + 2 * (stui::kRowH + stui::kGutter);   // 192
        const int cw = (rw - 12) / 2;                                  // 379
        for (int i = 0; i < st::kMaxVoices; ++i)
        {
            const int local = i % perPage();
            cards[(size_t) i]->setBounds (rx + (local % 2) * (cw + 12),
                                          voicesY + 59 + (local / 2) * (stui::kLandCardH + stui::kLandCardGap),
                                          cw, stui::kLandCardH);
        }
    }
}

#endif  // ST_HAS_DESKTOP_EDITOR
