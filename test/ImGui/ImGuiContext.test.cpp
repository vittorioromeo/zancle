#include "GraphicsUtil.hpp"
#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/ImGui/ImGuiContext.hpp"

#include "Zancle/Graphics/Color.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Image.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/RenderWindow.hpp"
#include "Zancle/Graphics/Texture.hpp"

#include "Zancle/ImGui/IncludeImGui.hpp"

#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/Mouse.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include "Zancle/Vocabulary/Optional.hpp"


TEST_CASE("[ImGui] za::ImGuiContext" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& graphicsContext = TST_CASE_SHARED(za::GraphicsContext::create().value());

    constexpr auto frameTime = za::milliseconds(16);

    auto             rt = za::RenderTexture::create({100u, 100u}).value();
    za::ImGuiContext imGuiContext;

    SECTION("Draw lists can have more than 65535 vertices")
    {
        imGuiContext.update({50, 50}, rt.getSize().toVec2f(), frameTime);

        ImDrawList& drawList = *ImGui::GetBackgroundDrawList();
        for (int i = 0; i < 20'000; ++i) // 4 vertices each
            drawList.AddRectFilled({0.f, 0.f}, {20.f, 20.f}, IM_COL32(255, 0, 0, 255));

        drawList.AddRectFilled({40.f, 40.f}, {60.f, 60.f}, IM_COL32(0, 255, 0, 255));
        CHECK(drawList.VtxBuffer.Size > 65'535);

        rt.clear(za::Color::Black);
        imGuiContext.render(rt);
        rt.display();

        const auto image = rt.getTexture().copyToImage();
        CHECK(image.getPixel({10u, 10u}) == za::Color::Red);
        CHECK(image.getPixel({30u, 30u}) == za::Color::Black);
        CHECK(image.getPixel({50u, 50u}) == za::Color::Green);
    }
}
