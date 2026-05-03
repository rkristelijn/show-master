# Design Principles - Show-Master

To ensure the project remains scalable, testable, and maintainable, we follow these principles:

## 1. Interface-Driven Development

Every major subsystem (Audio Output, Decoder, Hardware Driver) must be defined by a C++ abstract interface. This allows us to swap real implementations (e.g., SDL2) with Mocks during unit testing.

## 2. Dependency Injection (DI)

Components should never instantiate their own dependencies. All dependencies must be injected via constructors to facilitate testing and modularity.

## 3. Single Responsibility Principle (SRP)

Each class should have one reason to change. For example, the handles playback logic, while handles file parsing.

## 4. Headless-First Approach

The core logic must be entirely independent of the TUI or Web interface. This allows for automated testing in CI environments without any graphical dependency.
