# Building on Windows (from Hermes's V1.7 handoff)

## Build recipe (hard-won — do it EXACTLY this way)

```bash
cd /c/Users/you/MinersHaven && \
env "TEMP=C:\Users\you\AppData\Local\Temp" "TMP=C:\Users\you\AppData\Local\Temp" TMPDIR="C:/Users/you/AppData/Local/Temp" \
    make DEVKITPRO=/c/devkitPro DEVKITARM=/c/devkitPro/devkitArm -j4
```

Pitfalls hit repeatedly (all verified):
- **`export VAR=...` does NOT propagate to child processes** in this terminal tool — `make -E` proves make never
  receives exported vars. Set env via the `env "VAR=value" cmd` form instead, or pass Makefile vars as make
  arguments (`DEVKITPRO=... DEVKITARM=...`) which always work.
- Without `TEMP`/`TMP`, native arm-gcc's GetTempPath falls back to `C:\WINDOWS\` → "Cannot create temporary file
  ... Permission denied". Always set them (Windows-style path).
- The `/opt/devkitpro` mount vanished as of 2026-12-21; only `C:/devkitPro` exists now. If a build ever says
  make not found, check `type -a make` and put the devkit bin dirs on PATH via `env`.
- PR requirement: **zero warnings** (AGENTS rule 6). Current tree meets it; keep it that way.

---

## Repo/tooling gotchas found during this work

- **Git**: `git push` can hang on a stale `git-credential-helper-selector.exe` — `taskkill` it and bypass with
  `GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=credential.helper GIT_CONFIG_VALUE_0=` if needed. A hung push may have
  already updated the remote — `ls-remote` before re-pushing. Never embed `user:pass@host` in URLs (parser chokes).
- **Line endings**: every source file is CRLF. Any edit script must preserve `\r\n` (bite check: a LF-only write
  shows as a whole-file diff).
- **main.c is ~10k lines**: grep/awk to locate, patch with unique anchors; don't read it whole.
- **No Python in the terminal environment** — edit scripting was done via Perl or the agent's own exec kernel.
- Untracked junk in the repo root (`.vscode/`, `build.log`, old `.3dsx` dev builds) is intentionally not committed.
- `docs/` (added with this handoff): `style-guide.md`, `perf-audit.md`, `coop-save-audit.md` — agent reference
  material from the V1.6-era audits.
