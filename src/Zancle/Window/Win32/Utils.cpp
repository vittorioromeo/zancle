// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Window/Win32/Utils.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/WindowsHeader.hpp"


namespace za::priv
{
////////////////////////////////////////////////////////////
void setWindowBorderless(void* const hwnd, const unsigned int width, const unsigned int height)
{
    ZA_ASSERT(hwnd != nullptr);

    auto* hwndPtr = reinterpret_cast<HWND>(hwnd);

    // The new style has no `WS_VISIBLE`, so a visible window must be shown again
    const UINT showFlag = IsWindowVisible(hwndPtr) ? SWP_SHOWWINDOW : 0u;

    SetWindowLongPtr(hwndPtr, GWL_STYLE, WS_OVERLAPPED | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    SetWindowLongPtr(hwndPtr, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowPos(hwndPtr,
                 HWND_TOP,
                 0,
                 0,
                 static_cast<int>(width),
                 static_cast<int>(height),
                 SWP_FRAMECHANGED | SWP_NOOWNERZORDER | showFlag);
}

} // namespace za::priv
