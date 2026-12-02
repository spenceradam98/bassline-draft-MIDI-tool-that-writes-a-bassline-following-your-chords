// Renders the editor to PNGs (one per theme) for the docs, smoke-tests the processor
// (demo chords play through the preview synth, state round trip, MIDI clip export), and, if
// paths to built VST3 bundles are given, loads each one like a host would and checks it
// turns a held chord into bass notes.
#include "../Source/plugin/PluginEditor.h"

using namespace bld;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    int failures = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++failures; };
    auto set = [] (BasslineProcessor& p, const char* id, float v) { auto* prm = p.params.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

    BasslineProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.setCurrentProgram (2);   // Shuffled Bumps
    set (proc, "demo", 1.0f);
    set (proc, "preview", 1.0f);

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double peak = 0;
    int notes = 0;
    for (int b = 0; b < 750; ++b)
    {
        midi.clear();
        proc.processBlock (buf, midi);
        for (const auto m : midi) if (m.getMessage().isNoteOn()) ++notes;
        peak = juce::jmax (peak, (double) buf.getMagnitude (0, 512));
    }
    check (notes > 8, "demo chords produce bass notes (" + juce::String (notes) + ")");
    check (peak > 0.02, "preview synth is audible (peak " + juce::String (peak, 3) + ")");

    for (int t = 0; t < themes().size(); ++t)
    {
        proc.themeIndex = t;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setSize (BasslineEditor::W, BasslineEditor::H);
        if (auto* e = dynamic_cast<BasslineEditor*> (ed.get())) e->refreshNow();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto name = themes()[t].name.toLowerCase().replaceCharacter (' ', '-');
        juce::FileOutputStream os (outDir.getChildFile ("theme-" + name + ".png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    {
        proc.seed = 4242;
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        BasslineProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        check (p2.seed.load() == 4242, "seed restored from state");
        check (p2.currentSettings().style == proc.currentSettings().style, "style restored from state");
        check (p2.presetName == proc.presetName, "preset name restored");
    }
    {
        const auto f = proc.exportClip (4);
        juce::MidiFile mf;
        juce::FileInputStream in (f);
        check (in.openedOk() && mf.readFrom (in) && mf.getNumTracks() == 1 && mf.getTrack (0)->getNumEvents() > 8,
               "MIDI clip export " + f.getFileName());
        BasslineProcessor fresh;
        fresh.prepareToPlay (48000.0, 512);
        const auto f2 = fresh.exportClip (8);
        juce::MidiFile mf2;
        juce::FileInputStream in2 (f2);
        check (in2.openedOk() && mf2.readFrom (in2) && mf2.getTrack (0)->getNumEvents() > 8, "clip renders before anything has played");
    }

    juce::VST3PluginFormat vst3;
    for (int i = 2; i < argc; ++i)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        vst3.findAllTypesForFile (found, argv[i]);
        check (found.size() == 1, "found plugin in " + juce::String (argv[i]));
        if (found.isEmpty()) continue;
        juce::String err;
        auto inst = vst3.createInstanceFromDescription (*found[0], 48000.0, 512, err);
        check (inst != nullptr, "instantiated " + found[0]->name + " " + err);
        if (inst == nullptr) continue;
        inst->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (juce::jmax (2, inst->getTotalNumOutputChannels()), 512);
        juce::MidiBuffer m;
        int bassNotes = 0;
        for (int k = 0; k < 100; ++k)
        {
            m.clear();
            if (k == 0) for (int n : { 57, 60, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            inst->processBlock (b, m);
            for (const auto ev : m) if (ev.getMessage().isNoteOn() && ev.getMessage().getNoteNumber() < 48) ++bassNotes;
        }
        check (bassNotes > 3, found[0]->name + " plays a bass line from a held chord (" + juce::String (bassNotes) + " notes)");
        std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
        check (ed != nullptr, "editor opens");
        ed.reset();
        inst->releaseResources();
    }
    return failures == 0 ? 0 : 1;
}
