# Zancle review implementation

This log covers A1–D4 of the [follow-up review](ZANCLE_REVIEW_FOLLOWUP.md) at `e5abd2cc7`. The comparisons below use that revision as the baseline. The [older review](ZANCLE_REVIEW.md) has its own backlog.

## Frame costs

I ran [FrameCosts.cpp](test/benchmarks/FrameCosts.cpp) on Windows x64, Clang/UCRT64, static Release, desktop OpenGL on an NVIDIA GeForce RTX 4090. Both builds used the same local SDL checkout at `8505b73ad` and the same dependency cache. SDL differs from the repository pin. Each executable ran three times in alternating order. Each row uses five warmups then 41 measured groups per run. The two statistics are the median of the three run medians and the median of the three run p95 values (sorted index 38). See the [per-run samples and counters](test/benchmarks/review-windows.csv).

**All times below are microseconds on the calling thread.** Each row is a separately timed workload. A smaller time for a larger workload can occur across runs. Recording excludes display, GPU execution and presentation. The rows marked “through flush” include staging, the GL upload and draw submission. They still exclude GPU completion. None of these numbers is a headset frame-time estimate.

| Workload per timed group | Before median | After median | Before p95 | After p95 |
|---|---:|---:|---:|---:|
| 256 outlined circles, GPU batch, through flush | 6,992.6 | 157.6 | 7,412.4 | 181.2 |
| 256 filled circles, GPU batch, through flush | 1,622.1 | 52.7 | 1,733.5 | 56.0 |
| 256 outlined circles, GPU batch, recording | 7,295.6 | 137.9 | 7,692.8 | 141.6 |
| 256 filled circles, GPU batch, recording | 1,653.4 | 45.1 | 1,763.8 | 51.3 |
| 256 outlined circles, CPU batch, recording | 137.6 | 136.4 | 162.9 | 142.4 |
| 256 filled circles, CPU batch, recording | 46.0 | 45.6 | 63.6 | 50.0 |
| 256 instanced draws with streamed base mesh | 8,129.3 | 87.2 | 10,352.7 | 107.0 |
| 256 instanced draws, opt-in mesh reuse after change | 8,373.1 | 56.6 | 10,158.2 | 70.0 |
| 1,000 joystick updates, no devices | 63.3 | 35.2 | 145.5 | 37.4 |
| Idle event wait requesting 1 ms | 10,410.4 | 1,000.9 | 10,547.1 | 1,080.4 |
| One ImGui background rectangle, render only | 33.7 | 0.5 | 71.5 | 0.6 |
| 128 mapped labels, layout each draw | 25.1 | 25.0 | 70.5 | 25.4 |
| 128 cached labels | 23.7 | 8.8 | 38.7 | 9.1 |
| 100 local TCP packets of 256 bytes | 563.0 | 560.2 | 636.0 | 615.1 |
| 256 copies of a task on one worker | 19.8 | 19.5 | 20.2 | 20.1 |

- The instancing test uploads 64 floats per draw on one handle. Instrumented fence inserts and client waits with nonzero timeouts both fell from 256 to zero per group. The driver now handles store replacement. Streamed draws make 512 `glBufferData` calls per group, or 256 with the base mesh cached. The previous path made 256 plus mapped writes. Driver-internal stalls and allocations remain possible.
- ImGui VAO creations fell from one to zero per warmed render. The test still observes two buffer uploads. Joystick updates went from 1,000 SDL malloc calls to zero. TCP went from 100 ordinary caller-thread C++ allocations to zero. TCP timing and worker throughput were nearly unchanged. Counters cover the last timed group, the current thread's ordinary `operator new`, SDL's malloc hook and the listed GL entry points. They do not measure all process allocations.
- The first mapped label took 305–332 µs before and 5.8–10.1 µs after prewarming its actual adjacent pairs at load time. This shifts work to initialization. Static layout caching already existed in `GlyphMappedText`. Warm timing varied substantially across runs, so the static-label difference is not evidence of a separate layout optimization.
- The controlled audio comparison uses the same synthetic reader on both sides. A requested 2 ms sleep took about 15.5 ms on this Windows timer. Calling that reader synchronously took 15,510.3 µs median and 17,520.8 µs p95. Taking an already published block from `PcmReadAhead` took 0.2 µs for both. The producer's work and the wait for readiness are outside the queued measurement. This isolates the mixer handoff. It does not measure real codec throughput or the frequency of underruns. A separate regression blocks the producer and checks that an empty read returns immediately.

## Mixer under delayed I/O

[AudioMixer.cpp](test/benchmarks/AudioMixer.cpp) measures the engine read inside the actual playback callback. It links a private null backend and runs four looping sounds alongside streamed WAV music. Each trial covers 1,800 callbacks of 64 frames at 48 kHz. Each stream read during measurement requests a 2 ms sleep, with a 105 ms stall every twentieth read. Different chunk sizes change the number of reads. The null device's callback cadence and Windows timer resolution affect these results. Elapsed time includes any scheduling delays during the callback.

| Workload | Median of callback medians | Median of callback p99 | Worst callback across three runs | Mixer reads per run | Mixer ordinary new calls per run | Music underruns by run |
|---|---:|---:|---:|---:|---:|---|
| Original, immediate start | 2.4 µs | 15,554.5 µs | 110,550.2 µs | 25 | 1 | No counter |
| Updated, immediate start | 2.5 µs | 31.0 µs | 97.6 µs | 0 | 0 | 2, 0, 8 |
| Updated, 200 ms head start | 4.2 µs | 19.9 µs | 94.5 µs | 0 | 0 | 0, 0, 0 |

An initial four-block queue with 20 ms blocks produced 81–86 empty refills per run. Increasing blocks to 40 ms and retaining valid prefetched data on the first play reduced this to 0–8. The updated immediate-start runs performed 64–65 reads on the decoder worker. The preloaded runs did 60 during measurement. Prepare music during scene loading if the first audible frame matters. The 200 ms lead is a benchmark condition, not a required sleep. The original implementation stalls the entire mixer on a slow read, so its lack of an underrun counter cannot be interpreted as zero glitches.

## Compile costs

Five serial paired trials per workload, alternating order, using the Release compilation database without time tracing or linker-selection flags. All are median wall seconds for recompiling the indicated code. The isolated third-party implementations still compile on a clean build.

| Edited code | Before | After |
|---|---:|---:|
| Miniaudio wrappers | 15.102 | 1.246 |
| Error and stream I/O | 7.437 | 1.599 |
| Image operations | 6.867 | 0.471 |
| CPU and persistent batch units together | 6.477 | 4.668 |

The two batch objects' combined text size reported by `llvm-size` fell from 183,318 to 99,933 bytes. Timings depend on host load, especially parallel builds. These measurements support shorter edit cycles. They do not establish an end-to-end clean-build improvement.

## Changes and migration

### A1, A5 and B3 — input

The per-window joystick snapshot compares SDL instance IDs, resets history on replacement and only reports a nonzero delta that meets the threshold. Topology changes trigger enumeration. Idle input updates reuse open handles. The event wait caps the SDL wait by the remaining deadline, leaving dispatch to the ordinary multi-window path. The virtual SDL probe observed zero movement events at threshold zero and a disconnect followed by a connect on same-slot replacement. The unit test also covers equality at a positive threshold, accumulated small movements and button history.

### A2 and B4 — audio

Only the mixer applies seeks to a live sample cursor or stream chunk. A queued seek reports the requested frame. Otherwise time queries use the last published mixer position. Requests can coalesce. Custom stream `onSeek` hooks now run on the mixer before the next read, including when a paused source resumes. They must be safe for that thread. The bundled miniaudio change consumes a pending request before calling the source, preserving a new request posted during the callback. Keep this local change in mind on dependency updates.

A sound pins the immutable sample storage it started with. Music pins its decoder. Reassigning the original handle leaves active playback on the original source. Public getters still refer to the caller's handle. Keep that handle, any custom input stream and external backing memory alive. The music worker decodes up to four 40 ms blocks ahead. The mixer discards outdated generations after a seek and plays silence without advancing on starvation. `Music::getUnderrunCount()` exposes those events. Each music instance creates a worker and joins it during destruction. Avoid constructing or releasing a blocking source in a frame-critical loop.

### A3, A4, A6, B1 and B2 — graphics

Stencil clears invalidate the affected cached state. Existing text observes an atlas replacement via a font revision. Deferred draws borrow the shader and texture, including font atlases, until submission. Flush before replacing, mutating or destroying a borrowed resource. Temporary texture and font arguments are rejected on the borrowing overloads. Debug builds track outstanding batches per resource. These checks do not extend lifetimes in Release.

Both batch types now tessellate into the same reusable CPU vertex and index arrays. Persistent submission transfers only the needed ranges and preserves the submitted prefix across redraws. GPU memory remains triple buffered. Reserve expected geometry at load time with `reserveAutoBatchTriangles` or `reserveAutoBatchQuads`. This trades CPU staging memory and a contiguous copy for predictable reads and avoids generating two copies of the tessellator. A disabled immediate draw returns empty geometry. For an edit that works in every mode use the callback before submission.

```cpp
target.drawEdited([](za::BatchedGeometry geometry) {
    for (auto& vertex : geometry.fill)
        vertex.color = za::Color::Red;
}, rectangleData);
```

Instance uploads use one reusable CPU staging array per VBO and one replacement of the GL store per touched handle per draw. This delegates retirement to GL. Call `VBOHandle::reserveBytes` for the combined attributes in a draw and inspect `getCapacityBytes()` to verify staging capacity. The persistent geometry buffers keep only the latest fence per submitting context. Exceeding the binder's handle or attribute limits cancels the draw. Both instancing settings accept `meshRevision`. Leave it at zero for mutable geometry. For a stable mesh, use a nonzero revision unique to that VAO's contents and change it whenever vertices or indices change.

### A7 and B5 — packet ownership and recurring work

Moved-from packets reset their cursor and validity. A partial packet send keeps the serialized bytes and progress on that socket. Retry with the same packet until complete. A different packet on that socket is rejected while a partial send is pending. Other sockets maintain independent progress. Receive staging retains capacity up to 1 MiB and custom deserialization still runs.

Use `GlyphMappedText` for repeated static labels. For dynamically laid-out text, pass representative UTF-32 text in `GlyphLoadSettings::kerningText` when loading the mapping. The glyph table reserves its known size. ImGui reuses a context-owned VAO and the render target restores its state after the UI. ES flips keep separate high-water scratch textures for linear and sRGB content.

### C1–C3 — value types, contracts and removal

- String operations handle aliased views containing the terminator. Unique pointer assignment stages the incoming deleter before releasing chained ownership. Invalid file offsets preserve a pending peek. Text containing only ignored carriage returns has empty bounds. Sound buffers reject empty and incomplete sample frames.
- Mutable spans require a live lvalue owner. Glyph loading uses `.codePoints = {data, count}` in place of separate pointer and count fields. A direct mapped-text draw requires render states with an atlas texture. Mapping setters reject temporary resources.
- `FixedFunction<Signature, Size>` requires copyable targets. Use `FixedFunction<Signature, Size, false>` for move-only captures. `ThreadPool::Task` and effects are movable. `postCopies` requires a copyable callable. Move a named effect into the setter. Empty tasks fail immediately in Release as well as Debug to protect the worker shutdown protocol.
- Removed the inactive ImGui upload strategy, polling of stub sensors, obsolete flip helper, unused fence offsets and streaming reset helper, redundant stream clear and duplicated EGL source lists. The platform-specific worker wake strategy and CPU batching remain supported.

### D1–D4 — packaging

Miniaudio implementation, image codecs and filesystem code compile separately. ImGui lists sources explicitly and includes demo symbols when requested with `ZA_BUILD_IMGUI_DEMO=ON` or when building examples. Seven implementation headers moved under `src`. Downstream code including those internal GL or audio helpers needs to migrate. The installed ImGui internal include now has its dependencies. The CMake policy guard preserves the declared minimum. Module options resolve transitively and System propagates libatomic when needed. Rebuild consumers because public layouts and callable types changed.

## Verification and limits

| Suite | Release passed | Debug passed |
|---|---:|---:|
| Audio | 8 | 15 |
| Base | 263 | 263 |
| System | 124 | 128 |
| Window | 9 | 9 |
| Graphics | 59 | 59 |
| Network | 21 | 21 |
| ImGui | 1 | 1 |
| **Total** | **485** | **496** |

No failures in the selected runs. Release skipped seven audio device tests. Debug used miniaudio's null backend. The GLUtils runner registered no cases. Its persistent-buffer regressions ran in Graphics. Graphics excluded MultiContext, WindowHandle and RenderWindow. Window excluded clipboard, mouse, keyboard, window creation, cursor and Vulkan groups. Network excluded external Connection and IpAddress cases. The virtual SDL input probe additionally used a test-only SDL virtual joystick driver.

The old install failed to compile eight of 465 headers independently. All 459 current installed headers compiled in isolation and both external consumers built, linked and passed. System-only built successfully. Configuring ImGui with its dependencies explicitly off produced the expected Graphics, Window, GLUtils and System targets.

Unverified areas include physical audio and controllers, headset frame timing, multi-context stereo, ES/WebGL including MSAA flips, 32-bit libatomic, the minimum CMake release, shared libraries on supported platforms, non-Windows builds and race-detector coverage. The project disables DLL builds on Windows. The desktop benchmarks cannot establish GPU completion time, all driver costs or sustained performance on a target headset.

## Reproduction

Use a fresh install prefix so obsolete private headers cannot linger from an earlier install. The optional benchmark target requires a static desktop build with SDL3, ImGui, Network and the test suite. Run it from the repository root with the test font present. Use the same compiler, build flags and dependency sources for both revisions.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DZA_BUILD_TEST_SUITE=ON -DZA_RUN_DISPLAY_TESTS=ON
cmake --build build --target all zancle-frame-costs zancle-audio-costs
build/bin/zancle-frame-costs.exe
build/bin/zancle-audio-costs.exe
build/bin/zancle-audio-costs.exe --preload
cmake --install build --prefix "$PWD/stage"
python test/install/check-headers.py "$PWD/stage" --compiler clang++ -j 6
cmake -S test/install -B consumer -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/stage"
cmake --build consumer
ctest --test-dir consumer --output-on-failure
```

For the old executable, use the same benchmark source and its target definition with `ZA_BENCHMARK_BASELINE` defined against the unmodified baseline libraries and headers. That switch exists only in the benchmark. It omits the new mesh revision and kerning fields and runs the synchronous audio control. The original measurements used separately compiled benchmark executables with the matching static libraries. For the compile comparison, export `compile_commands.json` in both builds, remove tracing, and time the same named compile commands individually, alternating the old and new builds. Include both drawable batch objects for the combined row.

For the null-device comparison, compile the same `AudioMixer.cpp` with the baseline headers and libraries and `ZA_BENCHMARK_BASELINE`. In a separate build copy, take the `Unity/Miniaudio.cpp` include out of the old `MiniaudioUnity.cpp` and compile that old implementation as a separate source of the benchmark. This lets the callback instrumentation wrap only the engine call. Apply `MA_ENABLE_ONLY_SPECIFIC_BACKENDS` and `MA_ENABLE_NULL` to both sources. The production library has no timing hooks.
