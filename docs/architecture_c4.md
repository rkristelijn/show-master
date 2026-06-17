# Show-Master Architecture (C4 Model)

## Level 2: Container Diagram

```mermaid
graph TD
    User((DJ / User))

    subgraph "Show-Master CLI"
        Scanner[Scanner<br/>scan command]
        Planner[MixPlanner<br/>play command]
        Engine[AudioEngine<br/>two-deck mixer]
        Lister[Library View<br/>list / dupes]
    end

    JSON[(JSON Sidecars<br/>.mp3.json)]
    Aubio[Aubio CLI<br/>BPM + beats]
    KeyFinder[libkeyfinder<br/>key detection]

    User -->|scan / play / list| Scanner
    User -->|play --bpm 128| Planner
    Scanner -->|analyzes| Aubio
    Scanner -->|analyzes| KeyFinder
    Scanner -->|writes| JSON
    Planner -->|reads| JSON
    Planner -->|generates MixPlan| Engine
    Lister -->|reads| JSON
    Engine -->|audio| Speakers[🔊 CoreAudio]
```

## Level 3: Audio Engine (Two-Deck Mixer)

```mermaid
graph LR
    subgraph "Deck A"
        A_MP3[minimp3<br/>decode] --> A_TS[Signalsmith<br/>time-stretch] --> A_EQ[3-band EQ<br/>low/mid/high] --> A_G[Gain]
    end

    subgraph "Deck B"
        B_MP3[minimp3<br/>decode] --> B_TS[Signalsmith<br/>time-stretch] --> B_EQ[3-band EQ<br/>low/mid/high] --> B_G[Gain]
    end

    A_G --> Mix[miniaudio<br/>Mixer]
    B_G --> Mix
    Mix --> Out[CoreAudio<br/>Output]

    Trans{{Transition<br/>EQ automation}} -.->|controls| A_EQ
    Trans -.->|controls| B_EQ
    Trans -.->|controls| A_G
    Trans -.->|controls| B_G
    CF{{Crossfade<br/>0.0=A 1.0=B}} -.->|controls| Mix
```

## Level 3: Analysis Pipeline

```mermaid
graph LR
    MP3[MP3 File] --> Dec[minimp3<br/>decode to PCM]

    Dec --> Aub[Aubio CLI<br/>aubio tempo / beat]
    Aub --> BPM[BPM + first beat]

    Dec --> KF[libkeyfinder]
    KF --> Key[Musical Key]

    Dec --> RMS[RMS Energy<br/>per bar]
    BPM --> RMS

    RMS --> SA[StructureAnalyzer]
    SA --> Cues[Cue Points<br/>intro/drop/breakdown/outro]
    SA --> Loops[Loop Regions<br/>stable energy sections]
    SA --> MixPts[Mix-in / Mix-out]

    Dec --> ID3[ID3 Reader<br/>+ filename parser]
    ID3 --> Meta[Artist / Title<br/>/ Mix / Genre]

    BPM --> JSON[(JSON Sidecar)]
    Key --> JSON
    Cues --> JSON
    Loops --> JSON
    MixPts --> JSON
    Meta --> JSON
```

## Level 3: Mix Planner

```mermaid
graph TD
    Lib[Track Library<br/>JSON sidecars] --> Filter[Filter by BPM<br/>±8% of target]
    Filter --> Sort[Sort by Camelot<br/>key compatibility]
    Sort --> Trans[Assign Transitions<br/>random from 5 types]
    Trans --> Plan[MixPlan<br/>ordered steps]

    Plan --> Step1[Step 1: Track A<br/>cue_in → cue_out<br/>bass_swap 16 bars]
    Plan --> Step2[Step 2: Track B<br/>cue_in → cue_out<br/>eq_fade 32 bars]
    Plan --> StepN[Step N: ...]
```

## Level 4: Key Classes

```mermaid
classDiagram
    class TrackMeta {
        +string path, title, artist, remix, genre, key
        +float bpm, first_beat, mix_in, mix_out, duration_sec
        +vector~Cue~ cues
        +vector~Loop~ loops
        +vector~float~ energy
        +snap_to_beat(t) float
        +snap_to_phrase(t, bars) float
    }

    class Deck {
        +load(path)
        +play() / stop()
        +seek_to(seconds)
        +set_rate(float)
        +set_gain(float)
        +set_eq_low/mid/high(float)
        +set_loop(start, end)
        +render(output, frames) size_t
    }

    class MiniAudioEngine {
        +init() / shutdown()
        +load_deck_a/b(path, rate, cue)
        +set_crossfade(0.0-1.0)
        -audio_callback()
    }

    class Transition {
        +string name
        +int bars
        +EqState a_start, a_end, b_start, b_end
        +a_at(progress) EqState
        +b_at(progress) EqState
    }

    class MixPlanner {
        +plan(tracks, bpm) MixPlan
        +print(plan, tracks)
    }

    class Camelot {
        +from_key(string) CamelotCode
        +compatible(key_a, key_b) bool
        +score(key_a, key_b) int
    }

    class StructureAnalyzer {
        +analyze(path) TrackMeta
        +analyze_incremental(path) TrackMeta
    }

    MiniAudioEngine *-- Deck : deck_a, deck_b
    MixPlanner --> Camelot : key compatibility
    MixPlanner --> Transition : assigns
    StructureAnalyzer --> TrackMeta : produces
```

## Source Layout

```text
src/
├── main.cpp                              # CLI: scan, list, dupes, play
├── model/
│   ├── Track.hpp                         # basic track (path, title, bpm)
│   ├── TrackMeta.hpp                     # full analysis metadata
│   └── TrackMetaJson.hpp                 # JSON sidecar read/write
├── analysis/
│   ├── BpmAnalyzer.hpp                   # Aubio CLI wrapper (BPM + beats)
│   ├── KeyAnalyzer.hpp                   # libkeyfinder wrapper
│   ├── StructureAnalyzer.hpp             # energy, cues, loops, mix points
│   └── Id3Reader.hpp                     # ID3v1/v2 tags + filename parser
├── mix/
│   ├── Camelot.hpp                       # Camelot wheel key mapping
│   ├── Transition.hpp                    # 5 transition types + EQ curves
│   └── MixPlanner.hpp                    # mix plan generator
├── engine/
│   ├── Deck.hpp                          # decode + stretch + EQ + gain
│   └── MiniAudioEngine.hpp              # two-deck mixer via miniaudio
├── scanner/
│   └── DirectoryScanner.hpp              # find mp3 files
├── playlist/
│   ├── SimplePlaylist.hpp
│   └── ShufflePlaylist.hpp
├── interfaces/
│   ├── IAudioOutput.hpp
│   ├── IFileDecoder.hpp
│   └── IPlaylist.hpp
└── implementations/
    ├── MiniMp3Decoder.hpp                # minimp3 wrapper
    ├── AfplayOutput.hpp                  # legacy macOS afplay
    └── mocks/MockDrivers.hpp
vendor/
├── miniaudio.h
├── minimp3.h, minimp3_ex.h
└── signalsmith-stretch/
cleanup.txt                               # filename/tag cleanup rules
```
