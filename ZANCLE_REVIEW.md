# Zancle review

Reviewed: the whole library at `b794edb27`, December 2026.

- **280 fixes are in the commit that adds this file.** [ZANCLE_REVIEW_FIXES.md](ZANCLE_REVIEW_FIXES.md) lists every one, with everything that behaves differently afterwards.
- **103 items below need your decision.** Each has a recommendation. S, M and L are the effort: under an hour, up to a day, more.
- **Start with** 38, 4, 5, 28, 37, 39, 52 and 53 (bugs your users can meet), then 85 and 86 (compile time, little work).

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

**4. Underlined and struck-through text looks like plain text** (S)
The lines take their colour from the atlas texel at (1, 1), which SFML keeps white. Zancle keeps nothing there, so they are drawn fully transparent. `TextUtils.hpp`, `TextureAtlas.cpp`
→ **Do it:** let the `TextureAtlas` constructor pack a 4 x 4 white block first. The first image you add then no longer sits at (0, 0), and an atlas filled to the last pixel loses 16 of them.

**5. Replacing a texture used as a shader uniform draws black** (S)
After `setUniform(location, lut)`, the line `lut = Texture::create(...)` leaves the shader sampling a deleted texture, without any message. `Shader.cpp`, `RenderTarget.cpp`
→ **Do it:** remember the id of the bound texture and bind again when it differs.

**6. No GL context is current after `window.setActive(false)`** (M)
Zancle believes the shared context took over, but none is active. Creating a texture at that point aborts in debug and calls OpenGL without a context in release. `GlContext.cpp`
→ **Do it:** record "none", and make the shared context current only while it is needed. Keeping it current would block it for the thread that takes the window over.

**7. The documented CPU fallback for GPU storage does not exist** (S)
On OpenGL 4.3 and 4.4 the first batched draw calls a null pointer. Below 4.3 the built-in shader (`#version 430`) already fails to compile, which rules out macOS (4.1). `RenderTarget.hpp:174`
→ **Require 4.5 on the desktop**: delete the promise, request 4.5 instead of 4.1 by default, and fail with a clear message when the graphics context is created.

**8. Split-screen views leave a gap or overlap by one pixel** (S)
Position and size are rounded separately: three columns on 1366 px leave column 910 undrawn. `ScissorRect::fromRectClamped` has a related flaw: it moves a rectangle instead of clipping it. `View.hpp`
→ **Do it:** round or clamp both edges and derive the size from them, in one helper for viewport and scissor. Equal views can then differ by one pixel in size.

**9. The 255th window of a process writes outside an array** (S)
Context ids are never reused. Debug builds assert, release builds corrupt memory. Only programs that open and close windows constantly get there. `RenderTarget.cpp`
→ **Do it:** keep the active render target's id in `GlContext` and drop the global array.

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

**22. Two windows with different views draw wrongly on Mesa (Linux)** (S)
Zancle does not upload a view again that the shader already has. On Mesa, a uniform changed in one context can stay stale in another, so geometry is drawn with the other window's view and disappears. NVIDIA is fine. `RenderTarget.cpp`, `setupDrawMVP`
→ **Do it:** upload Zancle's own uniforms again after a context change, and document that yours need the same.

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

**28. ImGui windows with more than 65,535 vertices break** (S)
Large tables and plots reach this. Debug builds abort, release builds draw garbage. `ImConfigZancle.hpp`
→ **Do it:** `#define ImDrawIdx unsigned int`, tried successfully. Costs twice the index memory.

**29. ImGui widgets stay hovered after the mouse leaves the window** (S)
`WantCaptureMouse` stays true, so the game keeps ignoring its mouse input. `ImGuiContext.cpp`
→ **Do it:** clear the position on `MouseLeft` unless a button is held.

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

**37. The end of every sound is cut off and heard at its next play** (S)
A miniaudio bug: up to 63 frames (1.3 ms) of each 16-bit sound are lost, then come out at the start of the next play. `miniaudio.c:65435`
→ **Do it:** patch the vendored file (3 lines, tested) and send the fix upstream. The 64-frame device period that hides the worst of it can then be reconsidered.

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

**56. FTP parameters can inject commands, and the server picks the data address** (S)
→ **Reject CR and LF**, and connect the data channel to the control connection's host, as curl does. `Ftp.cpp`

**57. Values in HTTP requests can add header lines** (S)
A player name with a line break, passed to `setField`, adds headers of its own. `Http.cpp`
→ **Reject CR and LF** in names, values and the URI, in the same way as in item 56.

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

## Text, files, containers and base

**74. `Path` throws on invalid UTF-8 (Windows), wide text (Unix) or UTF-32** (S)
A Latin-1 file name from an old config throws, or aborts without exceptions. `Path.cpp`
→ **Replace invalid parts with U+FFFD**, as `Path::to` and the `Utf` classes do. `writeToFile` then creates a file with a changed name; if you prefer an error, return an empty `Path`.

**75. File functions have a `StringView` and a `Path` overload** (S)
Once `Path.hpp` is included, a plain string literal is ambiguous and the build breaks. The overloads also duplicate about 50 lines. `IO.hpp`, `IO.cpp`
→ **Remove the `StringView` overloads**, after 74. `IO.hpp` must then include `Path.hpp`.

**76. `writeToFile` cannot save to long names the program can open** (S)
The temporary name adds 15 to 20 characters to the target's.
→ **Use a short name of its own** in the same directory. A file left by a crash then no longer shows which file it belonged to.

**77. `InFile` positions are wrong in text mode on Windows** (S)
`tellPos` and `seekPos` miscount in files with LF line endings, so reading continues at the wrong place. The C runtime causes it. `IO.cpp`
→ **Document that positions need `FileOpenMode::bin`.** Always opening in binary and converting CRLF yourself is the full solution, but it changes how Ctrl+Z is read.

**78. `std::setw` does not work with `za::String`** (S)
The width is passed on to the next value, so tables printed through `std::ostream` come out crooked. `StringStreamOp.hpp`, `StringViewStreamOp.hpp`
→ **Leave it, now that the docs say so.** `za::fmt` has widths of its own.

**79. Numeric format tags on a `char` print a sign-extended int** (S)
`{:x}` gives `ffffffe9` instead of `e9`, and differs where `char` is unsigned. `FmtNumeric.cpp`
→ **Do it:** convert to `unsigned char`, as `std::format` does.

**80. An empty hash map allocates, and moving one allocates again** (M)
Create plus destroy went from 23 to 1.5 ns in a prototype that allocates on the first insertion.
→ **Do it if maps are often members or temporaries.** It costs about 2 KiB of code per map type (Quake VR has about 220 maps), and `bucket_count()` of an empty map becomes 0.

**81. `SmallVector` and `InPlaceVector` lack `Vector`'s range insert and `assign`** (M)
Changing a member's type can break the build.
→ **Do it:** move them into the shared macro in `VectorUtils.hpp`.

**82. `Utf8String` is 32 bytes instead of 24 outside clang-cl** (S)
Two empty bases of the same type cannot share an address.
→ **Low priority:** tag the mixin type.

**83. A lifetime-tracking mismatch still links in optimized builds** (S)
Library and program then disagree on class layouts. Only clang-cl and `-O0` builds catch it. `Config.hpp`
→ **Do it:** `auto* volatile` instead of `volatile auto*`. Programs that include headers without linking `zancle-system` stop linking. GCC with `-flto` still misses it. Then correct the sentence in `ZancleConfig.cmake.in` that describes the gap.

**84. `Optional<const T>` cannot be emplaced, or copied for non-trivial types** (S)
It fails with an error about `operator new`. Nobody uses it so far. `Optional.hpp`
→ **Reject it with a `static_assert`** that says so. Supporting it takes nine `const_cast`s.

## Compile time

**85. Replace the 2.5 MB `PrecomputedQuadIndices.inl` by a small function** (S)
It adds 0.5 to 0.9 s to every compile of `RenderTarget.cpp` and 1.5 MB to every binary.
→ **Do it:** fill a static table on the first `drawQuads`. That takes 0.6 ms once (5 ms in debug). The table becomes writable memory.

**86. Every format call compiles the buffer handling again** (S)
A file with 48 argument combinations takes 728 ms instead of 383 (Clang `-O2`), 1624 instead of 749 (GCC), and its object is 2 to 3.6 times larger. `Fmt.hpp`
→ **Do it:** move that code to `Fmt.cpp`. A call gets 1 to 5 ns slower.

**87. `parallelFor` is compiled once per call site** (M)
About 40 ms (Clang) or 70 ms (GCC) each at `-O2`. `ParallelFor.hpp`
→ **Do it if you have many call sites.** Costs one indirect call per chunk, and the tests that call `parallelForImpl` directly need a small change. Quake VR goes through one wrapper and gains little.

**88. `<windows.h>` in eight compiled files** (M)
About 0.45 s each with MinGW Clang when no PCH is used.
→ **Low priority:** declare the few needed functions in one internal header, as moodycamel's semaphore does. That works for six; the two network files need `winsock2.h` and `wincrypt.h`.

**89. `tieAsTuple` lists 64 branches** (S)
→ **Wait** until all supported compilers have structured binding packs. `Rfl.hpp`

## Build, packaging and CI

**90. The installed static package cannot be linked** (M)
SDL is neither installed nor looked for, so `find_package(Zancle)` works and the link then fails on `SDL_*` symbols.
→ **Install SDL with it and call `find_dependency(SDL3)`**, plus a CI step that builds a tiny consumer.

**91. DLL builds do not work on Windows** (M)
With clang-cl, the System module does not compile. With MinGW, the first ImGui call crashes, because the DLL and the program each contain a copy of Dear ImGui. Shared libraries on Linux are fine. `ThreadPool.hpp`, `GLPersistentBuffer.hpp`, `ImGui/CMakeLists.txt`
→ **Reject `BUILD_SHARED_LIBS` on Windows with a clear message,** unless you need DLLs. Repairing them means compiling Dear ImGui into `zancle-imgui` (tried by hand), deleting the copy functions of `ThreadPool`, exporting the `GLPersistentBuffer` instances, and a CI job.

**92. `ZA_OPENGL_ES=ON` still runs on desktop OpenGL** (S)
The context is never requested as ES, so ANGLE is unused and two CI jobs do not test what they claim. `SDLLayer.cpp:1127`
→ **Do it:** request `SDL_GL_CONTEXT_PROFILE_ES`. The graphics tests pass that way on Mesa. Windows then needs a driver with ES support or ANGLE.

**93. SDL is taken from `../SDL` if that folder exists, whatever its version** (S)
`src/Zancle/Window/CMakeLists.txt:31`
→ **Make it an option** (or use CPM's own `CPM_sdl_SOURCE`) and print the version.

**94. CI covers only Linux** (M)
No Windows (clang-cl is what Quake VR uses), no sanitizers, no format check, no install test.
→ **Add a clang-cl job and an ASan+UBSan job first.** Both pass today on this PC. A hosted Windows runner without a GPU needs `ZA_USE_MESA3D`.

**95. The tests do not compile for 32-bit MinGW** (S)
Five test files assume 64 bits; the library itself compiles. `ToChars.test.cpp` and others
→ **Only if you want to support 32-bit:** add the missing guards.

**96. The levelization check fails and nothing runs it** (M)
14 violations in 7 files, so it cannot catch new ones. `scripts/check_levelization.py`
→ **Update the declared levels, move two files, remove the Android includes (item 101), run it in CI.** The include order follows the levels, so many files change mechanically.

**97. The pkg-config files are incomplete** (S)
`graphics` and `window` do not list `glutils`, `zancle-all` misses `glutils` and `imgui`, and the `-s` suffix of static builds is ignored.
→ **Delete them** unless somebody uses them; CMake is the supported way.

**98. Two ways to format, and five unformatted files** (S)
`clangformat_everthing.sh` (sic) does the same as the `format` target, which did nothing on Windows until this review.
→ **Delete the script** and run the target once.

**99. Small CMake clean-ups** (S)
Mbed TLS is the only dependency not fetched through CPM (already a TODO), and five `_zancle_apply_*` helpers are each called once.
→ **Do the first; fold the helpers when you next edit `Macros.cmake`.**

**100. `run_test.sh` and `run_example.sh` end every Python process on the PC** (S)
They do so before each Emscripten run, to stop an old `emrun` server.
→ **Do it:** remember the server's process id and stop only that one.

## Code to delete

**101. The Android and iOS ports** (M)
The iOS sources include missing headers and the Android build omits files it needs to link.
→ **Delete them:** `Window/{Android,iOS,EGL}`, `MainAndroid.cpp`, `MainiOS.mm`, `NativeActivity.hpp`, `examples/android` and the `#ifdef`s that use them. Keep `GLUtils/EGL`, and keep the Android branches in `Config.hpp`, `Clock`, `AtomicWait` and `Thread`: Quake VR's Quest build needs them. A later port would start from SDL's own support.

**102. Unused folders and files** (S)
`old/` (1.7 MB), `tools/rebrand/`, `extlibs/libs-mingw/` (4.2 MB, two libraries nothing links), `examples/bubble_idle/old/`, and `changelog.md`, which is SFML's with the names replaced.
→ **Delete them;** Git keeps the history. I left them because they may be your notes.

**103. Unused public headers and functions** (S)
`Base/FwdStdLocale.hpp`, `Base/FloatTypes.hpp`, `OpenGL.hpp`, `GLUtils/GLVertexArrayObject.hpp`, `deleteFenceIfNeeded`, `appendTriangleIndices`, `appendIncreasingIndices`, and the dense map's `IsSegmented` parameter. Neither Zancle nor Quake VR uses them.
→ **Delete them in one breaking commit.** `OpenGL.hpp` is also listed in `cmake/Macros.cmake:121`. `IsSegmented` also needs five one-word edits in Quake VR's `vr_mem.hpp`.

## What was checked, and what was not

All seven test suites pass with MinGW Clang, GCC and clang-cl on Windows, and with GCC, Clang and Clang with address and undefined-behaviour sanitizers on Linux. The examples and the precompiled-header build compile. An installed static package is found by another project but still does not link (item 90, not new). Quake VR builds in release and debug with the changed Zancle, without source changes and without warnings. After each round of fixes, separate review agents tried to break them. What they proved was repaired, except for two rare cases:

- A stereo WAV whose channel map lists the side or back channels right first is still written with the sides swapped.
- `genericSwap` does not notice that a `swap` is inherited if that `swap` overrides a virtual one or has a default argument. It then swaps only the base part, as before.

Not checked:

- **Quake VR was built, not played.** Your copy in `quakevr-iw` is unchanged.
- **Real devices:** sound cards, microphones, gamepads, touch screens. The audio tests that open a device were skipped, because they make sound.
- **macOS and iOS** were only read. **Android and Emscripten** were only compiled file by file, not linked or run.
- **Real FTP servers, and web servers other than GitHub.** The network suite sends a few HTTP and HTTPS requests to github.com on every run. One review agent repeated those tests about 200 times, which I had not intended; the other network tests ran on the local machine.

## Files to delete

A rule on this machine forbids me to delete files, so these are left for you.

In the repository, no longer used after the fixes:

- `src/Zancle/Audio/Unity/AudioSettings.cpp`
- `src/Zancle/Window/Win32/Unity/Utils.cpp` (now `Win32/Utils.cpp`)
- `src/Zancle/Window/Win32/Win32ImplUnity.cpp`

I had already deleted six files before I noticed the rule: `cmake/Modules/{FindDRM,FindGBM,FindUDev}.cmake`, `extlibs/headers/mingw/{dinput.h,_mingw_dxhelper.h}` and `Testing/Temporary/CTestCostData.txt`. Nothing uses them. `git checkout -- <path>` brings them back.

Outside the repository, my build folders:

- `C:\Users\vittorio\AppData\Local\Temp\claude\s\311865325073\scratchpad`, 32 GB. It also holds a clone with one commit per fix (`fx\main`), so keep it until you have looked at the changes.
- `/var/tmp/zar`, `/var/tmp/fx_*`, `/var/tmp/rv_*`, `/var/tmp/r3_*`, `/var/tmp/r4_*` and `/var/tmp/rv2_*` in the WSL distribution `archlinux`, 12 GB. The `qvr-*` folders there are not mine.
