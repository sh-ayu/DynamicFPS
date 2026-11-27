#pragma once

#include "core/Commands.hpp"
#include "core/PowerState.hpp"

#include <windows.h>

namespace dfps {

class WindowState {
public:
    WindowObservation observe();
    bool isHotkeyDown(Hotkey key) const;

private:
    HWND mWindow = nullptr;
    FramePacer::clock::time_point mNextSearch{};
};

} // namespace dfps
