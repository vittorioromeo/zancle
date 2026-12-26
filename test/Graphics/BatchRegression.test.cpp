// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md

#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/Graphics/BatchedGeometry.hpp"
#include "Zancle/Graphics/DrawInstancedVerticesSettings.hpp"
#include "Zancle/Graphics/Font.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Image.hpp"
#include "Zancle/Graphics/InstanceAttributeBinder.hpp"
#include "Zancle/Graphics/InstancedQuad.hpp"
#include "Zancle/Graphics/RectangleShapeData.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/RenderTextureCreateSettings.hpp"
#include "Zancle/Graphics/Text.hpp"
#include "Zancle/Graphics/Texture.hpp"
#include "Zancle/Graphics/VAOHandle.hpp"
#include "Zancle/Graphics/VBOHandle.hpp"

#include "Zancle/IO/Path.hpp"


namespace
{
template <typename Texture>
concept CanDraw = requires(za::RenderTarget& target, Texture&& texture) { target.draw(static_cast<Texture&&>(texture)); };

template <typename Texture>
concept CanDrawWithStates = requires(za::RenderTarget& target, Texture&& texture) {
    target.withRenderStates({}).draw(static_cast<Texture&&>(texture));
};

static_assert(CanDraw<za::Texture&> && !CanDraw<za::Texture>);
static_assert(CanDrawWithStates<za::Texture&> && !CanDrawWithStates<za::Texture>);
} // namespace

TEST_CASE("[Graphics] Batch submission and cache invalidation" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& context = TST_CASE_SHARED(za::GraphicsContext::create().value());
    auto target = za::RenderTexture::create({128, 64}, {.depthStencilFormat = za::DepthStencilFormat::Depth24Stencil8}).value();
    const za::RectangleShapeData rect{.size = {16.f, 16.f}};

    SECTION("Stencil clear restores the write mask independently of comparison")
    {
        za::RenderStates states;
        states.stencilMode.stencilComparison = za::StencilComparison::Equal;
        states.stencilMode.stencilMask       = za::StencilValue{1u};
        states.stencilMode.stencilReference  = za::StencilValue{0u};
        target.clear(za::Color::Black, za::StencilValue{0u});
        (void)target.draw(rect, states);
        target.clear(za::Color::Black, za::StencilValue{2u});
        states.stencilMode.stencilMask = za::StencilValue{~0u};
        (void)target.draw(rect, states);
        (void)target.display();
        CHECK(target.getTexture().copyToImage().getPixel({8, 8}) == za::Color::Black);
    }

    SECTION("Replacing an atlas rebuilds existing text")
    {
        auto       font = za::Font::openFromFile("tuffy.ttf").value();
        za::Text   text(font, {.string = "Hello", .characterSize = 30});
        const auto lit = [&]
        {
            target.clear(za::Color::Black);
            target.draw(text);
            (void)target.display();
            const auto   image = target.getTexture().copyToImage();
            unsigned int count = 0;
            for (unsigned int i = 0; i < 128 * 64; ++i)
                count += image.getPixelsPtr()[i * 4] != 0;
            return count;
        };
        const auto before = lit();
        REQUIRE(before > 0u);
        font = za::Font::openFromFile("tuffy.ttf").value();
        CHECK(lit() == before);
        text.setString("\r");
        CHECK(text.getLocalBounds().size == za::Vec2f{});
    }

    SECTION("Geometry edits run before submission in all modes")
    {
        using Mode = za::RenderTarget::AutoBatchMode;
        constexpr Mode modes[]{Mode::CPUStorage, Mode::GPUStorage, Mode::Disabled};
        for (auto mode : modes)
        {
            target.setAutoBatchMode(mode);
            target.clear(za::Color::Black);
            target.drawEdited(
                [](za::BatchedGeometry geometry)
            {
                for (auto& vertex : geometry.fill)
                    vertex.color = za::Color::Red;
            },
                rect);
            CHECK(target.getAutoBatchMode() == mode);
            (void)target.display();
            CHECK(target.getTexture().copyToImage().getPixel({8, 8}) == za::Color::Red);
        }
    }

    SECTION("Streaming invalidates the immutable mesh for the next draw")
    {
        za::VAOHandle vao;
        za::Vertex    vertices[] = {{{0, 0}}, {{0, 32}}, {{32, 0}}};
        const auto    render     = [&](za::SizeT revision, za::Color color)
        {
            for (auto& vertex : vertices)
                vertex.color = color;

            target.clear(za::Color::Black);
            target.drawInstancedVertices({.vaoHandle     = vao,
                                          .vertexSpan    = vertices,
                                          .instanceCount = 1u,
                                          .primitiveType = za::PrimitiveType::Triangles,
                                          .meshRevision  = revision},
                                         [](za::InstanceAttributeBinder&) {});
            (void)target.display();
            CHECK(target.getTexture().copyToImage().getPixel({8, 8}) == color);
        };

        render(1u, za::Color::Red);
        render(1u, za::Color::Red);
        render(2u, za::Color::Green);
        render(0u, za::Color::Blue);
        render(2u, za::Color::Green);
    }

    SECTION("An invalid instance setup cancels the entire draw")
    {
        za::VAOHandle vao;
        za::VBOHandle buffers[9];
        const float   value[1]{};
        constexpr int counts[]{9, 17};
        for (const int count : counts)
        {
            target.clear(za::Color::Black);
            target.drawInstancedVertices({.vaoHandle     = vao,
                                          .vertexSpan    = za::instancedQuadVertices,
                                          .instanceCount = 1u,
                                          .primitiveType = za::PrimitiveType::TriangleFan},
                                         [&](za::InstanceAttributeBinder& binder)
            {
                for (int i = 0; i < count; ++i)
                {
                    binder.uploadContiguousData(buffers[count == 9 ? i : 0], value);
                    binder.setupFlat<float>(3);
                }
            });
            CHECK(target.display().drawCalls == 0u);
            CHECK(target.getTexture().copyToImage().getPixel({0, 0}) == za::Color::Black);
        }
    }
}
