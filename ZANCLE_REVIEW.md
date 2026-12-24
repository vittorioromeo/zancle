# Zancle review

Reviewed: the whole library at `b794edb27`, December 2026.

- **280 fixes are in the commit that adds this file.** [ZANCLE_REVIEW_FIXES.md](ZANCLE_REVIEW_FIXES.md) lists every one, with everything that behaves differently afterwards.
- **69 of the 103 items are left for your decision.** Each has a recommendation. S, M and L are the effort: under an hour, up to a day, more.
- **32 items are done,** and most of 56 and 101. Part 3 of [ZANCLE_REVIEW_FIXES.md](ZANCLE_REVIEW_FIXES.md) lists them with what behaves differently. The items below keep their numbers.
- **Items 78 and 80 are closed without a change.** 78 only needed the sentence that the docs already have. 80 (no allocation for empty hash maps) had the condition that maps are often members or temporaries. They are not: of the maps in Zancle and Quake VR, 46 are global, 83 are members of objects that live long, and the 71 local ones are filled at once.
- **Start with** 38, 39, 52 and 53 (bugs your users can meet), then 24, 6 and 41 (crashes in rarer cases).

## What was fixed

- **Lost data:** a non-blocking TLS sender lost or repeated bytes in the middle of the stream, and `SoundBufferRecorder` lost the recording when the microphone was unplugged.
- **Crashes and memory errors:** assigning a `Variant` from its own content, windows made from a native handle (on Linux they always ended the program), an ImGui program that hides or draws its own cursor, joysticks with more than 32 buttons, fonts without a family name, images above 2^30 pixels, TLS on a moved socket, the FTP reply parser, full-size vertex data overwritten while the GPU still reads it.
- **Security:** a TLS socket went on in plain text after a fatal error or a failed setup.
- **Wrong results:** listener direction ignored, WAV files with more than 2 channels unreadable, silent 12 and 20 bit FLAC files, images and sounds from custom streams that return their data in pieces, thin stars and wide pie slices drawn wrongly, spikes on the outlines of trapezoids with a pointed end, sorting objects that inherit a member `swap`, uniforms set in another shader after a window moved between threads, OpenGL states and views kept from another window or an old size, FTP uploads to the wrong place from Windows.
- **Hangs:** stopping a recorder from its own callback, writing an incomplete FLAC frame, a read error while a FLAC file plays, waiting for a refused connection on Windows.
- **Speed:** filling and comparing vectors, hash map insertion, short strings, `Image::create` and `flipHorizontally` in debug builds, the window event queue, FTP transfers, music decoding in smaller steps.
- **Compile time:** module scanning is off (7 to 25% faster library rebuild), number formatting is compiled once, and clang-format no longer hangs on `Rfl.hpp`.
- **Removed:** unused CMake modules, options and defines, unreachable branches, and helper functions nobody called. The library code is slightly shorter although it does more; the tests grew by about 4,200 lines.
- **Build system:** the installed static package finds FreeType and no longer needs EGL, Zancle builds for Emscripten inside another project, and the `format` target works on Windows.

## Behaviour changes you should know

- **Ctrl+C and SIGTERM end the program again.** SDL had turned them into an event no window received.
- **The horizontal mouse wheel arrives** as `Wheel::Horizontal`. Code that does not check `wheel` now reacts to it.
- **Minimum and maximum window sizes also limit the user,** and a new window is created inside them.
- **`Listener::direction` is applied.** Programs that set it hear sounds from other sides than before.
- **Outlines of shapes with a negative sweep** are drawn on the same side as for positive sweeps.
- **`Color::fromVec4` rounds** instead of cutting off, so channels can be 1 higher.
- **`cornerRadius` is limited** to half of the smaller side.
- **Updating a whole texture while a batch still samples it** now logs an error and flushes first.
- **UDP on Unix:** a datagram larger than the buffer is an `Error`, as on Windows, instead of a silent cut.
- **TLS:** after a fatal error or a failed setup the socket only returns `Error`; open a new connection.
- **`packet << "text"` no longer compiles.** It sent a single byte, because the pointer became a `bool`.
- **A recorder must be stopped before it is started again,** also on another device. Otherwise the first device recorded for ever.
- **`Vulkan::isAvailable()` needs a `WindowContext`** and is asked anew on every call.
- **Windows made from a native handle repeat held keys,** as the docs say.
- **`toString` for numbers lives in the library,** so programs that only use headers must link `zancle-system`.
- **`za::milliseconds` takes 64 bits,** which corrects results beyond 24.8 days.

## Rendering

**1. Batched shapes read their vertices back from write-only GPU memory** (M)
With the default GPU auto-batch, shapes are generated inside the persistent mapping and read back for the outline and texture coordinates. The mapping has no read access, so OpenGL leaves this undefined, and it is slow: an outlined circle took 82 µs against 9 µs with CPU storage (debug build, this PC). `DrawableBatchImpl.inl`
→ **Do it.** Build fill and outline in a small reusable CPU array and copy the result once. On drivers whose mapping is ordinary cached memory, a shape then costs 1.3 to 1.8 times as much.

**2. Instanced drawing waits for the GPU between draws** (M)
The streaming buffer only grows until the data of one draw fits, so each further draw through the same `VBOHandle` blocks until the previous one is finished, even within a frame. `VBOHandle.cpp`, `GLPersistentRingBuffer.hpp`
→ **Do it:** three buffers that each hold a whole frame, switched at the end of the frame as `PersistentGPUDrawableBatch` does. `VBOHandle` must be told when a frame ends, and streamed data takes three times the memory. Measure one instanced example first.

**3. Clearing an sRGB target depends on what was drawn before** (S)
`clear({128, 128, 128})` stores 128 after a normal target and 188 after an sRGB one, so a background can change colour between frames. `RenderTarget.cpp`, `prepare()`
→ **Do it:** reset the GL states whenever they are unknown. Programs whose clears happen to run unconverted today get brighter. `Texture::clear` needs the same decision.

**6. No GL context is current after `window.setActive(false)`** (M)
Zancle believes the shared context took over, but none is active. Creating a texture at that point aborts in debug and calls OpenGL without a context in release. `GlContext.cpp`
→ **Do it:** record "none", and make the shared context current only while it is needed. Keeping it current would block it for the thread that takes the window over.

**7. The documented CPU fallback for GPU storage does not exist** (S)
On OpenGL 4.3 and 4.4 the first batched draw calls a null pointer. Below 4.3 the built-in shader (`#version 430`) already fails to compile, which rules out macOS (4.1). `RenderTarget.hpp:174`
→ **Require 4.5 on the desktop**: delete the promise, request 4.5 instead of 4.1 by default, and fail with a clear message when the graphics context is created.

**8. Split-screen views leave a gap or overlap by one pixel** (S)
Position and size are rounded separately: three columns on 1366 px leave column 910 undrawn. `ScissorRect::fromRectClamped` has a related flaw: it moves a rectangle instead of clipping it. `View.hpp`
→ **Do it:** round or clamp both edges and derive the size from them, in one helper for viewport and scissor. Equal views can then differ by one pixel in size.

**10. On OpenGL ES, two uploads through one `VBOHandle` in a draw overwrite each other** (S)
It works on the desktop, but in the browser the first attribute silently reads the second one's data. `VBOHandle.cpp`
→ **Assert on ES** that a handle is used once per draw, and document it.

**11. The GL debug callback can hide real errors** (S)
Messages with id 1 or 2 are dropped whatever they say, a leftover of a "WIP" commit. Installing the callback below OpenGL 4.3 without a debug extension calls a null pointer. `GLDebugCallback.cpp`
→ **Never filter errors**, and skip the installation when the function is missing.

**12. Three gaps in shader and buffer error handling** (S)
Long compiler logs are cut off; an empty file gives the default shader while an empty stream fails; a failed buffer mapping crashes later in release. `Shader.cpp`, `GLPersistentBuffer.cpp`
→ **Fix all three.** Only the second changes behaviour.

**13. Building a `ConvexShape` point by point is quadratic** (S)
Every `setPoint` rebuilds the whole shape: about 60 ms for 512 points in a debug build.
→ **Add `setPoints(Span<const Vec2f>)`** and mention it in the docs of `setPoint`.

**14. `VertexBuffer` cannot be moved cheaply and sets up its attributes on every draw** (M)
Moving one copies its content on the GPU, and each draw costs about a dozen extra GL calls. `VertexBuffer.hpp`, `RenderTarget.cpp`
→ **Add move operations first**, then give it its own `GLVAOGroup` if many static buffers are a real use case.

**15. Creating a texture, shader or renderbuffer switches GL contexts twice** (S)
It also saves framebuffer bindings that switching cannot change. `GLSharedContextGuard.hpp`
→ **Remove the saved bindings now.** Remove the guard itself only after item 6 and a test on several drivers.

**16. Render textures used in two windows leak until the other window closes** (M)
Destroying one while window B is active keeps its framebuffer in window A, and with it the texture memory: 100 textures of 2048 x 2048 kept about 1.5 GB. `WindowContext.cpp`
→ **Do it:** put such framebuffers on a list per context and delete them when that context is used again. Editors with several windows need it most.

**17. Avoidable GL work around textures** (M)
Each glyph added to an atlas costs a query, two binds and a `glFlush`; `RenderTexture` binds its framebuffer for every draw and copies the texture to flip it. `Texture.cpp`, `RenderTexture.cpp`
→ **Flush once per batch of glyphs**, and document that other contexts see new glyphs only after that. Leave the rest until a profile shows it.

**18. A full atlas logs up to four messages for one glyph** (S)
"No room" is a normal answer when trying several atlases in turn. `RectPacker.cpp`, `TextureAtlasUtils.cpp`
→ **Log only at the font level**, where the code point is known.

**19. `Font` aborts if its own atlas texture cannot be created** (S)
The open functions promise `nullOpt`, but the constructor calls `.value()`. `Font.cpp`
→ **Low priority:** a 1024 x 1024 texture practically never fails. Fix it for consistency when touching the file.

**20. `findCharacterPos` ignores the kerning before the character** (S)
A text cursor sits beside kerned letters: 8 px for "AV" and 11 px for "To" in Arial at size 100. SFML does the same. `TextBase.inl`
→ **Do it:** add the kerning of the requested character. Programs that compare exact positions see small differences.

**21. Arc sample counts and arrowhead points are computed in several places** (S)
Renderer and bounds are only held together by "must match" comments. A curved arrow whose head is exactly as wide as its body gets spikes in its outline, because two formulas for the same point differ by a rounding error. `DrawableBatchImpl.inl`, `CurvedArrowShapeData.cpp`, `RingPieSliceShapeData.cpp`
→ **Do it:** three small functions in `ShapeUtils`, used everywhere.

## Window, input and ImGui

**23. `Event::MouseMovedRaw` is documented but never sent** (M)
Nothing gives relative mouse motion, so a first-person camera has to hide and re-centre the cursor every frame, and `examples/raw_input` never gets an event. `SDLWindowImpl.cpp`
→ **Send it from SDL's relative motion and add a relative mouse mode.** SDL reports fractions, so the delta should become `Vec2f`. If unwanted, delete the event and the example.

**24. A failed OpenGL context or a missing display ends the program** (M)
`Window::create` asserts or crashes instead of returning an empty optional, so a game cannot show its own error. `Window.cpp`, `SDLLayer.cpp`, `WindowContext.cpp`
→ **Do it:** create the context inside `Window::create`, and let both `create` functions return `nullOpt`.

**25. The OpenGL settings of a window are not always the ones it has** (M)
A window made from a native handle ignores the settings you pass. `getSettings()` returns the requested depth and stencil bits, not the real ones. Asking for 32 depth bits ends the program on Windows, although the docs call the value a hint. `SDLWindowImpl.cpp`, `GlContext.cpp`
→ **Do it:** apply the settings to handle windows too, read the real values back, and ask for at most 24 depth bits. A native window accepts a pixel format only once, so wrapping it again keeps the first one.

**26. The default ImGui gamepad mapping mixes up the right stick and trigger** (M)
Xbox-style pad on Windows; the stick buttons are wrong too. Buttons held while the pad is unplugged also stay pressed. `ImGuiContext.cpp`
→ **Read gamepads through SDL's gamepad API**, which names buttons the same way everywhere, and clear `ImGuiBackendFlags_HasGamepad` while no pad is connected: ImGui then releases the keys itself.

**27. Gamepads only work while a window has the focus** (S)
The docs promise the real state without focus, and even without any window. SDL drops these events by default, so a tool without a window never sees a button press. `JoystickManager.cpp`
→ **Do it:** set `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`. Joystick events then also reach a game in the background, which must check `hasFocus()` if it wants to ignore them. If you prefer today's behaviour, correct the docs instead.

**30. A system request to quit is ignored** (S)
Cmd+Q and Dock > Quit do nothing on macOS. `SDLWindowImpl.cpp`, `SDLLayer.cpp`
→ **Do it:** send `Closed` to every window, and set `SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE` to 0, or closing the last window sends it twice.

**31. Fullscreen windows ignore the requested video mode** (M)
A log line says the mode was switched, but nothing is, and later monitors are not seen. `SDLWindowImpl.cpp`, `VideoModeUtils.cpp`
→ **Decide what you want.** I would keep desktop fullscreen, the usual choice today, and correct the message and docs. The list of modes would still cover only the first display.

**32. A borderless desktop-size window always moves to (0, 0) on Windows** (S)
`WindowSettings::position` is ignored, so it cannot be created on a second monitor of the same size, and every `setSize` moves it back. `Win32/Utils.cpp`
→ **Do it:** keep the position when one was given. `setSize` then no longer snaps such a window to the corner.

**33. Four window settings do not do what they say** (S)
`closable = false` still shows a close button; `frametimeLimit` is in frames per second; a second window shows a cursor the first one hid; the Help cursor is the arrow.
→ **Rename to `framerateLimit`, remove `closable`,** return `nullOpt` for Help, touch the cursor only when asked to hide it.

**34. `isVerticalSyncEnabled()` answers for whichever context is current** (S)
After `setActive(false)` it returns false and logs an error. `Window.cpp`
→ **Remember the value that was set.** A driver that forces vertical sync on or off then no longer shows in the answer.

**35. A gamepad that cannot be opened logs an error at every event poll** (S)
A ninth connected gamepad does the same, and each time opening the device is tried again. Found by reading. `JoystickManager.cpp`
→ **Do it:** remember the ids that failed until they disappear.

**36. A quarter of the ImGui OpenGL backend can never run** (M)
About 230 of its 920 lines handle GL versions and loaders Zancle never selects. `ImGui/Backend.cpp`
→ **Trim it to the used path** and check that device objects were created. It already differs from upstream.

## Audio

**38. Assigning to a `SoundBuffer` that a sound uses crashes** (M)
`buf = SoundBuffer::loadFromFile(...).value()` frees the samples while the audio thread reads them. With another channel count or sample rate, the sound overruns a buffer or plays at the wrong speed. The docs and two tests allow this assignment, and `MusicReader` has the same problem. `Sound.cpp`, `Music.cpp`
→ **Keep the samples in shared, reference-counted storage,** so that a sound goes on with the old data. The small alternative is to forbid it and let lifetime tracking report it.

**39. Stereo sounds play at half the volume of mono ones, except MP3s** (S)
On a stereo device miniaudio halves sounds with front left and right channels, unless spatialization is off. MP3s escape this because they wrongly report side channels, and for the same reason they cannot be saved as FLAC or OGG. `MiniaudioUtils.cpp`, `SoundFileReaderMp3.cpp`
→ **Do it:** on stereo devices, tell miniaudio that the two channels are side channels, and report front channels for MP3s. Other stereo sounds then get twice as loud, so existing games may have to turn them down.

**40. The centre channel of surround files is silent on stereo devices** (S)
Usually this is the speech. With spatialization off, 5.1 OGG files also play the centre on the right and lose the right channel. Both are gaps in miniaudio. `miniaudio.c:43496` and `:65307`
→ **Do it:** patch the vendored file and mix the centre into both sides at half level; both patches were tried. Surround files get louder and full mixes can clip.

**41. Seeking a playing stream races with the audio thread** (M)
`setPlayingOffset` clears the buffer the audio thread may be reading, and `onSeek` runs twice, once per thread. `SoundStreamStateImpl.cpp`
→ **Let only the audio thread seek.** Custom streams then get `onSeek` on that thread only, slightly later. miniaudio can lose a second seek made while the first is running, so keep the target on Zancle's side.

**42. Saving a sound reports success when the disk is full** (M)
`saveToFile` returns true and leaves a truncated file. `SoundFileWriter.hpp`, `OutputSoundFile.hpp`
→ **Do it:** `write` and a new `close` return `[[nodiscard]] bool`, because the last buffered data is only written when the file is closed. Custom writers change their signatures. FLAC must then write through `OutFile`: libFLAC itself ignores the error, so on Windows files under 10 MB do not even log it.

**43. Three gaps in audio error handling** (S)
`SoundRecorder::start(device, 0)` succeeds, but the recording is lost at `stop()`. A WAV file above 4 GiB, about 6 hours of 48 kHz stereo, is saved with a wrong size. If a capture device does not start, `onStart` was called but `onStop` never is. `CaptureDevice.cpp`, `SoundFileWriterWav.cpp`, `SoundRecorder.cpp`
→ **Reject a sample rate of 0**, log an error and write the largest possible size for such WAV files, and document that `onStop` only follows a successful `start`.

**44. Sound does not follow a change of the default device** (S)
Plugging in headphones leaves the game on the old device. `PlaybackDevice.cpp`, `CaptureDevice.cpp`
→ **Do it:** pass no device id for the default handle. The reported name can then still be the old device's. Needs a test with real devices.

**45. Device constructors cannot report failure** (M)
The program continues with a dead device and only a log line. `PlaybackDevice`, `CaptureDevice`
→ **Use a factory returning `Optional`**, like `AudioContext::create`. Every program that creates a device must change. An `isValid()` query is the smaller step.

**46. FLAC files with a false or unknown length** (M)
The length in the header is allocated unchecked, so a damaged file can end the program. Streamed files legally store 0 and load as an empty sound. `SoundBuffer.cpp`, `SoundFileReaderFlac.cpp`
→ **Reject implausible lengths now.** Add decoding in chunks if you need streamed FLACs.

**47. The WAV reader ignores the stored channel layout** (M)
A 6-channel WAV written by Zancle comes back with side instead of back speakers. `Unity/SoundFileReaderWav.cpp`
→ **Do it when surround matters:** read the channel mask with a small header parser, with today's order as fallback.

**48. A custom stream that returns an incomplete frame stops silently** (S)
→ **Assert** that the sample count is a multiple of the channel count, and document it. `SoundStreamStateImpl.cpp`

**49. Music is still decoded inside the audio callback** (L)
I cut the chunk from 1 s to 100 ms, but a slow disk can still cause a dropout.
→ **Leave it** unless dropouts are reported. The real solution is a decoding thread.

**50. `MiniaudioSoundSource` hides a public struct behind a PImpl** (S)
Every sound keeps this 92-byte public struct in a 288-byte buffer, which wastes 196 bytes and hides nothing.
→ **Store `AudioSettings` directly**, after measuring the extra include. Clamp the cone angles in `applyAudioSettings` as `setCone` does.

**51. `InputSoundFile` repeats its opening code three times** (S)
→ **Do it:** one private helper that takes the stream and rejects 0 channels or a sample rate of 0.

## Network

**52. HTTP and FTP timeouts only cover connecting** (M)
A server that accepts and then stays silent blocks forever, although the docs say "maximum time to wait". `Http.cpp`, `Ftp.cpp`
→ **Do it**, as a limit for each wait rather than for the whole request, so that slow but healthy downloads still finish. FTP needs a new setting for it. It must also cover `Ftp::connect`, which now waits without a limit for a server that first answers 120 ("ready later").

**53. A truncated HTTP response reports 200 OK, and its size is unlimited** (M)
→ **Return `InvalidResponse`** when the length does not match, stop at `Content-Length`, and add a configurable maximum. Skip the check for `HEAD` requests and status 304, which have a length but no body. FTP has the same two gaps: replies have no size limit, and a download cut off by a connection reset succeeds if the server then answers 226. `Http.cpp`

**54. `receive(Packet)` accepts up to 4 GiB from any peer** (S)
→ **Add a maximum per socket**, for example 64 MiB, and return `Error` above it. `TcpSocket.cpp`

**55. A packet sent to several non-blocking sockets can corrupt their streams** (M)
The send position lives in `Packet`, so after a partial send the next socket starts in the middle. `send` can also return `NotReady` halfway through.
→ **Move the position into `TcpSocket`** and return `Partial` until everything is sent.

**56. An FTP server picks the address of the data connection** (S)
A hostile server can make the client connect to any computer it can reach, for example inside your network. Line breaks in FTP parameters, the other half of this item, are rejected now.
→ **Do it:** connect the data channel to the control connection's host, as curl does. `Ftp.cpp`

**58. Your own certificate chain does not replace the system store** (S)
Pinning a private certificate still trusts every public authority. `TcpSocket.cpp`, `setupTls`
→ **Load the system store only when no chain is given**, or let the caller choose: programs that rely on both stop connecting. Caching the parsed store also saves about 15 ms per connection on Windows.

**59. A TLS connection ended by the destructor looks cut off to the peer** (S)
Only `disconnect()` sends the closing message. OpenSSL clients report an error after they have received everything. `TcpSocket.cpp`
→ **Do it:** call `disconnect()` in the destructor when TLS is active. On a blocking socket with a full send buffer, the destructor can then wait.

**60. Setting up TLS during a pending `connect` breaks the connection on Windows** (S)
`getRemoteAddress` already returns an address at that point, so `setupTlsClient` starts too early, fails, and the socket has to be connected again. On Linux it just returns `NotConnected`. `Win32/SocketImpl.cpp`
→ **Do it:** return no address until the connection is made, as on Linux. A Windows program that reads the address right after `connect` would notice.

**61. `SocketSelector` misses data that TLS has already buffered** (M)
A program can hang with data available. A zero timeout means "forever", so checking without waiting needs a tiny timeout such as 1 µs.
→ **Treat such sockets as ready**, using the otherwise unused `Socket::m_type` to recognise TCP sockets, and add a non-waiting check.

**62. `SocketSelector` spins if a socket is closed without `remove()`** (M)
→ **Drop invalid handles** when `select` fails. Best done with item 73.

**63. `connect` with a timeout returns different statuses per platform** (S)
Refused: `Error` on Windows, `Disconnected` on Linux. Timed out: `Error` or `NotReady`. `TcpSocket.cpp`
→ **Pick one status for each**, document it, and read the result with `SO_ERROR`.

**64. Waiting ends early or differently in rare cases** (S)
An empty `SocketSelector` without a timeout returns at once on Windows and blocks forever on Linux. On Linux, a signal ends `receive`, `accept` and `wait` with an error. `SocketSelector.cpp`, `Unix/SocketImpl.cpp`
→ **Assert that the selector is not empty and return at once everywhere, and continue after a signal.** Programs that use a signal to interrupt a blocking call then need another way.

**65. `receive` with a size of 0 reports a live connection as closed** (S)
A program whose buffer is full can drop a healthy client. `TcpSocket.cpp`
→ **Do it:** look at the next byte without taking it (`MSG_PEEK`) and return `Done`, `NotReady` or `Disconnected`. Returning `Error` is simpler, but an existing test waits for the end of a connection this way.

**66. A non-blocking TLS receive without data returns `Partial`** (S)
A plain socket returns `NotReady`. `TcpSocket.cpp`
→ **Return `NotReady`**, and adapt `Http.cpp`.

**67. A restarted server may be unable to use its port for about a minute on Linux** (S)
This happens while connections of the old process are in TIME_WAIT. Found by reading, not reproduced.
→ **Do it:** set `SO_REUSEADDR`, on Unix only. `TcpListener.cpp`

**68. A UDP server on Windows may get `Disconnected` because one client left** (S)
→ **Disable `SIO_UDP_CONNRESET`**, once reproduced reliably. `UdpSocket.cpp`

**69. `IpAddressUtils::resolve` takes a `StringView` but needs a null terminator** (S)
→ **Copy into a `String` inside.** The cost disappears next to a name lookup.

**70. Two FTP text features are incomplete** (S)
`getDirectoryListing` loses the last name if the server ends it without CRLF, and all names if it separates them with LF. ASCII mode does not convert line endings on Linux and macOS. `Ftp.cpp`
→ **Split at LF and accept a last name without one**; an existing test expects the opposite and must change. For ASCII mode, document that only the server converts.

**71. A `std::wstring` in a `Packet` breaks between Linux and Windows** (S)
`wchar_t` has 32 and 16 bits there, so emoji arrive damaged. `Packet.cpp`
→ **Document that it only works between equal platforms** and recommend `za::String`. Converting would change what existing Windows programs send.

**72. `TcpSocket` allocates without TLS and warns on every simple non-blocking send** (S)
→ **Allocate the TLS state only when used**, and warn only after a partial send.

**73. Merge the Windows and Unix socket files and use `poll`** (L)
Much of the code exists twice, and `select` limits the number of sockets.
→ **Do it when you next work on networking**, together with 61 and 62.

## Compile time

**87. `parallelFor` is compiled once per call site** (M)
About 40 ms (Clang) or 70 ms (GCC) each at `-O2`. `ParallelFor.hpp`
→ **Do it if you have many call sites.** Costs one indirect call per chunk, and the tests that call `parallelForImpl` directly need a small change. Quake VR goes through one wrapper and gains little.

**88. `<windows.h>` in eight compiled files** (M)
About 0.45 s each with MinGW Clang when no PCH is used.
→ **Low priority:** declare the few needed functions in one internal header, as moodycamel's semaphore does. That works for six; the two network files need `winsock2.h` and `wincrypt.h`.

**89. `tieAsTuple` lists 64 branches** (S)
→ **Wait** until all supported compilers have structured binding packs. `Rfl.hpp`

## Code to delete

**101. Nothing uses `GLUtils/EGL`** (S)
The Android and iOS ports are deleted, but I kept this folder, because this report said that Quake VR's Quest build needs it. That was wrong: its copy of Zancle does not have the folder. Glad's `egl.h`, `glx.h` and `wgl.h` have no other user either.
→ **Delete** `src/Zancle/GLUtils/EGL` and the three headers in `extlibs/headers/glad`. `zancle-glutils` then no longer needs `dl` on Linux.

## What was checked, and what was not

All test suites pass:

- **Windows:** MinGW Clang (debug and release), GCC and clang-cl, and clang-cl once more with the commands of the CI job (rendering with Mesa).
- **Linux:** GCC and Clang in debug and release, Clang with OpenGL ES, and Clang with address, leak and undefined-behaviour sanitizers. The network suite did not run in these, only its FTP tests.

Earlier versions of this report spoke of seven suites that pass. There are eight, but **the one for GLUtils contains no test.**

The examples and the build with precompiled headers compile. Separate projects build and run with the installed package: static on Windows with MinGW Clang, GCC and clang-cl, shared and static on Linux with GCC and Clang.

After the items were done, separate review agents looked for mistakes in the new commits, and other agents tried to disprove what they found. What held up is fixed, in commits of its own.

Rare cases that are still open:

- A stereo WAV whose channel map lists the side or back channels right first is still written with the sides swapped.
- `genericSwap` does not notice that a `swap` is inherited if that `swap` overrides a virtual one or has a default argument. It then swaps only the base part, as before.
- Drawing to a `RenderTexture` on a thread without a GL context crashes, as before. Only activating and clearing it fail with a message.
- An installed static Zancle puts FreeType, Ogg, Vorbis, FLAC, Mbed TLS and ImGui next to its own libraries, as before. In a shared folder such as `/usr/local` they can replace other versions, and other programs can find them. Only SDL has a folder of its own.

Not checked:

- **Quake VR was not built against these commits,** only against the first one. It needs the edits listed at the end of [ZANCLE_REVIEW_FIXES.md](ZANCLE_REVIEW_FIXES.md). Your copy in `quakevr-iw` is unchanged.
- **The CI workflow has never run on GitHub.** I ran its commands here, except those of the libc++ preset, because libc++ is not installed in this WSL.
- **Real devices:** sound cards, microphones, gamepads, touch screens. The audio tests that open a device were skipped, because they make sound.
- **macOS** was only read. **Emscripten** was not linked or run, and the scripts of item 100 were only tried with a stand-in for `emrun`.
- **Real FTP servers, and web servers other than GitHub.** The network suite sends a few HTTP and HTTPS requests to github.com on every run; the other network tests ran on the local machine.

## Files to delete

A rule on this machine forbids me to delete files outside of commits, so my build folders are left for you:

- `C:\Users\vittorio\AppData\Local\Temp\claude\s\311865325073\scratchpad`, about 30 GB. It also holds the clones in which the commits were made (`w` for this round, `fx\main` for the first).
- `/var/tmp/zar` and `/var/tmp/za_*` in the WSL distribution `archlinux`, about 35 GB. The `qvr-*` folders there are not mine.
