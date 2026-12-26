// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

// Standalone Release benchmark. Run with an idle GPU. Timings are CPU submission time.
#include "Zancle/Graphics/CircleShapeData.hpp"
#include "Zancle/Graphics/DrawInstancedVerticesSettings.hpp"
#include "Zancle/Graphics/FontFace.hpp"
#include "Zancle/Graphics/GlyphMappedText.hpp"
#include "Zancle/Graphics/GlyphMapping.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Texture.hpp"
#include "Zancle/Graphics/TextureAtlas.hpp"

#include "Zancle/IO/Path.hpp"
#ifndef ZA_BENCHMARK_BASELINE
    #include "Zancle/Audio/PcmReadAhead.hpp"
#endif
#include "Zancle/Graphics/InstanceAttributeBinder.hpp"
#include "Zancle/Graphics/InstancedQuad.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/VAOHandle.hpp"
#include "Zancle/Graphics/VBOHandle.hpp"

#include "Zancle/ImGui/ImGuiContext.hpp"
#include "Zancle/ImGui/IncludeImGui.hpp"

#include "Zancle/Network/IpAddress.hpp"
#include "Zancle/Network/Packet.hpp"
#include "Zancle/Network/TcpListener.hpp"
#include "Zancle/Network/TcpSocket.hpp"

#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/Joystick.hpp"
#include "Zancle/Window/WindowBase.hpp"
#include "Zancle/Window/WindowSettings.hpp"

#include "Zancle/Concurrency/ThreadPool.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Chrono/Clock.hpp"
#include "Zancle/Chrono/Time.hpp"

#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_stdinc.h>
#include <glad/gl.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <new>
#include <thread>

#include <cstdio>
#include <cstdlib>

// Count allocations made by Zancle's regular Vector storage on this thread.
static thread_local unsigned int allocations;
void*                            operator new(std::size_t n)
{
    ++allocations;
    if (void* p = std::malloc(n ? n : 1))
        return p;
    std::abort();
}
void operator delete(void* p) noexcept
{
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept
{
    std::free(p);
}

namespace
{
SDL_malloc_func           originalMalloc;
std::atomic<unsigned int> sdlAllocations{};
void* SDLCALL             countedMalloc(std::size_t size)
{
    ++sdlAllocations;
    return originalMalloc(size);
}

PFNGLCLIENTWAITSYNCPROC  originalWait;
PFNGLFENCESYNCPROC       originalFence;
PFNGLGENVERTEXARRAYSPROC originalGen;
PFNGLBUFFERDATAPROC      originalUpload;
unsigned int             fences, waits, vaos, uploads;

GLenum GLAD_API_PTR countWait(GLsync sync, GLbitfield flags, GLuint64 timeout)
{
    waits += timeout != 0;
    return originalWait(sync, flags, timeout);
}
GLsync GLAD_API_PTR countFence(GLenum condition, GLbitfield flags)
{
    ++fences;
    return originalFence(condition, flags);
}
void GLAD_API_PTR countGen(GLsizei n, GLuint* ids)
{
    vaos += static_cast<unsigned int>(n);
    originalGen(n, ids);
}
void GLAD_API_PTR countUpload(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
{
    ++uploads;
    originalUpload(target, size, data, usage);
}

void measure(const char* label, auto before, auto work, auto after)
{
    long long samples[41]{};
    for (int i = -5; i < 41; ++i)
    {
        before();
        fences = waits = vaos = uploads = allocations = 0;
        sdlAllocations                                = 0;
        const auto start                              = za::Clock::nowNanoseconds();
        work();
        const auto elapsed = za::Clock::nowNanoseconds() - start;
        if (i >= 0)
            samples[i] = elapsed;
        if (i == 40)
            std::printf("%-20s new=%u sdl=%u fences=%u waits=%u vaos=%u uploads=%u ",
                        label,
                        allocations,
                        sdlAllocations.load(),
                        fences,
                        waits,
                        vaos,
                        uploads);
        after();
    }
    std::sort(samples, samples + 41);
    std::printf("median=%.2fus p95=%.2fus\n",
                static_cast<double>(samples[20]) / 1000.,
                static_cast<double>(samples[38]) / 1000.);
}
} // namespace

int main()
{
    SDL_calloc_func  callocFn;
    SDL_realloc_func reallocFn;
    SDL_free_func    freeFn;
    SDL_GetMemoryFunctions(&originalMalloc, &callocFn, &reallocFn, &freeFn);
    if (!SDL_SetMemoryFunctions(&countedMalloc, callocFn, reallocFn, freeFn))
        return 1;

    auto       context = za::GraphicsContext::create().value();
    auto       window  = za::WindowBase::create({.size = {32, 32}, .visible = false}).value();
    const auto empty   = [] {};
    int        devices = 0;
    SDL_free(SDL_GetJoysticks(&devices));
    std::printf("devices=%d\n", devices);
    measure("1000 input updates",
            empty,
            []
    {
        for (int i = 0; i < 1000; ++i)
            za::Joystick::update();
    },
            empty);
    measure("wait 1ms",
            [&]
    {
        for (int i = 0; i < 256 && window.pollEvent(); ++i)
        {
        }
    },
            [&] { (void)window.waitEvent(za::milliseconds(1)); },
            empty);

    auto target = za::RenderTexture::create({128, 128}).value();
    target.clear();
    std::printf("renderer=%s\n", glGetString(GL_RENDERER));
    originalWait       = glClientWaitSync;
    originalFence      = glFenceSync;
    originalGen        = glGenVertexArrays;
    originalUpload     = glBufferData;
    glClientWaitSync   = countWait;
    glFenceSync        = countFence;
    glGenVertexArrays  = countGen;
    glBufferData       = countUpload;
    const auto clear   = [&] { target.clear(); };
    const auto display = [&] { (void)target.display(); };

    za::VAOHandle vao;
    za::VBOHandle vbo;
    float         data[64]{};
    const auto    instances = [&](const auto& settings)
    {
        for (int i = 0; i < 256; ++i)
            target.drawInstancedVertices(settings,
                                         [&](za::InstanceAttributeBinder& binder)
            {
                binder.uploadContiguousData(vbo, data);
                binder.setupFlat<float>(3);
            });
    };
    za::DrawInstancedVerticesSettings mesh{.vaoHandle     = vao,
                                           .vertexSpan    = za::instancedQuadVertices,
                                           .instanceCount = 64,
                                           .primitiveType = za::PrimitiveType::TriangleFan};
    measure("256 instance draws", clear, [&] { instances(mesh); }, display);
#ifndef ZA_BENCHMARK_BASELINE
    mesh.meshRevision = 1u;
#endif
    measure("256 cached draws", clear, [&] { instances(mesh); }, display);

    using Mode = za::RenderTarget::AutoBatchMode;
    for (auto mode : {Mode::CPUStorage, Mode::GPUStorage})
    {
        target.setAutoBatchMode(mode);
        target.setAutoBatchVertexThreshold(200'000u);
        target.reserveAutoBatchTriangles(45'000);
        for (float outline : {0.f, 1.f})
        {
            const auto record = [&]
            {
                for (int i = 0; i < 256; ++i)
                    (void)target.draw(za::CircleShapeData{.position         = {float(i % 16) * 8, float(i / 16) * 8},
                                                          .outlineThickness = outline,
                                                          .radius           = 3,
                                                          .pointCount       = 32});
            };
            measure(mode == Mode::CPUStorage ? (outline ? "CPU outlined" : "CPU fill")
                                             : (outline ? "GPU outlined" : "GPU fill"),
                    clear,
                    record,
                    display);
            if (mode == Mode::GPUStorage)
                measure(outline ? "GPU outlined+submit" : "GPU fill+submit",
                        clear,
                        [&]
                {
                    record();
                    (void)target.flush();
                },
                        display);
        }
    }

    // Run from the repository root to use the same test font in both builds.
    {
        auto             face = za::FontFace::openFromFile("test/Graphics/tuffy.ttf").value();
        za::TextureAtlas atlas(za::Texture::create({1024u, 1024u}).value());
        auto             settings = za::GlyphLoadSettings::ascii(18u, false, 0.f);
#ifndef ZA_BENCHMARK_BASELINE
        constexpr char32_t label[] = U"AVATAR 0123456789";
        settings.kerningText       = {label, 17u};
#endif
        auto                          mapping = face.loadGlyphs(atlas, settings).value();
        const za::GlyphMappedTextData text{.string = "AVATAR 0123456789"};
        const za::RenderStates        states{.texture = &atlas.getTexture()};
        const auto                    first = za::Clock::nowNanoseconds();
        (void)target.draw(face, mapping, text, states);
        std::printf("first mapped label=%.2fus\n", double(za::Clock::nowNanoseconds() - first) / 1000.);
        display();
        measure("128 dynamic labels",
                clear,
                [&]
        {
            for (int i = 0; i < 128; ++i)
                (void)target.draw(face, mapping, text, states);
        },
                display);
        const za::GlyphMappedText cached(face, atlas.getTexture(), mapping, text);
        measure("128 static labels",
                clear,
                [&]
        {
            for (int i = 0; i < 128; ++i)
                target.draw(cached);
        },
                display);
    }

    za::ImGuiContext ui;
    measure("ImGui submit",
            [&]
    {
        clear();
        ui.update({50, 50}, target.getSize().toVec2f(), za::milliseconds(16));
        ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, {20, 20}, IM_COL32(255, 0, 0, 255));
    },
            [&] { ui.render(target); },
            display);
    glClientWaitSync  = originalWait;
    glFenceSync       = originalFence;
    glGenVertexArrays = originalGen;
    glBufferData      = originalUpload;
    if (glGetError() != GL_NO_ERROR)
        return 2;

    using Status  = za::Socket::Status;
    auto listener = za::TcpListener::create(za::Socket::AnyPort, true, za::IpAddress::LocalHost).value();
    auto client   = za::TcpSocket::create(true).value();
    if (client.connect(za::IpAddress::LocalHost, listener.getLocalPort()) != Status::Done)
        return 3;
    auto       server = listener.accept().socket.value();
    za::Packet out, in;
    for (int i = 0; i < 64; ++i)
        out << za::U32{123};
    measure("100 TCP packets",
            empty,
            [&]
    {
        for (int i = 0; i < 100; ++i)
            if (client.send(out) != Status::Done || server.receive(in) != Status::Done ||
                in.getDataSize() != out.getDataSize())
                std::abort();
    },
            empty);

    {
        za::ThreadPool        pool(1u);
        std::atomic<unsigned> done{};
        const auto            task = [&] { done.fetch_add(1u, std::memory_order_release); };
        measure("256 worker tasks",
                [&] { done = 0; },
                [&]
        {
            pool.postCopies(task, 256);
            while (done.load(std::memory_order_acquire) != 256)
                std::this_thread::yield();
        },
                empty);
    }

    // Controlled decoder delay. Measure only the caller's refill work.
    struct Reader
    {
        std::atomic<unsigned> completed{};
        void                  read(za::Vector<za::I16>& block)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            block.resize(1920);
            ++completed;
        }
#ifndef ZA_BENCHMARK_BASELINE
        za::priv::PcmReadAhead<Reader>::Range decode(za::U64 start, za::Vector<za::I16>& block)
        {
            read(block);
            return {start + block.size(), start + block.size()};
        }
#endif
    } reader;
    za::Vector<za::I16> samples;
#ifdef ZA_BENCHMARK_BASELINE
    measure("delayed refill", empty, [&] { reader.read(samples); }, [&] { samples.clear(); });
#else
    za::priv::PcmReadAhead<Reader>        queue(reader);
    za::priv::PcmReadAhead<Reader>::Range range{};
    unsigned                              consumed = 0;
    measure("delayed refill",
            [&]
    {
        // Require two completed blocks so the first one has already been published.
        while (reader.completed.load() < consumed + 2)
            std::this_thread::yield();
    },
            [&]
    {
        if (!queue.consume(samples, range))
            std::abort();
    },
            [&]
    {
        ++consumed;
        samples.clear();
    });
#endif
}
