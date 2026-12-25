// Win32Input.h - cursor and click input for Auto My Aim and Pick My Loot (the
// two copies are identical).
//
// The host's WorldToScreen answers in the game window's client area, SendInput needs
// absolute desktop coordinates: without the ClientToScreen step the cursor lands in
// the wrong place in windowed mode and on a second monitor.
#pragma once

#include <Windows.h>

namespace PfInput {

// Whose window has the focus right now. The host's Game.IsForeground() is up to
// 100 ms old and also true for POEFixer's own menu and overlay, so input gated on it
// alone can land in the window the player just switched to.
enum class Front { Game, Program, Other };

inline Front FrontWindow(HWND game) {
    const HWND front = ::GetForegroundWindow();
    if (!front) return Front::Other;
    if (front == game) return Front::Game;
    DWORD pid = 0;
    ::GetWindowThreadProcessId(front, &pid);
    return pid == ::GetCurrentProcessId() ? Front::Program : Front::Other;
}

// Without a window the point is passed through (right for borderless fullscreen at
// the desktop origin).
inline POINT ClientToDesktop(HWND game, int x, int y) {
    POINT p{x, y};
    if (game) ::ClientToScreen(game, &p);
    return p;
}

inline void NormalizeAbsolute(POINT desk, LONG& nx, LONG& ny) {
    const int vsX = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vsY = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vsW = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vsH = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (vsW <= 1) vsW = ::GetSystemMetrics(SM_CXSCREEN);
    if (vsH <= 1) vsH = ::GetSystemMetrics(SM_CYSCREEN);
    const long long dw = vsW > 1 ? vsW - 1 : 1;
    const long long dh = vsH > 1 ? vsH - 1 : 1;
    nx = static_cast<LONG>((static_cast<long long>(desk.x - vsX) * 65535 + dw / 2) / dw);
    ny = static_cast<LONG>((static_cast<long long>(desk.y - vsY) * 65535 + dh / 2) / dh);
}

inline void MoveCursorDesktop(POINT desk) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    NormalizeAbsolute(desk, in.mi.dx, in.mi.dy);
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    ::SendInput(1, &in, sizeof(INPUT));
}

inline void MoveCursorClient(HWND game, int x, int y) {
    MoveCursorDesktop(ClientToDesktop(game, x, y));
}

// Left click AT a point of the game's client area: both button events carry the
// absolute coordinate, so the click lands there even if something moved the
// cursor in between (the host's hardware click does the same).
inline void LeftClickClient(HWND game, int x, int y) {
    INPUT in[2]{};
    LONG nx = 0, ny = 0;
    NormalizeAbsolute(ClientToDesktop(game, x, y), nx, ny);
    const DWORD move = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    for (INPUT& i : in) {
        i.type = INPUT_MOUSE;
        i.mi.dx = nx;
        i.mi.dy = ny;
    }
    in[0].mi.dwFlags = move | MOUSEEVENTF_LEFTDOWN;
    in[1].mi.dwFlags = move | MOUSEEVENTF_LEFTUP;
    ::SendInput(2, in, sizeof(INPUT));
}

inline bool GetCursorDesktop(POINT& out) {
    return ::GetCursorPos(&out) != FALSE;
}

inline bool IsKeyDown(int vk) {
    if (vk <= 0 || vk > 0xFE) return false;
    return (::GetAsyncKeyState(vk) & 0x8000) != 0;
}

}  // namespace PfInput
