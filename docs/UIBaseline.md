# Grain UI Baseline

## 1. Source baseline

- Branch: `rebuild/text-editor-core`.
- HEAD: `54dc9b7` (`textfield refactoring`).
- The UI completeness plan and these Phase 0 documents/benchmarks were added without changing production behavior.

Revalidate the branch, working tree, and results before each later phase. Benchmark timings are machine- and build-specific; compare only equivalent builds on the same machine.

## 2. Automated test baseline

Command:

```bash
build-catch311/tests/GrainTests
```

Result:

```text
test cases:  1131 |  1128 passed | 3 failed
assertions: 70178 | 70174 passed | 4 failed
```

Exit code: `42`, caused only by these established unrelated failures:

1. `Font invalid name` — one failed assertion.
2. `LadderFilterNode defines its audio connectors` — one failed assertion.
3. `Vec2 CSV parsing` — two failed assertions.

Do not attribute these failures to UI work or modify them as part of the UI plan.

## 3. UI benchmark baseline

Configure and run:

```bash
cmake -S . -B build-bench-release
cmake --build build-bench-release --target GrainUIBenchmark --parallel 2
build-bench-release/benchmarks/GrainUIBenchmark
```

Recorded output:

```text
nested_layout_100_passes_rounds=7
nested_layout_100_passes_median_ms=3.280
nested_layout_100_passes_checksum=1400000
large_document_content_size_rounds=5
large_document_content_size_median_ms=279.033
large_document_content_size_checksum=500240
formatting_runs_content_size_rounds=5
formatting_runs_content_size_median_ms=54.515
formatting_runs_content_size_checksum=436240
inline_objects_content_size_rounds=5
inline_objects_content_size_median_ms=54.012
inline_objects_content_size_checksum=436240
scroll_200000_operations_rounds=7
scroll_200000_operations_median_ms=3.229
scroll_200000_operations_checksum=27997200000
```

### Scenario definitions

- **Nested layout:** depth 4, four child Views per level, two fixed-size Components per View, 100 complete layout passes per measured round, seven rounds.
- **Large document:** 1000 paragraphs using Helvetica 12 with a fixed document format; one eager `ParagraphLayoutView::contentSize()` call per round, five rounds.
- **Formatting runs:** 200 paragraphs with repeated two-grapheme bold ranges every four graphemes; one eager content-size call per round, five rounds.
- **Inline objects:** 200 paragraphs with fixed-size inline images every eight graphemes; one eager content-size call per round, five rounds.
- **Scrolling:** 200,000 iterations, each performing `setScrollPosition()` and `scrollBy()` with checksum accumulation; seven rounds.

Document and View setup is outside the timed region. Checksums are printed to make the work observable and to detect accidental scenario changes.

The existing `GrainTextEditorBenchmark` was also run before UI changes and reported `median_ms=81.826` for 500 insertions into a 2048-character document.

## 4. Conventions and manual verification

- Engineering contracts: `docs/UIConventions.md`.
- Native/manual checklist: `docs/UIManualVerification.md`.
- Implementation phases: `docs/UICompletenessPlan.md`.

## 5. Initial optimization interpretation

The eager large-document content-size path is the dominant measured cost. Nested layout and scrolling are much cheaper in the current scenarios, but their full-tree and repeated-geometry behavior still needs coverage before optimization. Formatting and inline-object scenarios provide separate baselines for the per-line run/object scans identified in the audit.

## 6. Later measured results

Phase 8 comparisons, additional scenarios, correctness results, and native-verification limits are recorded in `docs/UIPhase8Results.md`. Phase-by-phase implementation status is in `docs/UIPhaseProgress.md`.
