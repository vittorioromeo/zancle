// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/Color.hpp"
#include "Zancle/Graphics/Image.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"
#include "Zancle/Geometry/Rect2.hpp"

#include "Zancle/IO/IO.hpp"
#include "Zancle/IO/InputStream.hpp"
#include "Zancle/IO/InputStreamUtils.hpp"
#include "Zancle/IO/Path.hpp"
#include "Zancle/IO/PathUtils.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Math/MinMax.hpp"

#include "Zancle/Vocabulary/Optional.hpp"
#include "Zancle/Vocabulary/PassKey.hpp"
#include "Zancle/Vocabulary/UniquePtr.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/IntTypes.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/PtrDiffT.hpp"
#include "Zancle/Base/SizeT.hpp"
#include "Zancle/Base/Swap.hpp"

#define QOI_IMPLEMENTATION

// Avoid conflicts when static linking:
// See https://github.com/SFML/SFML/commit/548cdb9c394da1b08e563a1d7f6fa6225a6f3ece
#define qoi_decode sf_qoi_decode
#define qoi_encode sf_qoi_encode
#define qoi_read   sf_qoi_read
#define qoi_write  sf_qoi_write

#include <qoi.h>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wnull-dereference"
#pragma GCC diagnostic ignored "-Warray-bounds"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#pragma GCC diagnostic pop

#include <cstdlib>


namespace
{
////////////////////////////////////////////////////////////
// stb_image callback for constructing a buffer
void bufferFromCallback(void* const context, void* const data, int size)
{
    const auto* const source = static_cast<za::U8*>(data);
    auto* const       dest   = static_cast<za::Vector<za::U8>*>(context);

    dest->emplaceBackRange(source, static_cast<za::SizeT>(size));
}

////////////////////////////////////////////////////////////
// Deleter for STB pointers
struct StbDeleter
{
    void operator()(stbi_uc* const image) const
    {
        stbi_image_free(image);
    }
};


////////////////////////////////////////////////////////////
using StbPtr = za::UniquePtr<stbi_uc, StbDeleter>;


////////////////////////////////////////////////////////////
// RAII wrapper for malloc-ed pointers
// (this is used with qoi.h)
struct MallocPointerDeleter
{
    void operator()(za::U8* ptr) const
    {
        free(ptr); // NOLINT(*-no-malloc)
    }
};


////////////////////////////////////////////////////////////
using MallocPtr = za::UniquePtr<za::U8, MallocPointerDeleter>;


////////////////////////////////////////////////////////////
// A helper to check if the given buffer is a valid QOI file magic number
[[nodiscard]] bool isQoiMagicNumber(const char* const buffer, const za::SizeT size)
{
    return size >= 4 && buffer[0] == 'q' && buffer[1] == 'o' && buffer[2] == 'i' && buffer[3] == 'f';
}


////////////////////////////////////////////////////////////
struct QOISaveData
{
    MallocPtr ptr;
    za::SizeT size;
};


////////////////////////////////////////////////////////////
[[nodiscard]] QOISaveData saveQOIImpl(const za::U8* pixels, const za::Vec2u size)
{
    const qoi_desc desc = {
        .width      = size.x,
        .height     = size.y,
        .channels   = 4,
        .colorspace = QOI_LINEAR,
    };

    int dataSize = 0;
    if (auto ptr = MallocPtr(static_cast<za::U8*>(qoi_encode(pixels, &desc, &dataSize))))
        return {ZA_MOVE(ptr), static_cast<za::SizeT>(dataSize)};

    return {nullptr, 0u};
}


////////////////////////////////////////////////////////////
[[nodiscard]] za::Optional<za::Image> loadQOIImpl(za::PassKey<za::Image>&& passKey, const za::U8* const data, const za::SizeT size)
{
    qoi_desc   formatDesc{};
    const auto ptr = MallocPtr(static_cast<za::U8*>(qoi_decode(data, static_cast<int>(size), &formatDesc, 4)));

    if (!ptr)
    {
        za::priv::errMsg("Failed to load image from memory. Reason: invalid QOI data");
        return za::nullOpt;
    }

    const za::Vec2u imageSize{formatDesc.width, formatDesc.height};
    return za::makeOptional<za::Image>(ZA_MOVE(passKey), imageSize, ptr.get(), ptr.get() + imageSize.x * imageSize.y * 4);
}

} // namespace


namespace za
{

////////////////////////////////////////////////////////////
za::Optional<Image> Image::loadFromFile(const Path& filename)
{
    za::Optional<Image> result; // Use a single local variable for NRVO

    // Read the entire file into the thread-local scratch buffer in a single
    // native I/O call, then delegate to `loadFromMemory` which is the single
    // decode entry point (handles QOI + stbi formats).
    za::Vector<char>& scratch = getThreadLocalScratchCharBuffer();

    if (!readFromFile(filename, scratch))
    {
        priv::errMsg("Failed to load image\n{}\nReason: Failed to open the file", priv::PathDebugFormatter{filename});

        return result; // Empty optional
    }

    // Hoist `result` to function scope so NRVO can apply (declaring it inside
    // an `if (...)` initializer would defeat the optimisation).
    result = loadFromMemory(scratch.data(), scratch.size());
    if (!result.hasValue())
    {
        // `loadFromMemory` already wrote a decoder-specific error; add path context.
        priv::errMsg("Failed to load image\n{}", priv::PathDebugFormatter{filename});
    }

    return result;
}


////////////////////////////////////////////////////////////
za::Optional<Image> Image::loadFromMemory(const void* data, za::SizeT size)
{
    if (data == nullptr || size == 0)
    {
        priv::errMsg("Failed to load image from memory, no data provided");
        return za::nullOpt;
    }

    // QOI fast path: detect by magic and decode in-place. This is the single
    // QOI entry point -- `loadFromFile` and `loadFromStream` both delegate here.
    if (isQoiMagicNumber(static_cast<const char*>(data), size))
        return loadQOIImpl(za::PassKey<Image>{}, static_cast<const za::U8*>(data), size);

    // stb_image path for everything else (PNG/JPG/BMP/...)
    int width    = 0;
    int height   = 0;
    int channels = 0;

    const auto*  buffer = static_cast<const unsigned char*>(data);
    const StbPtr ptr(stbi_load_from_memory(buffer, static_cast<int>(size), &width, &height, &channels, STBI_rgb_alpha));

    if (ptr == nullptr)
    {
        priv::errMsg("Failed to load image from memory. Reason: {}", stbi_failure_reason());
        return za::nullOpt;
    }

    ZA_ASSERT(width > 0 && "Loaded image from memory with width == 0");
    ZA_ASSERT(height > 0 && "Loaded image from memory with height == 0");

    return za::makeOptional<Image>(za::PassKey<Image>{},
                                   Vec2i{width, height}.toVec2u(),
                                   ptr.get(),
                                   ptr.get() + width * height * 4);
}


////////////////////////////////////////////////////////////
za::Optional<Image> Image::loadFromStream(InputStream& stream)
{
    // stb_image and QOI both need the entire encoded blob in memory anyway, so
    // skip the streaming-callbacks dance: slurp the stream into a buffer and
    // delegate to `loadFromMemory`. Not the thread-local scratch buffer, which
    // the user's stream may use itself.
    if (!stream.seek(0).hasValue())
    {
        priv::errMsg("Failed to seek image stream");
        return za::nullOpt;
    }

    const za::Optional streamSize = stream.getSize();
    if (!streamSize.hasValue())
    {
        priv::errMsg("Failed to determine image stream size");
        return za::nullOpt;
    }

    za::Vector<char> encoded;
    encoded.reserve(*streamSize);
    encoded.unsafeSetSize(*streamSize);

    const za::Optional readSize = priv::readFully(stream, encoded.data(), *streamSize);
    if (!readSize.hasValue() || *readSize != *streamSize)
    {
        priv::errMsg("Failed to read full image stream contents");
        return za::nullOpt;
    }

    return loadFromMemory(encoded.data(), encoded.size());
}


////////////////////////////////////////////////////////////
bool Image::saveToFile(const Path& filename) const
{
    const auto convertedSize = m_size.toVec2i();

    // Context for the stbi write callback. The callback's signature is fixed
    // (void return), so failures from `OutFile::write` are accumulated into
    // `error` and checked once `stbi_*_to_func` returns.
    struct StbiOutCtx
    {
        OutFile& file;
        bool     error = false;
    };

    auto writeStdOfstream = [](void* context, void* data, int size)
    {
        auto& ctx = *static_cast<StbiOutCtx*>(context);
        if (ctx.error)
            return;

        if (!ctx.file.write(static_cast<const char*>(data), static_cast<za::SizeT>(size)))
            ctx.error = true;
    };

    const auto runStbiWriter = [&](auto writerFn)
    {
        auto optFile = OutFile::open(filename.c_str(), FileOpenMode::bin);
        if (!optFile.hasValue())
            return false;

        // Close explicitly: buffered data that cannot be written is only reported there
        StbiOutCtx ctx{*optFile};
        return writerFn(&ctx) != 0 && !ctx.error && optFile->close();
    };

    // Deduce the image type from its extension
    if (filename.extensionIs(".bmp"))
    {
        if (runStbiWriter([&](void* ctx)
        { return stbi_write_bmp_to_func(writeStdOfstream, ctx, convertedSize.x, convertedSize.y, 4, m_pixels.data()); }))
            return true;
    }
    else if (filename.extensionIs(".tga"))
    {
        if (runStbiWriter([&](void* ctx)
        { return stbi_write_tga_to_func(writeStdOfstream, ctx, convertedSize.x, convertedSize.y, 4, m_pixels.data()); }))
            return true;
    }
    else if (filename.extensionIs(".png"))
    {
        if (runStbiWriter([&](void* ctx) {
            return stbi_write_png_to_func(writeStdOfstream, ctx, convertedSize.x, convertedSize.y, 4, m_pixels.data(), 0);
        }))
            return true;
    }
    else if (filename.extensionIs(".jpg") || filename.extensionIs(".jpeg"))
    {
        if (runStbiWriter([&](void* ctx) {
            return stbi_write_jpg_to_func(writeStdOfstream, ctx, convertedSize.x, convertedSize.y, 4, m_pixels.data(), 90);
        }))
            return true;
    }
    else if (filename.extensionIs(".qoi"))
    {
        if (const auto [data, size] = saveQOIImpl(m_pixels.data(), m_size); data)
        {
            auto optFile = OutFile::open(filename.c_str(), FileOpenMode::bin);
            if (optFile.hasValue() && optFile->write(reinterpret_cast<const char*>(data.get()), size) && optFile->close())
                return true;
        }
    }
    else
    {
        priv::errMsg("Image file extension {} not supported\n", filename.getExtension());
    }

    priv::errMsg("Failed to save image\n{}", priv::PathDebugFormatter{filename});
    return false;
}


////////////////////////////////////////////////////////////
za::Vector<za::U8> Image::saveToMemory(SaveFormat format) const
{
    // Choose function based on format
    const auto convertedSize = m_size.toVec2i();

    za::Vector<za::U8> buffer; // Use a single local variable for NRVO

    if (format == SaveFormat::BMP)
    {
        if (stbi_write_bmp_to_func(bufferFromCallback, &buffer, convertedSize.x, convertedSize.y, 4, m_pixels.data()))
            return buffer; // Non-empty
    }
    else if (format == SaveFormat::TGA)
    {
        if (stbi_write_tga_to_func(bufferFromCallback, &buffer, convertedSize.x, convertedSize.y, 4, m_pixels.data()))
            return buffer; // Non-empty
    }
    else if (format == SaveFormat::PNG)
    {
        if (stbi_write_png_to_func(bufferFromCallback, &buffer, convertedSize.x, convertedSize.y, 4, m_pixels.data(), 0))
            return buffer; // Non-empty
    }
    else if (format == SaveFormat::JPG)
    {
        if (stbi_write_jpg_to_func(bufferFromCallback, &buffer, convertedSize.x, convertedSize.y, 4, m_pixels.data(), 90))
            return buffer; // Non-empty
    }
    else if (format == SaveFormat::QOI)
    {
        if (const auto [data, size] = saveQOIImpl(m_pixels.data(), m_size); data)
        {
            // Skip the zero-init pass that `resize` would do; we immediately overwrite via memcpy.
            buffer.reserve(size);
            buffer.unsafeSetSize(size);
            ZA_MEMCPY(buffer.data(), data.get(), size);
            return buffer;
        }
    }

    priv::errMsg("Failed to save image to memory");

    buffer.clear(); // The encoder may have written a part of the image before failing
    return buffer;
}

} // namespace za
