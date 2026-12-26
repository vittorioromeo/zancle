#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Audio/Export.hpp"

#include "Zancle/Audio/Priv/MiniaudioSoundSource.hpp"

#include "Zancle/Vocabulary/InPlacePImpl.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
namespace za
{
class MusicReader;
class PlaybackDevice;
class Time;
struct AudioSettings;
} // namespace za


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Streamed music source pulling samples from a `MusicReader`
///
/// `Music` is the high-level streamed counterpart to
/// `za::Sound`: it pulls samples on demand from a
/// `za::MusicReader` instead of holding the entire decoded
/// audio in memory. It is the right choice for long tracks
/// (background music, voice-overs, etc.) where loading the
/// whole file at once would be wasteful.
///
/// A `Music` instance is bound to a `za::PlaybackDevice` and a
/// `za::MusicReader`; both must outlive the music object.
///
/// Each instance has one decoding worker and a queue of up to four
/// 40 ms blocks. Destruction joins the worker, so release music away
/// from the frame loop if a custom stream may block during a read.
///
/// `Music` also adds support for custom loop sub-ranges via
/// `setLoopPoints` / `getLoopPoints`.
///
////////////////////////////////////////////////////////////
class ZA_AUDIO_API Music : public priv::MiniaudioSoundSource
{
public:
    ////////////////////////////////////////////////////////////
    /// \brief Construct a music stream from a music reader and a settings snapshot
    ///
    /// The music is bound to `playbackDevice` (which must
    /// outlive it) and pulls samples from `musicReader` (which
    /// must also outlive it). Every property in `audioSettings`
    /// is applied immediately.
    ///
    /// \param playbackDevice Playback device to render through
    /// \param musicReader    Music source to stream data from
    /// \param audioSettings  Initial audio settings to apply
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] explicit Music(PlaybackDevice& playbackDevice, MusicReader& musicReader, const AudioSettings& audioSettings);

    ////////////////////////////////////////////////////////////
    /// \brief Construct a music stream from a music reader with default settings
    ///
    /// Equivalent to passing a default-constructed
    /// `AudioSettings` to the other constructor.
    ///
    /// \param playbackDevice Playback device to render through
    /// \param musicReader    Music source to stream data from
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] explicit Music(PlaybackDevice& playbackDevice, MusicReader& musicReader);

    ////////////////////////////////////////////////////////////
    /// \brief Disallow construction from a temporary music reader
    ///
    /// `Music` exposes a reference to the original reader, so
    /// constructing one from a temporary would immediately
    /// dangle.
    ///
    ////////////////////////////////////////////////////////////
    Music(PlaybackDevice&, const MusicReader&& buffer, const AudioSettings& audioSettings) = delete;
    Music(PlaybackDevice&, const MusicReader&& buffer)                                     = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Destructor
    ///
    ////////////////////////////////////////////////////////////
    ~Music() override;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy constructor
    ///
    ////////////////////////////////////////////////////////////
    Music(const Music&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted copy assignment
    ///
    ////////////////////////////////////////////////////////////
    Music& operator=(const Music&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted move constructor
    ///
    ////////////////////////////////////////////////////////////
    Music(Music&&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Deleted move assignment
    ///
    ////////////////////////////////////////////////////////////
    Music& operator=(Music&&) = delete;

    ////////////////////////////////////////////////////////////
    /// \brief Generic `[offset, offset + length)` range
    ///
    /// Used to express loop ranges (see `setLoopPoints`) in
    /// either time units or sample units.
    ///
    ////////////////////////////////////////////////////////////
    template <typename T>
    struct [[nodiscard]] Span
    {
        T offset{}; //!< Beginning of the range
        T length{}; //!< Length of the range
    };

    /// Time-valued specialization of `Span`, used by `setLoopPoints` / `getLoopPoints`.
    using TimeSpan = Span<Time>;

    ////////////////////////////////////////////////////////////
    /// \brief Get the current loop range of the music
    ///
    /// \return `TimeSpan` describing the active loop sub-range
    ///
    /// \warning Since `setLoopPoints()` performs some adjustments on the
    /// provided values and rounds them to internal samples, a call to
    /// `getLoopPoints()` is not guaranteed to return the same times passed
    /// into a previous call to `setLoopPoints()`. However, it is guaranteed
    /// to return times that will map to the valid internal samples of
    /// this music stream if they are later passed to `setLoopPoints()`.
    ///
    /// \see `setLoopPoints`
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] TimeSpan getLoopPoints() const;

    ////////////////////////////////////////////////////////////
    /// \brief Sets the beginning and duration of the sound's looping sequence using `TimeSpan`
    ///
    /// `setLoopPoints()` allows for specifying the beginning offset and the duration of the loop such that, when the music
    /// is enabled for looping, it will seamlessly seek to the beginning whenever it
    /// encounters the end of the duration. Valid ranges for `timePoints.offset` and `timePoints.length` are
    /// `[0, Dur)` and `(0, Dur-offset]` respectively, where Dur is the value returned by `getDuration()`.
    /// Note that the EOF "loop point" from the end to the beginning of the stream is still honored,
    /// in case the caller seeks to a point after the end of the loop range. This function can be
    /// safely called at any point after a stream is opened, and will be applied to a playing sound
    /// without affecting the current playing offset.
    ///
    /// A length that reaches past the end of the music is shortened. An offset past the end or a length of zero
    /// resets the loop to the whole music.
    ///
    /// \param timePoints The definition of the loop. Can be any time points within the sound's length
    ///
    /// \see `getLoopPoints`
    ///
    ////////////////////////////////////////////////////////////
    void setLoopPoints(TimeSpan timePoints);

    ////////////////////////////////////////////////////////////
    /// \brief Number of mixer refills that had no decoded block available
    ///
    /// Includes starvation during initial buffering and after seeks.
    /// The mixer plays silence without advancing the source cursor.
    ////////////////////////////////////////////////////////////
    [[nodiscard]] unsigned int getUnderrunCount() const;

    ////////////////////////////////////////////////////////////
    /// \brief Get the original reader handle
    ///
    /// The stream pins the decoder selected at construction. Assigning a new
    /// reader to this handle leaves playback on the original source. External
    /// memory and custom streams backing that source must stay alive.
    ///
    /// \return Reference to the music reader this music was constructed with
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] const MusicReader& getMusicReader() const;

    ////////////////////////////////////////////////////////////
    /// \brief Get the playback device this music is rendered through
    ///
    /// \return Reference to the playback device this music was constructed with
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] PlaybackDevice& getPlaybackDevice() const;

    ////////////////////////////////////////////////////////////
    /// \brief Change the current playing position of the music
    ///
    /// The playing position can be changed at any time. If the
    /// music is not playing, `resume()` starts from the new
    /// position, while `play()` starts from its own argument (the
    /// beginning by default).
    ///
    /// \param playingOffset New playing position, from the beginning of the music
    ///
    ////////////////////////////////////////////////////////////
    void setPlayingOffset(Time playingOffset) override;

private:
    ////////////////////////////////////////////////////////////
    /// \brief Return the underlying `SoundBase`
    ///
    /// Inherited virtual -- routes the public
    /// `MiniaudioSoundSource` API (volume, pitch, looping, ...)
    /// to the `ma_sound` owned by the internal
    /// `SoundStream<MusicState>`, so there is only one
    /// authoritative audio source per `Music`.
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard]] priv::MiniaudioUtils::SoundBase& getSoundBase() const override;

    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    struct Impl;
    za::InPlacePImpl<Impl, 2304> m_impl; //!< Holds the templated `SoundStream<MusicState>` (hidden from this header)
};

} // namespace za


////////////////////////////////////////////////////////////
/// \class za::Music
/// \ingroup audio
///
/// Musics are sounds that are streamed rather than completely
/// loaded in memory. This is especially useful for compressed
/// musics that usually take hundreds of MB when they are
/// uncompressed: by streaming it instead of loading it entirely,
/// you avoid saturating the memory and have almost no loading delay.
/// This implies that the underlying resource (file, stream or
/// memory buffer) must remain valid for the lifetime of the
/// `za::Music` object.
///
/// Apart from that, a `za::Music` has almost the same features as
/// the `za::SoundBuffer` / `za::Sound` pair: you can play/pause/stop
/// it, request its parameters (channels, sample rate), change
/// the way it is played (pitch, volume, 3D position, etc...), etc.
///
/// As a sound stream, a music is played in its own thread in order
/// not to block the rest of the program. This means that you can
/// leave the music alone after calling `play()`, it will manage itself
/// very well.
///
/// Usage example:
/// \code
/// // Create an audio context and get the default playback device
/// auto audioContext = za::AudioContext::create().value();
/// za::PlaybackDevice playbackDevice{za::AudioContext::getDefaultPlaybackDeviceHandle().value()};
///
/// // Open a music source from an audio file
/// auto musicReader = za::MusicReader::openFromFile("music.ogg").value();
///
/// // Create a music stream from the music source
/// za::Music music(playbackDevice, musicReader);
///
/// // Change some parameters
/// music.setPosition({0, 1, 10}); // change its 3D position
/// music.setPitch(2);             // increase the pitch
/// music.setVolume(0.5f);         // reduce the volume (50%)
/// music.setLooping(true);        // make it loop
///
/// // Play it
/// music.play();
/// \endcode
///
/// \see `za::Sound`, `za::SoundStream`, `za::AudioSettings`
///
////////////////////////////////////////////////////////////
