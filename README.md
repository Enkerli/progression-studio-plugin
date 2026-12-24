# Progression Studio (plugin)

The corpus-driven jazz progression generator as an AUv3/AU/VST3 **MIDI
processor** (aumi): generate and curate progressions in the WebView UI —
the same code as the [mtilt-suite webapp](https://github.com/Enkerli/mtilt-suite)
in plugin mode — while the host plays them, strictly transport-synced
(the host's play button is the play button; tempo changes followed).
Session state (key, engine, seed, **curation profile**) persists in the
DAW session.

Built on [enkerli-juce](https://github.com/Enkerli/enkerli-juce)
(submodule): archetype settings, `BridgedWebView`, `MidiClipScheduler`,
`TransportSnapshot`.

## Build

```bash
git clone --recurse-submodules https://github.com/Enkerli/progression-studio-plugin
cmake -B build && cmake --build build      # macOS AU/VST3/Standalone
auval -v aumi Prst Enke                    # AU VALIDATION SUCCEEDED
cmake -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS   # then run the
# ProgressionStudio_Standalone scheme to an iPad (launch once; the AUv3
# appears under AUM's MIDI Processor node picker — see enkerli-juce/TESTING.md)
```

`WebUI/index.html` is a committed single-file bundle generated from the
monorepo app by `node WebUI/build.mjs` — regenerate after app changes.

## License

The plugin's own code is public domain: CC0-1.0 ([LICENSE](LICENSE)). Its
transition statistics are counts of chord changes derived from Impro-Visor's
imaginary-book corpus, which is GPL; no lead sheet is included, and the
source is credited.
The plugins and apps built from it also contain JUCE 9, which the suite
uses under the AGPLv3 (so each such build as a whole is AGPLv3, with its
source public), and other people's code under its own licences (the CLAP and VST3 SDKs, and what JUCE bundles). The suite's
installers carry their notices in a `LICENCES.txt`; the suite-wide overview,
public-domain material included, is at <https://mtilt.ca/doc.html?p=licences>.

## Suite handoff

This repo is part of the MTILT Suite. For the whole-suite picture —
repo map, conventions (leftmost-LSB bit order, structural spelling),
build/validation ladders, and open queues — start at the suite handoff:
<https://github.com/Enkerli/mtilt-suite/blob/main/HANDOFF.md>.
