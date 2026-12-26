#include "GraphicsUtil.hpp"
#include "Tst/Tst.hpp"
#include "WindowUtil.hpp"

#include "Zancle/ImGui/ImGuiContext.hpp"

#include "Zancle/Graphics/Color.hpp"
#include "Zancle/Graphics/GraphicsContext.hpp"
#include "Zancle/Graphics/Image.hpp"
#include "Zancle/Graphics/RectangleShape.hpp"
#include "Zancle/Graphics/RenderTexture.hpp"
#include "Zancle/Graphics/RenderWindow.hpp"
#include "Zancle/Graphics/Texture.hpp"

#include "Zancle/ImGui/IncludeImGui.hpp"

#include "Zancle/Window/Event.hpp"
#include "Zancle/Window/Mouse.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include "Zancle/Chrono/Time.hpp"

#include "Zancle/Vocabulary/Optional.hpp"


TEST_CASE("[ImGui] za::ImGuiContext" * tst::skip(skipDisplayTests))
{
    [[maybe_unused]] auto& graphicsContext = TST_CASE_SHARED(za::GraphicsContext::create().value());

    constexpr auto frameTime = za::milliseconds(16);

    auto             rt = za::RenderTexture::create({100u, 100u}).value();
    za::ImGuiContext imGuiContext;

    SECTION("Cached VAOs preserve draw order and restore the target")
    {
        for (int i = 0; i < 3; ++i)
        {
            imGuiContext.update({50, 50}, rt.getSize().toVec2f(), frameTime);
            ImGui::GetBackgroundDrawList()->AddRectFilled({20, 0}, {60, 60}, IM_COL32(0, 255, 0, 255));
            rt.clear(za::Color::Black);
            rt.draw(za::RectangleShape{{.fillColor = za::Color::Red, .size = {60.f, 60.f}}});
            imGuiContext.render(rt);
            rt.draw(za::RectangleShape{{.position = {40.f, 0.f}, .fillColor = za::Color::Blue, .size = {20.f, 60.f}}});
            (void)rt.display();
            const auto image = rt.getTexture().copyToImage();
            CHECK(image.getPixel({10, 10}) == za::Color::Red);
            CHECK(image.getPixel({30, 10}) == za::Color::Green);
            CHECK(image.getPixel({50, 10}) == za::Color::Blue);
        }
    }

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

    SECTION("Widgets are not hovered after the mouse left the window")
    {
        auto window = za::RenderWindow::create({.size{100u, 100u}, .title = "ImGui", .visible = false}).value();

        struct Result
        {
            bool buttonHovered;
            bool buttonHeld;
            bool wantCaptureMouse;
        };

        const auto runFrame = [&]
        {
            imGuiContext.update(window, rt, frameTime);

            ImGui::SetNextWindowPos({0.f, 0.f});
            ImGui::SetNextWindowSize({80.f, 80.f});
            ImGui::Begin("Test", nullptr, ImGuiWindowFlags_NoDecoration);
            ImGui::Button("Button", {60.f, 60.f});

            const Result result{ImGui::IsItemHovered(), ImGui::IsItemActive(), ImGui::GetIO().WantCaptureMouse};

            ImGui::End();
            ImGui::EndFrame();

            return result;
        };

        // Windows are hovered from the second frame on
        const auto runFrames = [&]
        {
            (void)runFrame();
            return runFrame();
        };

        const za::Vec2i insideButton{30, 30};

        imGuiContext.processEvent(window, za::Event::MouseMoved{.position = insideButton});

        const auto inside = runFrames();
        CHECK(inside.buttonHovered);
        CHECK(inside.wantCaptureMouse);

        SECTION("Without a mouse button")
        {
            imGuiContext.processEvent(window, za::Event::MouseLeft{});

            const auto outside = runFrames();
            CHECK(!outside.buttonHovered);
            CHECK(!outside.wantCaptureMouse);

            imGuiContext.processEvent(window, za::Event::MouseMoved{.position = insideButton});
            CHECK(runFrames().buttonHovered);
        }

        SECTION("While dragging")
        {
            imGuiContext.processEvent(window,
                                      za::Event::MouseButtonPressed{.button   = za::Mouse::Button::Left,
                                                                    .position = insideButton});
            imGuiContext.processEvent(window, za::Event::MouseLeft{});

            const auto dragging = runFrames();
            CHECK(dragging.buttonHeld);
            CHECK(dragging.wantCaptureMouse);
            CHECK(ImGui::GetIO().MousePos.x == 30.f);

            // SDL reports that the mouse left the window right after the button is released
            imGuiContext.processEvent(window,
                                      za::Event::MouseButtonReleased{.button   = za::Mouse::Button::Left,
                                                                     .position = insideButton});
            imGuiContext.processEvent(window, za::Event::MouseLeft{});

            const auto outside = runFrames();
            CHECK(!outside.buttonHeld);
            CHECK(!outside.buttonHovered);
            CHECK(!outside.wantCaptureMouse);
        }
    }
}
