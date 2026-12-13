# Desktop and sprite-stress benchmarks — 2026-12-13 (`REV#75`)

Scoped desktop Release measurements on one named Windows machine using
`LabradorBench.exe` (complexity-class and sprite/text CPU microbenchmarks) and
`LineSweeperFrameBench.exe` (10,000-particle falling-block frame workload under
presentation pacing), following [the local procedure](local-frame-bench.md) and
[the measurement decision](2026-09-19-g6f-ratchet.md#measurement-decision-sm-03).

Read **Scope and non-claims** below before quoting any figure.

## Session and build metadata

| Field | Value |
|---|---|
| Date (UTC) | `2026-12-13` (`08:36:18Z`–`08:37:48Z`) |
| OS | Microsoft Windows 11 Pro (`10.0.26300`) |
| CPU | AMD Ryzen 9 9950X3D (16 cores / 32 logical processors) |
| CPU affinity (`LineSweeperFrameBench`) | Held to 4 physical cores + SMT siblings (`0xFF`, verified from running process) |
| GPU | NVIDIA GeForce RTX 5080 (`vendor_id: 4318`, `device_id: 11266`, `hardware`) |
| Windows GPU driver | `32.0.16.1692` |
| Display session | `2560x1440`, nominal `59 Hz` (`\\.\DISPLAY2`, unchanged start/end) |
| Preset & compiler | `x64-release` (MSVC `19.51.36256.0`, Direct3D 11, SDL3, native Release IPO enabled) |
| JSON `build.source_revision` | `39568d0f297a3e3ab654120e0fd9cf6ac5a814fe-dirty` (the only uncommitted engine source edit at build time was the 5-line MSVC `/LTCG` fix in `engine/render/sprite.cpp`, committed unchanged as `4e64b3f8`) |
| `LabradorBench.exe` SHA-256 | `d69505f249837f111d6a731c0acca75450fae3675a873f178b29ef7e89d8ad3e` |
| `LineSweeperFrameBench.exe` SHA-256 | `c338338cf7f53d01ee394118ea1ffb6a09e0f61c288c2119a5bd9364c38db0b9` |
| Local capture artifacts (ignored `out/`) | `out/performance/local/2026-12-13/local-4e64b3f85baa-d3d11-1.json`, `analysis-4e64b3f85baa.json`, `machine-4e64b3f85baa-1.txt`, `labrador-bench-4e64b3f85baa.txt` |

## 1. `LabradorBench.exe` — scene, collision, sprite quad, and text scaling (`x64-release`)

All 10 complexity-class assertions passed (`All benchmarks kept their complexity class.`).

### Scene and collision

| Case | Objects | Median (us) | ns / object |
|---|---:|---:|---:|
| `Scene::update` | 64 | 0.3 | 4.7 |
| `Scene::update` | 256 | 0.9 | 3.5 |
| `Scene::update` | 1,024 | 3.1 | 3.0 |
| `Scene::update` | 4,096 | 13.4 | 3.3 |
| `Scene::resolve` (broad phase) | 64 | 4.1 | 64.1 |
| `Scene::resolve` (broad phase) | 256 | 16.9 | 66.0 |
| `Scene::resolve` (broad phase) | 1,024 | 44.3 | 43.3 |
| `Scene::resolve` (broad phase) | 4,096 | 441.7 | 107.8 |
| `Scene::resolve` ($O(n^2)$ sweep) | 64 | 26.1 | 407.8 |
| `Scene::resolve` ($O(n^2)$ sweep) | 256 | 287.3 | 1,122.3 |
| `Scene::resolve` ($O(n^2)$ sweep) | 1,024 | 5,339.7 | 5,214.6 |
| `Scene::resolve` ($O(n^2)$ sweep) | 4,096 | 65,600.2 | 16,015.7 |
| `Scene::end_tick` | 4,096 | 26.5 | 6.5 |
| `render cull` (one view) | 4,096 | 19.8 | 4.8 |
| `Scene tick` (1/8 spawned & retired) | 4,096 | 353.8 | 86.4 |

At `n = 4,096`, the spatial broad phase ran **148.5x faster** than the all-pairs
sweep (`441.7 us` vs `65,600.2 us`).

### Sprite-quad geometry and text layout (up to 65,536 items)

| Case | Objects | Median (us) | ns / object |
|---|---:|---:|---:|
| `build_sprite_quad` (upright) | 1,024 | 7.0 | 6.8 |
| `build_sprite_quad` (upright) | 4,096 | 28.4 | 6.9 |
| `build_sprite_quad` (upright) | 16,384 | 116.7 | 7.1 |
| `build_sprite_quad` (upright) | 65,536 | 471.3 | 7.2 |
| `build_sprite_quad` (rotated) | 1,024 | 13.2 | 12.9 |
| `build_sprite_quad` (rotated) | 4,096 | 52.5 | 12.8 |
| `build_sprite_quad` (rotated) | 16,384 | 216.0 | 13.2 |
| `build_sprite_quad` (rotated) | 65,536 | 857.8 | 13.1 |
| `build_scaled_quad` | 65,536 | 287.4 | 4.4 |
| `Font::measure` (glyph walk) | 65,536 | 257.2 | 3.9 |
| `Font::wrap` (every word breaks) | 65,536 | 456.0 | 7.0 |

Rotated sprite quad construction stayed linear at ~1.82x–1.89x upright cost
across 1,024–65,536 sprites.

## 2. `LineSweeperFrameBench.exe` — Direct3D 11 Release (`local-4e64b3f85baa-d3d11-1`)

- **Workload:** 1280×720 window, LineSweeper scripted match + up to 10,000-particle field.
- **Pacing:** `--warmup 1800 --sample 3600 --pacing presentation`, `dxgi_sync_interval = 1`.
- **Analyzer verdict:** `presentation_wait_candidate` (3,600 retained frames; mean interval `16.681 ms`, realized `59.95 Hz`; `interval_scope`: `presentation-driven frame-start interval; not display scan-out`).

Nearest-rank percentiles in milliseconds (from `analysis-4e64b3f85baa.json`):

| Phase | Role (`SM-03`) | p50 (ms) | p95 (ms) | p99 (ms) | max (ms) |
|---|---|---:|---:|---:|---:|
| `update_ns` | CPU simulation duration | 0.028 | 0.040 | 0.163 | 0.305 |
| `record_submit_ns` | CPU render recording & submission | 0.347 | 0.443 | 0.535 | 1.164 |
| `scheduled_interval_ns` | CPU frame-start cadence | 16.679 | 16.922 | 17.947 | 20.943 |
| `begin_ns` | Diagnostic (includes waits) | 0.001 | 0.002 | 0.003 | 0.141 |
| `present_ns` | Diagnostic (includes vsync wait) | 16.315 | 16.570 | 17.470 | 20.478 |
| `whole_frame_ns` | Diagnostic (includes vsync wait) | 16.677 | 16.918 | 17.939 | 20.940 |

## Scope and non-claims

Per [Measurement decision (`SM-03`)](2026-09-19-g6f-ratchet.md#measurement-decision-sm-03):

1. **`update_ns` and `record_submit_ns` are CPU-observed durations only.** They
   do not establish GPU execution duration or GPU completion.
2. **`scheduled_interval_ns` measures CPU frame-start cadence, not display
   scan-out or input-to-display latency.** Pipeline latency requires separately
   correlated input, GPU-completion, and presentation timestamps.
3. **This is a high-end desktop capture (RTX 5080 / Ryzen 9 9950X3D), not
   low-tier evidence.** It does **not** close or substitute for the named
   low-tier integrated Radeon qualification (`SM-01` / `SM-07`), which remains
   open in [TODO.md](../../TODO.md#performance).
4. **Single-machine, single-repetition D3D11 snapshot.** Results belong to this
   exact build, driver, and display session and should not be generalized to
   other GPUs, backends, or operating systems without measuring them.

## Reproduction

From an x64 Native Tools Command Prompt / Developer PowerShell with `VCPKG_ROOT`
set:

```powershell
cmake --preset x64-release
cmake --build --preset x64-release --target LabradorBench LineSweeperFrameBench
out/build/x64-release/bench/LabradorBench.exe
```

Then run `LineSweeperFrameBench.exe` with the four-core affinity hold and
analyzer command in [docs/performance/local-frame-bench.md](local-frame-bench.md#the-run).
