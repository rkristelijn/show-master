
# ADR 0001: Integration of CPM into show-master Workflow

## Status

Proposed

## Context

Currently, `cpm` resides in a separate directory (`./cpm/`) from the main project (`./show-master/`). The goal is to establish `cpm` as the primary build/task orchestration tool for `show-master`, providing standardized commands: `build`, `clean`, `test`, `lint`, and `format`.

To facilitate local development, a symlink will be used: `./show-master/cpm` $\rightarrow$ `./cpm/cpm`. This ensures that changes to the `cpm` codebase are immediately reflected in the `show-master` environment without manual re-linking. Long-term, `cpm` is intended to be a globally installed tool.

Additionally, `cpm` will be enhanced by integrating the mature boilerplate patterns found in `./llama-cli/` to improve its robustness and feature set.

## Decision

We will implement a symlink-based local development workflow and adopt the `llama-cli` boilerplate structure for `cpm` development.

## Advantages

* **Immediate Feedback Loop**: Changes to the `cpm` source code are instantly available to `show-master` via the symlink.
* **Standardized Interface**: Provides a consistent developer experience (DX) across projects using `cpm` (build, test, etc.).
* **Code Reuse**: Leveraging the `llama-cli` boilerplate reduces "reinventing the wheel" for task orchestration.
* **Seamless Transition**: The move from local symlink to global installation is transparent to the `show-master` command usage.

## Risks

* **Symlink Fragility**: Relative paths in symlinks can break if the directory structure is moved or if developers use different OS environments (e.g., Windows without developer mode).
* **Dependency Drift**: While `cpm` updates are immediate, the `show-master` project might depend on specific `cpm` features/versions that are not yet backward compatible.
* **Complexity Overhead**: Integrating boilerplate from `llama-cli` might introduce complexity that `cpm` needs to manage carefully to remain "lightweight."

## Alternatives

* **Submodule Approach**: Using Git submodules for `cpm`.
  * *Pros*: Versioned dependency.
  * *Cons*: More friction for rapid local development/iteration compared to symlinks.
* **Copy-on-Build**: Copying `cpm` into `show-master` during a setup script.
  * *Pros*: No symlink dependency.
  * *Cons*: Requires an extra step; loses the "live" update benefit.
* **Direct Global Installation**: Always using the global `cpm`.
  * *Pros*: Closest to final production state.
  * *Cons*: Slows down the development loop for the `cpm` tool itself.

## Consequences

* Requires developers to maintain the `cpm` symlink during setup.
* `cpm` development becomes tightly coupled with `llama-cli` patterns.
