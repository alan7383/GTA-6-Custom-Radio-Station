// mock_kittytune.cpp  --  CI test fixture mimicking KittyTune Desktop on Windows:
//   * Exposes the hidden STATIC window titled "KittyTune" with PKEY_AppUserModel_ID = "KittyTune.KittyTune"
//   * Optionally publishes a live WinRT SMTC session and logs received playback/seek commands
//   * Auto-exits when the quit event fires, parent process exits, or after a 25 s safety timeout
#include <unknwn.h>
#include <windows.h>
#include <propsys.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <systemmediatransportcontrolsinterop.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

namespace {

using namespace winrt::Windows::Media;

// PKEY_AppUserModel_ID: {9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3}, 5
constexpr PROPERTYKEY kAppUserModelIdKey{
    {0x9F4C2855, 0x9F79, 0x4B39, {0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3}},
    5
};

std::mutex g_log_mu;
std::wstring g_log_path;

void write_log(const char* line)
{
    std::lock_guard<std::mutex> lk(g_log_mu);
    if (g_log_path.empty()) return;
    if (FILE* f = _wfopen(g_log_path.c_str(), L"ab")) {
        fprintf(f, "%s\n", line);
        fflush(f);
        fclose(f);
    }
}

std::wstring read_env(const wchar_t* name)
{
    const DWORD need = GetEnvironmentVariableW(name, nullptr, 0);
    if (need == 0) return {};
    std::wstring val(need, L'\0');
    const DWORD got = GetEnvironmentVariableW(name, val.data(), need);
    if (got == 0 || got >= need) return {};
    val.resize(got);
    return val;
}

bool set_window_aumid(HWND hwnd, const wchar_t* aumid)
{
    IPropertyStore* store = nullptr;
    if (FAILED(SHGetPropertyStoreForWindow(hwnd, __uuidof(IPropertyStore), reinterpret_cast<void**>(&store))) || !store) {
        return false;
    }
    PROPVARIANT pv{};
    pv.vt = VT_LPWSTR;
    pv.pwszVal = const_cast<LPWSTR>(aumid);
    const HRESULT hr1 = store->SetValue(kAppUserModelIdKey, pv);
    const HRESULT hr2 = store->Commit();
    store->Release();
    return SUCCEEDED(hr1) && SUCCEEDED(hr2);
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int)
{
    g_log_path = read_env(L"GTA6_KT_MOCK_LOG");
    const std::wstring mode = read_env(L"GTA6_KT_MOCK_MODE");
    const std::wstring quit_ev_name = read_env(L"GTA6_KT_MOCK_EVENT");
    const std::wstring parent_str = read_env(L"GTA6_KT_MOCK_PARENT_PID");
    const DWORD parent_pid = parent_str.empty() ? 0 : wcstoul(parent_str.c_str(), nullptr, 10);

    winrt::init_apartment(winrt::apartment_type::single_threaded);

    HWND hidden = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"KittyTune", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!hidden) {
        write_log("ERROR:CreateWindowExW_failed");
        return 1;
    }

    const bool aumid_ok = set_window_aumid(hidden, L"KittyTune.KittyTune");
    write_log(aumid_ok ? "WINDOW_READY" : "ERROR:AUMID_failed");

    SystemMediaTransportControls smtc{nullptr};
    winrt::event_token btn_tok{}, seek_tok{};
    if (mode != L"no_smtc") {
        try {
            auto interop = winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
            winrt::check_hresult(interop->GetForWindow(
                hidden, winrt::guid_of<SystemMediaTransportControls>(), winrt::put_abi(smtc)));

            smtc.IsEnabled(true);
            smtc.IsPlayEnabled(true);
            smtc.IsPauseEnabled(true);
            smtc.IsStopEnabled(true);
            smtc.IsNextEnabled(true);
            smtc.IsPreviousEnabled(true);
            smtc.PlaybackRate(1.25);
            smtc.PlaybackStatus(MediaPlaybackStatus::Paused);

            auto updater = smtc.DisplayUpdater();
            updater.Type(MediaPlaybackType::Music);
            updater.MusicProperties().Title(L"Midnight ~n~ Drive");
            updater.MusicProperties().Artist(L"Synthwave Artist");
            updater.MusicProperties().AlbumTitle(L"Outrun OST");
            updater.Update();

            SystemMediaTransportControlsTimelineProperties tl;
            tl.StartTime(std::chrono::seconds(0));
            tl.EndTime(std::chrono::seconds(180));
            tl.MinSeekTime(std::chrono::seconds(0));
            tl.MaxSeekTime(std::chrono::seconds(180));
            tl.Position(std::chrono::seconds(30));
            smtc.UpdateTimelineProperties(tl);

            btn_tok = smtc.ButtonPressed(
                [smtc](SystemMediaTransportControls const&, SystemMediaTransportControlsButtonPressedEventArgs const& args) {
                    switch (args.Button()) {
                    case SystemMediaTransportControlsButton::Play:
                        smtc.PlaybackStatus(MediaPlaybackStatus::Playing);
                        write_log("CMD:PLAY");
                        break;
                    case SystemMediaTransportControlsButton::Pause:
                    case SystemMediaTransportControlsButton::Stop:
                        smtc.PlaybackStatus(MediaPlaybackStatus::Paused);
                        write_log("CMD:PAUSE");
                        break;
                    case SystemMediaTransportControlsButton::Next: {
                        auto u = smtc.DisplayUpdater();
                        u.Type(MediaPlaybackType::Music);
                        u.MusicProperties().Title(L"Vice Coast");
                        u.MusicProperties().Artist(L"Neon Cats");
                        u.MusicProperties().AlbumTitle(L"KittyMix Vol 2");
                        u.Update();
                        write_log("CMD:NEXT");
                        break;
                    }
                    case SystemMediaTransportControlsButton::Previous:
                        write_log("CMD:PREV");
                        break;
                    default:
                        break;
                    }
                });

            seek_tok = smtc.PlaybackPositionChangeRequested(
                [smtc](SystemMediaTransportControls const&, PlaybackPositionChangeRequestedEventArgs const& args) {
                    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(args.RequestedPlaybackPosition()).count();
                    SystemMediaTransportControlsTimelineProperties ntl;
                    ntl.StartTime(std::chrono::seconds(0));
                    ntl.EndTime(std::chrono::seconds(180));
                    ntl.MinSeekTime(std::chrono::seconds(0));
                    ntl.MaxSeekTime(std::chrono::seconds(180));
                    ntl.Position(args.RequestedPlaybackPosition());
                    smtc.UpdateTimelineProperties(ntl);
                    char buf[64];
                    snprintf(buf, sizeof buf, "CMD:SEEK:%lld", ms);
                    write_log(buf);
                });

            write_log("SMTC_READY");
        } catch (winrt::hresult_error const& e) {
            char buf[64];
            snprintf(buf, sizeof buf, "SMTC_UNAVAILABLE:0x%08X", static_cast<unsigned>(e.code().value));
            write_log(buf);
        } catch (...) {
            write_log("SMTC_UNAVAILABLE");
        }
    }

    const DWORD main_tid = GetCurrentThreadId();
    HANDLE quit_ev = quit_ev_name.empty() ? nullptr : OpenEventW(SYNCHRONIZE, FALSE, quit_ev_name.c_str());
    HANDLE parent = parent_pid ? OpenProcess(SYNCHRONIZE, FALSE, parent_pid) : nullptr;
    std::thread watchdog([main_tid, quit_ev, parent] {
        HANDLE handles[2]{};
        DWORD cnt = 0;
        if (quit_ev) handles[cnt++] = quit_ev;
        if (parent) handles[cnt++] = parent;
        if (cnt > 0) {
            WaitForMultipleObjects(cnt, handles, FALSE, 25000);
        } else {
            Sleep(25000);
        }
        PostThreadMessageW(main_tid, WM_QUIT, 0, 0);
    });

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    watchdog.join();
    if (quit_ev) CloseHandle(quit_ev);
    if (parent) CloseHandle(parent);
    if (smtc) {
        if (btn_tok.value) smtc.ButtonPressed(btn_tok);
        if (seek_tok.value) smtc.PlaybackPositionChangeRequested(seek_tok);
        smtc.IsEnabled(false);
    }
    DestroyWindow(hidden);
    return 0;
}
