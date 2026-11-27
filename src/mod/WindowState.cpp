#include "mod/WindowState.hpp"

namespace dfps {
namespace {

bool belongsToGame(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

HWND findWindow() {
    struct Search {
        HWND window = nullptr;
        long long area = 0;
    } search;

    EnumWindows([](HWND window, LPARAM data) -> BOOL {
        if (!belongsToGame(window) || !IsWindowVisible(window) ||
            GetWindow(window, GW_OWNER) || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) {
            return TRUE;
        }
        WINDOWPLACEMENT placement{};
        placement.length = sizeof(placement);
        if (!GetWindowPlacement(window, &placement)) return TRUE;
        auto const& rect = placement.rcNormalPosition;
        auto const area = static_cast<long long>(rect.right - rect.left) * (rect.bottom - rect.top);
        auto& best = *reinterpret_cast<Search*>(data);
        if (area > best.area) best = {window, area};
        return TRUE;
    }, reinterpret_cast<LPARAM>(&search));

    return search.window;
}

bool keyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

} // namespace

WindowObservation WindowState::observe() {
    auto now = FramePacer::clock::now();
    if ((!belongsToGame(mWindow) || !IsWindowVisible(mWindow)) && now >= mNextSearch) {
        if (auto const visible = findWindow()) mWindow = visible;
        mNextSearch = now + std::chrono::milliseconds(500);
    }
    WindowObservation obs;
    if (!belongsToGame(mWindow)) return obs;

    obs.hasWindow = true;
    obs.foreground = belongsToGame(GetForegroundWindow());
    obs.minimized = IsIconic(mWindow) || !IsWindowVisible(mWindow);
    POINT cursor{};
    if (!obs.minimized && GetCursorPos(&cursor)) {
        obs.hovered = GetAncestor(WindowFromPoint(cursor), GA_ROOT) == mWindow;
    }
    LASTINPUTINFO input{sizeof(LASTINPUTINFO)};
    if (GetLastInputInfo(&input)) {
        obs.idleSeconds = static_cast<DWORD>(GetTickCount() - input.dwTime) / 1000.0;
    }
    return obs;
}

bool WindowState::isHotkeyDown(Hotkey key) const {
    return key.valid && key.vk != 0 && keyDown(key.vk) &&
           key.ctrl == keyDown(VK_CONTROL) && key.shift == keyDown(VK_SHIFT) && key.alt == keyDown(VK_MENU);
}

} // namespace dfps
