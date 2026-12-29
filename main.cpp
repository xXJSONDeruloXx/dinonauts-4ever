#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>
#include <windows.h>
namespace fs = std::filesystem;
using namespace std;
void check(bool ok, const char *why)
{
    if (!ok)
        throw runtime_error(why);
}
struct Search
{
    DWORD pid;
    HWND hwnd{};
};
BOOL CALLBACK match(HWND w, LPARAM p)
{
    auto &s = *reinterpret_cast<Search *>(p);
    DWORD id;
    GetWindowThreadProcessId(w, &id);
    if (id == s.pid && IsWindowVisible(w))
    {
        RECT r{};
        GetClientRect(w, &r);
        if (r.right >= 600 && r.bottom >= 440)
        {
            s.hwnd = w;
            return FALSE;
        }
    }
    return TRUE;
}
void sizeClient(HWND w)
{
    RECT client{}, outer{};
    check(GetClientRect(w, &client) && GetWindowRect(w, &outer), "window bounds");
    if (client.right == 640 && client.bottom == 480)
        return;
    check(SetWindowPos(w, nullptr, 0, 0, outer.right - outer.left + 640 - client.right,
                       outer.bottom - outer.top + 480 - client.bottom, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE),
          "resize");
    check(GetClientRect(w, &client) && client.right == 640 && client.bottom == 480, "expected 640x480");
}
int frame(HWND w, int time, fs::path dir)
{
    HDC src = GetDC(w), dc = CreateCompatibleDC(src);
    BITMAPINFO bi{};
    auto &h = bi.bmiHeader;
    h.biSize = sizeof(h);
    h.biWidth = 640;
    h.biHeight = -480;
    h.biPlanes = 1;
    h.biBitCount = 32;
    void *buf = nullptr;
    auto bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &buf, nullptr, 0);
    check(bmp && src && dc, "capture buffer");
    auto old = SelectObject(dc, bmp);
    check(BitBlt(dc, 0, 0, 640, 480, src, 0, 0, SRCCOPY), "capture failed");
    GdiFlush();
    auto px = static_cast<DWORD *>(buf);
    set<DWORD> colors;
    int black = 0;
    unsigned long long hash = 14695981039346656037ull;
    for (int i = 0; i < 640 * 480; i++)
    {
        auto c = px[i] & 0xffffff;
        colors.insert(c);
        black += c == 0;
        hash = (hash ^ c) * 1099511628211ull;
    }
    BITMAPFILEHEADER fh{};
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof(fh) + sizeof(h);
    fh.bfSize = fh.bfOffBits + 640 * 480 * 4;
    string name = to_string(time) + ".bmp";
    ofstream f(dir / name, ios::binary);
    f.write((char *)&fh, sizeof(fh)).write((char *)&h, sizeof(h)).write((char *)buf, 640 * 480 * 4);
    f.close();
    check(f.good(), "frame write");
    cout << "{\"ms\":" << time << ",\"file\":\"" << name << "\",\"colors\":" << colors.size() << ",\"black\":" << black
         << ",\"hash\":\"" << hex << hash << dec << "\"}" << endl;
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(w, src);
    return int(colors.size());
}
int wmain(int argc, wchar_t **argv)
try
{
    check(argc >= 4, "usage: jeep OTVDMW.EXE WINJEEP.EXE PROFILE [OUT SECONDS [MS,X,Y ...]]");
    fs::path vdm = fs::absolute(argv[1]), engine = fs::absolute(argv[2]), profile = fs::absolute(argv[3]);
    bool dos = engine.extension() == L".conf";
    bool native = engine.extension() == L".iso" || engine.extension() == L".ISO";
    check(fs::is_regular_file(vdm) && fs::is_regular_file(engine) &&
              (native || dos || fs::is_regular_file(profile / "JEEP.INI")),
          "missing executable or JEEP.INI");
    bool test = argc > 4;
    if (test && native)
        SetEnvironmentVariableW(L"JEEP_MUTE", L"1");
    int seconds = 0;
    int samplePeriod = 1000;
    if (auto period = _wgetenv(L"JEEP_CAPTURE_MS"))
    {
        samplePeriod = stoi(period);
        check(samplePeriod >= 50 && samplePeriod <= 10000, "capture interval 50..10000 ms");
    }
    struct Click
    {
        int t, x, y, hold;
    };
    vector<Click> clicks;
    wstring desktop = L"JeepTest" + to_wstring(GetCurrentProcessId());
    HANDLE job = nullptr;
    STARTUPINFO si{};
    si.cb = sizeof(si);
    if (test)
    {
        check(argc >= 6 && (seconds = stoi(argv[5])) > 0 && seconds <= 600, "duration 1..600");
        for (int i = 6; i < argc; i++)
        {
            Click c{};
            check(swscanf_s(argv[i], L"%d,%d,%d,%d", &c.t, &c.x, &c.y, &c.hold) >= 3 && c.t >= 0 && c.hold >= 0 &&
                      c.hold < seconds * 1000 && c.t < seconds * 1000 - c.hold && c.x >= 0 && c.x < 640 && c.y >= 0 &&
                      c.y < 480 && (clicks.empty() || clicks.back().t + clicks.back().hold < c.t),
                  "invalid click");
            clicks.push_back(c);
        }
        check(fs::create_directories(argv[4]), "choose a new output directory");
        auto d = CreateDesktop(desktop.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        check(d && SetThreadDesktop(d), "private desktop unavailable");
        si.lpDesktop = desktop.data();
        job = CreateJobObject(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        check(job && SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)),
              "job setup");
    }
    wstring cmd = L"\"" + vdm.wstring() + L"\" \"" + engine.wstring() + L"\"";
    PROCESS_INFORMATION pi{};
    if (dos)
        cmd = L"\"" + vdm.wstring() + L"\" -noconsole -conf \"" + engine.wstring() + L"\" -exit";
    else if (!native && !_wgetenv(L"JEEP_DEFAULT_COLOR"))
        SetEnvironmentVariable(L"__COMPAT_LAYER", L"256Color");
    check(CreateProcess(vdm.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, profile.c_str(),
                        &si, &pi),
          "launch failed");
    if (test && !AssignProcessToJobObject(job, pi.hProcess))
    {
        TerminateProcess(pi.hProcess, 1);
        throw runtime_error("job isolation");
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    auto start = GetTickCount64();
    int next = 500, peak = 0;
    size_t action = 0;
    int releaseAt = -1;
    LPARAM heldPosition = 0;
    bool reported = false;
    while (WaitForSingleObject(pi.hProcess, 20) == WAIT_TIMEOUT)
    {
        int ms = int(GetTickCount64() - start);
        if (ms >= (test ? seconds * 1000 : 15000))
            break;
        Search s{pi.dwProcessId};
        EnumDesktopWindows(GetThreadDesktop(GetCurrentThreadId()), match, LPARAM(&s));
        if (!s.hwnd)
            continue;
        if (!dos)
            sizeClient(s.hwnd);
        else
        {
            RECT r{};
            GetClientRect(s.hwnd, &r);
            if (r.right != 640 || r.bottom != 480)
                continue;
        }
        if (!test)
            return 0;
        if (!reported)
        {
            RECT r{};
            GetClientRect(s.hwnd, &r);
            cout << "{\"width\":" << r.right << ",\"height\":" << r.bottom << "}" << endl;
            reported = true;
        }
        if (ms >= next)
        {
            peak = max(peak, frame(s.hwnd, ms, argv[4]));
            next += samplePeriod;
            if (next <= ms)
                next = ms + samplePeriod;
        }
        if (releaseAt >= 0 && ms >= releaseAt)
        {
            check(PostMessage(s.hwnd, WM_LBUTTONUP, 0, heldPosition), "release dispatch");
            releaseAt = -1;
        }
        if (releaseAt < 0 && action < clicks.size() && ms >= clicks[action].t)
        {
            auto c = clicks[action++];
            auto xy = MAKELPARAM(c.x, c.y);
            check(PostMessage(s.hwnd, WM_MOUSEMOVE, 0, xy) && PostMessage(s.hwnd, WM_LBUTTONDOWN, MK_LBUTTON, xy),
                  "click dispatch");
            if (c.hold)
            {
                releaseAt = ms + c.hold;
                heldPosition = xy;
            }
            else
                check(PostMessage(s.hwnd, WM_LBUTTONUP, 0, xy), "release dispatch");
            cout << "{\"ms\":" << ms << ",\"posted\":[" << c.x << "," << c.y << "]}" << endl;
        }
    }
    check(test, "game window missing");
    check(WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT, "early exit");
    CloseHandle(job);
    check(WaitForSingleObject(pi.hProcess, 5000) == WAIT_OBJECT_0, "child shutdown timeout");
    CloseHandle(pi.hProcess);
    check(peak > 8 && action == clicks.size() && releaseAt < 0, "no usable frame or missed input");
    return 0;
}
catch (const exception &e)
{
    cerr << e.what() << endl;
    return 1;
}
