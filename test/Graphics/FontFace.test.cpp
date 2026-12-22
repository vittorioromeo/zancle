#include "SystemUtil.hpp"

#include "Zancle/Graphics/FontFace.hpp"

#include "Zancle/Graphics/FontInfo.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"

// Other 1st party headers
#include "LoadIntoMemoryUtil.hpp"
#include "PiecewiseInputStream.hpp"
#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/IO/FileInputStream.hpp"
#include "Zancle/IO/Path.hpp"

#include "Zancle/Trait/IsCopyAssignable.hpp"
#include "Zancle/Trait/IsCopyConstructible.hpp"
#include "Zancle/Trait/IsDefaultConstructible.hpp"
#include "Zancle/Trait/IsMoveAssignable.hpp"
#include "Zancle/Trait/IsMoveConstructible.hpp"


namespace
{
////////////////////////////////////////////////////////////
// Bitmap font without a family name: one glyph ('A'), 16 pixels high and 12 pixels wide per em (75 x 100 dpi)
constexpr char bitmapFontData[] = R"(STARTFONT 2.1
FONT -x-y-medium-r-normal--16-160-75-100-c-80-iso10646-1
SIZE 16 75 100
FONTBOUNDINGBOX 8 16 0 -4
STARTPROPERTIES 9
PIXEL_SIZE 16
POINT_SIZE 160
RESOLUTION_X 75
RESOLUTION_Y 100
AVERAGE_WIDTH 80
FONT_ASCENT 12
FONT_DESCENT 4
CHARSET_REGISTRY "ISO10646"
CHARSET_ENCODING "1"
ENDPROPERTIES
CHARS 1
STARTCHAR A
ENCODING 65
SWIDTH 500 0
DWIDTH 8 0
BBX 8 8 0 0
BITMAP
FF
81
81
81
81
81
81
FF
ENDCHAR
ENDFONT
)";

} // namespace


TEST_CASE("[Graphics] za::FontFace" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& graphicsContext = TST_CASE_SHARED(za::GraphicsContext::create().value());

    SECTION("Type traits")
    {
        STATIC_CHECK(!ZA_IS_DEFAULT_CONSTRUCTIBLE(za::FontFace));
        STATIC_CHECK(!ZA_IS_COPY_CONSTRUCTIBLE(za::FontFace));
        STATIC_CHECK(!ZA_IS_COPY_ASSIGNABLE(za::FontFace));
        STATIC_CHECK(ZA_IS_MOVE_CONSTRUCTIBLE(za::FontFace));
        STATIC_CHECK(ZA_IS_MOVE_ASSIGNABLE(za::FontFace));
    }

    SECTION("openFromFile()")
    {
        SECTION("Invalid filename")
        {
            CHECK(!za::FontFace::openFromFile("does/not/exist.ttf").hasValue());
        }

        SECTION("Valid file")
        {
            const auto fontFace = za::FontFace::openFromFile("tuffy.ttf").value();
            CHECK(fontFace.getInfo().family == "Tuffy");
            CHECK(fontFace.hasGlyph(0x41));
            CHECK(fontFace.hasGlyph(0xC0));
            CHECK(fontFace.getKerning(0x41, 0x42, 12, false) == -1);
            CHECK(fontFace.getKerning(0x43, 0x44, 24, true) == 0);
            CHECK(fontFace.getLineSpacing(24) == 30);
            CHECK(fontFace.getUnderlinePosition(36) == Approx(2.20312f));
            CHECK(fontFace.getUnderlineThickness(48) == Approx(1.17188f));
        }
    }

    SECTION("openFromMemory()")
    {
        SECTION("Invalid data and size")
        {
            CHECK(!za::FontFace::openFromMemory(nullptr, 1).hasValue());
            const unsigned char testByte{0xCD};
            CHECK(!za::FontFace::openFromMemory(&testByte, 0).hasValue());
        }

        SECTION("Valid data")
        {
            const auto memory   = loadIntoMemory("tuffy.ttf");
            const auto fontFace = za::FontFace::openFromMemory(memory.data(), memory.size()).value();
            CHECK(fontFace.getInfo().family == "Tuffy");
            CHECK(fontFace.hasGlyph(0x41));
            CHECK(fontFace.getLineSpacing(24) == 30);
        }

        SECTION("Font without a family name")
        {
            const auto fontFace = za::FontFace::openFromMemory(bitmapFontData, sizeof(bitmapFontData) - 1u).value();
            CHECK(fontFace.getInfo().family == "");
            CHECK(fontFace.hasGlyph(0x41));
        }

        SECTION("Bitmap font with non-square pixels: only the height is an available size")
        {
            const auto fontFace = za::FontFace::openFromMemory(bitmapFontData, sizeof(bitmapFontData) - 1u).value();
            CHECK(fontFace.getLineSpacing(16) == 16);
            CHECK(fontFace.getLineSpacing(12) == 0);
        }
    }

    SECTION("getKerning() of line breaks and tabs")
    {
        const auto fontFace = za::FontFace::openFromFile("tuffy.ttf").value();

        for (char32_t c = U'a'; c <= U'z'; ++c)
        {
            CHECK(fontFace.getKerning(U'\n', c, 30, false) == 0);
            CHECK(fontFace.getKerning(c, U'\n', 30, false) == 0);
            CHECK(fontFace.getKerning(U'\t', c, 30, false) == 0);
            CHECK(fontFace.getKerning(c, U'\t', 30, false) == 0);
        }
    }

    SECTION("openFromStream()")
    {
        auto       stream   = za::FileInputStream::open("tuffy.ttf").value();
        const auto fontFace = za::FontFace::openFromStream(stream).value();
        CHECK(fontFace.getInfo().family == "Tuffy");
        CHECK(fontFace.hasGlyph(0x41));
        CHECK(fontFace.getKerning(0x41, 0x42, 12, false) == -1);
    }

    SECTION("openFromStream() with a stream that returns its data in pieces")
    {
        za::testing::PiecewiseInputStream stream("tuffy.ttf");

        const auto fontFace = za::FontFace::openFromStream(stream);
        REQUIRE(fontFace.hasValue());
        CHECK(fontFace->getInfo().family == "Tuffy");
        CHECK(fontFace->getKerning(0x41, 0x42, 12, false) == -1);
    }
}
