# AGENTS.md — CatCurseNew repository guidance

## Start here

Read [README.md](README.md) and the release-specific [README.txt](README.txt), [Tests.txt](Tests.txt). [AGENT.md](AGENT.md) is the operator runbook for installing and configuring startup on a user's Windows machine; follow it only when that action was actually requested. Do not run programs or change Windows startup merely to edit repository files.

This repository is a portable, native Win32/C++20 project, targeting Windows 10/11 x64. Preserve all copyright notices and upstream attribution in `LICENSE` and `LICENSE-upstream.txt`. It derives from CatCursor-Native and its upstream CatCursor. Maintain the existing portability and small footprint; do not introduce network telemetry, Electron, new always-running services or additional runtime dependencies without an explicit project decision.

## How to work

- Inspect the current files and actual version first; do not invent APIs, change broad subsystems to add one animation, or regress the previous appearance and interactions.
- `src/main.cpp` owns the Win32 message loop, tray options, preferences, mouse handling, monitor/DPI changes, sprite rendering, pause and cursor recovery. Look here before connecting an event or adding a tray option.
- `src/cat_pose.h`, `cat_clips.h`, `cat_rig.h`, `cat_controller.h` implement the pose, clip interpolation, CPU rasterizer and movement controller. Keep channels consistent across packing, blending and drawing. Prefer additive actions and actual renderer output.
- `src/habits.h`, `hole.h`, `pounce.h`, `perch.h`, `yarn.h`, `window_poses.h` (if present in the current version) contain animation state machines. Preserve movement continuity when handing control back to the follow controller, including mid-flight interruption and DPI/monitor changes. The common return_follow.h uses the last displayed ground anchor, live pointer position and bounded walking/running; the controller itself caps total ground displacement per physics step. Never bypass these by resetting ordinary motion to the cursor. edge_peek.h is a deliberate off-screen scene; require actual monitor topology, clip to its originating physical monitor and let the dedicated re-entry land before ordinary pursuit.
- `src/window_policy.h`, `window_events_win.h`, `browser_tabs_win.h` contain window lifecycle and browser tab detection. Candidate-window support uses src/ime_candidates_win.h and src/ime_candidate_policy.h; keep strict Microsoft-system-host checks, exact conversion ID or explicit dedicated legacy View validation; only permit unknown-ID modern fallback with the actual Chinese layout, caret geometry and compact selectable controls. Native IME events are discovery hints, never evidence on their own; non-CJK layout permits low-rate checks for exact conversion ID/legacy View only. No candidate string should be read. A geometry-only active UIA TextPattern2 caret range (GetCaretRange / GetBoundingRectangles; adjacent clone geometry if needed) is permitted: never call GetText, read Name/Value or keyboard data, alter selection/focus, or persist user content. V10.2 uses trusted input process desktop UIA children / system bridges and official conversion UIA events, never a desktop-wide descendant scan. Keep candidate-window departure as a local jump down, followed by walking toward the moving pointer. Preserve the charged-pounce smooth flight speed profile, and keep the existing quick five-click hop independent.
- `src/frame_pacing.h`, `surface.h`, `scene_render.h`, `canvas2d.h` define pacing/composition and sprite bounds. Retain active frame-rate scheduling and low-power/deep-sleep behavior; don't slow a moving cat to a sleeping rate.
- `src/laser.h` and `--guard` handle the original system-cursor replacement and recovery. Do not break normal exit, pause, full-screen suspend or `Restore.cmd`.
- Preserve existing command-line diagnostics and line-compatible preference parsing. Add new optional fields with deliberate defaults rather than overwriting someone's saved settings.

## Privacy & behavior constraints

Use only the minimal event/geometry/control metadata needed. Do not capture keyboard input, IME candidate text, typed content, clipboard, window/page titles, URLs or browsing history. Do not persist a desktop event history. The explicit, owner-run Check-IME.cmd is an exception for a 20-second local metadata-only diagnostic; never commit or automatically share its log. UIA/foreign-process calls must not block the low-level mouse hook or rendering loop. No click interception, focus manipulation outside the app's UI, injected code, protected-desktop access, privilege escalation or automatic network activity. Unknown application/IME/browser providers should fail conservatively; don't claim support that hasn't been verified.

Keep the tray's built-in per-user opt-in login startup implementation. It uses exactly HKCU Run / CatCursor (quoted current exe path). Don't add a duplicate service, task or shortcut; don't modify other startup entries. Do not enable startup by default during download or build.

## Build and verify

- MSVC with the Desktop Development with C++ workload and SDK: `build.ps1` from the repository root.
- Windows x64 cross-build: original `build-zig.txt` (Zig 0.14.1 release baseline).
- Source-only tests can be compiled on Linux with e.g. `g++ -Isrc -std=c++20 -O2 window_policy_test.cpp -o policy_test && ./policy_test`. Do not define `NDEBUG` in assertion-based test builds.
- For rendering/animation changes, run relevant independent tests plus edge, monitor, hand-back, timing and old-action regressions; existing root-level tests cover these. Use actual CPU-rendered preview output, not fabricated images.
- On real Windows with the app stopped, run `Check-v8.cmd`, `Check-v9.cmd`, and Check-v10.2.cmd and current-version checks as documented. A passing synthetic/isolated WinEvent test is not proof of Chrome/Firefox/IME compatibility. Test real user actions on spare local windows/tabs and dummy input when available; distinguish tests run from tests merely supplied or planned. Never claim Windows GUI tests were run on a Linux-only environment.
- Rebuild the executable from exactly the final maintained sources. If the repository ships a prebuilt `CatCursor.exe`, verify PE x86-64 type and resource/library dependencies, regenerate the release manifest, and verify ZIP CRC and hashes. Never ship a stale binary renamed to a newer version.
- Keep small automated tests and update applicable README/test docs to describe real observed behavior and known limitations. Verify install/start, opt-in/opt-out startup, pause, normal exit and fallback recovery separately on Windows.

## Public repository boundary

Before committing or packaging, inspect the exact staging scope. Include project source, assets, licenses, docs, test source, build/diagnostic scripts and the explicitly intended release executable. Do not include another version's unpacked directory, downloads, generated test output, development build/cache folders, `preferences.txt`, clipboard/desktop captures, environment files, tokens, passwords, local absolute paths or machine-identifying diagnostics. The hash manifest must correspond to the published files.

Do not commit, push, publish a new release, add external integrations or change repository visibility unless the user specifically authorizes that action. Never alter user configuration just to verify a build. Prefer incremental updates with reversible changes and record the evidence behind any compatibility claim.

- Current Windows 11 fallback and normal follow regressions: ime_candidate_test, normal_follow_trace, motion_continuity_test, return_follow_test and perch_return_test. The opt-in Check-IME.cmd v3 log is strictly local metadata only; never include it or a user screenshot in a public commit/package. The screenshot-derived regression uses synthetic geometry only.
