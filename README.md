# Genoma for macOS

An independent musical interpretation of Giorgio Sancristoforo’s [Genoma work-in-progress video](https://www.youtube.com/watch?v=FaAw8tr7kAo). The standalone app runs locally on Apple Silicon. The demo sequences, pitch mapping and synthesized sounds are original to this build. The track labels and score layout follow the reference.

![Genoma molecular score with five tracks](Genoma-score.png)

## Quick start

On macOS with Xcode command line tools, CMake and Ninja, run `./build-package.sh`, then `open Genoma.app`. Press Space to hear the demo. [Listen to the demo recording](Genoma-preview.wav).

## Domestic cat sessions

Use **Open** inside Genoma to play either project. Each has ten tracks with its own mixer settings and runs without third-party plug-ins.

| Session | Musical material | Preview |
|---|---|---|
| [Cat Nocturne](Felis%20catus/Cat%20Nocturne.genoma) | Ten mitochondrial genomes in D minor pentatonic | [WAV](Felis%20catus/Cat%20Nocturne.wav) |
| [Cat Chromosomes](Felis%20catus/Cat%20Chromosomes.genoma) | Five chromosome pairs from two assemblies in F Dorian | [WAV](Felis%20catus/Cat%20Chromosomes.wav) |

The [session notes](Felis%20catus/README.md) list sources and coordinates. Both projects include the letters they play. The optional `Felis catus/download-assemblies.sh` script retrieves and verifies the two full archives (about 1.58 GB).

## Play the session

Open **Genoma.app** and press **Space**. The five demo parts work without installing any instruments. **Space** pauses and resumes, **Esc** stops and rewinds, and **Panic** releases notes while the clock keeps moving. Use **Audio** to select a stereo device and buffer size.

- **1 · Score** — Select a lane to see its triplets. Hover over the letters to inspect one triplet. In Perspective, drag a lane to change the projection. Use the small bank switch above the lanes to move between tracks 1–5 and 6–10.
- **2 · Mixer** — Click a voice name or insert and choose **Load AU / VST3**. Search by name, then double-click or press Return. Click the slot again to reopen the editor or remove the plug-in. Each channel has two inserts. Send A feeds reverb and B feeds a dotted-eighth echo. Multi-output instruments use the first stereo pair. The host loads compatible AUv2 and VST3 plug-ins in process. Use trusted plug-ins and projects.
- **3 · Library** — Select a record, then **+ New track** or **Replace**. Select a row to choose the replacement target. **Clear** removes the entire track including its plug-ins.

Click the ends of a numeric control or drag vertically. Each complete group of nine letters is one event. The first triplet selects a pitch across two octaves of the chosen scale, the second sets velocity from 42 to 105, and the third controls duration when **D** is active. Triplets use A=0, C=1, G=2, T=3. The probability seed takes effect on rewind.

## MIDI and projects

Click **MIDI off** and select a destination or create a virtual Genoma port for another app. Choosing a destination enables all track sends. Toggle individual MIDI sends and choose channels in Mixer. For external sound alone, choose **MIDI only** in the instrument menu. Select the destination again after relaunching.

Use **Cmd S** to save and **Cmd O** to open a local .genoma project. It includes assigned letters, settings and plug-in state in a readable XML file. Unassigned library entries and the physical output device are outside the project. Keep projects with personal data private.

## Source limits

Use **Cmd I** or drop one FASTA, text or BAM file. **Library → From URL** reads a direct public HTTPS link to FASTA or text. No file upload is involved. Text downloads and files are limited to 16 MB. The library retains up to 256 records of up to two million letters each. BAM support previews the first playable read strings within the first 16 MiB of decompressed input. It ignores alignment and other metadata. Text accepts A, C, G, T, U and N. U plays as T and N plays as A. Ambiguous BAM letters play as A. Trailing incomplete events are omitted from playback.

This is a music tool. It does not reproduce the video's genome search, annotation browser, or full BAM coverage display. Its diagrams and counts reflect the letters used for music.

## Rebuild and test

Run `./build-package.sh` from Terminal with Xcode command line tools, CMake and Ninja available. CMake fetches the pinned JUCE 8.0.12 source. The script builds, tests and ad-hoc signs Genoma.app in this folder. The test VST3 stays under build and is never installed. The tests use a temporary virtual Core MIDI port and the Apple DLS instrument and delay. The app is built for local use and has no Developer ID notarization.
