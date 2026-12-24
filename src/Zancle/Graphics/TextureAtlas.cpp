// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/TextureAtlas.hpp"

#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Image.hpp"
#include "Zancle/Graphics/Texture.hpp"
#include "Zancle/Graphics/TextureAtlasUtils.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"
#include "Zancle/Geometry/Rect2.hpp"
#include "Zancle/Geometry/RectPacker.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Vocabulary/Optional.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"


namespace za
{
////////////////////////////////////////////////////////////
TextureAtlas::TextureAtlas(Texture&& atlasTexture) :
    m_atlasTexture(ZA_MOVE(atlasTexture)),
    m_rectPacker(m_atlasTexture.getSize())
{
    // The atlas owns the entire surface: clear it so that entry padding and
    // uncovered regions hold transparent black instead of undefined contents
    // (which linear filtering would blend into the entries' edges)
    if (!m_atlasTexture.clear())
        priv::errMsg("Failed to clear texture atlas texture on construction");

    // Reserve the white corner. It is packed first, hence at `(0, 0)`. Only 2x2 pixels of it are white: the
    // others keep the corner out of the edges of the entries next to it when the texture is smooth
    constexpr Vec2u reservedSize{4u, 4u};
    constexpr Vec2u whiteSize{2u, 2u};

    if (const Vec2u size = m_atlasTexture.getSize(); size.x < reservedSize.x || size.y < reservedSize.y)
        return;

    [[maybe_unused]] const auto position = m_rectPacker.pack(reservedSize);
    ZA_ASSERT(position.hasValue() && *position == Vec2u{});

    constexpr za::U8 whitePixels[]{255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    static_assert(sizeof(whitePixels) == whiteSize.x * whiteSize.y * 4u);

    m_atlasTexture.update(whitePixels, whiteSize, /* dest */ {});
}


////////////////////////////////////////////////////////////
za::Optional<Rect2f> TextureAtlas::add(const za::U8* pixels, Vec2u size, Vec2u padding)
{
    return TextureAtlasUtils::add(m_atlasTexture, m_rectPacker, padding, pixels, size);
}


////////////////////////////////////////////////////////////
za::Optional<Rect2f> TextureAtlas::add(const Image& image, Vec2u padding)
{
    return TextureAtlasUtils::add(m_atlasTexture, m_rectPacker, padding, image);
}


////////////////////////////////////////////////////////////
za::Optional<Rect2f> TextureAtlas::add(const Texture& texture, Vec2u padding)
{
    return TextureAtlasUtils::add(m_atlasTexture, m_rectPacker, padding, texture);
}


////////////////////////////////////////////////////////////
Texture& TextureAtlas::getTexture()
{
    return m_atlasTexture;
}


////////////////////////////////////////////////////////////
const Texture& TextureAtlas::getTexture() const
{
    return m_atlasTexture;
}


////////////////////////////////////////////////////////////
RectPacker& TextureAtlas::getRectPacker()
{
    return m_rectPacker;
}


////////////////////////////////////////////////////////////
const RectPacker& TextureAtlas::getRectPacker() const
{
    return m_rectPacker;
}

} // namespace za
