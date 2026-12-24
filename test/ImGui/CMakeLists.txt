file(GLOB IMGUI_SRC CONFIGURE_DEPENDS "*.cpp" "*.hpp" "*.inl")
zancle_add_test(test-zancle-imgui SOURCES ${IMGUI_SRC} DEPENDS Zancle::ImGui ImGui::ImGui)
