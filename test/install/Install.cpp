#include "Zancle/Audio/AudioContext.hpp"
#include "Zancle/Audio/SoundFileFactory.hpp"
#include "Zancle/Audio/SoundFileReader.hpp" // IWYU pragma: keep
#include "Zancle/Audio/SoundFileWriter.hpp" // IWYU pragma: keep

#include "Zancle/Graphics/Color.hpp"
#include "Zancle/Graphics/Font.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Image.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/Texture.hpp"

#include "Zancle/ImGui/ImGuiContext.hpp"
#include "Zancle/ImGui/IncludeImGui.hpp"

#include "Zancle/Network/Packet.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/IO/Path.hpp"

#include "Zancle/Fmt/FmtNumeric.hpp"
#include "Zancle/Fmt/FmtToString.hpp"

#include "Zancle/String/String.hpp"
#include "Zancle/String/Utf8String.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/IntTypes.hpp"


// Uses every module and every library that Zancle is linked with, to find out whether an installed Zancle is complete.
// Needs a display, but no audio device. Returns the number of the check that failed.
int main(int argc, char**)
{
    // System
    if (za::fmtToString("{} {}", "Zancle", 42) != "Zancle 42")
        return 1;

    // Network, Mbed TLS
    za::Packet packet;
    za::U32    number = 0;
    packet << za::U32{42};

    if (!(packet >> number) || number != 42)
        return 2;

    auto socket = za::TcpSocket::create(/* isBlocking */ true).value();
    if (socket.setupTlsClient("localhost") != za::TcpSocket::TlsStatus::NotConnected)
        return 3;

    // Audio, FLAC, Ogg, Vorbis
    if (za::SoundFileFactory::createWriterFromFilename("sound.flac") == nullptr ||
        za::SoundFileFactory::createWriterFromFilename("sound.ogg") == nullptr ||
        za::SoundFileFactory::createReaderFromMemory("no sound", 8) != nullptr)
        return 4;

    // Opening an audio device can fail and make noise: only link what it needs, unless an argument is given
    if (argc > 1 && !za::AudioContext::create().hasValue())
        return 5;

    // Graphics, Window, GLUtils, SDL, FreeType
    auto graphicsContext = za::GraphicsContext::create();
    if (!graphicsContext.hasValue())
        return 6;

    if (za::Font::openFromMemory("no font", 7).hasValue())
        return 7;

    auto renderTexture = za::RenderTexture::create({64u, 64u}).value();
    renderTexture.clear(za::Color::Blue);

    // ImGui, Dear ImGui
    za::ImGuiContext imGuiContext;
    imGuiContext.update({0, 0}, renderTexture.getSize().toVec2f(), za::milliseconds(16));
    ImGui::GetBackgroundDrawList()->AddRectFilled({0.f, 0.f}, {32.f, 32.f}, IM_COL32(255, 0, 0, 255));
    imGuiContext.render(renderTexture);
    renderTexture.display();

    const auto image = renderTexture.getTexture().copyToImage();
    if (image.getPixel({16u, 16u}) != za::Color::Red || image.getPixel({48u, 48u}) != za::Color::Blue)
        return 8;

    return 0;
}
