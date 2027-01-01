# Sample Drop

A VST3 sampler instrument with 4 tabs of 4 sample cells. Each cell holds up to 8 audio files and
plays the one selected in its dropdown.

## Using it
* **Tabs and cells:** **ONSET**, **BODY**, **EXTRA** and **TAIL**, each with four cells. A cell is a
  complete sampler: up to 8 files, dropdown, undo history, selection, SPEED, LEVEL and delay. Every
  trigger plays all 16 cells and sums them. Click a cell to make Ctrl+Z and the status line refer to
  it. Tab names are in `Source/LayerConfig.h`.
* **Mute / solo:** **M** and **S** on every cell and on every tab. Mute wins; if anything is soloed,
  only soloed cells and tabs are heard. Muted sounds keep running silently.
* **Typing values:** double-click the number inside a knob. LEVEL can be typed up to +24 dB (the
  knob itself stops at 0). Double-click the ring, or Alt-click, to reset.
* **Randomise:** **Random sample** picks any loaded file of each cell on every play (never the same
  twice in a row). **Random lvl/speed** varies each play within the **RND** bar under each knob (drag
  sideways; double-click = off): LEVEL in +/- dB, SPEED in +/- semitones, around the knob or envelope.
  Burst shots each get new values. With either on, the cell and timeline waveforms show the latest
  shot (file, level, pitch); hover a cell's waveform to see and edit the selected file again.
* **Layout:** the four cells of a tab are slots on the left (file, S/M, level fader, undo/redo/clear,
  envelope switches). The selected slot fills the editor on the right: waveform with S/E markers,
  SPEED and LEVEL knobs with their Random knobs, burst rate, TAIL options and the envelope panel.
  Double-click the value under a knob to type it.
* **Style:** colours of the editor waveform, editor background, timeline waveform and window, plus
  the font (a condensed face, or Lucida Grande where installed). Saved for all projects.
* **Drop files** on a cell (several at once is fine). Formats: WAV, AIFF, FLAC, OGG, MP3 (Windows
  also reads other Windows Media formats).
* **One shot / Burst:** in **Burst**, holding Play (or a MIDI note) retriggers every cell each
  **RATE** ms (30 to 400); letting go stops the retriggering, and sounds already started ring out.
* **TAIL fires on release** (shown on the TAIL tab): off, TAIL triggers like the other tabs; on, it
  plays once when Play / the last held note is released. Its delays then count from the release.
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
  audio is kept in memory, no re-loading). History keeps the last 40 steps and at most 128 MB of
  removed audio per cell; loading a project starts with an empty history.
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
* **Timeline (lower panel):** a time axis in ms (0 = the trigger). The open tab's four cells are
  drawn in their colours with one delay **handle** each; the other tabs are faint behind them.
  **SCALE** sets the span, 100 to 5000 ms. Drag a handle to delay that cell; double-click resets it.
  The waveforms show SPEED (length) and LEVEL (height), knob or envelope, and follow edits live.
* **Play** is like MIDI note 60 (velocity 100). It needs the host to be processing audio (in REAPER:
  arm/monitor the track, or enable "Run FX when stopped").
* **Clear** removes all files. **Perf** toggles the live performance overlay.
* Resize by dragging the window edge / bottom-right corner. Size, files and selections are saved
  with the project (the files must still exist at the same path).

## Playback rules
* A note-on or pressing Play triggers (note number ignored). Velocity scales volume.
* Note-off matters only for Burst and for TAIL-on-release. All-notes-off / all-sound-off stop
  everything, without a tail.
* 32 voices per cell; when all are busy the oldest audible one is faded out (~5 ms) and reused.
* A file at a different sample rate than the project plays at the correct pitch (linear interpolation).

## Performance design
* Audio thread: no locks, no allocation, no reference counting, no virtual calls. MIDI bytes are
  parsed directly. Same-rate playback uses SIMD. Notes start sample-accurately. The Play button and
  the selection reach the audio thread through single atomics.
* Files decode on background threads (low priority), in chunks, and are published to the audio
  thread through atomic pointers. Removed samples are freed only after the audio thread has moved
  on, so a block in flight can never read freed memory.
* Burst timing is computed on the audio thread, sample-accurately (`Source/Trigger.h`).
* Random values are rolled once when a voice starts. Silent voices are advanced without mixing.
* All cells share one pool of loader threads. The timeline caches the other tabs as one image.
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
