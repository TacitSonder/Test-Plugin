# Sample Drop

A VST3 sampler instrument. Drop up to 8 audio files on the window, pick one from the
dropdown, optionally select part of it, and any MIDI note (or the Play button) plays it.

## Using it
* **Layers and tabs:** the plugin has two layers, **ONSET** and **BODY**, each on its own tab. A layer is a
  complete sampler: its own bank of up to 8 files, dropdown, undo history, selection, SPEED and LEVEL. Every
  MIDI note and the Play button trigger **all layers at once** and their sounds are summed. Dropped files go
  to the layer whose tab is showing. The timeline (and SCALE) below the tabs is shared and never moves: it
  draws every layer in its colour, with one delay handle per layer. The active tab is saved with the project.
  Adding a layer is a one-line change in `Source/LayerConfig.h` plus a colour in `UiTheme.h`.
* **Drop files** anywhere on the window (several at once is fine). Formats: WAV, AIFF, FLAC,
  OGG, MP3 (Windows also reads other Windows Media formats).
* **Dropdown** lists the loaded files; selecting one switches the waveform and the file that plays.
  Click the **x** at the right end of a row to remove just that file (later files move up).
* **Select a part of the file:** drag on the waveform. Drag either edge to adjust it,
  double-click to go back to the whole file. Only the selected part plays; the cut points get a
  ~1.3 ms fade so they never click. Each file remembers its own selection.
* **Zoom the waveform editor:** mouse wheel zooms around the pointer; shift + wheel (or a sideways
  wheel) pans; right-click for "Zoom to selection", "Zoom to fit", "Select whole file". A bar along
  the bottom shows which part of the file you are viewing.
* **Move the selection:** drag inside the selected area. Drag its edges to resize it.
* **Undo / Redo** (buttons, Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z): importing files (one drop = one step),
  Clear, removing a file, selection edits and delay drags. Removed files come back instantly (their
  audio is kept in memory, no re-loading). History keeps the last 40 steps and at most 512 MB of
  removed audio; loading a project starts with an empty history.
* **SPEED and LEVEL (right of the waveform):** SPEED is the playback rate, x0.25 to x4 (logarithmic,
  x1 in the middle; it changes pitch and length). LEVEL is the volume in dB (0 dB = unchanged): every halving of the knob position is -6 dB (50 % = -6, 25 % = -12, 12.5 % = -18); below -60 dB (the very bottom) is silence. Both apply live and knob
  moves are smoothed. Double-click a knob to reset it. Flip **ENV / KNOB** under a control to replace the
  knob with an envelope: click empty space to add a point (up to 8), drag points, double-click a point to
  remove it. The envelope plays over the length of the selected part of the file (left = start of the
  selection, right = its end). The first and last points only move up and down. The LEVEL envelope height follows the same scale as the knob (top = 0 dB, half = -6 dB, bottom = silence). Projects saved with the older dB-linear axis keep each point's loudness when opened. The default LEVEL
  envelope is a gate (instant start, hold, drop at the end); drag its second point to make an attack.
  **Zoom the envelope:** wheel = zoom time, Ctrl + wheel = zoom value, Shift + wheel = pan time,
  Alt + wheel = pan value (axis labels appear when zoomed; while dragging a point you see its exact
  values). **Right-click** the envelope for *Reset envelope* (back to flat x1 for SPEED, the gate for
  LEVEL), *Undo reset* (available right after a reset) and *Reset zoom*.
* **Timeline (lower panel):** shows the selected part on a time axis in ms (0 = the moment you
  trigger). **SCALE** sets how much time the panel spans, 100 to 5000 ms. The **handle** under the
  waveform delays the sound: drag it (or click the track) and the waveform slides along the ruler;
  double-click it to reset to 0. The waveforms show the current SPEED (length) and LEVEL (height),
  knob or envelope, and follow edits live. The delay is real: the file starts that many ms after the note.
  Each file keeps its own delay (saved with the project), ready for several players layered together.
* **Play** sends the same trigger as MIDI note 60 (middle C, velocity 100) so you can audition
  without drawing a note. It needs the host to be processing audio (in REAPER: arm/monitor the
  track, or enable "Run FX when stopped").
* **Clear** removes all files. **Perf** toggles the live performance overlay.
* Resize by dragging the window edge / bottom-right corner. Size, files and selections are saved
  with the project (the files must still exist at the same path).

## Playback rules (current)
* Any note-on starts the selected file's region at its original speed (note number ignored).
* Velocity scales volume (velocity / 127). Note-off is ignored: one-shot, the region plays to its
  end. All-notes-off / all-sound-off stop everything.
* 32 voices; if all are busy the oldest is restarted.
* A file at a different sample rate than the project plays at the correct pitch (linear interpolation).

## Performance design
* Audio thread: no locks, no allocation, no reference counting, no virtual calls. MIDI bytes are
  parsed directly. Same-rate playback uses SIMD. Notes start sample-accurately. The Play button and
  the selection reach the audio thread through single atomics.
* Files decode on background threads (low priority), in chunks, and are published to the audio
  thread through atomic pointers. Removed samples are freed only after the audio thread has moved
  on, so a block in flight can never read freed memory.
* Timeline modulation: no timer. An edit marks the outline stale and requests a repaint; it is
  rebuilt in `paint()`, at most once per frame. SPEED re-reads the audio columns; LEVEL only
  rescales the cached ones. The audio thread is not involved.
* Waveform: peaks are computed once at load. The outline is rebuilt only when the file or window
  size changes (cost proportional to window width). The waveform is a cached image; dragging a
  selection repaints only a thin transparent layer.

## How to find what is slow (three tools)

**1. Live overlay (real host, real machine): click Perf.** Refreshes twice a second.
* `load avg/max/peak`: audio time used as a % of the time available per block. `xruns`: blocks
  that took longer than their budget (turns red). `voices`: active voices.
* One row per measured section, with `avg` and `max` (this window), `peak` (whole session), `calls`:
  audio `processBlock`, `midi`, `voiceRender`, `trigLatency` (Play click to the block that starts it);
  loader `fileDecode`, `peakBuild`; UI `libCommit`, `libRemove`, `editorResize`, `menuBuild`,
  `wavePath`, `wavePaint`, `selPaint`, `tlPath`, `tlPaint`, `envPaint`, `modTable`, `libHistory`.
* To measure new code add an entry to `perf::Id` and `perf::kInfo` in `PerfMonitor.h`, then put
  `perf::ScopedTimer t (monitor, perf::Id::MyThing);` at the top of the code.
* Release build without any measurement code: configure with `-DSAMPLER_PERF_MONITOR=OFF`.

**2. Benchmarks (`SamplerBenchmarks`, run by GitHub on every push).** Each part is timed in
isolation against the real-time budget: idle block, 1/8/32 voices (same rate and rate conversion),
a 32-notes-per-block retrigger storm with fades, MIDI parsing, file decoding speed, waveform outline
at several widths, and the profiler's own overhead. Median and best of several runs; fails if a
budget is exceeded. Results appear on the workflow run page (summary) and as the `benchmark-results`
artifact. Compare the numbers between runs to spot slowdowns early. Add a new case in
`Benchmarks/Benchmarks.cpp` whenever you add a performance-critical feature.

**3. Tests (`SamplerTests`, also run by GitHub on every push).** They check the audio output
sample by sample, region fades, removal while playing, memory safety, project state, and the report.

Local build of the developer targets (optional):
`cmake -B build -DSAMPLER_BUILD_TESTS=ON -DSAMPLER_BUILD_BENCHMARKS=ON`
