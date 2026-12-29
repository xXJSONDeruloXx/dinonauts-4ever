#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "session.hpp"
#include <windows.h>

#include <mmsystem.h>
namespace jeep
{
// Let the Windows sequencer play the original disc's GM file unchanged.
struct Sequencer
{
    std::string current;
    wchar_t path[MAX_PATH]{};
    int poll = 0;
    void close()
    {
        if (path[0])
        {
            mciSendStringW(L"close jeepscore", nullptr, 0, nullptr);
            DeleteFileW(path);
            path[0] = 0;
        }
    }
    ~Sequencer()
    {
        close();
    }
    void update(Engine &e)
    {
        if (e.music != current)
        {
            close();
            current = e.music;
            if (!e.disc->files.contains(current))
                return;
            wchar_t dir[MAX_PATH]{};
            auto n = GetTempPathW(MAX_PATH, dir);
            if (!n || n >= MAX_PATH || !GetTempFileNameW(dir, L"jep", 0, path))
                return;
            auto midi = e.disc->files.at(current);
            std::ofstream file(std::filesystem::path(path), std::ios::binary);
            file.write((const char *)midi.data(), midi.size());
            file.close();
            std::wstring cmd = L"open \"" + std::wstring(path) + L"\" type sequencer alias jeepscore";
            if (!file || mciSendStringW(cmd.c_str(), nullptr, 0, nullptr))
            {
                std::cerr << "MIDI device unavailable\n";
                close();
                return;
            }
            poll = 0;
        }
        if (path[0] && e.now >= poll)
        {
            poll = e.now + 500;
            wchar_t mode[32]{};
            if (!mciSendStringW(L"status jeepscore mode", mode, 32, nullptr) && std::wstring(mode) == L"stopped")
                mciSendStringW(L"play jeepscore from 0", nullptr, 0, nullptr);
        }
    }
};
struct Channel
{
    HWAVEOUT handle{};
    WAVEHDR hdr{};
    void stop()
    {
        if (!handle)
            return;
        waveOutReset(handle);
        waveOutUnprepareHeader(handle, &hdr, sizeof(hdr));
        waveOutClose(handle);
        handle = nullptr;
        hdr = {};
    }
    ~Channel()
    {
        stop();
    }
    void start(const Sample &s)
    {
        stop();
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 1, DWORD(s.rate), DWORD(s.rate), 1, 8, 0};
        if (waveOutOpen(&handle, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
            return;
        hdr.lpData = (LPSTR)s.pcm.data();
        hdr.dwBufferLength = DWORD(s.pcm.size());
        if (waveOutPrepareHeader(handle, &hdr, sizeof(hdr)) == 0)
            waveOutWrite(handle, &hdr, sizeof(hdr));
    }
};
inline RECT viewport(HWND w)
{
    RECT r{};
    GetClientRect(w, &r);
    int k = std::max(1L, std::min(r.right / 4, r.bottom / 3));
    int x = (r.right - 4 * k) / 2, y = (r.bottom - 3 * k) / 2;
    return {x, y, x + 4 * k, y + 3 * k};
}
inline LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    auto e = reinterpret_cast<Engine *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (m == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    if (e && m == WM_PAINT)
    {
        PAINTSTRUCT ps{};
        auto dc = BeginPaint(w, &ps);
        FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        auto r = viewport(w);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = 640;
        bi.bmiHeader.biHeight = -480;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, 640, 480, e->rgb.data(), &bi,
                      DIB_RGB_COLORS, SRCCOPY);
        if (!e->bg)
        {
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            DrawTextW(dc, L"Activity unavailable in this build. Press Backspace to return.", -1, &r,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        EndPaint(w, &ps);
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
inline int run(Engine &e, int startPage)
{
    Session session{startPage};
    std::array<Channel, 8> audio;
    Sequencer sequencer;
    wchar_t muteSetting[2]{};
    bool muted = GetEnvironmentVariableW(L"JEEP_MUTE", muteSetting, 2) == 1 && muteSetting[0] == L'1';
    e.play = [&](const Sample &s) {
        if (muted)
            return;
        for (auto &c : audio)
            if (!c.handle || (c.hdr.dwFlags & WHDR_DONE))
            {
                c.start(s);
                return;
            }
    };
    e.silence = [&]() {
        for (auto &c : audio)
            c.stop();
    };
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"JeepNative";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassW(&wc);
    RECT r{0, 0, 960, 720};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND w = CreateWindowW(wc.lpszClassName, L"JEEP Native", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    if (!w)
        throw std::runtime_error("could not create player");
    SetWindowLongPtrW(w, GWLP_USERDATA, LONG_PTR(&e));
    e.load(startPage);
    e.tick(0);
    e.render();
    ShowWindow(w, SW_SHOW);
    auto start = GetTickCount64();
    int previous = -1;
    int repeatAt = -1, repeatX = 0, repeatY = 0;
    int dragX = -1, dragY = -1;
    while (true)
    {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                return 0;
            if (msg.message == WM_LBUTTONDOWN)
            {
                auto v = viewport(w);
                int x = int16_t(LOWORD(msg.lParam)), y = int16_t(HIWORD(msg.lParam));
                if (PtInRect(&v, {x, y}))
                {
                    x = (x - v.left) * 640 / (v.right - v.left);
                    y = (y - v.top) * 480 / (v.bottom - v.top);
                    if (int delay = e.activity.repeatDelay(x, y))
                    {
                        SetCapture(w);
                        repeatX = x;
                        repeatY = y;
                        repeatAt = e.now + delay;
                    }
                    session.send(e, x, y);
                    if (e.activity.object >= 0)
                    {
                        SetCapture(w);
                        dragX = x;
                        dragY = y;
                    }
                }
            }
            if (msg.message == WM_LBUTTONUP && dragX >= 0)
            {
                auto v = viewport(w);
                if (GetCapture() == w && e.activity.object >= 0 && v.right > v.left && v.bottom > v.top)
                {
                    int x = std::clamp((int16_t(LOWORD(msg.lParam)) - v.left) * 640 / (v.right - v.left), 0L, 639L);
                    int y = std::clamp((int16_t(HIWORD(msg.lParam)) - v.top) * 480 / (v.bottom - v.top), 0L, 479L);
                    if (std::abs(x - dragX) > 5 || std::abs(y - dragY) > 5)
                        session.send(e, x, y);
                }
                if (GetCapture() == w)
                    ReleaseCapture();
                dragX = -1;
            }
            if (msg.message == WM_LBUTTONUP && repeatAt >= 0)
            {
                ReleaseCapture();
                repeatAt = -1;
            }
            if (msg.message == WM_KEYDOWN)
            {
                if (msg.wParam == VK_F8 && !(msg.lParam & (1LL << 30)))
                {
                    muted = !muted;
                    e.silence();
                    sequencer.close();
                    sequencer.current.clear();
                    previous = -1;
                }
                if (msg.wParam == VK_ESCAPE)
                {
                    DestroyWindow(w);
                    continue;
                }
                if ((msg.wParam == VK_BACK || msg.wParam == VK_LEFT) && e.page > 0)
                    session.send(e, -1, e.page - 1);
                if (msg.wParam == VK_RIGHT && e.page + 1 < int(e.pages.size()))
                    session.send(e, -1, e.page + 1);
                if (msg.wParam == VK_HOME)
                    session.send(e, -1, 0);
                if (msg.wParam == 'M' && e.labels.contains("planets"))
                    session.send(e, -1, e.labels.at("planets"));
                if (msg.wParam == VK_F5 || msg.wParam == VK_F9)
                    try
                    {
                        wchar_t local[MAX_PATH]{};
                        auto len = GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
                        if (!len || len >= MAX_PATH)
                            throw std::runtime_error("No local data folder");
                        auto dir = std::filesystem::path(local) / "JeepNative";
                        auto save = dir / "quick.save";
                        if (msg.wParam == VK_F5)
                        {
                            std::filesystem::create_directories(dir);
                            auto temp = dir / "quick.tmp";
                            std::ofstream out(temp);
                            session.write(out, e);
                            out.close();
                            if (!out || !MoveFileExW(temp.c_str(), save.c_str(), MOVEFILE_REPLACE_EXISTING))
                                throw std::runtime_error("Could not save");
                            SetWindowTextW(w, L"JEEP Native  |  Progress saved");
                        }
                        else
                        {
                            std::ifstream in(save);
                            session.restore(in, e);
                            start = GetTickCount64() - e.now;
                            previous = -1;
                            sequencer.poll = 0;
                        }
                    }
                    catch (std::exception &)
                    {
                        SetWindowTextW(w, L"JEEP Native  |  Save or load failed");
                    }
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        e.tick(int(GetTickCount64() - start));
        int repeatDelay = e.activity.repeatDelay(repeatX, repeatY);
        if (GetCapture() != w || !repeatDelay)
            repeatAt = -1;
        if (repeatAt >= 0 && e.now >= repeatAt)
        {
            session.send(e, repeatX, repeatY);
            repeatAt += repeatDelay;
        }
        POINT point{};
        int mx = -1, my = -1;
        if (GetCursorPos(&point) && WindowFromPoint(point) == w && ScreenToClient(w, &point))
        {
            auto v = viewport(w);
            if (PtInRect(&v, point))
            {
                mx = (point.x - v.left) * 640 / (v.right - v.left);
                my = (point.y - v.top) * 480 / (v.bottom - v.top);
                SetCursor(e.pointerAt(mx, my) ? nullptr : wc.hCursor);
            }
        }
        e.render(mx, my);
        if (!muted)
            sequencer.update(e);
        if (e.page != previous)
        {
            previous = e.page;
            auto title = std::string(muted ? "JEEP Native  |  Muted  |  " : "JEEP Native  |  ") + e.pages.at(previous);
            SetWindowTextA(w, title.c_str());
        }
        InvalidateRect(w, nullptr, FALSE);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 16, QS_ALLINPUT);
    }
}
} // namespace jeep
