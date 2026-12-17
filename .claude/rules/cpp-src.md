---
paths:
  - "src/**"
  - "tests/**"
---

# C++ rules for src/ and tests/

- Keep the existing style: C-style functions, `snake_case`, braces on new lines for functions, 4 spaces.
- No new third-party libraries. Standard library only.
- Global state (`g_rules`, `g_config`, `g_stats`, static buffers) is shared by all worker threads. Any change that touches it states how concurrent evaluation is handled.
- Addresses and ports cross several modules; check the representation at every boundary (`file:line`) before using a value.
- Every behaviour change has a tinytest case registered in `CMakeLists.txt`.
- Build with the preset from `CLAUDE.md` with zero new warnings.
