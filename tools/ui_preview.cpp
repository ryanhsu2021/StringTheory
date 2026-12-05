//==============================================================================
//  Offscreen layout check for the iPad editor.
//
//  Building for the simulator needs a multi-gigabyte runtime; this renders the
//  real editor at exact iPad point sizes instead, so layout can be inspected
//  (and diffed) without one. It drives the processor for a moment first so the
//  balls are out on the plate and a pluck is still ringing.
//
//      cmake -B build-preview -DST_IOS_UI_PREVIEW=ON
//      cmake --build build-preview --target StringTheoryUIPreview
//      ./build-preview/UiPreview_artefacts/StringTheoryUIPreview 834 1194 out.png
//==============================================================================
#include "PluginEditorIOS.h"
#include "PluginEditor.h"      // 桌面编辑器的固定横版 / 竖版
#include "PluginProcessor.h"   // 预览需要真处理器把球打出去，编辑器本身只认模型层

#include <iostream>

int main (int argc, char** argv)
{
    const int  w     = argc > 1 ? std::atoi (argv[1]) : 834;
    const int  h     = argc > 2 ? std::atoi (argv[2]) : 1194;
    const auto file  = juce::File::getCurrentWorkingDirectory()
                         .getChildFile (argc > 3 ? argv[3] : "ipad-preview.png");
    //  fifth argument "desktop" renders the fixed-size Mac editor; adding
    //  "landscape" as a sixth argument opens its wide layout first.
    const bool desktop   = argc > 4 && juce::String (argv[4]).containsIgnoreCase ("desktop");
    const bool landscape = argc > 5 && juce::String (argv[5]).containsIgnoreCase ("landscape");

    juce::ScopedJuceInitialiser_GUI juceInit;

    StringTheoryProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    proc.world.bpm.store (72.0);
    proc.setPlaying (true);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    for (int i = 0; i < 60; ++i)
    {
        buffer.clear();
        midi.clear();
        proc.processBlock (buffer, midi);
    }

    // one hand-plucked string, so the plate shows a live ripple
    proc.world.requestPluck (3, 0.62f, 0.75f, 2);
    for (int i = 0; i < 6; ++i)
    {
        buffer.clear();
        midi.clear();
        proc.processBlock (buffer, midi);
    }

    StringTheoryEditorIOS ipad (proc);
    StringTheoryEditor    desktopEditor (proc);
    juce::Component& editor = desktop ? static_cast<juce::Component&> (desktopEditor)
                                      : static_cast<juce::Component&> (ipad);
    if (desktop && landscape)
        desktopEditor.setFullView (true);
    else
    {
        editor.setSize (w, h);
        if (! desktop) ipad.setSafeInsets (24, 20);
        editor.resized();
    }

    //  Let the editor's own 30 Hz timer run: the chord read-out and the
    //  cross-fade are only correct after a couple of ticks.
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);

    const int scale = 2;
    juce::Image img (juce::Image::RGB, w * scale, h * scale, true);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale ((float) scale));
        editor.paintEntireComponent (g, true);
    }

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk())
    {
        std::cerr << "cannot write " << file.getFullPathName() << "\n";
        return 1;
    }

    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);

    std::cout << "wrote " << file.getFullPathName().toStdString()
              << "  (" << w << " x " << h << " @2x)\n";
    return 0;
}
