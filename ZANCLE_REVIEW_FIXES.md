# Zancle review: every fix

Parts 1 and 2 are about the first commit: each fix in one line, by area, and everything that behaves differently afterwards. Part 3 is about the items of the report that were done later. What is left for you to decide is in [ZANCLE_REVIEW.md](ZANCLE_REVIEW.md).

# Part 1: fixes

## Containers (15)

- Keep the end pointers in locals in Vector::resize, so that filling bytes vectorizes
- Construct vector elements in one shared helper, with memset for integers whose bytes are all equal
- ChunkedVector::operator== compares element by element with itself too, like the other vectors
- Compare vectors of integers with memcmp
- `extract()` zeroes the buckets, which still referred to the values that were moved out
- Clearing an empty map does not zero its buckets again
- Insert of an element looks its key up first, instead of constructing the element (and maybe growing) to do so
- Remove code of the dense map that cannot run (segmented containers, value containers without reserve)
- Remove the unreachable all-zero fallback of the generator's seeding
- Vector::assign grows geometrically, so do not document that every assignment allocates exactly
- State the limit of the assignments' aliasing guarantee
- za::fill passes the whole range to memset, and its test converts explicitly, which silences three warnings
- genericSwap ignores a member swap inherited from a base class, as that left the derived members in place and sorting mixed up such objects
- SmallVector's copy, move, sized, range and list constructors do not zero the whole inline buffer first (moving 4 elements of a SmallVector<int, 1024> cleared 4 KiB)
- A dense map or set can be constructed from a list and a bucket count (and a hash), two redundant constructors made those calls ambiguous

## Base (7)

- Detect a ZA_ENABLE_LIFETIME_TRACKING mismatch in optimized static MSVC-ABI builds, without needing a library symbol
- za::sqrt: use Clang's __builtin_elementwise_sqrt, a lone square root instruction also without -fno-math-errno
- Fix the float conversion and double promotion warnings of the Base math tests
- ToChars and the IsFinite/IsInf/IsNan docs: use IsFiniteBits.hpp instead of a volatile round trip
- Do not redefine a ZA_DEBUG given on the command line
- MakeIndexSequence docs: MSVC takes the std fallback, its __make_integer_seq rejects alias templates
- ZancleConfig.cmake.in: say that optimized builds outside the MSVC ABI do not detect a lifetime-tracking mismatch, instead of promising a link error

## Vocabulary types, errors, threads (14)

- Variant: copy the new value before destroying the old one, as the source may live inside it
- parallelFor: keep the chunk loop's inputs in locals, off the cache line of the contended counter
- Pair: trivially relocatable when both members are, like Optional and Variant, so vectors of pairs grow with a memcpy
- LifetimeDependee: print the diagnostic as one message (one prefix, one stack trace)
- LifetimeDependee: a plain counter used with atomic builtins, and one copy operation of each kind, instead of raw storage and four special members
- ErrMsgScope: build the whole message in its own buffer and emit it in the destructor, instead of the exported emitErr that copied it again
- Thread: no cleanup of the callable right before abort, and joinable() from the id instead of a second flag
- Rfl.hpp: spell out tieAsTuple's branches, as clang-format never finished on the macro that hid their if constexpr
- Rfl.hpp: getField through Tuple::get, instead of three getImpl overloads of which only one was used
- milliseconds takes I64, so that it accepts what asMilliseconds returns without truncating it (wrong beyond 24.8 days)
- ShaderUtils: print each include error with its include stack as one message, instead of a prefix per line and a stack trace in between
- Variant: destroy the old alternative out of line in replaceWithCopy, as inlining that into every alternative made the copy assignment's compile time and code size quadratic
- Variant::recursiveVisit converts a visitor's result to the result type directly, as going through the common type of all results rounded some and could return a dangling reference (now rejected, like in linearVisit)
- Count a ThreadPool worker's polls in 64 bits, as the signed 32-bit counter overflowed (undefined behaviour) after about a minute with a long setWorkerSpin window

## Shapes, images, fonts, maths (44)

- FontFace: accept fonts whose FreeType family_name is null instead of building a string from a null pointer
- Vec2::clampLength: compare squares when choosing the limit, so a vector of minimum length is not scaled to the maximum
- Color::fromVec4: round to the nearest integer as documented (0.999 gave 254, 0.5 gave 127)
- Color: remove the unreachable hue >= 360 branch (positiveRemainder returns [0, b)) and the wrong comment on inline
- RectPacker: remove the TODO about a limits header, which exists and is used two lines above
- Rounded rectangle: clamp the corner radius to half of the smaller side, larger radii drew self-overlapping geometry outside the documented bounds
- computeConvexShapeGeometricCenter: sum relative to one point, absolute coordinates cancel for polygons away from the origin
- updateOutlineImpl: evaluate every point and segment normal once instead of three times and twice, bitwise identical output
- Batched fan shapes: reserve fill and outline vertices at once, a storage that grew in between made the outline pass read a GPU mapping whose copy had not run yet
- Batched stars and cogs: use the center as fan apex, the bounding box center of thin shapes with an odd point count lies outside and flips triangles
- Batched pie slices: use the hub as fan apex, the bounding box center of slices beyond half a turn does not see every edge and flips triangles
- Batched pie slices, ring slices and curved arrows: keep a positive outline on top of the fill for negative sweeps too, as documented for built-in shapes
- Slice and curved arrow centroids: treat sweeps beyond a full turn as a full turn, like the renderer; drop an epsilon that rounds away in float
- Ring slice and curved arrow bounds: skip the inner arc points that always lie inside the hull of the others, half the transforms
- Batched curved arrow: use the plain shape transform, the shifted origin and the correcting translation cancelled each other
- ChevronShapeData::getCentroid: cancel 2s from the formula, which removes two special cases and the precision loss for thin chevrons
- Image::saveToFile: close the file explicitly, a failed write of the buffered tail was reported as success
- Image: say why a corrupt QOI image does not load; saveToMemory returns an empty buffer on failure, as documented
- Image: compute pixel offsets in SizeT, 32 bits wrap from 2^30 pixels on
- Image::create: fill whole pixels and skip the zero fill, about 5 times faster in debug builds
- Image::flipHorizontally: swap whole pixels, about 7 times faster in debug and 3 times in optimised builds
- FontFace::setCurrentSize: compare heights, a bitmap font with non-square pixels accepted its width as a size
- FontFace: share kerning cache entries between bold and regular (same value), do not search the charmap again to load a glyph
- Fix the compiler warnings about missing initialisers (FontFace) and a copy on return (curved arrow bounds)
- DrawableBatchUtils: only the single primitive index helpers advance their pointer, correct the namespace documentation
- Fix the spelling of a parameter name in the ring outline helper
- Outline documentation: the miter is shortened beyond the limit (there are no bevels), negative thickness grows on the other side of the perimeter
- computePieSlicePoint: document the angles that it computes, allow negative sweeps as documented
- Font: getFillAndOutlineGlyph returns references that a later glyph load invalidates; answer the TODO at m_impl
- Remove references to functions and a namespace that do not exist from the documentation
- DrawableBatch::add documentation: TriangleFan was listed twice
- Give neighbouring outline points at the same place one joint, the zero-length segment between them made tips spike and rounded rectangles with radius 0 lose their corners
- Compute the shared root point of neighbouring cog teeth once, a rounding difference made outline joints spike at some roots
- Give glyphs without pixels no padding, a no-break space drew a dot with the corner of a shared atlas
- Give line breaks and tabs no kerning, the hinting of the missing glyph shifted the first letter of some lines by a pixel
- Draw no underline or strikethrough for an empty first line, its outline was a stray block
- Widen the bounds of italic text by the sheared part of its outline, a thick outline stuck out on both sides
- Update the text before returning getFillVerticesStartIndex, it returned 0 or the index of the previous string
- Fold every vertex of a star into its global bounds, the inner points can stick out of the hull of the outer ones
- Compute the global bounds of pie and ring slices of a full turn or more from the circle that is drawn, the old samples could miss half of it
- Say that the default texture rect of a shape is empty and shows one color, not the entire texture
- Correct the order of the equivalent chains of Transform::rotate and scaleBy with a center, and two examples that did not compile
- Name create instead of loadFromMemory as the za::Image function that takes RGBA pixels, loadFromMemory needs an encoded image
- Say in the za::View docs that a view applies to a single draw call, they described a setView function that does not exist

## Core graphics and GL (24)

- Release the VAO that a move assignment of GLVAOGroup overwrites, it leaked until its context was destroyed
- Allocate and unmap persistent buffers without binding them, an index buffer replaced the one of the VAO that happened to be bound; forget the capacity when unmapping
- Fence every draw of a persistent batch, redrawing an unchanged one was not covered and it could be refilled while the GPU still read it
- Identify the last bound shader by an id that is never reused, a new shader with the GL name of a destroyed one was taken for already bound
- Apply an unchanged view again when the size of the target changed, the viewport and the scissor kept the old size
- Clear the CPU batch when the auto-batch mode changes, geometry left behind by immediate draws was drawn again
- Disable the scissor test in RenderTexture::display unless it is known to be off, the scissor of another target clipped the copy
- Let resetGLStates distrust its cache and set the sRGB conversion, the stencil write mask and GL_FRAMEBUFFER_SRGB kept foreign values
- Tie the states cache of a render target to one GL context, a target that came back to a context it had used before drew with the states cached for the other one
- Merge glStatesSet into the enable flag of the states cache, setupDraw resets everything once and then only compares
- Do not read the bottom left corner of a sprite back from the vertex storage, it can be a write-only GPU mapping
- Activate the target before flushing the writes of the GPU auto-batch, flush() crashed when the context of the window was not current
- Detach copied textures from the scratch framebuffers, a deleted texture kept its memory until the next copy
- Report the overwrite of a whole texture to batched draws that sample it, as documented
- Say that Texture::update(window) does not see draws that are still batched
- Do not save and restore the framebuffer bindings around the flipped copy on desktop GL either, no caller needs it
- Drop the special case for an empty ring buffer, the write cursor is 0 then
- Remove dead code: unused GL function types, isSharedContext, the uncallable default constructor of GLUniqueResource, the moves of VBOHandle::Impl, NUL terminators nobody reads, unused declarations
- Correct wrong or outdated comments and documentation
- A texture uniform and Shader::CurrentTexture at the same location replace each other, the older one won or pointed to a destroyed texture
- Assigning a new shader to one with pending draws is noticed (error message, batch split), it silently redrew them with the new shader
- Ask OpenGL for the current program again after another thread used the context, a uniform could be set on that thread's shader
- Setting a uniform does not restore a program that was destroyed while another context was active, the failed glUseProgram left the wrong program current
- ImGuiContext leaves the mouse cursor alone while ImGuiConfigFlags_NoMouseCursorChange is set, the flag had no effect

## Window, input, ImGui (33)

- Let SIGINT and SIGTERM end the process again (SDL turned them into a quit event that no window receives)
- Destroy the SDL window of a window created from a handle (SDL leaves the native window alone and restores its WNDPROC)
- End a touch on SDL_EVENT_FINGER_CANCELED, one array replaces the finger map and the index pool
- Ignore mouse buttons beyond the fifth (asserted in debug, reported as Left in release)
- Wheel events carry the mouse position instead of the scroll amount, and report the horizontal wheel
- Clamp the joystick button count to Joystick::ButtonCount (the event loop read past JoystickState::buttons)
- Joystick POV axes only exist with a hat, a nameless joystick no longer builds a string from nullptr, missing vendor/product IDs are no error, log a failed joystick init
- A second ImGuiContext set up the first one (flags, clipboard, default font) instead of itself
- Forward the numpad Enter/Period/Equal, lock, PrintScreen, Application and F13-F24 keys to ImGui
- The ImGui D-pad up/down is inverted on every platform, PovY is always positive when up
- Do not query a joystick that is not connected during ImGui gamepad navigation
- Release the caller's font atlas when its driving ImGuiContext is destroyed
- Compile Dear ImGui itself with Zancle's IMGUI_USER_CONFIG, as zancle-imgui and its users do
- ImGui mouse warps are relative to the window, not to the desktop
- Enforce the minimum/maximum window size on user resizes, as documented
- Destroy the SDL properties used to create a window
- A hidden borderless desktop-size window stays hidden, query the desktop mode only for borderless windows
- Popping an event no longer moves the whole queue
- Keyboard::getDescription no longer returns an empty string for characters that are not in Keyboard::Key
- Remove dead code of the window module
- Remove the ignored bitsPerPixel parameter of the window's GL context creation
- Simplify the extension loading and the unshared GL resource bookkeeping of WindowContext
- Simplify Mouse::isButtonPressed
- Fix wrong docs of SDLGlContext and ImGuiContext, and the ImGui platform name
- A later ImGuiContext can drive the caller's atlas after its first driver rendered frames (restart the atlas frame count)
- Vulkan::isAvailable() asks SDL on every call, as an answer from before the window context (or from an earlier one) stayed wrong for good and could crash
- A window created from a native handle repeats held keys by default, as documented, instead of sending one KeyPressed only
- Destroying a window during a touch frees the finger index of that touch, as SDL never reports its end and 32 lost indices stopped all touch events
- Ask SDL for an OpenGL window on every platform when wrapping a native handle, on Linux creating a Window from a handle ended the program
- drawRect and drawRectFilled pass 0 (all corners) by default, with the old value 0x0F drawRect failed an assertion of Dear ImGui or drew nothing
- Hide the mouse cursor for ImGuiMouseCursor_None (also used with MouseDrawCursor), it indexed the cursor array with -1
- Take the modifier state for ImGui from the event, releasing one of two held Shift (Ctrl, Alt, Super) keys released the modifier
- Say in the za::Keyboard docs that every key reads as released without the focus, they promised the real state

## Network (49)

- Make Http::Request and Http::Response copyable and movable by users (defaulted in the header, Impl was incomplete)
- Http::setHost left HTTPS on when switching from a https:// host to a http:// one
- Parse HTTP header fields without a space after the colon (it is optional: RFC 9112, 5.1)
- Do not pass negative values from server data to tolower/isdigit (undefined behaviour)
- Copy the HTTP body in blocks instead of byte by byte
- RangeNotSatisfiable is status 416, not 407 (Proxy Authentication Required)
- Send the port in the Host field when it is not the default one (RFC 9110, 7.2)
- After a fatal TLS error, refuse to send and receive instead of continuing without encryption
- TLS on a moved TcpSocket used the address of the old object
- Report a TLS connection that the peer has reset as Disconnected instead of Error
- Split FTP responses into lines instead of relying on the boundaries of recv (desync, and a crash with an empty line)
- Reject a PASV response without a valid address (the missing data socket was used)
- Keep the FTP connection in step after a failed local file, and report lost data
- Forget how much of a Packet was sent when it is cleared or when its connection is lost
- Notice a failed connection attempt before the timeout ends on Windows, and allow handles above FD_SETSIZE on Unix
- Let SocketSelector remove disconnected and moved sockets, and report nothing as ready after an error
- Receive a Packet straight into its buffer instead of through a 1 KiB one
- Do not link and initialise Mbed TLS in programs that do not use it
- Fix the macOS certificate code: name lookup, CFRelease of null, leak, error text from a null pointer
- Do not load the system certificates when the peer is not verified
- Do not let SIGPIPE kill the process on Android and the BSDs
- Remove dead code (commented-out structs, unused socket functions, pragmas of a disabled warning) and fix two swapped messages
- Let getErrorString elide the copy of its result (-Wnrvo)
- Remove the backslash at the end of a comment line in TcpLoopback.test.cpp (-Wcomment)
- Initialize the IpAddress constants at compile time (a static object in another file could read them as 0.0.0.0)
- Allocate the 64 KiB buffer of UdpSocket when the first Packet is received
- Report a truncated UDP datagram as an error on Unix, as documented and as on Windows
- Test za::UdpSocket with packets
- Make the usage examples of the Network headers compile
- Transfer blocks of 2 GiB and more in pieces (on Windows, sending 4 GiB never returned)
- Copy FTP files in blocks of 16 KiB (upload 10 times and download 3 times as fast over loopback)
- SocketSelector::remove also finds a socket that was reassigned since it was added, otherwise its old entry stays and is reported as ready when its handle is reused
- Round the poll timeout of a Unix connect up without adding to it first, the largest timeouts overflowed (undefined behaviour)
- Search only the newly received bytes for the end of an FTP reply line, searching all of them again after every 1 KiB took 2 s for an 8 MiB line of a hostile server
- After an interrupted TLS send, send the rest of the encrypted data first, so that no byte of the next call is lost or sent twice
- On Windows, let SocketSelector report a refused non-blocking connect to addForSend sockets, as on the other systems
- Refuse to send and receive after setupTlsClient or setupTlsServer failed to load a certificate or key, instead of continuing without encryption
- Do not count the terminating zero as a part of the private key password, so that keys in the traditional encrypted PEM format load
- Reject pointers and string literals in Packet's operator<< at compile time, because they were sent as a bool
- On Windows, make SocketSelector::wait with a timeout wait for that time even if the selector is empty
- On Linux and macOS, keep waiting for the rest of the timeout if a signal interrupts TcpSocket::connect
- On Windows, start Winsock when the first socket is created, so that static objects of a program can create sockets
- Wait for the real greeting in Ftp::connect if the server first announces that it will be ready later (120)
- Do not send a password in Ftp::login if the server already logged the user in after the name (230)
- Read directories that contain quotation marks correctly from the replies of an FTP server
- Skip interim HTTP responses such as 103 Early Hints, so that the final response is returned
- Decode a chunked HTTP body also if the response lists other transfer encodings before 'chunked'
- Document that the body of an HTTP request is sent with any method, not only with POST
- Do not assume in the examples that an accepted client is still connected, getRemoteAddress can return nothing

## Text, files, streams (22)

- Convert paths that are not valid Unicode to U+FFFD instead of throwing (terminate when formatted)
- Move freshly computed std::filesystem::path results into the returned Path (one allocation less per call)
- Remove the stdio fallback of readFromFile, unreachable on every system that Config.hpp accepts
- Cap POSIX read() sizes at INT_MAX, above which macOS fails with EINVAL (files over 2 GiB)
- Abort instead of truncating when String::append(count, c) overflows the size
- Copy short strings as one fixed-size block instead of a variable-length memcpy
- Drop the success flag of heapFallbackLoop, which duplicates result == Ok
- Find line ends with StringView::find in scnReadLine and scnSkipPast
- Instantiate toString and appendToString of the standard number types once, in String.cpp
- Reject bad format strings without throw, so that Fmt.hpp compiles with exceptions disabled
- Correct comments that do not match the code (Utf.hpp, Path.hpp)
- IO docs: repair the InputStream examples (za::Music has no such interface), InFile does log close errors
- Size UTF-8 path strings by their ASCII count, as 3 bytes per unit put short names on the heap and kept 3 times their size
- Load images, fonts, MP3 and WAV from streams whose read() returns the data in pieces (as InputStream allows), with one loop shared with the shader loader
- Accept file names such as shot.PNG in Image::saveToFile, as the audio writers do
- Make p /= p join a path with itself with libc++ too, where it left an extra separator at the end
- Pass string sizes above 2 GiB unchanged when streaming on Windows, and say that std::setw does not apply to za::String and za::StringView
- Document that {} prints floats with six decimals and that the width counts bytes, unlike in std::format
- Read Windows pipes until their end in readFromFile, which failed because Windows reports that end as an error
- Start at the end of the file when OutFile::open gets app | ate, so that tellPos() gives its size on Windows too
- Document that a StringView file name must not point into the target of readFromFile
- Create the temporary file of writeToFile without the fopen mode x, which failed every save on MinGW toolchains that use msvcrt.dll

## Audio (43)

- applyListener sends the listener direction to miniaudio, it was the only field left out
- WAV files with more than 2 channels get valid chunk sizes, and a failed header write fails the open
- Reject WAV files with more channels than a channel map can hold, and don't assert on channels without a position
- Convert between time and frames with integers and to whole frames, so a seek cannot land between two channels and miss the loop end; MusicReader rejects files without a sample rate or channels
- play() right after a sound ended restarts it, instead of being undone by the audio callback that stops the sound
- Returning false from SoundRecorder::onProcessSamples ends the capture instead of deadlocking in ma_device_stop; the samples are no longer copied first
- Check for a running capture before changing the sample rate, which re-initialised the device under the other recorder
- Detach the effect node before replacing its processor, which the audio thread might be running
- The FLAC writer ends on an incomplete frame instead of looping forever, and logs a failed write (but see item 42 of the report)
- Read FLAC files of every bit depth, 12 and 20 bit ones were silent
- Decode FLAC blocks straight to the output buffer instead of choosing a destination per sample
- setLoopPoints changes the loop range under the mutex that the audio thread reads it with
- isLooping reads the atomic flag of miniaudio, as the audio thread calls it while setLooping can run
- Reject Vorbis files with more than 8 channels instead of asserting or opening them without channels, and don't overflow int for huge reads
- The Vorbis writer does not reseed rand() of the program, and counts frames in 64 bits
- Reaching the end of a WAV file is not an error
- Log a message when a sound buffer is not loaded because its data ends early
- Integer time arithmetic in InputSoundFile::seek and for the duration of a sound buffer
- Compile miniaudio as Objective-C++ on iOS, the property was set on a file that does not exist
- Remove Unity/AudioSettings.cpp, nothing uses its two conversion functions
- Remove two AudioDeviceHandle constructors that nothing can call
- Write WAV samples in chunks of 4 KiB instead of one fwrite per sample
- MusicReader only seeks when a read does not continue the last one
- The Vorbis writer fills Ogg pages instead of starting a new one for every packet
- The FLAC format check stops at the first error, the result was already decided
- SoundBufferRecorder appends samples in one step instead of zero-filling first
- Sound leaves looping from the end to miniaudio and does not need a reference to its owner
- SoundFileFactory keeps its few readers and writers in a Vector instead of a hash map
- Correct comments and docs about cones, loop points, playing offsets, music readers and channel names
- A music that is not looping no longer stops at the end of its loop range
- Music decodes 100 ms at a time in the audio callback instead of a second
- SoundRecorder::start refuses to start a recorder that was not stopped, as a second start on another device left the first one recording for ever
- SoundRecorder::stop calls onStop also after the capture device has stopped by itself (for example unplugged), as SoundBufferRecorder lost everything recorded until then
- SoundRecorder::stop waits until the capture device has really stopped, as miniaudio returns too early once a device has stopped by itself (a start right after it aborted)
- After a failed seek in a damaged FLAC file, make the decoder usable again at the next seek, as nothing could be read from the file any more
- Stop reading a FLAC file when its stream reports a read error, as the next read never returned and hung the audio thread of a playing music
- Report 0 bytes to miniaudio when the stream of a WAV file cannot be read, as it ignores the error and used an uninitialized number as the amount of data
- Write stereo WAV files with the left channel first also when the channel map says right, left, as the sides came back swapped (FLAC and OGG did this already)
- Continue behind a gap before the first sample of an OGG file, as SoundBuffer refused a radio stream that was recorded from the middle
- MiniaudioSoundSource::stop pauses before it rewinds, as an audio callback in between played the beginning of the sound and moved the position on
- Say in the documentation of setPosition that sounds with any number of channels are spatialized, not only mono sounds, and how to turn it off for music
- Load the files with non-ASCII names that two tests only named, and run the SoundBuffer tests always, as they need no audio device
- Also end a FLAC file whose stream returns 0 bytes before its reported end, as the decoder took the unchanged byte count for data and read for ever

## Build, scripts, tests (21)

- Module scanning is off for every build, not only for the presets, so that no source is preprocessed an extra time to look for modules
- Install the dependency file of the Graphics module, so that a static package finds FreeType
- Linux builds no longer need libudev and FreeBSD ones no longer link usbhid, as SDL handles gamepads
- Do not include dinput.h in the precompiled header, and remove the MinGW copy of it
- Remove the option ZA_USE_DRM with its two find modules, no code used it
- Remove eight defines that no source file reads, such as ZA_BUILD_AUDIO and ZA_BUILD_EXAMPLES
- Remove the detection of TDM GCC and two extra compiler runs at every configure
- Remove the system detection and the error messages of the installed dependency files, nothing used their results
- Link libatomic in one place, and dl only where it is used
- Remove leftovers of Catch2 and unused properties from the test and example macros
- The format target accepts clang-format 17 or newer, and leaves 3rd party and generated code alone
- run_test.sh: document the test filter as --tc, -tc did nothing
- Ignore the Testing folder that ctest creates
- Skip six more test cases that open a display when ZA_RUN_DISPLAY_TESTS is off; without a display they aborted the test program, so the tests after them did not run
- Make the installed package look only for the OpenGL libraries it links; find_package(Zancle) of a static desktop build failed on machines without EGL and GLES development files
- Find the Emscripten shell file and pre.js in Zancle's own folder; a project that adds Zancle with add_subdirectory could not be compiled for Emscripten
- Build only the examples whose modules are on; with ZA_BUILD_EXAMPLES=ON the configure failed as soon as Audio, ImGui or Graphics was off
- Always declare ZA_OPENGL_ES; with ZA_BUILD_WINDOW=OFF an Emscripten build of the Graphics module was compiled for desktop OpenGL
- Give the Windows DLLs the right version flags; normal ones were marked as pre-release, and debug ones had neither the debug flag nor their own file name
- Readme: drop the checkout of a branch that does not exist, and add the two packages without which SDL's configure stops on Ubuntu
- run_all_tests.sh: no longer document a DEBUGGER variable that the script ignores, and point to run_test.sh, which has it

## Across areas (8)

- Create windows with a size inside their limits, because X11 resizes asynchronously
- The format target works on Windows: clang-format runs in batches (one command line with all files was too long and failed silently), its errors are reported, and 3rd party .h files are left alone
- Variant: the comments say that moving out of the current value is not protected and that a copy goes through the stack
- FTP: send remote paths with / (on Windows, uploading to a directory sent a backslash, which a Unix server takes as part of the file name), and open local files by path instead of through a string
- Image::loadFromStream: read into a buffer of its own, as the stream belongs to the user and may use the thread's scratch buffer itself
- Say in the docs of StarShapeData::getLocalBounds that the box is too small if the inner radius is the larger one
- The waitEvent test no longer fails when an event arrives at the very end of the timeout
- Say in the docs of readFromFile that a named pipe has to be closed, not disconnected, by its server on Windows

# Part 2: what behaves differently

## Containers and base (16)

- Inserting an rvalue into an ankerl map or set whose key is already there used to move from the rvalue and destroy the copy; now the rvalue is left untouched. Code that checks the variable after a failed insert(ZA_MOVE(x)) will notice.
- insert() of a key that already exists used to be able to grow the values vector, which invalidated all pointers and iterators; now it never does. Only code that depended on the capacity having grown will notice.
- resize(n, x) on a vector of byte-sized integers (U8, char, bool, char8_t) now converts x to the element type once and repeats that value; before, x was converted again for every element. Only an x whose conversion operator has side effects shows it: with a counting object, Vector<U8> used to hold 0 1 2 3 and now holds 0 0 0 0, while Vector<int> still holds 0 1 2 3.
- Comparing a ChunkedVector with itself used to be true at once; now every element is compared. The result is false if an element is NaN, as for the other three vectors, and the comparison takes time proportional to the size.
- After ZA_MOVE(m).extract(), a map or set is now empty and can be used again; before, the next insertion read out of bounds. extract() now also zeroes the buckets, a small extra cost even when the map is destroyed right afterwards.
- Comparing very short integer vectors with == is a little slower, and longer ones are much faster. In tests with clang -O2, 1 int went from 1.5 to 4.9 ns, 4 ints from 3.5 to 5.0 ns, and 16 ints from 9.4 to 5.2 ns. At -O0, 1 int went from about 4.5 to 8.3 ns.
- Resizing a Vector<U8> to only 1 byte is about 1.5 to 2.5 ns slower at -O2, because it now goes through memset. From 16 bytes upwards it is faster, also at -O0.
- With static libraries and the MSVC ABI (Quake VR's configuration), a program and a Zancle library that disagree on ZA_ENABLE_LIFETIME_TRACKING used to link in optimized builds; now the linker stops with "mismatch detected for 'ZA_ENABLE_LIFETIME_TRACKING'". Such programs were already broken. Quake VR never defines the macro, so it is not affected.
- With static libraries and the MSVC ABI, a program that uses only Zancle headers no longer needs the zancle-system library to link in debug builds, and Config.hpp no longer adds a small start-up initializer to every source file.
- With Clang and without -fno-math-errno, za::sqrt of a negative number used to set errno to EDOM; now it never touches errno. The returned values are the same. Only code that reads errno after a square root will notice.
- If a build passes -DZA_DEBUG itself, the macro now keeps the value from the command line (1); before, Config.hpp redefined it as empty, with a warning. Zancle only tests whether it is defined, so only outside code that uses its value could notice.
- A class that inherits swap from its base used to have only the base part exchanged by genericSwap, sorting, shuffling and rotating; the whole object is now exchanged by three moves. Users who derive from Vector, String, Texture or similar classes notice, and get right results.
- Classes derived from a container without a swap of their own are now swapped more slowly. Clang, derived from Vector: 1.5 to 14 ns in debug and 1.4 to 2.2 ns at -O2; derived from SmallVector<int, 16>: 5.4 to 22 ns in debug and 1.2 to 3.8 ns at -O2. An own swap(Self&) in the class brings the old speed back.
- isNoThrowSwappable can change for derived classes, because it now describes the moves and not the inherited swap. A class that can neither be moved nor has its own swap is no longer swappable at all.
- SmallVector's copy, move, sized, range and list constructors no longer set the unused part of the inline storage to zero. Elements of SmallVector(n) are still zero. Only code that looks at the raw bytes of a SmallVector notices, for example by hashing or comparing its memory.
- A class that cannot be moved, and whose inherited `swap` works through a virtual function, no longer compiles with genericSwap. It needs a `swap` of its own.

## Vocabulary types, errors, threads (16)

- Copying into a Variant that holds a different alternative used to run one copy constructor; it now runs a copy, a move and one more destructor. Classes with a copy constructor but no move constructor are deep-copied twice. Code that counts special member calls, or has expensive copies, will notice.
- If the copy constructor of the new alternative throws, the Variant now keeps its old value; before, the old value was already destroyed and was destroyed again later. This only matters in builds with exceptions.
- A copyable alternative without a move constructor but with an unconstrained `template <class U> T(U&&)` constructor now ends up built by that template instead of by its copy constructor. Its own moves already behaved that way elsewhere.
- `za::milliseconds` with a 32-bit unsigned argument no longer wraps to a negative time. With U32 values, `milliseconds(now - start)` where now is 400 and start is 1000 gave -0.6 s and now gives about 49.7 days; `milliseconds(0xFFFFFFFFu)` gave -1 ms. No such call was found in Zancle or Quake VR.
- `za::milliseconds` takes a 64-bit value: larger values and out-of-range floats now give the right time instead of a truncated one. Above about 9.2e15 ms the multiplication overflows, which was impossible before. Float arguments are not ambiguous and still round toward zero. Code that stores the function in a pointer with an I32 parameter no longer compiles.
- Zancle's vectors now grow, insert and erase Pairs such as Pair<String, int> by copying their bytes, without running the members' move constructors, move assignments and destructors for the elements that only change place. This includes Pairs with const members, which used to be copied. Pairs with a reference member keep their old behaviour.
- Specializing `za::enableTrivialRelocation<Foo>` after a class with a `Pair<Foo, ...>` member was defined no longer compiles ("specialization after instantiation"). The specialization must now come first, as with Optional and Variant. Quake VR has no such specialization.
- The fatal lifetime error reaches the err sink as one prefixed message followed by a newline, instead of six prefixed messages plus an extra prefixed blank one. The stack trace is printed once instead of twice. On Android it becomes one log entry. Tools that count or split these messages will notice.
- The copy constructor of a class with ZA_LIFETIME_DEPENDED_ON_BY can now be noexcept when lifetime tracking is on, as the tracker's own copy is. Its dependant counts behave as before for copies, moves and assignments.
- `za::priv::emitErr` no longer exists in the header or in the library, so code calling it must use `errMsg` or `ErrMsgScope`. What the sink receives for errMsg, errMsgMulti and ErrMsgScope is byte for byte the same (Err.test.cpp checks it). Quake VR does not use it.
- When the system cannot start a thread, the program still aborts, but the callable's destructor no longer runs before that. Someone relying on it, for example to flush a log, would notice.
- The assertion for joining or detaching a thread that is not joinable now prints `joinable()` instead of `m_joinable`. Quake VR triggers it on purpose in vr_crash_test zassert, where a comment (vr_main.cpp:1496) quotes the old text. za::Thread also became 8 bytes smaller, so everything using it must be rebuilt together.
- The internal functions `za::rfl::priv::getImpl` are gone. getField returns the same reference types and addresses as before.
- Errors for a circular or missing GLSL #include are now one message, with the include stack before the stack trace. Before, every line had its own prefix and the stack trace sat in the middle. Log parsers that match the old lines will notice.
- Variant::recursiveVisit and recursiveMatch first converted each result to a common type of all visitors' results; each result now converts directly to the type of the first call's result. Visitors that return different types can get different, more exact values.
- If the first visitor call returns a reference and another one returns a value, the code used to compile and return a dangling reference; it is now a compile error with a clear message.

## Text, files, streams (16)

- Converting a Path that is not valid Unicode to a string of another encoding, or on Windows formatting it or calling extensionIs on it, used to throw or terminate the program; now the invalid parts become U+FFFD, so code that caught the exception no longer sees it.
- On Windows two different file names with unpaired surrogates can now give the same UTF-8 string, and turning that string back into a Path names a different file; code that stores paths as strings and reopens them notices, and to<std::wstring>() is the exact form there.
- String::append(count, c) with a count so large that the size overflows (such as a negative number converted to SizeT) used to shorten the string silently; now the program aborts, which code that relied on the wrap-around notices.
- scnReadLine and scnSkipPast used to go character by character and now search the buffer in one step; in optimized builds pieces shorter than roughly 10 to 30 characters take 1 to 5 ns longer and longer ones are faster, with the same results.
- toString and appendToString for the ten standard number types used to be compiled into every file that used them and now come from the library, so a program that uses only the headers without linking String.cpp no longer links.
- The code of those toString functions now has the optimization level, assertions and floating-point flags of the library build instead of those of the calling file; someone who mixes a debug library with a release program, or the reverse, notices.
- On POSIX a single read of more than 2 GiB used to be passed to the system in one call and is now split into several read calls; only somebody tracing system calls notices.
- Fmt.hpp used to need exceptions to be enabled and now compiles without them; the compiler error for a bad format string now names a call to rejectFmtString with the message instead of a throw expression.
- Custom InputStreams that return fewer bytes than asked used to make images, fonts, MP3 and WAV files fail to load or cut them short; they now load completely. Only users with their own InputStream class notice.
- WAV, FLAC and MP3 files whose stream fails in the middle deliver the samples up to the failure and then end. Before, WAV hit an assertion and FLAC hung.
- Saving an image to a file name with an upper-case extension such as .PNG was refused; the file is now saved.
- On Windows, reading a named pipe with the file functions always failed; it now reads until the writer closes the pipe. A program that relied on the quick failure now waits in that call for as long as the writer keeps the pipe open.
- User types that the string stream operators accept as a stream now get the length as PtrDiffT instead of long. Lengths from 2 GiB up are now right on Windows, but a user type whose write is overloaded for long and other integer types may become ambiguous there.
- On Windows, an OutFile opened with app and ate reported position 0; it now reports the size of the file. Writing still appends, and app alone still reports 0.
- With libc++, appending a Path to itself (p /= p) now gives the same result as with other standard libraries. Only code that appends a path to itself notices.
- writeToFile failed on every save in MinGW builds that use the old msvcrt runtime; it now works. With the usual UCRT runtime nothing changes: share mode, permissions and handle inheritance are the same.

## Shapes, images, fonts, maths (25)

- For pie slices, ring pie slices and curved arrows with a negative sweep, a positive outlineThickness used to draw the outline outside the shape and now draws it on top of the fill, as for positive sweeps; a negative thickness now grows outward. Anyone who draws outlined slices with negative sweeps sees a different picture, and code that flipped the thickness sign to compensate must drop that.
- For pie slices with a negative sweep, the arc vertices in the returned fill span now run from the end of the sweep back to its start; before, they ran from start to end. Ring pie slices and curved arrows keep their order. Only code that edits individual vertices of the returned span (for example a colour gradient along the arc) notices.
- Vertex 0 of the fill of stars and cogs was the centre of the bounding box and is now the centre of the shape. Only code that reads or recolours vertex 0 of the returned span notices, plus the fixed rendering of thin stars and cogs.
- Vertex 0 of the fill of a pie slice was the centre of the bounding box and is now the hub of the slice. A gradient made by recolouring vertex 0 now starts at the hub.
- A cornerRadius larger than half of the smaller side used to produce a shape that left its own rectangle; it is now clamped to half of the smaller side, also in ShapeUtils::computeRoundedRectanglePoint and in the global bounds. Programs that pass a huge radius now get a proper pill shape and smaller global bounds.
- ConvexShape::getGeometricCenter now computes relative to the first point. Far from the origin the result is much more accurate: at coordinates around 100000 the old result could be off by hundreds of shape sizes. Near the origin the result differs only in the last bits (worst relative error about 1.5e-7 now, 2.5e-8 before). Polygons with practically no area may give a different centre than before. Only exact comparisons with stored values notice.
- Color::fromVec4 used to truncate and now rounds to the nearest value, like fromFloats, so a channel can be 1 higher than before (0.5 gives 128, was 127). Exact colour comparisons and golden images notice.
- Vec2::clampLength of a vector whose length is about the minimum length could return a vector of the maximum length; it now returns the minimum length. Only code that depended on the wrong result notices.
- Image::saveToFile now also reports errors that only appear when the file is closed, such as a full disk. It can therefore return false and log an error where it returned true before.
- When encoding fails, Image::saveToMemory now logs an error and returns an empty buffer; before, a debug build stopped with an assertion. Loading a corrupt QOI image now writes an additional error line that gives the reason.
- The font size is now checked against the vertical pixel size instead of the horizontal one. For bitmap fonts with non-square pixels, a character size equal to the pixel width is no longer accepted (error message, zero metrics) and the pixel height is. Scalable fonts do not change.
- getCentroid of pie slices, ring pie slices and curved arrows with a sweep beyond a full turn now treats the sweep as one full turn. For pies and rings it is therefore the centre; before, it moved around with the extra sweep. Labels or anchors placed with it move in that case only.
- Curved arrow vertices are now transformed with the ordinary transform code. Positions can differ by rounding (at most 0.00006 units). Nobody should notice except bitwise comparisons.
- ChevronShapeData::getCentroid is now exact for very thin chevrons; before, the x coordinate could be wrong by up to half the width when the thickness was close to zero. Code that anchors very thin chevrons at their centroid sees them move.
- ShapeUtils::computePieSlicePoint no longer asserts that the sweep is positive, so zero and negative sweeps are accepted, as the slice data types already document. A program that relied on the assertion to catch a wrong sign no longer gets it.
- A font file without a family name now loads with an empty FontInfo::family; before, it stopped with an assertion in debug builds. Code that shows or compares the family name can now receive an empty string.
- Outline points that repeat the previous point used to get their own, often wrong, corner and now share one correct corner; outlines change for trapezoids with a side of width 0, rounded rectangles with radius 0, pills, ring slices with inner radius 0, arrows without barbs, full chevrons and crosses, and convex shapes with repeated or closing points, and the bounds of za::Shape objects with such points and an outline change too.
- The inner corners (roots) of a cog were mostly drawn flat and are now drawn pointed like every other corner; with a thick outline and narrow gaps between the teeth, all roots of such a cog now stick out beyond the ring, where before only a few random ones did (outline 10 px outside: 1475 of 4000 random cogs instead of 1971, but 24208 roots instead of 3611); a smaller miterLimit limits it.
- A no-break space and other glyphs without pixels used to draw a small dot from the corner of the texture atlas and now draw nothing; their four vertices are still written, but without area.
- StarShapeData::getGlobalBounds used to look only at the outer points and now looks at all points, so the box can be larger (up to several hundred pixels in extreme random cases) and stars that are placed by an anchor of that box move; the function also transforms twice as many points.
- The global bounds of pie slices and ring slices with a full turn or more could miss a large part of the circle and now contain all of it; slices that are placed by an anchor of that box move.
- Text::getFillVerticesStartIndex used to return 0 or the index of the previous string after a change and now updates the text first; the call can therefore be expensive, is not thread-safe, and a source file that calls it on a class derived from za::Text must include TextBase.inl, as was already needed for getVertices.
- Line breaks and tabs used to get a kerning value from the font's missing glyph and now get 0; the first letter of some lines and letters next to tabs move by a pixel or two, and text bounds and findCharacterPos move with them.
- Underlined or struck-through text that starts with a line break used to get a decoration block for the empty first line and now gets none; such texts have one quad less per decoration, in the drawn vertices and in precomputeTextQuadCount alike.
- The bounds of italic text with an outline used to ignore the slant of the outline and are now wider by about 0.21 times the outline thickness on each side; such text moves if it is aligned by its edges.

## Core graphics and GL (18)

- A full-size Texture::update (pixels, image, texture or window) now counts as a destructive change. Inside withLockedRenderStates, this sequence worked before and now aborts a debug build with 'State mutation detected': draw, flush(), update the whole locked texture, draw. This was seen with GPU storage; without auto-batching it still works. This matches what RenderTexture::display already does. A release build would print the 'Destructive texture mutation' message in that sequence although nothing was pending.
- Outside a locked context, a full-size update of a texture that a pending batch samples now prints the 'Destructive texture mutation' message and forces a flush before the next draw with it. Video-like use (update, draw, display in every frame, one texture on three targets) and several tiles through one texture with flush() in between print nothing in all three auto-batch modes.
- WindowContext::copyFlippedFramebuffer itself no longer restores any framebuffer binding on desktop GL.
- The protected function RenderTarget::isScissorEnabledCached() is gone, replaced by the protected disableScissorTest(). Custom classes derived from RenderTarget that used it do not compile any more.
- After RenderTexture::display() the scissor test stays disabled until the next draw. Before, it was enabled again if the last view was scissored. Raw OpenGL code after display() that relied on Zancle's scissor sees a difference.
- resetGLStates() now also sets GL_FRAMEBUFFER_SRGB to the kind of the target and always writes the stencil write mask. A program that set these itself before calling resetGLStates() loses its values.
- An unchanged explicit view is applied again when the size of the target changed, so viewport and scissor follow the new size. The virtual getSize() is now called for every draw, which matters for custom targets with an expensive or changing getSize().
- setAutoBatchMode() clears the CPU batch when the mode changes. Pointers in a BatchedGeometry obtained before the change are no longer meaningful.
- Every redraw of an unchanged persistent batch now creates a fence object and deletes the previous one, and a following clear and refill can wait for the GPU. Before, the memory could be overwritten while it was read: a stress test showed wrong cells before the change and none after it.
- GLPersistentBuffer::reserve and unmapIfNeeded no longer bind the buffer to its target, and unmapIfNeeded sets the capacity to 0. Code that uses these classes directly and relied on the binding must bind the buffer itself. The callers inside the library do.
- Move assignment of GLVAOGroup deletes the overwritten VAO of the active context and asserts that a context is active.
- Assigning a texture uniform makes the next draw bind the whole shader again (glUseProgram plus textures) instead of only the textures.
- flush() with pending GPU auto-batch geometry activates the target before it flushes the mapped writes. If the activation fails, that geometry is dropped.
- Forward declarations were removed from RenderTarget.hpp (VAOHandle, GLElementBufferObject, GLVertexBufferObject), Shape.hpp (CPUDrawableBatch, Texture, RenderStates) and Texture.hpp (TextureAtlas). User code that relied on them needs its own. The examples do not need it.
- If a shader's sampler was set first to CurrentTexture and then to a fixed texture, or the other way round, the last call now always wins; before, CurrentTexture could stay in effect and the wrong texture was drawn.
- Assigning a new shader to a za::Shader that still has undrawn batched vertices used to go unnoticed; it now prints an error and splits the batch. Programs that flush or display before they replace the shader see no message. Doing it while the render states are locked now fails an assertion in debug builds.
- After a GL context was used in another thread and handed back, setUniform could write to the wrong shader; it now writes to the right one. Only programs that move a context between threads notice.
- If a shader is destroyed while another GL context is current, the next setUniform in the first context no longer causes an OpenGL error; afterwards no program is current there instead of the deleted one. Code that makes raw OpenGL calls and relied on the old program still being current would notice.

## Window, input, ImGui (28)

- Ctrl+C and SIGTERM were swallowed. They now end the process at once, without destructors or Event::Closed, unless the program installs its own handler. Console users and programs run by a service manager notice. If the environment variable SDL_NO_SIGNAL_HANDLERS is set, SDL rejects the hint and an error is logged at start.
- Destroying a WindowBase made from a native handle used to leave the SDL window alive. It is now destroyed: the original window procedure is restored, the native window survives, and the same handle can be wrapped again. Programs that embed Zancle in a foreign window notice.
- A canceled touch gave no event and now gives TouchEnded. Motion or release of an unknown finger used to assert or be reported as finger 0 and is now ignored. More than 32 fingers no longer log an error. Touch programs notice.
- Mouse buttons beyond the fifth asserted in debug builds and arrived as Left in release builds. They now give no event. Users of mice with many buttons notice.
- A horizontal scroll arrived as a vertical event with delta 0 and now arrives as Wheel::Horizontal (positive is left). A diagonal scroll gives two events, and position is the mouse position instead of the scroll amount. Code that does not check `wheel` now reacts to horizontal scrolling.
- getButtonCount could return more than 32 and is now at most 32. Query::isButtonPressed with an index of 32 or more read out of bounds and now asserts in debug builds. Programs that use devices with many buttons notice.
- A second za::ImGuiContext wrote its flags, clipboard functions and default font into the first one. It now sets up itself, so the first context no longer gets a duplicate font. Programs with several ImGui windows notice.
- Minimum and maximum sizes only affected setSize. They now also limit resizing by the user, and a maximum can limit a maximised window. A window requested outside its limits is created inside them, so getSize() can differ from the requested size.
- Numpad Enter, Period and Equal, the lock keys, PrintScreen, Application and F13 to F24 were dropped and now reach ImGui. ImGui shortcuts and text fields can react to them.
- On Linux, macOS and the web, D-pad up and down were swapped in ImGui and are now correct. A program there that corrected this with setDPadYAxis(PovY, true) keeps working. One that swapped the direction in its own code gets it wrong now. Windows is unchanged.
- With gamepad navigation on, an active joystick that is not connected caused an assertion or undefined behaviour. Its input is now skipped.
- A shared font atlas had one extra reference and kept a dangling OwnerContext. RefCount now equals the number of contexts, OwnerContext is null after the driving context is destroyed, and a new driving context can be created for the same atlas. Code that reads these two fields notices.
- Assertions inside Dear ImGui's own sources used the C assert and now use ZA_ASSERT, so they print Zancle's message and stack trace. Programs that intercept the C assert notice.
- Keyboard::getDescription returned an empty string for keys whose character is not in Keyboard::Key and now returns the character. Users of non-US layouts notice, for example in key-binding menus.
- The seventh and eighth device axis were reported as available PovX and PovY although the values always came from a hat. These axes now exist only when there is a hat. A missing vendor or product ID no longer logs an error, and a failed joystick start does.
- On Windows, a hidden borderless window of the size of the desktop appeared on creation. It now stays hidden until it is shown.
- When ImGui asks to move the mouse, the move is now relative to the window instead of the desktop. The overload update(mousePos, displaySize, dt) moved the mouse to a wrong place and now never moves it. Only programs that use ImGui's mouse-moving navigation notice.
- io.BackendPlatformName was 'imgui_impl_sfml' and is now 'imgui_impl_zancle'. Only code that compares this name notices.
- za::Vulkan::isAvailable() used to keep its first answer for the whole program; it now asks SDL on every call, so the answer is right before, during and after each WindowContext. On a machine without Vulkan, every call now tries to load the library again and prints the error message, where before only the first call did; a program that asks every frame will notice.
- When SDL cannot list the Vulkan extensions, the message is now only 'No Vulkan extensions available'; the SDL error text that was printed before is gone.
- A window made from a native handle used to drop repeated KeyPressed events while a key was held; it now reports them, like every other window. Programs that wrap a handle and count key presses must call setKeyRepeatEnabled(false) or ignore the repeats.
- When a window is destroyed while a finger touches it, that finger number is now free again, so the next touch starts at 0 where it used to get 1. If the system reports the rest of that touch to another window, its TouchMoved and TouchEnded events are no longer delivered there.
- On Linux, creating a Window or RenderWindow from a native handle used to end the program; it now works and can be drawn to. A plain WindowBase from a handle is now an OpenGL window for SDL as well; on Wayland this means SDL also creates an EGL surface and a frame callback on the foreign surface.
- ImGuiContext::drawRect and drawRectFilled, called without the corner argument, now draw with ImGui's default corners; with the old default value drawRect drew nothing useful. Code that passes 0x0F itself still gets the old behaviour.
- When ImGui draws its own cursor (MouseDrawCursor) or asks for no cursor, the system cursor is now hidden; before, debug builds stopped with an assertion and release builds read outside an array. SDL hides the cursor for the whole program: with two windows and two ImGui contexts, the cursor also disappears over the other window.
- In ImGui, Ctrl, Shift, Alt or Super now stays active when one of two held keys of the same kind is released; before, it ended with the first release. Programs that build their own KeyPressed event for a modifier key must now also set the matching boolean (for example shift = true), because the key code alone no longer counts.
- The ImGui flag ImGuiConfigFlags_NoMouseCursorChange used to be ignored; now ImGui leaves the cursor alone while it is set, and sets the cursor again on the first frame after it is cleared. Programs that set the flag but relied on ImGui still changing the cursor will notice.
- On X11 with `SDL_VIDEO_FORCE_EGL=1`, a native window can be wrapped only once: SDL never frees the EGL surface it makes for it. The normal GLX mode is not affected.

## Network (47)

- After a fatal TLS error or a failed handshake, send, receive and setupTls on that socket now always return Error; before, the TLS state was dropped, so later data went out unencrypted and a second setupTls call started a new handshake on the same connection. Code that retried setupTls after an Error must now open a new connection.
- When the peer resets a TLS connection, send and receive now return Disconnected instead of Error; code that treats the two differently will notice.
- A multi-line FTP reply now ends only at a line that starts with the same code, without indentation, followed by a space or the end of the line; before, an indented line or a code followed by another character (such as '220.5 MB') also ended it. Only servers that do not follow RFC 959 are affected.
- An FTP reply is now accepted only once its line end has arrived; before, a final reply without a line end was accepted, and now the call waits for more data and returns ConnectionClosed when the server closes the connection.
- After an invalid FTP reply, further lines that arrived together with it are kept and answer the next command; before, they were thrown away. Only users of faulty servers can notice.
- In a multi-line FTP reply, a line that starts with a number keeps its leading zeros in the message text ('0220 x' was changed to '220 x' before).
- An FTP transfer or listing now fails with InvalidResponse if the server's PASV reply does not contain six numbers from 0 to 255; before, missing or larger numbers were used as they were.
- An FTP download or upload that loses data on the client's side now returns InvalidFile, and an incomplete listing returns ConnectionClosed; before, they returned the server's success status.
- A download that fails while writing the local file now deletes the partial file even if the server reported success; before, the partial file stayed on disk.
- If the local file of a download cannot be created, download() now waits for the server's final reply before it returns InvalidFile; before, it returned at once. With a server that never answers, the call now blocks.
- Packet::clear() and a send that returns Disconnected now reset the packet's send position, so the next send starts at the beginning; before, it continued in the middle. A program that resumed a half-sent packet on a new connection now sends all of it.
- On Windows, a blocking connect with a timeout to a closed port now returns after about 2 seconds instead of waiting for the whole timeout; the returned status is the same. Programs that used the timeout as a delay between attempts now retry sooner.
- Copying an Http::Request or Http::Response is no longer noexcept; only code that checks this trait could notice, because copying did not compile before.
- SocketSelector::remove() now returns true for a registered socket that was disconnected; before, it returned false and printed an error.
- When the wait of a SocketSelector fails, isReady and isReadyToSend now return false for every socket; before, they returned true for every registered socket.
- SocketSelector now identifies a registered socket by its handle instead of its address: a moved socket can be removed or added again from its new address, and adding it again updates the pointer in the ready lists; before, this created a second entry.
- Calling Http::setHost with an http:// or plain host after an https:// host now really switches to unencrypted HTTP; before, the object kept using TLS.
- HTTP response fields without a space after the colon are now recognised, and all whitespace around a value is removed; before, such fields were ignored and only one space and the final carriage return were removed. getField can return values that used to be empty, and 'Transfer-Encoding:chunked' is now decoded.
- Only an empty line now ends the header of an HTTP response; before, any line of up to two characters did, so the body started earlier for such malformed responses.
- HTTP field names and values are now converted to lower case for ASCII letters only, independent of the C locale; before, a program with another locale could also convert accented letters.
- The enumerator RangeNotSatisfiable now has the value 416 instead of 407; code that compared it with a status of 407, or stored the number, gets a different result.
- The Host field of an HTTP request now contains the port when it is not the default one ('example.org:8080'); before, only the name was sent. Servers that select a site by this field can answer differently.
- Mbed TLS is now initialised by the first TLS connection instead of at program start, and never freed. That first connection takes longer, the abort for a missing random source happens there, and leak checkers that also list reachable memory will show the block.
- IpAddress::getPublicAddress moved to the new source file IpAddressPublic.cpp; a project that lists the Zancle source files by hand instead of using its CMake files must add it.
- A TLS client with verifyPeer = false no longer reads the system's certificate store, so it connects faster and no longer fails when the store cannot be read.
- On Android, iOS and the BSDs, sending on a connection that the peer has closed now returns Disconnected instead of raising SIGPIPE; a program that relied on the signal no longer gets it.
- On Linux, macOS and the other Unix systems, receiving a UDP datagram that is larger than the buffer now returns Error and discards the datagram, as on Windows; before, the call returned Done with the first part of the data. A program that reads only the start of large datagrams will notice.
- A UdpSocket now allocates its 64 KiB packet buffer at the first receive(Packet) instead of at construction, so the allocation happens later, possibly on another thread or in a time-critical place.
- Blocks larger than 1 GiB are now sent and received in several system calls, so one receive call returns at most 1 GiB; before, blocks of 2 GiB and more failed or never finished on Windows.
- FTP transfers now use a 16 KiB buffer on the stack instead of 1 KiB; only programs that run transfers on threads with a very small stack could notice.
- After an interrupted non-blocking TLS send, bytes of the next call could be lost or sent twice; now the rest of the encrypted data goes out first and the next call continues exactly after it, so programs that send large data over non-blocking TLS notice that it arrives intact.
- To recognise a skipped message, a TLS socket now keeps an unencrypted copy of the last interrupted record (at most 16 KB) until the next interruption or the end of the connection; only TLS connections whose sends were interrupted pay for this copy and one comparison.
- On Windows, a socket registered with addForSend whose non-blocking connect was refused was never reported; now it is ready to send on every wait until it is removed, so a loop that ignores the failure now spins, as it already did on Linux.
- On Windows, each wait now makes one extra system call for every addForSend socket; with 60 such sockets, all ready, a wait took about 25 microseconds, which only programs with many such sockets could notice.
- After a TLS setup that failed because of a bad certificate or key, send and receive used to continue without encryption; now they return Error.
- After such a failure, a second setupTlsClient or setupTlsServer on the same connection used to succeed; now it fails too, so a program that first tries one certificate and then another one must connect again between the attempts.
- The correct password of a private key in the traditional encrypted PEM format was refused when it was passed as a string; now the key loads.
- `packet << x` with a pointer, array or string literal compiled and sent a single bool; now it does not compile, and the same is true for objects that convert to a data pointer, also if they convert to bool or int as well (for example std::atomic<int*>), while function pointers and member pointers are still sent as a bool.
- On Windows, SocketSelector::wait with a timeout returned at once if the selector was empty; now it waits for the whole timeout as on the other systems, so a game loop that calls it before any socket is added becomes slower.
- On Linux and macOS, a signal ended TcpSocket::connect with a timeout too early; now it waits for the rest of the timeout, so a program that used a signal to interrupt connect no longer can.
- On Windows, Winsock was started before main and stopped at the end; now it starts with the first Zancle socket or host name lookup and is never stopped, so a program that calls Winsock directly without its own WSAStartup can fail if it does so before it uses Zancle's network functions.
- If an FTP server greeted with 120 (ready later), Ftp::connect returned 120 at once; now it waits for the real greeting without a time limit, also when a timeout is given, because the timeout covers only the TCP connection, so a user interface that calls it can block for minutes.
- If an FTP server accepts the user name alone (230), Ftp::login used to send the password anyway and returned the server's reply to that; now it sends no password and returns 230.
- Directory names with quotation marks were returned cut off or with doubled marks; now they are returned as they are on the server, so a program that undid the doubling itself must stop doing so.
- If a server sent an interim reply such as 100 or 103 first, Http returned that reply as the result; now it returns the final reply, and InvalidResponse instead of the 1xx status if no final reply follows.
- The body of a response with several transfer encodings that end with chunked (for example 'gzip, chunked') contained the chunk sizes; now they are removed, but the body is still compressed, so a program that removed them itself must stop doing so.
- On Windows, FTP commands now send remote paths with '/'. Before, uploading to a directory sent a backslash, which a Unix server takes as part of the file name.

## Audio (35)

- Listener::direction was ignored and everything was heard as if the listener faced (0, 0, -1); it is now applied, so programs that set a direction hear sounds from different sides than before.
- WAV files written with more than 2 channels had a damaged header and could not be opened; they are now valid. Opening a WAV file for writing now fails if its header cannot be written, where it reported success before.
- WAV files with more than 20 channels are now rejected with a message (they hit an assertion or crashed before), and channels 9 to 20 are reported as SoundChannel::Unspecified, where release builds reported TopBackCenter.
- Playing offsets of sounds, music and streams are now rounded to the nearest frame (they were cut off through float seconds), so the offset read back or passed to onSeek can differ by a microsecond, or by many frames in long files, from what it was.
- A negative playing offset now means the beginning; before, it ended a sound and gave music a negative position.
- Music::setLoopPoints now rounds offset and length to the nearest frame instead of up, so a length under half a frame becomes zero and resets the loop to the whole music.
- MusicReader now refuses to open files whose header states a sample rate of 0 or no channels; they opened before but could not be played.
- Calling play() or resume() at the moment a sound reaches its end now restarts it; before, that call was sometimes lost and the sound stayed silent.
- Returning false from SoundRecorder::onProcessSamples used to deadlock. It now only ends the delivery of samples: the capture device keeps running, and cannot be started again, until stop() is called.
- The samples pointer given to onProcessSamples now points straight into the device's buffer instead of a copy, so a recorder that keeps the pointer after the callback returns reads other data.
- Starting a second recorder on a device that is already recording now fails and leaves the first recording alone; with a different sample rate it used to end the first recording.
- Writing a sample count that is not a whole number of frames to a FLAC file used to loop forever; the incomplete frame is now dropped with an error message.
- FLAC files with unusual bit depths, such as 12 and 20 bit, were read as silence and now play normally.
- Vorbis files with more than 8 channels are now rejected with a message; before, they hit an assertion in debug builds and opened without a channel map in release builds.
- Opening an OGG file for writing no longer reseeds the program's rand(), so programs that relied on that side effect get a different random sequence, and the stream serial numbers in the files differ.
- Reading to the end of a WAV file no longer prints an error message.
- SoundBuffer now logs a message when a file is rejected because its data ends early; it failed silently before.
- InputSoundFile::seek(Time) now goes to the nearest frame instead of the one below, and a negative time goes to the beginning; seeking to -5 s went to the end of the file before.
- The duration of a SoundBuffer is now computed with integers and cut off to whole microseconds, so it can differ slightly from the old float value, more so for long sounds.
- Two AudioDeviceHandle constructors that took a PassKey were removed; no program could call them, but they are gone from the exported symbols of the shared library.
- MusicReader no longer seeks before every read, only when a read does not continue the previous one, so custom readers and input streams see far fewer seek calls, and damaged compressed files can decode to other samples than before.
- OGG files are now slightly smaller and differ byte for byte from those of earlier versions, and data reaches the file in larger, later pieces.
- After a sound file format is unregistered from SoundFileFactory, the remaining formats keep their registration order; before, the last one moved into the gap, so a file that several formats accept can now go to a different reader.
- Music now decodes 100 ms at a time instead of one second, so custom input streams get about ten times as many, smaller reads, and two Music objects sharing one MusicReader seek about ten times as often.
- isLooping() now reads the flag stored in miniaudio; a program sees no difference except that calling it while another thread changes the flag is no longer a data race.
- A music that has loop points but is not looping now plays to its real end; before, it could stop at the end of the loop range.
- SoundRecorder::start() on a recorder that was not stopped used to start again; it now prints a message and returns false, also when its device has stopped by itself, so programs that restart without calling stop() first no longer record.
- SoundRecorder::stop() after the device had stopped by itself used to return false without calling onStop; it now calls onStop and returns its result, so the recording is kept and custom onStop code runs in this case too.
- SoundRecorder::stop() used to return while a device that had once stopped by itself could still run its callback; it now waits until the device has stopped, normally for a very short time, and one to two seconds at most in a rare case.
- A FLAC file could not be read any more after a failed seek; it can now be sought and read again, so a damaged FLAC music that used to play once now loops.
- A read error of a custom stream during a FLAC sound used to hang the audio thread and the program; the sound now ends, also when the stream returns 0 bytes too early.
- A read error of a custom stream in a WAV file used to give a random sample count, an assertion or an endless loop; reading now simply ends there.
- Saving a stereo WAV with the channel map front right, front left used to write the right channel first; it now writes the left channel first, so files saved this way differ from before, and programs that swapped the channels themselves to compensate now get them swapped.
- OGG files with a gap directly after the header, such as recorded radio streams, used to give no samples and were refused by SoundBuffer; they now load completely.
- stop() used to rewind first and pause afterwards, so the beginning of the sound could be heard for a moment; it now pauses first, and in custom streams the onSeek call made by stop() therefore sees isPlaying() as false.

## Build, scripts, tests (8)

- An installed static Zancle used to search for OpenGL, EGL and GLES together on desktop, and now searches only for what it links: OpenGL for desktop builds, EGL and GLES for ES builds; a project that used the EGL::EGL, GLES::GLES or OpenGL::GL targets without its own find_package call gets a configure error.
- If another project adds Zancle as a subfolder for Emscripten, shell.html and pre.js used to be searched in the outer project and are now taken from Zancle's own folder; an outer project that had put its own files at emscripten/shell.html and emscripten/pre.js for Zancle's examples and tests no longer gets them used.
- With ZA_BUILD_EXAMPLES on and a module switched off, configure used to fail and now leaves out the examples that need that module; somebody who expects an example and does not find it gets no message that says why.
- The option ZA_OPENGL_ES used to exist only when the Window module was built and now always exists; Emscripten, Android and iOS builds without the Window module are now compiled for OpenGL ES by default, where before they were not.
- The version information of the Windows DLLs used to say pre-release for every build and now does not; debug DLLs now carry the debug flag and their real file name with -d, which installers or tools that read these fields notice.
- With ZA_RUN_DISPLAY_TESTS off, six more test cases are skipped, also on a machine that has a display; before, they aborted the test program on a machine without one. The default (on) runs the same test cases as before.
- Defines such as `ZA_BUILD_AUDIO` and `ZA_BUILD_GRAPHICS` are no longer passed to programs that link Zancle. Only `ZA_BUILD_WINDOW` is left.
- The CMake option `ZA_USE_DRM` no longer exists.

# Part 3: items of the report that were done

The number is the one of the report. What behaves differently is in *italics*.

## Rendering, window, sound, compile time

- **4.** Underlines and strike-through lines are visible. They are at least one pixel high, also at small character sizes. *A `TextureAtlas` reserves its first 4x4 pixels. The first image is at (4, 0) instead of (0, 0), and images that would fill the atlas exactly, such as four of 512x512 in 1024x1024, no longer all fit.*
- **5.** A shader uniform sees a texture that was assigned to again.
- **9.** Windows can be opened without a limit. *Activating a render target, also a `RenderTexture`, on a thread without a GL context fails with a message.*
- **22.** Two windows with different views draw correctly on Mesa. Your own uniforms need a shader for each window; the docs of `Shader` say so.
- **28.** ImGui windows can have more than 65,535 vertices. *ImGui needs twice the memory for indices, and `ImDrawIdx` is 32 bits wide.*
- **29.** ImGui widgets are not hovered any more after the mouse left the window, unless a button is held.
- **37.** Sounds play to their end (a patch of three lines in the vendored miniaudio, not yet sent upstream).
- **85.** The table for `drawQuads` is filled at run time: programs are 1.5 MB smaller, and `RenderTarget.cpp` compiles in 0.9 s instead of 2.2 s.
- **86.** Files with many format calls compile in half the time. *A format call is 1 to 3 ns slower.*
- **87.** `parallelFor` is compiled once, in the library. A call site takes about 6 ms to compile instead of 50 (Clang) or 65 (GCC) at `-O2`. *Each chunk costs 0.5 to 0.9 ns more, and a tiny call that fits in one chunk 4 to 7 ns. From 100 ns of work per chunk, no difference could be measured. Programs that use the shared library must be compiled again.*
- **88.** With MinGW, `WindowsHeader.hpp` keeps `<windows.h>` from including every AVX-512 intrinsic. Small files that need it compile in half the time with Clang and in 40% of it with GCC. That needs none of the hand-written declarations that the report proposed, and also helps the two network files. Compiling all of Zancle with 8 jobs takes 0.1 to 0.5 s less with Clang, of about 4.2 s; with GCC the difference was lost in the noise. Nothing changes for clang-cl. *Code that got such intrinsics through `WindowsHeader.hpp` must include `<x86intrin.h>` itself.*
- **89 (Clang).** `tieAsTuple` uses a structured binding pack with Clang 21 and later, and the 64 branches elsewhere. `RflFallback.test.cpp` runs the tests a second time with the code for older compilers. *With these versions of Clang, reflected types can have more than 64 fields.*

## Network

- **56 (half).** *FTP commands with a line break are not sent and return `ParametersUnknown`.*
- **57.** *HTTP requests with a line break in the URI or in a field are not sent and return `BadRequest`.*

## Text, files, containers and base

- **74.** *A `Path` from invalid text contains U+FFFD instead of throwing.* Text that already has the encoding of the system is kept as it is, so that files with such names can still be opened.
- **75.** *The file functions only take a `Path`.* Every kind of string converts to one, so calls need no change. `IO.hpp` includes `Path.hpp`, which costs about 10 ms in a file that includes nothing else.
- **76.** *The temporary file of `writeToFile` is called `.za` and up to 8 hexadecimal digits.*
- **77.** The docs of `InFile` say that positions need binary mode on Windows.
- **79.** *Numeric format tags print a `char` as a byte: `{:x}` of `'\xE9'` gives `e9`, `{:d}` gives 233. A width such as `{:4x}` aligns it to the right.*
- **81.** `SmallVector` and `InPlaceVector` have range insert, list insert and `assign(count, value)`. *A braced argument of `insert` is a list now, as for `Vector`: `insert(pos, {})` inserts nothing. Write `emplace(pos)` or `insert(pos, T{})` for one element.*
- **82.** `Utf8String` is 24 bytes everywhere. *Types of your own that inherit the mixin must write `FmtAppendMixin<TheType>`.*
- **83.** *A lifetime tracking mismatch between program and library stops the link in optimized builds too, and so does using Zancle headers without linking `zancle-system`.*
- **84.** `Optional<const T>` is rejected with a clear message.

## Build, packaging and CI

- **90.** An installed static Zancle works with `find_package` alone, SDL included. `test/install` checks that, also in CI. This SDL can only do what Zancle needs, so it is in a folder of its own, `lib/zancle`, where other programs do not find it. *The debug versions of SDL, ImGui and libbacktrace have names of their own (`libSDL3d`, `libimguid`, `libzancle-libbacktrace-d`), so that Debug and Release can be installed to one folder.* Installed shared libraries on Linux find each other in their own folder (RUNPATH `$ORIGIN`). If your project also uses one of the bundled libraries, call `find_package(Zancle)` first.
- **91.** *`BUILD_SHARED_LIBS=ON` stops the configuration on Windows with a message.*
- **92.** *`ZA_OPENGL_ES=ON` creates a real OpenGL ES context, so Windows needs a driver with ES support or ANGLE.* `WindowContext::create` returns nothing instead of hitting an assertion when there is no context.
- **93.** *`../SDL` is not used any more unless you ask for it.* To go on with your local copy, run `setx ZA_SDL_SOURCE_DIR C:/OHWorkspace/SDL` once, or pass `-DZA_SDL_SOURCE_DIR=...` to CMake.
- **94.** CI has a clang-cl job on Windows (rendering with Mesa) and a job with address, leak and undefined-behaviour sanitizers. The X server of the Linux jobs keeps running between tests, which removes a random failure of the graphics suite.
- **95.** The tests compile for 32-bit x86.
- **96.** The module levels match the code, and CI checks them. *`Zancle/Fmt/FmtAppendMixinFwd.hpp` is now in `Zancle/String`.*
- **97.** *The pkg-config files are gone*, with `ZA_INSTALL_PKGCONFIG_FILES` and `ZA_PKGCONFIG_INSTALL_DIR`.
- **98.** `clangformat_everthing.sh` is gone, and the `format` target was run once.
- **99.** Mbed TLS comes through CPM, so a new build folder does not download it again. Four helper functions became part of `zancle_add_library`.
- **100.** The Emscripten scripts stop only the server that they started before.

## Deleted code

- **101 (most).** *The Android and iOS ports, `Main.hpp` and `examples/assets`.* The utility modules still compile for Android, which Quake VR's Quest build needs. `za::Sensor` has no implementation on any system any more.
- **102.** `old/`, `tools/rebrand/`, `extlibs/libs-mingw/`, `examples/bubble_idle/old/` and `changelog.md`. Some files in `old/` may be notes of yours: the measurements `surface_batching_tests.txt`, `trigbench.txt` and `vectorbench.txt`, the SDL bug reproductions `sdlbug.cpp` and `sdl3_emscripten_assert_recursion_repro.c`, and API sketches such as `cpp23_transformable_mixin.cpp`, which has a "TODO P0". `git show 9d6485ea2:old/<file>` prints them.
- **103.** *`Base/FwdStdLocale.hpp`, `Base/FloatTypes.hpp`, `OpenGL.hpp`, `GLUtils/GLVertexArrayObject.hpp`, `deleteFenceIfNeeded`, `appendTriangleIndices`, `appendIncreasingIndices`, and the last parameter of the dense map's `detail::table`.*

## What Quake VR has to change at its next update

- `Quake/vr/vr_mem.hpp`, lines 77, 79, 149, 151 and 156: remove the last template argument (`, false`).
- `docs/vr-port/ZANCLE.md`, line 35, mentions `Base/FloatTypes.hpp`, which no longer exists.
