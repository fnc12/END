---
applyTo: '**/*.{cpp,h,hpp,c}'
---

## Code Quality & Maintainability

- **Scope discipline**: Focus on cross-platform port (SDL3, DXVK, MiniAudio). Avoid unrelated refactors.
- **Root cause**: Fix underlying issues, not symptoms. No lazy workarounds.
- **Isolation**: Platform-specific code stays in platform layers (`Core/GameEngineDevice/`, `Core/Libraries/Source/Platform/`)
- **Fallback paths**: Keep legacy Windows paths (DX8, Miles) intact behind `#ifdef` guards for VC6 baseline.
- **Determinism**: Never break gameplay determinism. Rendering/audio changes must not affect logic.
- **Audio Architecture**: MiniAudio is the primary cross-platform audio backend across all platforms (Linux and macOS). OpenAL is legacy/deprecated and no longer maintained. All audio improvements and fixes should be implemented in MiniAudio.
- **Generals Backporting**: All general bugfixes and improvements must be backported to the Generals base game.

## Code Style & Conventions

- **English only**: All code, comments, identifiers in English.
- **No lazy solutions**: No empty stubs, empty `catch` blocks, or commented-out code.
- **C++ heritage**: Maintain consistency with surrounding legacy code patterns, except where END's style rules
  (`AGENTS.md`, "END Editor C++ core style") say otherwise: no `m_` prefixes (`this->x`), no abbreviated names
  (locals included), braces on every `if`/`else`/`for`/`while` body, `.at()` instead of `[]`. Touched files move
  towards them file by file.
- **Change annotation**: Every user-facing code change needs `// END @keyword author DD/MM/YYYY Description` above it.
  Our own comments start with `END`, never `GeneralsX`; existing `// GeneralsX @...` tags are upstream authors' and stay as they are.
  - Keywords: `@bugfix` / `@feature` / `@performance` / `@refactor` / `@tweak` / `@build`
- **Upstream PR attribution**: When implementing work derived from a specific upstream PR, add an adjacent comment:
  - `// Upstream reference: <author>, PR #<id>` and the full GitHub URL.

## Platform Isolation Patterns

**Good** — Platform-specific code isolated in device/platform layers:
```cpp
// Core/GameEngineDevice/Include/w3dgraphicsdevice.h
#ifdef BUILD_WITH_DXVK
    #include "dxvk_adapter.h"
#else
    #include <d3d8.h>
#endif
```

**Bad** — Platform code leaking into game logic:
```cpp
// GeneralsMD/Code/GameEngine/GameLogic/object.cpp -- WRONG
#ifdef __linux__
    // Linux-specific hack in gameplay code
#endif
```

SDL3 is the unified platform layer — no native POSIX (`pthread_*`, `open()`), Win32, or Cocoa calls in game code.
