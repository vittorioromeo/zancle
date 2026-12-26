// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/Image.hpp"

#include "Zancle/Graphics/Color.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"
#include "Zancle/Geometry/Rect2.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/PassKey.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/PtrDiffT.hpp"
#include "Zancle/Base/SizeT.hpp"
#include "Zancle/Base/Swap.hpp"


namespace za
{
////////////////////////////////////////////////////////////
za::Optional<Image> Image::create(Vec2u size, Color color)
{
    za::Optional<Image> result; // Use a single local variable for NRVO

    if (size.x == 0 || size.y == 0)
    {
        priv::errMsg("Failed to create image, invalid size (zero) provided");
        return result; // Empty optional
    }

    result.emplace(za::PassKey<Image>{}, size, za::SizeT{0});

    // Skip the zero-init pass that a sized construction would do: every byte is written below
    const auto byteCount = za::SizeT{size.x} * za::SizeT{size.y} * 4;
    result->m_pixels.reserve(byteCount);
    result->m_pixels.unsafeSetSize(byteCount);

    // Fill it with the specified color, a whole pixel at a time
    za::U8*       ptr = result->m_pixels.data();
    za::U8* const end = ptr + byteCount;

    for (; ptr != end; ptr += 4)
        ZA_MEMCPY(ptr, &color, 4);

    return result;
}


////////////////////////////////////////////////////////////
za::Optional<Image> Image::create(Vec2u size, const za::U8* pixels)
{
    if (size.x == 0 || size.y == 0)
    {
        priv::errMsg("Failed to create image, invalid size (zero) provided");
        return za::nullOpt;
    }

    if (pixels == nullptr)
    {
        priv::errMsg("Failed to create image, null pixels pointer provided");
        return za::nullOpt;
    }

    return za::makeOptional<Image>(za::PassKey<Image>{}, size, pixels, pixels + za::SizeT{size.x} * za::SizeT{size.y} * 4);
}


////////////////////////////////////////////////////////////
Image::Image(za::PassKey<Image>&&, Vec2u size, za::SizeT pixelCount) : m_size(size), m_pixels(pixelCount)
{
    ZA_ASSERT(size.x > 0 && "Attempted to create an image with size.x == 0");
    ZA_ASSERT(size.y > 0 && "Attempted to create an image with size.y == 0");
}


////////////////////////////////////////////////////////////
Image::Image(za::PassKey<Image>&&, Vec2u size, const za::U8* itBegin, const za::U8* itEnd) :
    m_size(size),
    m_pixels(itBegin, itEnd)
{
    ZA_ASSERT(size.x > 0 && "Attempted to create an image with size.x == 0");
    ZA_ASSERT(size.y > 0 && "Attempted to create an image with size.y == 0");
}



////////////////////////////////////////////////////////////
Vec2u Image::getSize() const
{
    return m_size;
}


////////////////////////////////////////////////////////////
void Image::createMaskFromColor(Color color, za::U8 alpha)
{
    // Make sure that the image is not empty
    ZA_ASSERT(!m_pixels.empty());

    // Replace the alpha of the pixels that match the transparent color
    za::U8* ptr = m_pixels.data();
    za::U8* end = ptr + m_pixels.size();

    while (ptr != end)
    {
        if ((ptr[0] == color.r) && (ptr[1] == color.g) && (ptr[2] == color.b) && (ptr[3] == color.a))
            ptr[3] = alpha;
        ptr += 4;
    }
}


////////////////////////////////////////////////////////////
bool Image::copy(const Image& source, Vec2u dest, const Rect2i& sourceRect, bool applyAlpha)
{
    // Make sure that both images are valid
    ZA_ASSERT(source.m_size.x > 0 && source.m_size.y > 0 && m_size.x > 0 && m_size.y > 0);

    // Make sure the sourceRect components are non-negative before casting them to unsigned values
    if (sourceRect.position.x < 0 || sourceRect.position.y < 0 || sourceRect.size.x < 0 || sourceRect.size.y < 0)
        return false;

    auto srcRect = sourceRect.toRect2u();

    // Use the whole source image as srcRect if the provided source rectangle is empty
    if (srcRect.size.x == 0 || srcRect.size.y == 0)
    {
        srcRect = Rect2u({0, 0}, source.m_size);
    }
    // Otherwise make sure the provided source rectangle fits into the source image
    else
    {
        // Checking the bottom right corner is enough because
        // left and top are non-negative and width and height are positive.
        if (source.m_size.x < srcRect.position.x + srcRect.size.x || source.m_size.y < srcRect.position.y + srcRect.size.y)
            return false;
    }

    // Make sure the destination position is within this image bounds
    if (m_size.x <= dest.x || m_size.y <= dest.y)
        return false;

    // Then find the valid size of the destination rectangle
    const Vec2u dstSize(za::min(m_size.x - dest.x, srcRect.size.x), za::min(m_size.y - dest.y, srcRect.size.y));

    // Self-copy is only valid when the source and destination regions do not
    // overlap: the row copies below would otherwise `ZA_MEMCPY` overlapping
    // ranges (UB), and the alpha path would read already-written pixels.
    ZA_ASSERT(&source != this || dest.x >= srcRect.position.x + dstSize.x || srcRect.position.x >= dest.x + dstSize.x ||
              dest.y >= srcRect.position.y + dstSize.y || srcRect.position.y >= dest.y + dstSize.y);

    // Precompute as much as possible
    const auto pitch     = za::SizeT{dstSize.x} * 4;
    const auto srcStride = za::SizeT{source.m_size.x} * 4;
    const auto dstStride = za::SizeT{m_size.x} * 4;

    const za::U8* srcPixels = source.m_pixels.data() + srcRect.position.y * srcStride + za::SizeT{srcRect.position.x} * 4;
    za::U8* dstPixels = m_pixels.data() + dest.y * dstStride + za::SizeT{dest.x} * 4;

    // Copy the pixels
    if (applyAlpha)
    {
        // Interpolation using alpha values, pixel by pixel (slower)
        for (unsigned int i = 0; i < dstSize.y; ++i)
        {
            for (unsigned int j = 0; j < dstSize.x; ++j)
            {
                // Get a direct pointer to the components of the current pixel
                const za::U8* src = srcPixels + j * 4;
                za::U8*       dst = dstPixels + j * 4;

                // Interpolate RGBA components using the alpha values of the destination and source pixels
                const za::U8 srcAlpha = src[3];
                const za::U8 dstAlpha = dst[3];
                const auto   outAlpha = static_cast<za::U8>(srcAlpha + dstAlpha - srcAlpha * dstAlpha / 255);

                dst[3] = outAlpha;

                if (outAlpha)
                    for (int k = 0; k < 3; k++)
                        dst[k] = static_cast<za::U8>((src[k] * srcAlpha + dst[k] * (outAlpha - srcAlpha)) / outAlpha);
                else
                    for (int k = 0; k < 3; k++)
                        dst[k] = src[k];
            }

            srcPixels += srcStride;
            dstPixels += dstStride;
        }
    }
    else
    {
        // Optimized copy ignoring alpha values, row by row (faster)
        for (unsigned int i = 0u; i < dstSize.y; ++i)
        {
            ZA_MEMCPY(dstPixels, srcPixels, pitch);
            srcPixels += srcStride;
            dstPixels += dstStride;
        }
    }

    return true;
}


////////////////////////////////////////////////////////////
void Image::setPixel(Vec2u coords, Color color)
{
    ZA_ASSERT(coords.x < m_size.x && "Image::setPixel() x coordinate is out of bounds");
    ZA_ASSERT(coords.y < m_size.y && "Image::setPixel() y coordinate is out of bounds");

    const auto index = (coords.x + za::SizeT{coords.y} * m_size.x) * 4;
    za::U8*    pixel = &m_pixels[index];

    *pixel++ = color.r;
    *pixel++ = color.g;
    *pixel++ = color.b;
    *pixel++ = color.a;
}


////////////////////////////////////////////////////////////
Color Image::getPixel(Vec2u coords) const
{
    ZA_ASSERT(coords.x < m_size.x && "Image::getPixel() x coordinate is out of bounds");
    ZA_ASSERT(coords.y < m_size.y && "Image::getPixel() y coordinate is out of bounds");

    const auto    index = (coords.x + za::SizeT{coords.y} * m_size.x) * 4;
    const za::U8* pixel = &m_pixels[index];

    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}


////////////////////////////////////////////////////////////
const za::U8* Image::getPixelsPtr() const
{
    ZA_ASSERT(!m_pixels.empty());
    return m_pixels.data();
}


////////////////////////////////////////////////////////////
void Image::flipHorizontally()
{
    ZA_ASSERT(!m_pixels.empty());

    const auto rowSize = za::SizeT{m_size.x} * 4;

    for (za::SizeT y = 0; y < m_size.y; ++y)
    {
        auto* left  = m_pixels.begin() + static_cast<za::PtrDiffT>(y * rowSize);
        auto* right = m_pixels.begin() + static_cast<za::PtrDiffT>((y + 1) * rowSize - 4);

        for (za::SizeT x = 0; x < m_size.x / 2; ++x)
        {
            // Swap whole pixels: a range swap would be a call and four byte swaps per pixel in debug builds
            za::U32 leftPixel{};
            za::U32 rightPixel{};
            ZA_MEMCPY(&leftPixel, left, 4);
            ZA_MEMCPY(&rightPixel, right, 4);
            ZA_MEMCPY(left, &rightPixel, 4);
            ZA_MEMCPY(right, &leftPixel, 4);

            left += 4;
            right -= 4;
        }
    }
}


////////////////////////////////////////////////////////////
void Image::flipVertically()
{
    ZA_ASSERT(!m_pixels.empty());

    const auto rowSize = static_cast<za::PtrDiffT>(za::SizeT{m_size.x} * 4);

    auto* top    = m_pixels.begin();
    auto* bottom = m_pixels.end() - rowSize;

    for (za::SizeT y = 0; y < m_size.y / 2; ++y)
    {
        za::swapRanges(top, top + rowSize, bottom);

        top += rowSize;
        bottom -= rowSize;
    }
}


////////////////////////////////////////////////////////////
void Image::rotateHue(const float degrees)
{
    applyTransformation([degrees](const unsigned int, const unsigned int, const Color color)
    { return color.withRotatedHue(degrees); });
}

} // namespace za
