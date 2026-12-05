#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <mutex>
#include <vector>

#include "StringTheoryModel.h"
#include "StringSynth.h"

//==============================================================================
//  String Theory -- strummed-string ambience generator
//
//  Audio path :  ball physics -> pluck events -> Karplus-Strong string bank
//                -> body resonance -> tempo-synced ping-pong delay -> reverb
//
//  MIDI path  :  every pluck is also emitted as a note on the voice's own MIDI
//                channel, either to the host bus (VST3) or to a hardware port
//                (standalone).
//==============================================================================
class StringTheoryProcessor : public juce::AudioProcessor,
                              public StringTheoryModel
{
public:
    StringTheoryProcessor();
    ~StringTheoryProcessor() override = default;

    //==== lifecycle ===========================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==== editor ==============================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==== metadata ============================================================
    const juce::String getName() const override { return "String Theory"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==== MIDI out ============================================================
    //  实现侧的差异全在基类的虚函数里：这层只管打开 / 关闭硬件端口。
    void enumerateMidiPorts (juce::StringArray& names, juce::StringArray& ids) const override;
    void flushMidi() override;
    void panicMidi() override;

protected:
    void midiRouteChanged (const juce::String& routeId) override;
    void voiceTimbreChanged (int voiceIndex) override;

public:
    //==== state ===============================================================
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    void fireNote (const st::StrumEvent& e);
    void renderSegment (float* l, float* r, int start, int num);

    st::StringSynth synth;
    juce::dsp::StateVariableTPTFilter<float> body;
    juce::Reverb reverb;

    double currentSampleRate = 48000.0;

    // delay
    std::vector<float> delayBufferL, delayBufferR;
    int delayWrite = 0, delaySize = 0;
    float delayDampL = 0.0f, delayDampR = 0.0f;

    juce::SmoothedValue<float> wetDelay, wetReverb, outGain;
    juce::AudioBuffer<float> scratch;    // dry copy for the reverb send

    // silence gate: after a couple of seconds of a silent bus the FX chain is
    // skipped entirely, so an idle instrument draws no CPU at all
    double silentSeconds = 0.0;
    bool   fxFrozen = false;
    float  prevOutPeak = 1.0f;

    // host / hardware MIDI
    std::vector<juce::MidiMessage> hostNoteOffs;    // parallel arrays are cheaper
    std::vector<int> hostNoteOffSamples;
    juce::MidiBuffer* hostMidi = nullptr;

    struct PendingMsg { double atMs; juce::MidiMessage msg; };
    std::vector<PendingMsg> pendingMidi;
    std::mutex midiMutex;
    std::unique_ptr<juce::MidiOutput> midiOutput;
    std::atomic<bool> midiPortOpen { false };

    double gateSeconds = 0.30;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StringTheoryProcessor)
};
