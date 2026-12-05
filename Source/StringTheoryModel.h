#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <vector>

#include "StrumModel.h"

//==============================================================================
//  String Theory -- the model, without the plugin wrapper.
//
//  编辑器（iPad 版、桌面版）只跟这一层打交道。它持有 StrumWorld、
//  全局参数和声部设置，全部是纯 C++ 加 juce_core 的值类型（juce::String /
//  jlimit / SpinLock），不碰 juce_audio_processors、不碰任何 GUI。
//
//  这样做有两个直接好处：
//    1. 编辑器不再依赖 juce::AudioProcessor；
//    2. 「谁在跑音频」变成可替换的——VST3 宿主里是 StringTheoryProcessor，
//       界面代码不需要知道音频由谁驱动。
//
//  插件相关的部分（有声音才需要的东西）通过虚函数留了口子：
//  panicMidi / flushMidi / midiPorts / midiRouteChanged / voiceTimbreChanged。
//==============================================================================
class StringTheoryModel
{
public:
    StringTheoryModel() = default;
    virtual ~StringTheoryModel() = default;

    //==== model ===============================================================
    st::StrumWorld world;

    //  插件包装（宿主里就是 StringTheoryProcessor 自身）。编辑器基类
    //  juce::AudioProcessorEditor 要求一个 AudioProcessor 指针，这一层是
    //  唯一需要它的地方；原生平台上没有插件包装，保持为空。
    void* pluginWrapper = nullptr;

    // ---- global parameters (message thread writes, audio thread reads) ------
    //  defaults = the factory sound: a fairly wet ambient send, dotted-eighth
    //  echo off, straight 1/8, output just under unity
    std::atomic<float> reverbMix { 0.67f };
    std::atomic<float> delayMix  { 0.55f };
    std::atomic<float> delayFb   { 0.30f };
    std::atomic<int>   delayDiv  { 0 };      // 0 = 1/8, 1 = 1/8D, 2 = 1/4, 3 = 1/4D, 4 = 1/2
    std::atomic<float> master    { 0.60f };
    //  TENSION lives in `world.tension` -- the model owns it, so the editor, the
    //  visuals and the synth all read one single value.

    //==== transport ===========================================================
    void setPlaying (bool on)
    {
        if (! on) panicMidi();
        world.playing.store (on);
    }
    bool isRunning() const { return world.playing.load(); }

    //==== voices ==============================================================
    void addVoice()                      { world.setVoiceCount (world.voiceCount + 1); }
    void removeVoice (int index);
    int  voiceCount() const              { return world.voiceCount; }

    void setVoiceRate (int i, int r);
    void setVoiceRandomRate (int i, bool on);   // R: re-roll the division every few beats
    void setVoiceRand (int i, double v);
    void setVoiceGain (int i, double g);
    void setVoiceTimbre (int i, int t);
    void setVoiceOctave (int i, int o);
    void setVoiceChannel (int i, int ch);
    void setVoiceFollow (int i, bool f);
    void setVoiceMute (int i, bool m);
    void setVoiceSolo (int i, bool s);

    //  re-assign the six chord tones across the strings (RETUNE)
    void retuneStrings()                 { world.retuneNow(); }
    void setRetuneBars (int bars)        { world.retuneBars.store (juce::jlimit (0, 16, bars)); }

    //==== MIDI out ============================================================
    //  硬件端口的枚举差异在实现侧：插件宿主里问 juce::MidiOutput。
    virtual void enumerateMidiPorts (juce::StringArray& /*names*/,
                                     juce::StringArray& /*ids*/) const {}
    juce::String getMidiRoute() const             { return midiRoute; }

    void setMidiRoute (const juce::String& routeId)
    {
        if (midiRoute == routeId)
            return;

        panicMidi();
        midiRoute = routeId;
        midiRouteChanged (routeId);
    }

    virtual void flushMidi() {}
    virtual void panicMidi() {}

protected:
    //  音色换了，旧的延音要放掉——只有真正在发声的实现才需要处理。
    virtual void voiceTimbreChanged (int)             {}
    //  路由变了，打开的端口要跟着换。
    virtual void midiRouteChanged (const juce::String&) {}

    juce::String midiRoute { "HOST" };
};

//==============================================================================
inline void StringTheoryModel::removeVoice (int index)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (world.voiceCount <= 2) return;          // chord voice + at least one ball
    index = juce::jlimit (0, world.voiceCount - 1, index);
    if (index == 0) return;                     // the chord voice is fixed

    for (int i = index; i < world.voiceCount - 1; ++i)
        world.balls[(size_t) i] = world.balls[(size_t) (i + 1)];

    world.balls[(size_t) (world.voiceCount - 1)] = st::BallState();
    world.voiceCount--;
}

inline void StringTheoryModel::setVoiceRate (int i, int r)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
    {
        auto& b = world.balls[(size_t) i];
        b.rate  = juce::jlimit (0, st::kNumRates - 1, r);
        b.speed = st::rateSpeed (b.rate, world.bpm.load());
    }
}

inline void StringTheoryModel::setVoiceRandomRate (int i, bool on)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
    {
        auto& b = world.balls[(size_t) i];
        b.randomRate = on;
        //  arming counts as "lurch now": the first jump happens at once, the
        //  ones after it land a random couple of beats apart
        b.rateJumpIn = 0.0;
    }
}

inline void StringTheoryModel::setVoiceRand (int i, double v)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].rand = juce::jlimit (0.0, 1.0, v);
}

inline void StringTheoryModel::setVoiceGain (int i, double g)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].gain = (float) juce::jlimit (0.0, 1.0, g);
}

inline void StringTheoryModel::setVoiceTimbre (int i, int t)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
    {
        world.balls[(size_t) i].timbre = juce::jlimit (0, st::timbreCount() - 1, t);
        //  the old patch would ring on behind the new one for bars -- let it go
        voiceTimbreChanged (i);
    }
}

inline void StringTheoryModel::setVoiceOctave (int i, int o)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].octave = juce::jlimit (-2, 2, o);
}

inline void StringTheoryModel::setVoiceChannel (int i, int ch)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].channel = juce::jlimit (1, 16, ch);
}

inline void StringTheoryModel::setVoiceFollow (int i, bool f)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].follow = f;
}

inline void StringTheoryModel::setVoiceMute (int i, bool m)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].mute = m;
}

inline void StringTheoryModel::setVoiceSolo (int i, bool s)
{
    const juce::SpinLock::ScopedLockType sl (world.lock);
    if (juce::isPositiveAndBelow (i, world.voiceCount))
        world.balls[(size_t) i].solo = s;
}
