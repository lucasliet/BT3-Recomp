#pragma once

#include "gfx/bt3gl_api.h"
#include "imgui.h"

namespace ps2x::gfx
{
    /** Feeds digital overlay navigation and releases held keys when the panel closes. */
    inline void FeedOverlayGamepad(ImGuiIO &io, unsigned buttons, bool active)
    {
        if (active)
        {
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
            io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        }
        else
        {
            io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
            io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        }

        constexpr struct { ImGuiKey key; unsigned button; } bindings[] = {
            {ImGuiKey_GamepadDpadUp, GAMEPAD_BUTTON_LEFT_FACE_UP},
            {ImGuiKey_GamepadDpadDown, GAMEPAD_BUTTON_LEFT_FACE_DOWN},
            {ImGuiKey_GamepadDpadLeft, GAMEPAD_BUTTON_LEFT_FACE_LEFT},
            {ImGuiKey_GamepadDpadRight, GAMEPAD_BUTTON_LEFT_FACE_RIGHT},
            {ImGuiKey_GamepadFaceDown, GAMEPAD_BUTTON_RIGHT_FACE_DOWN},
            {ImGuiKey_GamepadFaceRight, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT},
        };
        for (const auto &binding : bindings)
            io.AddKeyEvent(binding.key, active && (buttons & (1u << binding.button)) != 0);
    }
}
