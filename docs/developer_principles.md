# Developer Principles - Show-Master

This document defines the standards for development, automation, and maintenance of the Show-Master project.

All lifecycle tasks—including building, linting, testing, and automation—must be executed via the **CPM** tool. We do not run raw Usage

  cmake [options] <path-to-source>
  cmake [options] <path-to-existing-build>
  cmake [options] -S <path-to-source> -B <path-to-build>

Specify a source directory to (re-)generate a build system for it in the
current working directory. Specify an existing build directory to
re-generate its build system.

Run 'cmake --help' for more information. or commands directly; we leverage the orchestration provided by the executable in the project root.

## Workflow Standards

- **Builds**: Use (or the equivalent task defined in ).
- **Testing**: Use to run the unit and integration test suites.
- **Linting**: Use to ensure code style and quality standards are met.

## 2. Dependency Injection & Interface-Driven Design

As established in , all hardware and audio drivers must be decoupled via interfaces to ensure the core engine remains testable in headless environments via .

## 3. Documentation-First Development

No feature is considered 'Done' until its architectural impact is recorded in an **ADR** and its implementation details are reflected in the directory.
