#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../enkerli-juce/src/MidiClipScheduler.h"
#include "../enkerli-juce/src/TransportSnapshot.h"
#include "SuiteLibraryJuce.h"
#include "SuiteLibraryCloud.h"
#include "../enkerli-juce/src/MidiInputCollector.h"

// Progression Studio plugin — the corpus-driven generator as an aumi MIDI
// processor. The WebView UI (the same web bundle as the browser app, in
// plugin mode) generates and curates; this side schedules the voiced
// progression host-synced and persists the session state.
class ProgressionStudioProcessor : public juce::AudioProcessor
{
public:
    ProgressionStudioProcessor()
        : juce::AudioProcessor (BusesProperties()) // MIDI effect: no audio buses
    {
        enkerli::suitejuce::useAppGroup();   // iPad: the suite's shared library folder
        enkerliSuiteLibraryUseICloud();      // and, in the app, the suite's iCloud folder
    }

    void prepareToPlay (double newSampleRate, int) override { sampleRate = newSampleRate; }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        audio.clear();
        if (audio.getNumSamples() > 0)
            lastBlockSize = audio.getNumSamples();
        // Capture host MIDI in (chord input) BEFORE the scheduler adds its
        // own notes — incoming played notes only; they still pass through.
        midiIn.collect (midi);
        transport.capture (getPlayHead());
        scheduler.process (getPlayHead(), sampleRate, lastBlockSize, midi);
    }

    void processBlock (juce::AudioBuffer<double>& audio, juce::MidiBuffer& midi) override
    {
        if (audio.getNumSamples() > 0)
            lastBlockSize = audio.getNumSamples();
        midiIn.collect (midi);
        transport.capture (getPlayHead());
        scheduler.process (getPlayHead(), sampleRate, lastBlockSize, midi);
    }

    bool isMidiEffect() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Progression Studio"; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // Session state: the web UI's full state as JSON (key, engine, seed,
    // curation profile). The DAW session carries the curated vocabulary.
    // Saved as {"sessionFormat":2,"ui":<the page's state>,"clip":<the clip it last scheduled>}.
    // The clip used to live only in the scheduler, set by the page, so a reopened project was
    // silent until someone opened the plugin window. Now it comes back with the session and
    // plays on the host's transport with the window closed. A state saved before this (the
    // page's JSON alone) still loads; its clip arrives when the window next opens, as before.
    void getStateInformation (juce::MemoryBlock& dest) override
    {
        juce::String ui, clip;
        {
            const juce::ScopedLock sl (stateLock);
            ui = stateJson;
            clip = clipJson;
        }
        const auto text = "{\"sessionFormat\":2,\"ui\":" + (ui.isEmpty() ? juce::String ("null") : ui)
                        + ",\"clip\":" + (clip.isEmpty() ? juce::String ("null") : clip) + "}";
        dest.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
    }

    void setStateInformation (const void* data, int size) override
    {
        const auto text = juce::String::fromUTF8 (static_cast<const char*> (data), size);
        const auto parsed = juce::JSON::parse (text);
        juce::String ui = text, clip;
        if (parsed.isObject() && parsed.hasProperty ("sessionFormat"))
        {
            const auto u = parsed["ui"];
            ui = u.isObject() || u.isArray() ? juce::JSON::toString (u, true) : juce::String();
            const auto c = parsed["clip"];
            if (c.isObject())
            {
                clip = juce::JSON::toString (c, true);
                scheduler.setClip (clipFromVar (c));   // lock-free swap: safe from any thread
            }
            else
            {
                scheduler.clear();
            }
        }
        const juce::ScopedLock sl (stateLock);
        stateJson = ui;
        clipJson = clip;
    }

    /** The page scheduled a clip (message thread): play it, and keep it as session state. */
    void setClipFromPage (const juce::var& v)
    {
        // Strict host sync: the host's play button is the play button.
        scheduler.setClip (clipFromVar (v));
        storeClipJson (juce::JSON::toString (v, true));
    }

    /** The page cleared the clip (message thread). */
    void clearClipFromPage()
    {
        scheduler.clear();
        storeClipJson ({});
    }

    /** The page's clip message as a scheduler clip. */
    static enkerli::MidiClipScheduler::Clip clipFromVar (const juce::var& v)
    {
        enkerli::MidiClipScheduler::Clip clip;
        clip.lengthBeats = static_cast<double> (v.getProperty ("lengthBeats", 0.0));
        clip.loop = static_cast<bool> (v.getProperty ("loop", true));
        if (auto* arr = v.getProperty ("notes", juce::var()).getArray())
        {
            for (const auto& n : *arr)
            {
                enkerli::ClipNote note;
                note.startBeat = static_cast<double> (n.getProperty ("startBeat", 0.0));
                note.lengthBeats = static_cast<double> (n.getProperty ("lengthBeats", 1.0));
                note.pitch = static_cast<int> (n.getProperty ("pitch", 60));
                note.velocity = static_cast<int> (n.getProperty ("velocity", 96));
                note.channel = juce::jlimit (1, 16, static_cast<int> (n.getProperty ("channel", 1)));
                clip.notes.push_back (note);
            }
        }
        return clip;
    }

    /** The page's state. A change tells the host (message thread), so it marks the project changed. */
    void storeUiState (const juce::String& json)
    {
        bool changed;
        {
            const juce::ScopedLock sl (stateLock);
            changed = json != stateJson;
            stateJson = json;
        }
        if (changed)
            updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }

    juce::String loadUiState() const
    {
        const juce::ScopedLock sl (stateLock);
        return stateJson;
    }

    enkerli::MidiClipScheduler scheduler;
    enkerli::TransportSnapshot transport;
    enkerli::MidiInputCollector midiIn;

private:
    double sampleRate = 44100.0;
    int lastBlockSize = 512;
    juce::String stateJson;
    juce::String clipJson;   // the clip the page last scheduled, as it sent it ("" = none)
    juce::CriticalSection stateLock;

    void storeClipJson (const juce::String& json)
    {
        bool changed;
        {
            const juce::ScopedLock sl (stateLock);
            changed = json != clipJson;
            clipJson = json;
        }
        if (changed)
            updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProgressionStudioProcessor)
};
