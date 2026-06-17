# Developer Principles - Show-Master

This document defines the standards for development, automation, and maintenance of the Show-Master project.

All lifecycle tasks—including building, linting, testing, and automation—must be executed via **cpm**. We do not run raw `make` or compiler commands directly; we leverage the orchestration provided by the `cpm` executable in the project root.

## 1. Workflow Standards

- **Build**: `cpm build`
- **Test**: `cpm test`
- **Lint + Format**: `cpm check`

## 2. Dependency Injection & Interface-Driven Design

All hardware and audio drivers must be decoupled via interfaces (`src/interfaces/`) to ensure the core engine remains testable in headless environments via mock implementations (`src/implementations/mocks/`).

## 3. Documentation-First Development

No feature is considered 'Done' until its architectural impact is recorded in an **ADR** (`adr/`) and its implementation details are reflected in the source.
