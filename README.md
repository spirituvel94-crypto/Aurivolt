# Aurivolt
Hi-tech sound design instrument (VST3 + Standalone), built with JUCE 8.0.4.

## Get the plugin from GitHub
1. Create a repository and upload everything in this folder, including the hidden `.github` folder.
2. Open the Actions tab and wait for "Build Aurivolt" to finish (or run it by hand).
3. Download the artifact for your system and copy `Aurivolt.vst3` to
   - Windows: `C:\Program Files\Common Files\VST3`
   - macOS: `~/Library/Audio/Plug-Ins/VST3`
4. Rescan plugins in your DAW.

macOS builds are not notarized, so macOS may block them until you allow them.

## Using it
Press PLAY, or send MIDI notes. RECORD captures up to 3 minutes; the 16 pads play slices; SAVE WAV exports the take.
The take is not stored in the DAW project, so save it before closing.

JUCE is dual licensed (AGPLv3 or commercial). Check its terms before distributing or selling.
