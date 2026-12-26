# Zancle review follow-up

**Revision `e5abd2cc7` · Windows x64 · Release · review only**

See the [implementation, migration notes and paired measurements](ZANCLE_REVIEW_IMPLEMENTATION.md) for the subsequent fixes. Source paths and line numbers below refer to the original revision.

I would fix the event-loop hang and audio ownership first. For frame time, start with procedural geometry and instance streaming. Both have measured costs large enough to matter at 90 Hz. For iteration time, separate the miniaudio implementation from the wrappers.

This is a follow-up to [the existing review](ZANCLE_REVIEW.md) and [fixes log](ZANCLE_REVIEW_FIXES.md). Numbers prefixed with # refer to that review. The table gives an order for landing changes. P0 covers hangs and concurrent memory access, P1 covers correctness hazards and frame stalls, and P2 covers the remaining improvements. **Reproduced** means a local probe observed the failure. **Measured** means the timing or count was recorded. **Source** means a specific code path supports the finding, with runtime verification still open.

| Priority | Start here | Acceptance check |
| --- | --- | --- |
| P0 | A1 joystick polling, A2 audio cursor ownership | An idle event queue drains. Concurrent offset reads and seeks never access mutable mixer state. |
| P1 | A3–A7 rendering, input identity, object lifetime and packet state | Pixel and lifecycle tests pass in Release, including resource replacement and moved-from reuse. |
| P1 | B1–B4 batch storage, instance uploads, input and audio refills | No mapped reads, no per-draw waits in steady state, no allocation for an unchanged controller list, no blocking decode on the mixer. |
| P1–P2 | C and D API invariants, cleanup and build structure | Invalid calls fail at compile time where feasible. Every supported installed header compiles. Wrapper edits avoid recompiling the codec engine. |

The event-loop hang, same-slot controller replacement, stencil mask, font reload and moved packet are additional reproducible cases beyond the prior review. B1 and B2 quantify two existing concerns. A2 extends the stream-seek finding to ordinary buffered sounds and time queries.

## A. Correctness and lifetime

### A1 · P0 · A stationary controller can keep the event loop running forever — reproduced

[WindowBase.hpp](include/Zancle/Window/WindowBase.hpp#L422) allows a threshold of zero. [SDLWindowImpl.cpp](src/Zancle/Window/SDLWindowImpl.cpp#L757) refills an empty queue, and [the axis test](src/Zancle/Window/SDLWindowImpl.cpp#L867) accepts `abs(current - previous) >= threshold`. After each event the stored value is current. The next empty poll generates another event for zero movement. A normal `while (auto event = window.pollEvent())` loop can starve rendering.

A hidden 32×32 window and one stationary virtual axis yielded **256 movement events in 256 bounded polls** at zero. At 0.1 it drained, both before and after the zero test. Require a positive delta as well as meeting the threshold. Test a stationary device, a real change at zero, and equality at a positive threshold. Bound the test loop so a regression cannot hang CI.

### A2 · P0 · The game and mixer threads both own playback state — source, extends #41

- [Sound.cpp](src/Zancle/Audio/Unity/Sound.cpp#L67) checks a plain cursor, computes the remaining length, reads the cursor again to choose a copy address, then advances it. [setPlayingOffset](src/Zancle/Audio/Unity/Sound.cpp#L184) assigns that same cursor from the caller. A seek between the length and address calculations can make the copy run beyond the samples. [getCursor](src/Zancle/Audio/Unity/Sound.cpp#L123) also reads it without synchronization. Merely polling the time during playback can race.
- [MiniaudioUtils.cpp](src/Zancle/Audio/Unity/MiniaudioUtils.cpp#L375) forwards time queries to the data source. The innocently named `getFrameIndex` also **posts a seek** to miniaudio. The engine [consumes it during playback](extlibs/headers/miniaudio/miniaudio.c#L65368) and [queries the source cursor](extlibs/headers/miniaudio/miniaudio.c#L67978) when there is no pending seek.
- [SoundStreamStateImpl.cpp](src/Zancle/Audio/Unity/SoundStreamStateImpl.cpp#L136) reads and advances a vector cursor and sample counter. [Offset queries](src/Zancle/Audio/Unity/SoundStreamStateImpl.cpp#L214) read the counter directly. [Setting the offset](src/Zancle/Audio/Unity/SoundStreamStateImpl.cpp#L261) clears the vector, resets both counters and calls the seek callback on the caller as well. The atomic streaming flag cannot protect these operations.

Keep the mutable cursor and chunk on one thread. Use a single seek path, publish a frame position once per callback, and define what a time query returns while a seek is pending. Split conversion from dispatch and propagate failures before changing state. An atomic cursor alone would still allow the length and address to come from different frames. Exercise short buffers, end-of-buffer seeks, looping, rapid seeks and independent time polling under a race detector. Also close [#38](src/Zancle/Audio/SoundBuffer.cpp#L75) by keeping attached sample storage alive through replacement, with reclamation off the mixer.

### A3 · P1 · Clearing the target can silently change stencil results — reproduced

[prepare](src/Zancle/Graphics/RenderTarget.cpp#L330) opens the stencil **write** mask and stores all ones in the cached mode. [applyStencilMode](src/Zancle/Graphics/RenderTarget.cpp#L1359) uses the same member for the **comparison** mask and the write mask. [The next draw](src/Zancle/Graphics/RenderTarget.cpp#L1451) can skip setting the comparison mask because the cached mode appears current.

On a depth24/stencil8 target, clear to stencil 0, draw a rectangle with Equal, reference 0 and mask 1, clear to black with stencil 2, then draw white with only the mask changed to all ones. The center red channel was **255**, expected **0**. Resetting GL state after the second clear returned 0. Invalidate the affected stencil state or track the two masks separately. Test color-only and stencil clears with consecutive masked draws. A full GL reset here would add unnecessary work.

### A4 · P1 · Reloading a font makes existing text disappear — reproduced

[Font's move assignment](src/Zancle/Graphics/Font.cpp#L159) replaces the atlas while the font object's address stays the same. [Text::setFont](src/Zancle/Graphics/Text.cpp#L42) short-circuits on that address, [TextBase](include/Zancle/Graphics/TextBase.inl#L143) trusts its dirty flag, and [draw](src/Zancle/Graphics/RenderTarget.cpp#L548) combines old geometry with the new atlas.

Draw “Hello” at size 30 using the test font `tuffy.ttf` on a black 128×64 target. Assign a freshly opened copy of the same font to the same object and redraw. Lit pixels went **518 → 0 → 518**, with the last result after changing and restoring the string. Extend [the assignment test](test/Graphics/Text.test.cpp#L644) to draw. Give the font object a revision that changes on atlas replacement and compare it before cached layout or bounds are returned. Avoid invalidating all text for an unrelated glyph insertion.

### A5 · P1 · Replacing a joystick in one polling interval loses both events — reproduced

[JoystickManager](src/Zancle/Window/JoystickManager.cpp#L219) removes disconnected IDs then immediately reuses vacant slots. [The per-window snapshot](src/Zancle/Window/SDLWindowImpl.cpp#L837) compares only the connected bits. Detaching virtual device 4 and attaching device 5 before the next poll produced **zero disconnects and zero connects**. Removing device 5 later produced one disconnect. Button and axis history can cross device boundaries.

Store an instance ID or connection generation alongside the slot. On replacement emit disconnect, reset history and emit connect in order. Cover a held button, two windows and a replacement with fewer axes. For ImGui, also clear [the gamepad capability](src/Zancle/ImGui/ImGuiContext.cpp#L342) when the last device disappears so held keys are released (#26).

### A6 · P1 · Deferred draws borrow objects beyond the call — source

[draw(const Texture&)](src/Zancle/Graphics/RenderTarget.cpp#L444) saves an address in [RenderStates](include/Zancle/Graphics/RenderStates.hpp#L47). The [batch comparison and flush](src/Zancle/Graphics/RenderTarget.cpp#L1117) can use it after a temporary has expired. Moving a texture also transfers its native ID to another object. [The move constructor](src/Zancle/Graphics/Texture.cpp#L150) leaves the source generation unchanged, while assignment increments it. A generation check after destruction already requires a live object. A flush after mutation cannot reconstruct old contents.

Make the lifetime through submission explicit for textures, font atlases and shaders. Reject rvalue resources on borrowing overloads, and provide a clear submission boundary before moves, mutation or destruction. Add debug checks for outstanding borrows or batch stable resource handles if deferred ownership is required. Test both a temporary at compile time and a resource moved between draw and display. Avoid adding reference-count traffic to every vertex.

### A7 · P1 · Moving a packet leaves its cursors out of range — reproduced

[Packet](include/Zancle/Network/Packet.hpp#L78) defaults its moves. [Vector](include/Zancle/Container/Vector.hpp#L229) empties its source, while the scalar positions and validity flag survive. Serialize and extract a U32, then move-construct another packet. The source reported **size 0, read position 4, valid true**. [The read checks](src/Zancle/Network/Packet.cpp#L275) rely on a valid position when subtracting it from size. Unsigned subtraction can wrap.

Transfer the data and positions together, restore the source to the same state as a fresh packet, and guard subtraction. Test move construction, assignment, a failed extraction and immediate reuse. The send offset belongs with socket-specific pending bytes (#55).

## B. VR frame time and steady-state work

### B1 · P1 · Shapes read vertices back from a write-only mapping — measured, extends #1

[GLPersistentBuffer](src/Zancle/GLUtils/GLPersistentBuffer.cpp#L100) requests write-only persistent storage. [Shape generation](src/Zancle/Graphics/DrawableBatchImpl.inl#L526) reads it again to repeat the first point, [remap UVs](src/Zancle/Graphics/DrawableBatchImpl.inl#L588), compute [outline normals and joins](src/Zancle/Graphics/DrawableBatchImpl.inl#L621), and finalize the outline. These reads violate the mapping contract and can be very slow. [GPU storage is the default](include/Zancle/Graphics/RenderTarget.hpp#L1224).

**Elapsed time on the submitting thread to record 256 circles**, in milliseconds, on an RTX 4090. Four separate runs. Each cell gives the range of the per-run statistic.

| 32 points per circle | CPU median | GPU median | CPU p95 | GPU p95 |
| --- | ---: | ---: | ---: | ---: |
| Fill only | 0.044–0.064 | 1.61–1.72 | — | — |
| Fill and 1 px outline | 0.137–0.209 | 6.99–7.82 | 0.139–0.239 | 8.30–20.85 |

Each run used a 128×128 render texture, radius 3, 45,000 pre-reserved triangles, a 200,000-vertex flush threshold, five warm-ups and 41 timed groups. The p95 estimate uses sorted sample 39 of 41. Only the draw calls were timed. Clear and display were outside the interval. These are storage-path comparisons for one workload. They exclude GPU completion and headset presentation. The outlined GPU median alone takes roughly two thirds of an 11.11 ms budget at 90 Hz.

**Immediate mitigation** — use `AutoBatchMode::CPUStorage` for batches dominated by procedural shapes. Measure the complete frame before changing the global default. Prefer one tessellator working on reusable CPU storage with a contiguous upload. Keep a direct streaming path for inputs that can be emitted in one pass without reading the destination. Reserve at scene load, record capacity growth, and verify identical pixels for outlines, textures and mirrored transforms.

**API issue** — [BatchedGeometry](include/Zancle/Graphics/BatchedGeometry.hpp#L17) explicitly allows inspection and mutation. In [disabled batching](src/Zancle/Graphics/RenderTarget.cpp#L817), a scope guard submits before the caller can edit the returned spans. Editing a rectangle's fill to red before display produced red in both batched modes and **white** with batching disabled. Expose a CPU-side edit callback before submission, or split geometry construction from submission. This also removes the incentive to expose readable spans into write-only storage.

### B2 · P1 · Instance uploads serialize submission and then retire fences quadratically — measured and source, extends #2

[Every upload](src/Zancle/Graphics/VBOHandle.cpp#L79) checks for overflow, and [every submitted binder](src/Zancle/Graphics/InstanceAttributeBinder.cpp#L111) commits each touched VBO. The [buffer](include/Zancle/GLUtils/GLPersistentRingBuffer.hpp#L425) restarts from zero by draining all fences.

I counted GL calls around 256 instanced quad draws on one handle with 64 floats per upload, after eight warm-up draws. **256 fence inserts, 256 nonzero-timeout client waits** per group. In one run 249–256 waits per group returned `GL_CONDITION_SATISFIED`. The five groups took 4.35–7.70 ms each. Later elapsed times varied from tens of milliseconds to seconds on the same machine. The call counts held. The elapsed time includes all submission work and scheduling. The wait counts are the more reliable finding. It cannot be attributed entirely to the waits.

A warm-up upload of 16,384 floats with `glFinish` outside timing reduced the first group's waits to one. Each following group again issued 256 waits, now concentrated at rollover. Reserving more space alone postpones the work.

- [Marker storage](include/Zancle/GLUtils/GLPersistentRingBuffer.hpp#L112) has eight inline entries. A group of 256 can spill to the heap. [Erasing the front](include/Zancle/GLUtils/GLPersistentRingBuffer.hpp#L402) repeatedly shifts up to 32,640 subsequent entries over a full drain. Marker offsets are recorded but never consumed. [Waiting in handleOverflow](include/Zancle/GLUtils/GLPersistentRingBuffer.hpp#L343) cannot reduce the write cursor.
- Use pre-sized rotating upload regions, fenced once per submitted region in its owning context. Recycle a region only after its consumers finish. Define a bounded overflow policy and preserve rollback of unsubmitted bytes. Track high-water bytes, spills and blocking wait time by context. If keeping markers temporarily, consume via a head index. Avoid treating a single eye or render-texture display as a global frame boundary.
- [The base mesh](src/Zancle/Graphics/RenderTarget.cpp#L683) is streamed on each call, including [indexed draws](src/Zancle/Graphics/RenderTarget.cpp#L706). Allow an immutable mesh or pre-bound geometry for repeated quads, with a separate instance stream.

**Separate correctness defect** — the [ninth distinct VBO](src/Zancle/Graphics/InstanceAttributeBinder.cpp#L132) becomes current and receives its upload *before* the [eight-handle limit](include/Zancle/Graphics/InstanceAttributeBinder.hpp#L296) is checked. Release logs “upload ignored” but setup can still reference that handle. The destructor neither commits nor rolls it back. Preflight capacity and mark the draw failed on overflow, including the 17th setup. Verify zero submission and complete rollback at both boundaries. Also test duplicate-handle uploads on ES (#10).

### B3 · P1 · Empty event polling allocates and short timeouts oversleep — measured

[JoystickManager::update](src/Zancle/Window/JoystickManager.cpp#L185) polls SDL, gets a newly allocated ID list and frees it each time. This also happens [while refilling events](src/Zancle/Window/SDLWindowImpl.cpp#L920). With SDL's allocation hook installed before initialization, **1,000 warmed updates with zero devices produced 1,000 SDL malloc calls**. The count is for direct updates, independent of how many windows poll per frame.

Enumerate once, enable add/remove notifications selectively, and route them before [window-specific dispatch](src/Zancle/Window/SDLWindowImpl.cpp#L1148). Keep manual joystick updates working without a window. Combine with A5, and read each hat once for both axes. Test zero steady-state allocations for zero, one and several devices.

[waitEvent](src/Zancle/Window/SDLWindowImpl.cpp#L730) sleeps in fixed 10 ms increments despite [a maximum timeout](include/Zancle/Window/WindowBase.hpp#L164). Four empty 1 ms waits in one run took **10.17–10.74 ms** each. Wait for the lesser of the remaining budget and the next required device poll. Use an event wake-up where possible, dispatch the received event once, and retain the infinite-wait convention.

### B4 · P1 · Music refill takes locks and does file work on the mixer — source, #49

[The stream callback](src/Zancle/Audio/Unity/SoundStreamStateImpl.cpp#L118) synchronously calls [Music::onGetData](src/Zancle/Audio/Unity/Music.cpp#L101), which takes the loop lock, resizes the buffer and calls [MusicReader::seekAndRead](src/Zancle/Audio/MusicReader.cpp#L134) under a second lock. A tenth of a second at 48 kHz stereo is 9,600 samples per refill. Capacity reuse helps allocation, but resizing from empty can initialize data immediately overwritten by decoding. A first allocation, a slow custom stream or contention can delay every sound sharing the device.

Prefill fixed PCM blocks away from the mixer. Let the callback consume ready frames from a bounded single-producer/single-consumer queue, output silence on underrun and increment a counter. Carry a seek generation so old blocks cannot reappear. Coordinate this with A2. Verify callback p99, worst-case duration, allocations and underruns with a deliberately delayed reader and several simultaneous sounds.

### B5 · P2 · Recurring work to remove from rendering and networking — source

| Path | Cost and targeted change |
| --- | --- |
| [Mapped text](src/Zancle/Graphics/DrawableBatchImpl.inl#L1427) | [The API describes cached layout](include/Zancle/Graphics/RenderTarget.hpp#L430), but a preloaded mapping still leaves character counting, traversal and [kerning](include/Zancle/Graphics/TextUtils.hpp#L402). [New pairs](src/Zancle/Graphics/FontFace.cpp#L222) can load glyphs and grow a map. Cache layout for static HUD labels, prewarm actual pairs for dynamic labels and reserve known mapping sizes. Measure first use separately from steady state (#17, #20). |
| [ES framebuffer flip](src/Zancle/Window/WindowContext.cpp#L262) | One exact-size scratch texture per context is deleted and recreated when dimensions or sRGB alternate. [ES always uses the intermediate](src/Zancle/Window/WindowContext.cpp#L947). Test alternating eye/HUD sizes. Keep bounded per-format capacity and copy the used subrectangle where legal. Validate MSAA and flipped coordinates on device. |
| [ImGui rendering](src/Zancle/ImGui/ImGuiContext.cpp#L1046) | Two full state resets surround a backend that also [creates a VAO](src/Zancle/ImGui/Backend.cpp#L458) and deletes it each render. Define which states the backend owns, cache the VAO per context with teardown, then measure state calls and verify drawing immediately before and after the UI. |
| [TCP packet receive](src/Zancle/Network/TcpSocket.cpp#L1289) | Staging grows, the default packet copies bytes, and assigning an empty pending packet discards capacity on every completion. Clear logical state and retain a bounded typical capacity. Preserve custom deserializers. [Partial sends](src/Zancle/Network/TcpSocket.cpp#L1227) repeat serialization and copying. Keep a per-socket snapshot until completion or cancellation (#55, #72). Count allocations after warm-up with fragmented loopback traffic. |

## C. Smaller defects, type safety and deletion candidates

### C1 · Value types and I/O

| Priority and evidence | Failure | Change and regression test |
| --- | --- | --- |
| P1 · Reproduced | [String::append](src/Zancle/String/String.cpp#L293) excludes the terminator from its self-alias check. For a string of `maxSsoSize` copies of 'a', appending one byte at `s.cStr() + s.size()` yielded **0x80 instead of NUL**. [Growth](src/Zancle/String/String.cpp#L49) overwrites the inline representation or frees the old heap allocation. [insert and replace](src/Zancle/String/String.cpp#L439) repeat the test. | Recognize the terminator as an alias when the input is nonempty. Use one helper for all three functions. Test inline-to-heap, forced heap growth, and views ending at or starting on the terminator. |
| P1 · Source | [UniquePtr assignment](include/Zancle/Vocabulary/UniquePtr.hpp#L170) calls `reset(rhs.release())` before moving the deleter. In `head = std::move(head->next)`, [reset](include/Zancle/Vocabulary/UniquePtr.hpp#L250) can destroy the node containing `rhs`. A stateful deleter is then moved from a dead subobject. | Stage the incoming pointer and deleter before disposing of the previous pointee with its original deleter. Test chained ownership with distinct allocator IDs, converting assignment and self-move. |
| P2 · Reproduced | [InFile::seekPos](src/Zancle/IO/Unity/IO.cpp#L761) drops the peek cache before knowing if a seek succeeds. For a file containing `abc`, the first peek returned 'a', seeking to −1 failed, and the next peek was empty on this runtime. The relative path can also subtract one from the minimum signed offset. | Reject negative absolute positions and unrepresentable adjusted offsets before touching the stream. Commit cache changes on success. Specify the state after other native failures. Test peek, failed seek, tell and read together. |
| P2 · Reproduced | [TextUtils](include/Zancle/Graphics/TextUtils.hpp#L358) initializes minima to the character size and maxima to zero. A string containing only `\r` skips every update and [returns](include/Zancle/Graphics/TextUtils.hpp#L504) **(30, 30) with size (−30, −30)** at size 30. | Track whether bounds received any contribution. Return empty bounds if none. Preserve layout for spaces, tabs and line breaks. |
| P2 · Reproduced | [SoundBuffer::loadFromSamples](src/Zancle/Audio/SoundBuffer.cpp#L163) accepts **three samples for two channels**. [Playback](src/Zancle/Audio/Unity/Sound.cpp#L71) floors the frame count and [saving](src/Zancle/Audio/SoundBuffer.cpp#L193) forwards all samples. | Reject incomplete interleaved frames. Prefer a sample span, validate nonempty data and channel count together, and test mono, stereo and incomplete multichannel data. |

### C2 · Replace runtime traps with explicit contracts — source

- **Move-only callables.** [FixedFunction](include/Zancle/Vocabulary/FixedFunction.hpp#L207) accepts invocable move-only captures but [aborts when copied](include/Zancle/Vocabulary/FixedFunction.hpp#L130), even in Release. [EffectProcessor](include/Zancle/Audio/EffectProcessor.hpp#L107) inherits this constructor. [Installing an effect](src/Zancle/Audio/Unity/MiniaudioUtils.cpp#L252) copies it even if the caller passed a temporary. [ThreadPool::postCopies](src/Zancle/Concurrency/ThreadPool.cpp#L350) has the same requirement. Make the ordinary task movable, require a copyable wrapper for replication and move effects into storage. Add compile tests with a unique-owner capture.
- **Worker shutdown.** [The thread pool](src/Zancle/Concurrency/ThreadPool.cpp#L264) treats an empty callable as a stop message. [Public enqueue checks](src/Zancle/Concurrency/ThreadPool.cpp#L302) are assertions. Accidentally posting a moved-from task in Release violates a precondition and silently removes a worker. For a one-worker pool, subsequent work can stall. Use an internal stop tag or an always-on check at public entry, including bulk posting. Measure the normal path before adding extra queue metadata.
- **Borrowed ranges.** [Span's forwarding constructor](include/Zancle/Vocabulary/Span.hpp#L97) accepts temporary owners because it calls `data()` on the named parameter as an lvalue. A stored mutable span can dangle after the full expression. Restrict mutable construction to lvalues or explicitly borrowed views. Preserve safe immediate consumption of const views and add lifetime annotations where supported.
- **Glyph resources.** [GlyphMappedText](include/Zancle/Graphics/GlyphMappedText.hpp#L79) rejects temporary font faces and textures at construction, while [the setter](include/Zancle/Graphics/GlyphMappedText.hpp#L133) rejects only a temporary mapping. [The direct draw overload](include/Zancle/Graphics/RenderTarget.hpp#L446) defaults its states to an empty texture and [immediately asserts a texture exists](src/Zancle/Graphics/RenderTarget.cpp#L866). Require the atlas explicitly, align setter and constructor constraints, and link the face, mapping and texture in a single borrowed view if frequently passed together. Replace [the code-point pointer/count pair](include/Zancle/Graphics/GlyphMapping.hpp#L55) with a span.

### C3 · What can come out

| Candidate | Safe scope |
| --- | --- |
| [ImGui buffer strategy](src/Zancle/ImGui/Backend.cpp#L224), #36 | The only assignment of true is commented out. Remove the flag, two size fields, commented vendor test and [unreachable branch](src/Zancle/ImGui/Backend.cpp#L483). Keep the active `glBufferData` path. |
| [Sensor polling](src/Zancle/Window/SDLWindowImpl.cpp#L893) | [Every platform aliases the stub](src/Zancle/Window/SensorImpl.hpp#L14). Remove the per-window sensor array, initialization and polling loop while preserving the unavailable public API. Verify settings and event compatibility before removing public types. |
| [Two-argument ensureFlipTexture](src/Zancle/Window/WindowContext.cpp#L339) | No callers. Keep the three-argument helper used for FBO creation. Update [the stale comment](include/Zancle/Window/WindowContext.hpp#L378). |
| [Marker offset](include/Zancle/GLUtils/GLPersistentRingBuffer.hpp#L114) and [empty clear](src/Zancle/Audio/Unity/SoundStreamStateImpl.cpp#L118) | The offset never drives reclamation. Remove it with B2. The stream clears a vector inside its own empty check. Remove that redundant call independently. |
| [Duplicated EGL source lists](src/Zancle/GLUtils/CMakeLists.txt#L7), #101 | Collapse the identical desktop branches. Remove unsupported combinations only after checking the supported ES build matrix. |

Keep [parallelForTreeWake](include/Zancle/Concurrency/ParallelFor.hpp#L44). It selects a platform-specific wake strategy. Both branches have a purpose. Likewise, the measured storage differences make the CPU batching option useful. Deleting these as apparent experiments would remove useful behavior.

## D. Build time and package boundaries

### D1 · Split the expensive implementation from frequently edited audio code — measured

[MiniaudioUnity.cpp](src/Zancle/Audio/MiniaudioUnity.cpp#L10) includes the miniaudio implementation alongside the engine wrappers. I built temporary equivalents with the existing Release flags, disabling trace collection for this comparison. Three serial trials rotated compilation order. Median wall times per compilation were as follows.

| Compilation | Seconds |
| --- | ---: |
| Current combined translation unit | 8.973 |
| Separate miniaudio implementation | 8.245 |
| Wrappers without implementation | 0.693 |

A wrapper-only edit could save **8.28 seconds of compiler time** here. Total serial work for a clean compile was almost unchanged. I linked both split objects with the remaining audio objects in place of the original audio archive. All six enabled device-free cases passed, with 461 assertions. Before landing, check shared-library exports, consistent miniaudio configuration macros, device playback and binary size. Keep the small wrappers together initially.

### D2 · Where to spend compile-time effort — measured costs, proposed changes

138 Clang time traces under the module build directory summed to **107.56 compiler-seconds**, including 48.13 frontend and 57.52 backend. These are accumulated translation-unit durations in a parallel build. Clean-build wall time will differ. The five Dear ImGui sources are included. Trace collection and concurrency affect the numbers.

| Unit or dependency | Time in this run | Next experiment |
| --- | ---: | --- |
| [Dear ImGui](src/Zancle/ImGui/CMakeLists.txt#L21) | 31.13 s across five files, including 3.81 s for `imgui_demo.cpp` | List sources explicitly. Make demo code opt-in for builds without demo callers while retaining symbols for consumers and examples that request them. Keep third-party objects cacheable across wrapper edits. |
| [MiniaudioUnity.cpp](src/Zancle/Audio/MiniaudioUnity.cpp#L10) | 12.86 s, 9.14 s backend | D1 gives the measured incremental benefit. |
| [ErrIOUnity.cpp](src/Zancle/IO/ErrIOUnity.cpp) | 5.51 s, including 2.36 s in `<filesystem>` | Isolate the path implementation so diagnostic or stream edits avoid rebuilding filesystem-heavy code. |
| [Image.cpp](src/Zancle/Graphics/Image.cpp) | 5.32 s, 4.46 s backend | Compile codec implementations separately from pixel operations. Time a touch of the latter. |
| [DrawableBatchImpl.inl](src/Zancle/Graphics/DrawableBatchImpl.inl) | 2.17 s CPU unit plus 2.69 s persistent GPU unit | Share storage-independent geometry work from B1. Measure generated code size and frame time as well as rebuilds. |

Inclusive header costs included GLAD `gl.h` at 2.22 s across 24 units, `SDLLayer.hpp` at 1.83 s across 12, and `Err.hpp` at 1.77 s across 60. These overlap other costs. Narrow internal includes where a declaration suffices and keep cold error formatting out of broadly instantiated templates. Compare clean and single-file rebuilds before changing global inlining or PCH policy.

### D3 · Eight installed headers fail in isolation — reproduced

Both existing [installed-consumer tests](test/install/CMakeLists.txt) configured, linked and passed. Separately I compiled a translation unit for each of the **465 installed Zancle .hpp files** with C++23, `ZA_STATIC`, `NDEBUG` and only the staged include root. **457 passed**. The first missing include in each failure was as follows.

| Installed header under Zancle | Missing include |
| --- | --- |
| GLUtils/GLBufferObject.hpp, GLRenderBufferObject.hpp, GLPersistentBuffer.hpp, GLPersistentRingBuffer.hpp, GLVAOGroup.hpp | `Zancle/GLUtils/GLCheck.hpp` |
| Audio/Priv/SoundBase.hpp | `miniaudio.h` |
| Graphics/Priv/EnumToGlEnumConversions.hpp | `Zancle/GLUtils/Glad.hpp` |
| ImGui/IncludeImGuiInternal.hpp | `imgui_internal.h` |

[Header collection](cmake/Macros.cmake#L92) exports implementation files along with supported headers. [ImGui's file set](src/Zancle/ImGui/CMakeLists.txt#L26) installs only the main and config headers. Separate internal implementation headers from supported public components. Move private helpers under `src` if no supported public header requires them. For public GL utilities, hide private GL calls out of line or supply a complete exported dependency. [GLVAOGroup](include/Zancle/GLUtils/GLVAOGroup.hpp#L14) also reaches up into Window despite GLUtils linking only System. Move the context-aware part up a layer. Add a staged header check per supported module, retaining the existing link tests. Do not solve this by exposing the whole private source tree.

### D4 · Build configuration inconsistencies — source

- [Top-level CMake](CMakeLists.txt#L1) declares 3.28 but sets CMP0168 unconditionally at line 19. That policy first exists in 3.30. Guard with `if(POLICY CMP0168)` to retain the advertised minimum, then configure CI at that minimum.
- [Module options](CMakeLists.txt#L109) promote Window before ImGui promotes Graphics. With only ImGui requested, [subdirectory selection](src/Zancle/CMakeLists.txt#L18) still builds dependencies, but option-based definitions, framework header selection and [test gating](CMakeLists.txt#L410) can disagree. Resolve ImGui → Graphics → Window → GLUtils once before using flags. Test minimal configurations and exported consumers.
- [The GCC libatomic check](src/Zancle/CMakeLists.txt#L47) links selected leaf libraries and omits System, which owns the concurrency code. On targets requiring library-backed 64-bit atomics this risks link errors for System-only consumers. Propagate the dependency from System when the link probe requires it. Test a System-only parallel loop on a matching 32-bit target.

## Scope and reproducibility

I inventoried 671 files and 115,343 lines under `include` and `src`, then traced the public APIs, implementations, tests and build rules relevant to the findings. The pass combined tree-wide searches, targeted code reading, standalone compilation, runtime probes and existing tests. It was not a line-by-line proof of every file. Examples and vendored code were examined where relevant to behavior, callers or build cost.

- **Build** — Windows x64, Clang 22.1.8 UCRT64, Ninja, static Release, `-O3 -DNDEBUG`, eight build jobs, no PCH, Clang time traces, local cached dependencies. The SDL checkout was 3.5.0 at `8505b73ad`, different from the project's pinned `6b010e28`. Recheck SDL-specific counts against the pinned revision before making them performance gates. The virtual driver was enabled only for the input probe.
- **Tests** — all seven initial CTest executables passed with 432 cases passed and 47 skipped in total. GLUtils had zero registered cases and ImGui's sole case was skipped. A separate display-enabled graphics run passed 58 cases and 4,504 assertions, excluding MultiContext, WindowHandle and RenderWindow. This overlaps the initial graphics cases. A separate local network run passed 19 cases and 1,566 assertions on the recorded rerun, excluding Connection and IpAddress. Both staged consumer tests passed.
- **Limits** — no headset frame capture, hardware audio or physical controller exercise, race-detector run, live Internet integration, other operating systems, ES/WebGL or 32-bit execution. The benchmark supports prioritization on this machine. Validate full-frame CPU and GPU p95/p99 on the target headset, including stereo passes, overlays, cold glyphs, controller replacement and streaming audio.

The local, ignored `build_review_dec/repro` directory holds the instrumented sources and helper scripts. Run them from the repository root with this build present. `review_probe.py` runs the packet, joystick, timeout and stencil checks. Pass `review_render` or `review_values` to select the other probes. `review_compile.py` and `review_link.py` reproduce the audio split. `review_trace.py` summarizes compiler traces and `review_headers.py` checks the staged install. The scripts use this machine's toolchain and dependency paths. The review does not modify the library, tests or build definitions.
