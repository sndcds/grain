# Grain UI Phase 8 — Performance Results

## 1. Implemented work

### Layout and measurement

- Added bounded `Font` measurement caches for glyph advances, pair advances, and text dimensions. Keys respect explicit byte lengths, including embedded nulls. Each cache holds at most 4096 entries and clears deterministically when full.
- Cached native measurement and `Font::set()` share one mutex, including null-input branches and exception cleanup. This prevents stale insertion and overlapping mutation/measurement for the cached APIs. Other Font operations document their external-synchronization requirement.
- Added dirty-subtree **sizing** through `LayoutEngine::layoutDirty()`. Clean subtrees are skipped, while allocation, grow, positioning, and rounding remain full passes. Direct `LayoutEngine::layout()` remains a forced full-pass API.
- Dirty flags are cleared before descending, so reentrant invalidation remains pending. Exceptions mark the active ancestor path dirty for retry.
- Childless Viewport content skips recursive positioning. Content with children retains the normal positioning path.

### Paragraph layout

- Added `ParagraphContentSizeMode::Accurate` and `Lazy`. The no-argument `contentSize()` remains Accurate for compatibility. Lazy performs no new paragraph layout and reports the current mixture of accurate and estimated heights.
- Accurate now throws when any paragraph cannot be laid out instead of silently returning estimates. Lazy retains the estimated fallback.
- Defined `setContentSizeChangedCallback()`: notifications follow accurate sizing work and visible-layout changes during drawing; Lazy estimation alone does not emit.
- Formatting runs use binary-searched line ranges. Inline objects use O(1) visible-anchor checks and source-index/position ranges, with a source-order fallback for unordered mutable input. Layouts retain indices rather than pointers into paragraph storage.
- Paragraphs have stable identities across moves and new identities across copies. Structural edits reuse layouts only when identity, revision, style, and format all match. Height and inline-object indices move with the paragraph.

### Rendering and timers

- View rectangle/point mapping is shared by drawing, redraw invalidation, hit-testing, and mouse dispatch. Zoomed and scrolled child components therefore use consistent content coordinates.
- `AnimationDriver` stops its platform driver when no animations remain. Submission still requires an explicit `start()` after idle shutdown.
- `CocoaAnimationDriver` uses atomic running state and shared tick state. Queued main-queue blocks retain that state rather than a raw pointer to the destroyable driver.

## 2. Correctness verification

Final full-suite result:

```text
test cases:  1264 |  1261 passed | 3 failed
assertions: 71312 | 71308 passed | 4 failed
```

Exit code `42` comes only from the established unrelated baseline failures:

1. `Font invalid name`
2. `LadderFilterNode defines its audio connectors`
3. `Vec2 CSV parsing` — two assertions

An independent read-only review identified reentrant invalidation, an undefined content-size callback, queued animation lifetime, Font mutation races, Accurate fallback behavior, and zoomed input mapping. Those findings were addressed with focused regressions. The follow-up review confirmed the two blockers resolved; the final null-input mutex gap was fixed afterward and its focused tests pass.

Additional coverage includes:

- Once-only reentrant layout invalidation and throw/retry.
- Capacity-preserving insert/erase layout reuse and identical-text/different-identity replacement.
- Inline-object source indices after insertion and erasure.
- Binary glyph keys, pair-split keys, and 4097-entry cache eviction.
- Accurate failure versus Lazy fallback and content-size callback behavior.
- A visible zoom+scroll Button click through hit-testing and event delivery.

## 3. Benchmark method

All comparisons use the same machine and Release benchmark build. Each reported value is the median of three isolated runs; every run reports the benchmark's own median over its rounds. Setup is outside the timed region. Original scenario definitions and checksums were preserved.

Original Phase 8 baseline logs:

```text
/tmp/grain-phase8-before-1.log
/tmp/grain-phase8-before-2.log
/tmp/grain-phase8-before-3.log
```

Final confirmation logs:

```text
/tmp/grain-phase8-isolated-final-1.log
/tmp/grain-phase8-isolated-final-2.log
/tmp/grain-phase8-isolated-final-3.log
```

### Original scenarios

| Scenario | Baseline median ms | Final median ms | Change | Checksum |
|---|---:|---:|---:|---:|
| `nested_layout_100_passes` | 4.794 | 4.978 | +3.8%; no improvement claimed | `1400000` |
| `large_document_content_size` | 323.963 | 18.956 | **−94.1%** | `500240` |
| `formatting_runs_content_size` | 63.902 | 4.073 | **−93.6%** | `436240` |
| `inline_objects_content_size` | 64.458 | 2.418 | **−96.2%** | `436240` |
| `scroll_200000_operations` | 5.407 | 2.920 | **−46.0%** | `27997200000` |

Direct nested layout intentionally remains a forced full pass. Its small timing difference is treated as run variation, not as an optimization or regression claim.

### Change-specific isolated comparisons

| Change | Before ms | After ms | Reduction | Checksum |
|---|---:|---:|---:|---:|
| Font cache — large document | 323.963 | 17.857 | 94.5% | `500240` |
| Font cache — formatting runs | 63.902 | 4.771 | 92.5% | `436240` |
| Font cache — inline objects | 64.458 | 2.556 | 96.0% | `436240` |
| Childless Viewport positioning — scroll | 5.585 | 2.961 | 47.0% | `27997200000` |
| Incremental structural reuse — 10 edit round-trips | 167.020 | 1.903 | 98.9% | `10005600` |
| Dirty sizing — 100 nested invalidations | 4.593 | 2.857 | 37.8% | `1286600` |

The final confirmation medians for structural reuse, dirty sizing, and scrolling were 1.845 ms, 2.917 ms, and 2.920 ms respectively, consistent with the dedicated comparisons.

Change-specific logs are retained as:

```text
/tmp/grain-phase8-font-cache-*.log
/tmp/grain-phase8-viewport-*.log
/tmp/grain-phase8-incremental-before-*.log
/tmp/grain-phase8-incremental-after-*.log
/tmp/grain-phase8-dirty-before-*.log
/tmp/grain-phase8-dirty-after-*.log
```

### Additional scenarios and interpretation

- `large_document_lazy_content_size` reported a final median of **0.003 ms** with checksum `580240`. This is an explicitly estimated Lazy result and is not semantically identical to Accurate content size; its checksum is therefore intentionally different.
- Formatting and inline-object redraw indexes did **not** show a reliable speedup. The dedicated comparison was 211.576 → 205.129 ms for formatting and 356.282 → 354.035 ms for inline objects, with overlapping run variance and native drawing dominating the timings. No redraw performance win is claimed. Their checksum remained `450000`.
- Logs from `/tmp/grain-phase8-final-*.log` were recorded while another process was active and were excluded from every performance claim.

## 4. Build and demo verification

- Release `Grain` and all seven demo targets built successfully.
- `GUIDemo1`, `focus_demo`, `popup_demo`, `text_field_demo`, `view_layout_demo`, `ViewportDemo`, and `TextEditorDemo` each ran for three seconds using absolute executable paths and tracked PIDs.
- Every demo remained alive until terminated, produced an empty log, and was stopped with status `143`. Only processes started for the checks were terminated.
- These are launch smoke tests, not native behavior certification. Queued display-link destruction was not tested under ASan or interactively, and no real clipboard was read or written.
