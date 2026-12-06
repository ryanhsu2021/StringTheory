#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_processors/juce_audio_processors.h>

//  桌面编辑器（键盘操作、弹出菜单、可缩放）只在有指针的平台上存在；
//  触屏平台使用 PluginEditorIOS。
#ifndef ST_HAS_DESKTOP_EDITOR
 #define ST_HAS_DESKTOP_EDITOR (! JUCE_IOS)
#endif

#include <array>
#include <cmath>
#include <functional>

#include "StringTheoryModel.h"

//==============================================================================
//  Visual direction -- "scientific plate", flat edition
//
//  Flat ivory paper, graphite hairlines, one editorial serif for chord symbols
//  and letterspaced caps for every label. Everything sits on an 8 px grid with
//  30 px outer margins, so the page reads as a single sheet: header, plate,
//  transport, progression, effects, voices. The only saturated colour is the
//  six voice balls.
//==============================================================================
namespace stui
{
    inline juce::Colour paper()      { return juce::Colour (0xfff7f4ed); }
    inline juce::Colour paperShade() { return juce::Colour (0xfff1ece1); }
    inline juce::Colour card()       { return juce::Colour (0xfffbf9f4); }
    inline juce::Colour ink()        { return juce::Colour (0xff1d1c19); }
    inline juce::Colour ink2()       { return juce::Colour (0xff6a665d); }
    inline juce::Colour ink3()       { return juce::Colour (0xff9c968a); }
    inline juce::Colour hair()       { return juce::Colour (0xffd6cfc1); }
    inline juce::Colour hairSoft()   { return juce::Colour (0xffe6e0d4); }
    inline juce::Colour field()      { return juce::Colour (0xffefeadf); }

    inline juce::Colour ball (int i)
    {
        // Six voices, six inks: one hue family, matched lightness, no neon.
        // They are used for the balls, the voice-card spine and the string flash,
        // so they have to sit quietly on ivory and still be told apart at 9 px.
        //  The hues are spaced ~55-60 deg apart: the old teal sat only 24 deg
        //  from the verdigris, and the two balls looked like the same voice.
        static const juce::Colour c[6] =
        {
            juce::Colour (0xffc4165c),   // rose        ~340
            juce::Colour (0xff2a5ba8),   // indigo      ~216
            juce::Colour (0xffcc8a14),   // ochre       ~38
            juce::Colour (0xff11805a),   // verdigris   ~160
            juce::Colour (0xff74509e),   // violet      ~270
            juce::Colour (0xff4c8430),   // moss        ~95
        };
        return c[(size_t) (((i % 6) + 6) % 6)];
    }

    //----------------------------------------------------------------------
    //  High-DPI crispness -- sizes are snapped to whole physical pixels.
    //
    //  A plugin window is often handed a fractional scale (1.25 on a 125%
    //  display, 1.5 on 150%). At 9.8 x 1.5 = 14.7 device pixels the
    //  rasteriser cannot hint the glyphs and smears the stems: that is the
    //  soft type you see inside the VST while the standalone stays sharp.
    //  So every size below is inverted through the current scale, giving the
    //  logical size whose physical result is integral (14.7 -> 15 px -> 10.0).
    //
    //  The scale is published once per paint by the editor: free helpers
    //  such as drawCaps() have no component of their own to ask.
    //----------------------------------------------------------------------
    inline float& uiScaleRef()       { static float s = 1.0f; return s; }
    inline void   setUiScale (float s) { uiScaleRef() = juce::jmax (0.5f, s); }
    inline float  uiScale()          { return uiScaleRef(); }

    //----------------------------------------------------------------------
    //  Reading size for touch.
    //
    //  This UI was drawn for a pointer at 40 cm: 8-9.5 pt captions are sharp
    //  on a monitor and unreadable on a tablet held at arm's length. Rather
    //  than fork every number, one multiplier is applied to the small type in
    //  the iPad build. It fades out by 18 pt, so the wordmark and the chord
    //  symbol keep the proportions they were designed with -- only the labels
    //  a thumb has to read grow.
    //----------------------------------------------------------------------
    inline float& touchScaleRef()       { static float s = 1.0f; return s; }
    inline void   setTouchScale (float s) { touchScaleRef() = juce::jlimit (1.0f, 1.6f, s); }
    inline float  touchScale()          { return touchScaleRef(); }

    //  iPad 的阅读距离补偿（scale 1.3）同时也是触摸态标记：字号放大时，
    //  控件也按手指来画（大球、圆角、不缩的触控目标）。
    inline bool  isTouch()              { return touchScale() > 1.0f; }

    inline float touchAdjusted (float size)
    {
        const float ts = touchScale();
        if (ts <= 1.0f) return size;
        const float w = juce::jlimit (0.0f, 1.0f, (18.0f - size) / 6.0f);
        return size * (1.0f + (ts - 1.0f) * w);
    }

    //  A caption line has to grow with its type, or the taller glyphs sit on
    //  the track. Everything that reserves space for text goes through this.
    inline int touchGap (float logical)
    {
        return juce::jmax (1, (int) std::round (logical * juce::jmax (1.0f, touchScale() * 0.72f + 0.28f)));
    }

    inline float snapFontSize (float logicalSize, float scale)
    {
        if (scale <= 0.0f || logicalSize <= 0.0f)
            return logicalSize;

        const float physical = touchAdjusted (logicalSize) * scale;
        return juce::jmax (1.0f, std::round (physical) / scale);
    }

    //  A caption designed at 9 pt for a monitor is still 9 pt on a tablet
    //  unless the layout asks for more. touchAdjusted() alone takes 9 -> 11.7,
    //  which is legible but still reads as "small print" at arm's length.
    //  This second, tablet-only step lifts the original design size first;
    //  desktop is untouched because touchScale() is 1 there.
    inline float touchTextSize (float size)
    {
        return (touchScale() > 1.0f && size < 18.0f) ? size * 1.18f : size;
    }

    //  Family names are a platform detail; the letter shapes are the design.
    //  Georgia / Segoe UI / Consolas may not exist on a Linux device, and JUCE
    //  draws nothing at all when the family is missing -- so
    //  each platform names its closest equivalent here, and nothing else in the
    //  interface has to know which platform it is running on.
    #define ST_FONT_SANS  "Segoe UI"
    #define ST_FONT_SERIF "Georgia"
    #define ST_FONT_MONO  "Consolas"

    inline juce::Font sans (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::String (ST_FONT_SANS), snapFontSize (touchTextSize (h), uiScale()),
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    inline juce::Font serif (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::String (ST_FONT_SERIF), snapFontSize (touchTextSize (h), uiScale()),
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    inline juce::Font mono (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::String (ST_FONT_MONO), snapFontSize (touchTextSize (h), uiScale()),
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    //  Hierarchy: a caption is a caption. It must stay visibly smaller than
    //  the value it names -- enlarging label and value by the same amount is
    //  what turns a control into an undifferentiated block of text.
    inline juce::Font capsFont (float h, float tracking = 0.16f, bool bold = false)
    {
        const float role = touchScale() > 1.0f ? (bold ? 0.96f : 0.86f) : 1.0f;
        return sans (h * role, bold).withExtraKerningFactor (tracking);
    }

    //  JUCE 9 removed Font::getStringWidthFloat; measuring now lives on
    //  GlyphArrangement (or TextLayout). This keeps the call sites short.
    inline int textWidth (const juce::Font& f, const juce::String& s)
    {
        return (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, s));
    }

    // A glyph rasterised at a half-pixel offset is smeared across two device
    // pixels and reads soft however good the type is. Layout coordinates are
    // whole logical numbers, but odd ones land on .5 at 1.25 / 1.5 scaling, so
    // every text origin is pulled back onto the device grid before drawing.
    inline float snapToPixel (float logicalValue)
    {
        const auto s = uiScale();
        return std::round (logicalValue * s) / s;
    }

    //  Pixel-true text. JUCE lays glyphs out with fractional advances (kerning
    //  factor, tracking, justification), so every glyph after the first lands
    //  between device pixels and is smeared across two -- small tracked caps
    //  then read soft however good the type is. This lays the line out, pulls
    //  every glyph onto the device grid, and draws the run directly.
    inline void drawSnappedLine (juce::Graphics& g, const juce::String& text,
                                 const juce::Font& font, juce::Colour colour,
                                 juce::Rectangle<float> area, juce::Justification just)
    {
        if (text.isEmpty() || area.getWidth() <= 0.0f) return;
        juce::GlyphArrangement ga;
        ga.addLineOfText (font, text, 0.0f, 0.0f);
        const int n = ga.getNumGlyphs();
        if (n <= 0) return;
        const auto box = ga.getBoundingBox (0, n, true);
        if (box.isEmpty()) return;

        float x = area.getX();
        const auto hf = just.getOnlyHorizontalFlags();
        if (hf & juce::Justification::horizontallyCentred)
            x += (area.getWidth() - box.getWidth()) * 0.5f;
        else if (hf & juce::Justification::right)
            x += area.getWidth() - box.getWidth();

        //  single line: vertical flag decides how the ink box hangs in the band
        const auto vf = just.getOnlyVerticalFlags();
        float yTop = area.getY();
        if (vf & juce::Justification::verticallyCentred)
            yTop += (area.getHeight() - box.getHeight()) * 0.5f;
        else if (vf & juce::Justification::bottom)
            yTop += area.getHeight() - box.getHeight();

        const float dx = snapToPixel (x) - box.getX();
        const float dy = snapToPixel (yTop) - box.getY();

        g.setColour (colour);
        for (int i = 0; i < n; ++i)
        {
            auto& gl = ga.getGlyph (i);
            gl.moveBy (snapToPixel (gl.getLeft() + dx) - gl.getLeft(), dy);
            gl.draw (g);
        }
    }

    inline void drawCaps (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                          juce::Colour colour, juce::Justification just = juce::Justification::centredLeft,
                          float size = 8.4f, float tracking = 0.16f)
    {
        auto font = capsFont (size, tracking);

        //  A caption that does not fit shrinks its point size -- never its
        //  glyphs. Narrowed letters ("FEEDBACK" squeezed to 80 % width) read
        //  as a printing fault; the same word a half point smaller just fits.
        if (textWidth (font, text) > area.getWidth())
        {
            float h = size;
            for (; h > size - 1.5f; h -= 0.5f)
            {
                font = capsFont (h, tracking);
                if (textWidth (font, text) <= area.getWidth()) break;
            }
            if (textWidth (font, text) > area.getWidth())
            {
                g.setColour (colour);
                g.setFont (font);
                g.drawFittedText (text, area, just, 1, 1.0f);
                return;
            }
        }
        drawSnappedLine (g, text, font, colour, area.toFloat(), just);
    }

    // layout constants -- one grid for the whole page
    constexpr int kMargin   = 30;
    constexpr int kGutter   = 8;
    constexpr int kContentW = 740;

    //  One uniform margin on all four sides. The artwork itself used to start
    //  at y=8, so the whole sheet is nudged down by the difference to give the
    //  top the same breathing room as the left and right edges.
    constexpr int kEdge           = 30;
    constexpr int kTopShift       = kEdge - 8;   // artwork used to start at y=8
    constexpr int kLandBottomAdj  = kEdge - 16;  // landscape: dial used to end 16 pt short

    //  Vertical rhythm. Everything below the stage is positioned off these,
    //  so the page can be tightened in exactly one place. Text sizes are
    //  deliberately NOT derived from them: squeezing the page must never
    //  shrink the type.
    //
    //  The stage is square and as wide as the content column, so the dial's
    //  ring runs right out to the margin on all four sides -- the page reads
    //  as one circle with an equal gutter around it. The height that bought
    //  is taken out of the control strip below instead (tighter rows, three
    //  bands instead of four in each voice card).
    constexpr int kStageY   = 74;
    constexpr int kStageH   = 740;
    constexpr int kRowH     = 46;                   // one control row
    constexpr int kRow1Y    = 822;                  // tempo / chord / tension
    constexpr int kRow2Y    = kRow1Y + kRowH + kGutter;  // effects: same gap as the columns
    constexpr int kRuleY    = 932;                  // hairline + VOICES header
    constexpr int kHeadY    = 934;
    constexpr int kCardY    = 958;                  // first voice card
    constexpr int kCardH    = 96;
    constexpr int kCardGapY = 4;
    constexpr int kCardBotPad = kEdge;

    //  Landscape is the same sheet turned on its side: a square stage on the
    //  left, one control column on the right. Both views have a fixed size --
    //  no window scaling, no system full-screen. 1600 x 800 is wide enough for
    //  a 700 pt dial and a full column of four voice cards at native type size.
    constexpr int kLandW      = 1600;
    constexpr int kLandH      = 800;
    constexpr int kLandStage  = 700;
    constexpr int kLandStageX = 58;     // left inset: 28 pt margin + 28 pt to the divider
    constexpr int kLandRightX = 800;
    constexpr int kLandRightW = 770;
    //  Three rows of cards + two gaps end at y=784, the same line as the 700 pt
    //  stage bottom (84 + 700) -- the two columns share one bottom edge.
    //  2 columns x 3 rows = 6 voices, matching portrait.
    constexpr int kLandCardH  = 167;
    constexpr int kLandCardGap = 16;
}

//==============================================================================
//  A flat "choose from a list" control that matches the paper plate.
//==============================================================================
class ChoiceBox : public juce::Component
{
public:
    explicit ChoiceBox (juce::String captionText = {});

    void setItems (const juce::StringArray& newItems,
                   const juce::StringArray& newIds = {},
                   int selectedIndex = 0);
    void setSelectedIndex (int idx, bool notify = false);
    int  getSelectedIndex() const { return sel; }
    juce::String getSelectedId() const;
    void setCaption (const juce::String& c) { caption = c; repaint(); }

    // caption on the same line as the value instead of above it -- the only
    // way to get a labelled box into a card band that is 24-30 px tall
    void setInlineCaption (bool shouldInline) { inlineCaption = shouldInline; repaint(); }

    //  Short value-in-a-box controls (OCT, CH) on a touch screen: keep the
    //  inline caption but give back the padding a full-size picker needs.
    void setTouchCompact (bool c) { touchCompact = c; repaint(); }

    //  A row of controls can share one panel: the panel owns the ground and
    //  the dividers, the cells only draw their content.
    void setFrameDrawn (bool f) { frameDrawn = f; repaint(); }

    //  A picker sitting in a row of MiniButtons must show the same face size:
    //  buttons inset their plate, pickers draw to the edge. Inset only the
    //  frame; the hit target and the control's position never change.
    void setFaceInset (int i) { faceInset = i; repaint(); }

    // faint caps tag at the right edge (the patch family: LOW / MID / HIGH) --
    // it fills the long box with information instead of air
    void setTrailingText (const juce::String& t) { if (t == trailing) return; trailing = t; repaint(); }

    std::function<void()> onChange;
    // fills items / ids / selection right before the menu opens (MIDI devices
    // are enumerated on demand, never on a timer)
    std::function<void (juce::StringArray& items, juce::StringArray& ids, int& selected)> menuBuilder;
    // optional section header for entry i (chord families, timbre families)
    std::function<juce::String (int index)> groupOf;
    //  Display-only text transform. The menu keeps the full entry ("ENSEMBLE · L"
    //  vs "ENSEMBLE · S" must stay distinguishable where you choose), but the
    //  closed box shows the short form -- one name length per row, one type size.
    std::function<juce::String (const juce::String&)> displayOf;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::String caption, shown, trailing;
    juce::StringArray items, ids;
    int sel = 0;
    bool hover = false;
    bool inlineCaption = false;
    bool touchCompact = false;
    bool frameDrawn = true;
    int faceInset = 0;
};

//==============================================================================
//  Flat text / glyph button. Toggle buttons invert to a solid ink face.
//==============================================================================
class MiniButton : public juce::Component
{
public:
    enum class Glyph { none, play, stop, plus, up, down, cross };

    explicit MiniButton (juce::String text, bool isToggle = false);

    void setOn (bool shouldBeOn, bool notify = false);
    bool isOn() const { return on; }
    void setText (juce::String t) { label = std::move (t); repaint(); }
    void setGlyph (Glyph g) { glyph = g; repaint(); }
    void setCompact (bool c) { compact = c; repaint(); }
    void setActiveFace (bool solid) { solidFace = solid; repaint(); }

    //  Row-grid alignment. flushFace: the plate shares the exact outer bounds
    //  of the framed boxes beside it, instead of insetting a touch-slop margin.
    //  textTopInset: the caption band height of the row -- the button's glyph
    //  and label centre in the band BELOW that line, so every value and every
    //  button text in the row shares one baseline.
    void setFlushFace (bool f) { flushFace = f; repaint(); }
    void setTextTopInset (int px) { textTopInset = px; repaint(); }

    // a small dot in the corner: this button is on a timer, not just a click
    void setArmed (bool a) { if (armed == a) return; armed = a; repaint(); }

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String label;
    Glyph glyph = Glyph::none;
    bool toggle = false, on = false, hover = false, down = false;
    bool compact = false, solidFace = false, armed = false;
    bool flushFace = false;
    int textTopInset = 0;
};

//==============================================================================
//  Inline "LABEL ----o---- value" strip. Two-line when tall enough.
//==============================================================================
class ParamStrip : public juce::Component
{
public:
    ParamStrip (juce::String label, double lo, double hi, int decimals, juce::String suffix = {});
    void setValue (double v, bool notify = false);
    double getValue() const { return value; }
    void setCaption (const juce::String& c) { labelText = c; repaint(); }

    // stepped mode: the strip snaps to N stops and prints labels[i] instead of
    // a number (1/1 1/2 1/4 1/8 1/16, 1/16 1/8 1/8 D 1/4 1/2 ...)
    void setTicks (const juce::StringArray& labels);

    // centre-detent drawing: the fill grows out from `detent` instead of the
    // left end (TENSION reads left = slack, centre = normal, right = tight)
    void setDetent (double at);

    // framed = the strip owns its own 1 px cell border (page grid);
    // unframed = it lives inside a card and only draws label + track
    void setFramed (bool f) { framed = f; repaint(); }
    void setFrameDrawn (bool f) { frameDrawn = f; repaint(); }

    std::function<void (double)> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void applyX (int x);
    juce::String labelText, suffix;
    double lo = 0.0, hi = 1.0, value = 0.0;
    double detent = 0.0;
    bool hasDetent = false;
    int decimals = 0;
    bool hover = false;
    bool framed = true;
    bool frameDrawn = true;
    juce::StringArray tickLabels;
    juce::Rectangle<int> trackArea;
};

//==============================================================================
//  Caption + big number, vertical drag. Used for BPM.
//==============================================================================
class DragValue : public juce::Component
{
public:
    DragValue (juce::String caption, double lo, double hi, double step, int decimals);
    void setValue (double v, bool notify = false);
    double getValue() const { return value; }

    std::function<void (double)> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::String caption;
    double lo = 0, hi = 0, step = 1, value = 0;
    int decimals = 0;
    bool hover = false;
    double dragStart = 0;
    int dragY = 0;
};

//==============================================================================
//  The stage: rim, six vibrating strings, balls, chord plate.
//==============================================================================
class StageView : public juce::Component
{
public:
    explicit StageView (StringTheoryModel&);
    void paint (juce::Graphics&) override;

    //  Touch play. A finger either grabs a ball (and can throw it) or plucks
    //  the string it lands on. Both are message-thread gestures; the model
    //  serialises them against the audio thread itself.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    //  A double-click on the hub toggles the compact layout's enlarged disc.
    //  The editor owns the layout, so it supplies the handler; on tablet this
    //  is never assigned and a double-click simply plucks like any other tap.
    std::function<void()> onHubDoubleClick;

    // advances the little UI animations (chord cross-fade) and reports whether
    // the stage still has something to draw -- the editor only repaints when it
    // does, which is what keeps the idle CPU near zero
    bool tick (double dt);

private:
    struct FrameBall
    {
        bool active = false;
        bool mute = false, solo = false;
        float x = 0.0f, y = 0.0f;
        float pulse = 0.0f;
        float tx[st::BallState::kTrail] { };
        float ty[st::BallState::kTrail] { };
        int tc = 0, th = 0;
    };

    struct Frame
    {
        int voiceCount = 0;
        std::array<FrameBall, st::kMaxVoices> balls { };
        std::array<st::Ripple, st::kMaxRipples> ripples { };
        int   rippleCount = 0;
        float nowSec = 0.0f;
        std::array<float, st::kNumStrings> flash { };
        std::array<int, st::kNumStrings> flashVoice { };
        std::array<int, st::kNumStrings> pitch { };
        int chordStep = 0;
    };

    void grab();
    void paintStrings (juce::Graphics&, juce::Point<float> c, float radius);
    void paintBalls (juce::Graphics&, juce::Point<float> c, float radius);
    void paintChordPlate (juce::Graphics&);

    //  Shared by the three touch handlers: local point -> plate coordinates
    struct Hit
    {
        juce::Point<float> n;      // normalised, rim = 1
        float r = 0.0f;
        float angle = 0.0f;
        bool  inside = false;
    };
    Hit hitTest (juce::Point<float> local) const;
    void pluckAt (const Hit&);
    int  ballUnder (const Hit&) const;
    int  voiceNearest (float angle) const;

    StringTheoryModel& proc;
    Frame frame;
    float cx = 0.0f, cy = 0.0f, radius = 100.0f;
    juce::Rectangle<float> plateRect;

    // chord change animation
    juce::String chordNow, chordPrev;
    float  chordFade = 1.0f;      // 0 -> 1 after a chord change
    int    lastChordStep = -1;
    int    lastProgression = -1;

    // idle watchdog: counts frames in which the stage has nothing left to draw
    int   frozenTicks = 0;

    // ---- touch state ------------------------------------------------------
    bool  touching   = false;
    int   dragVoice  = -1;
    int   lastPluckString = -1;
    juce::Point<float> touchPt { };
    juce::Point<float> dragFrom { };
    double dragTime = 0.0;
};

//==============================================================================
//  One voice: its own patch, octave, MIDI channel, rate, humanize, level,
//  chord follow, mute / solo / delete. Three bands: colour, performance,
//  plumbing.
//==============================================================================
class VoiceCard : public juce::Component
{
public:
    VoiceCard (StringTheoryModel&, int voiceIndex);
    void refresh();

    std::function<void (int)> onDelete;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    StringTheoryModel& proc;
    int index = 0;

    //  Voice 1 is the fixed chord voice: no ball, it walks the progression and
    //  cannot be deleted. Its card trades PROB and the follow switch for a live
    //  read-out of the chord it is sounding, and its RATE strip is labelled
    //  ROLL because it says how often the chord is struck, not how fast a ball
    //  travels.
    bool chordVoice = false;
    juce::Rectangle<int> chordCell;
    juce::String chordShown;

    bool hover = false;
    float hoverAmt = 0.0f;

    ChoiceBox timbreBox { "TIMBRE" };          // this voice's own patch
    ChoiceBox octaveBox { "OCT" };
    ChoiceBox channelBox { "MIDI CH" };
    ParamStrip rateStrip { "RATE", 0, (double) (st::kNumRates - 1), 0 };
    //  R -- random rate. Armed, the voice re-rolls its own division every
    //  couple of beats, so the strum lurches slow -> fast -> slow on its own.
    MiniButton randButton { "R", true };
    //  PROB, not RAND: the control is a probability (chance a crossed string
    //  actually sounds), and PROB is the abbreviation a player already reads
    //  in a sequencer. It also matches RATE / VOL at four characters.
    ParamStrip probStrip { "PROB", 0, 100, 0, "%" };
    ParamStrip volStrip  { "VOL", 0, 100, 0, "%" };
    MiniButton chordButton { "CHORD", true };
    MiniButton muteButton { "M" , true };
    MiniButton soloButton { "S", true };
    MiniButton delButton { "" };
};

#if ST_HAS_DESKTOP_EDITOR
//==============================================================================
class StringTheoryEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit StringTheoryEditor (StringTheoryModel&);
    ~StringTheoryEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    //  The LANDSCAPE button and the offline layout preview both drive this.
    void setFullView (bool landscape);

private:
    void timerCallback() override;
    void refreshAll();
    void rebuildPager();
    void setPage (int p);
    int  perPage() const;               // 6 in both layouts: portrait 3x2, landscape 2x3
    void buildMidiMenu (juce::StringArray& items, juce::StringArray& ids, int& selected) const;
    int  contentBottom() const;
    void layoutPortrait();
    void layoutLandscape();
    void updateConstrainer();
    void applyCanvasSize();
    juce::AffineTransform canvasTransform() const;

    StringTheoryModel& proc;

    //  All controls live in one canvas at native size. Portrait and landscape
    //  are two fixed layouts; the button swaps between them. The host window
    //  may be dragged to any size -- the canvas is fitted into it with a
    //  single uniform scale, so controls keep their proportions and hitTests.
    juce::Component content;
    bool  landscape = false;
    float canvasScale = 1.0f;
    int   canvasX = 0, canvasY = 0;

    StageView stage;

    DragValue bpmBox { "BPM", 40, 180, 1, 0 };
    MiniButton playButton { "PLAY" };
    MiniButton syncButton { "SYNC", true };
    ChoiceBox progressionBox { "PROGRESSION" };
    ChoiceBox paceBox { "PACE" };           // harmonic rhythm: bars per chord
    MiniButton retuneButton { "RETUNE" };
    ChoiceBox retuneBarsBox  { "EVERY" };
    uint32_t  lastMapShown = 0xffffffffu;   // repaint the stage when the strings change hands
    ParamStrip tensionStrip { "TENSION", 0, 100, 0, "%" };

    ParamStrip reverbStrip { "REVERB", 0, 90, 0, "%" };
    ParamStrip delayStrip  { "DELAY", 0, 70, 0, "%" };
    ParamStrip fbStrip     { "FEEDBACK", 0, 80, 0, "%" };
    ParamStrip outStrip    { "OUT", 0, 100, 0, "%" };
    ParamStrip divStrip    { "DELAY DIV", 0, 4, 0 };
    MiniButton internalButton { "SYNTH", true };

    ChoiceBox midiOutBox;
    ChoiceBox zoomBox;
    MiniButton fullButton { "LANDSCAPE", true };
    MiniButton addButton { "ADD VOICE" };
    MiniButton pageUpButton { "" };
    MiniButton pageDownButton { "" };

    std::array<std::unique_ptr<VoiceCard>, st::kMaxVoices> cards;
    int page = 0;
    int tick = 0;
    int lastVoiceCount = -1;

    // page transition
    float pageFade = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StringTheoryEditor)
};
#endif

