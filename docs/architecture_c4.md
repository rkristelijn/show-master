# Show-Master Architecture (C4 Model)

## Level 2: Container Diagram

```mermaid
graph TD
    User((DJ / User))

    subgraph "Show-Master System"
        TUI[TUI Interface - FTXUI]
        Web[Web Dashboard - uWebSockets]
        Engine[Core Audio Engine - C++]
        DB[(Metadata DB - SQLite)]
        Hardware[Hardware Controller Interface]
        DMX[DMX/Art-Net Controller]
    end

    User -->|Control/Monitor| TUI
    User -->|Remote Monitor| Web
    TUI -->|Commands| Engine
    Web -->|Queries| Engine
    Engine -->|Reads/Writes| DB
    Engine -->|Triggers| Hardware
    Hardware -->|DMX Signals| DMX
    Engine -->|Audio Stream| AudioOut[Audio Hardware/Speakers]
```

## Level 3: Component Diagram

```mermaid
componentDiagram
    package "Show-Master Core" {
        [AudioEngine] <<Container>>
        [PlaylistManager] <<Container>>
        [AnalysisService] <<Container>>
        [HardwareAbstractionLayer] <<Container>>
    }

    interface "IAudioOutput" as IAudio
    interface "IFileDecoder" as IDecoder
    interface "IHardwareDriver" as IDriver
    interface "IMetadataProvider" as IData

    [AudioEngine] --> IDecoder
    [AudioEngine] --> IDriver
    [PlaylistManager] --> IData
    [SDL2Output] --|> IAudio
    [MockOutput] --|> IAudio
    [FFmpegDecoder] --|> IDecoder
    [AubioDecoder] --|> IDecoder
    [DMXDriver] --|> IDriver
    [MidiDriver] --|> IDriver
```
