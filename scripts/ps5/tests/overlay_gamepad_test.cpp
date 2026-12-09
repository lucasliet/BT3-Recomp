#include "gfx/overlay_gamepad.h"

#include <cassert>

int main()
{
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(640.0f, 480.0f);
    unsigned char *pixels;
    int width;
    int height;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

    const unsigned buttons = (1u << GAMEPAD_BUTTON_LEFT_FACE_DOWN) |
                             (1u << GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    ps2x::gfx::FeedOverlayGamepad(io, buttons, true);
    ImGui::NewFrame();
    assert((io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) != 0);
    assert((io.BackendFlags & ImGuiBackendFlags_HasGamepad) != 0);
    assert(ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown));
    assert(ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown));
    assert(!ImGui::IsKeyDown(ImGuiKey_GamepadLStickDown));
    ImGui::EndFrame();

    ps2x::gfx::FeedOverlayGamepad(io, buttons, false);
    ImGui::NewFrame();
    assert((io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) == 0);
    assert((io.BackendFlags & ImGuiBackendFlags_HasGamepad) == 0);
    assert(!ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown));
    assert(!ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown));
    ImGui::EndFrame();
    ImGui::DestroyContext();
}
