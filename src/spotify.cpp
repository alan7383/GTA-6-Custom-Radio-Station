// spotify.cpp  --  Spotify and KittyTune through Windows' media controls (SMTC) and the per-app volume mixer.
#include "spotify.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winreg.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <psapi.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fm {
namespace {

using namespace winrt::Windows::Media::Control;

LogFn g_log = nullptr;
bool g_in_helper = false;
SpotifyConfig g_cfg;
std::thread g_thread;
std::atomic<bool> g_quit{false};
std::mutex g_mu;
SpotifyState g_state;
std::deque<std::function<void(GlobalSystemMediaTransportControlsSession&)>> g_cmds;
std::atomic<bool> g_active{false}, g_want_play{false};
std::atomic<int> g_target{static_cast<int>(SmtcTarget::None)};
std::atomic<float> g_volume{1.0f};
std::atomic<int> g_seek_ms{0};

#define L(...) do { if (g_log) g_log(__VA_ARGS__); } while (0)

std::string narrow(const std::wstring& w)
{
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring widen(const std::string& s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

std::wstring process_exe_name(DWORD pid)
{
    if (!pid) return {};
    wchar_t path[MAX_PATH] = {};
    if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        DWORD n = MAX_PATH;
        if (!QueryFullProcessImageNameW(h, 0, path, &n)) path[0] = L'\0';
        CloseHandle(h);
    }
    std::wstring exe = smtc_lower(path);
    const size_t slash = exe.find_last_of(L'\\');
    if (slash != std::wstring::npos) exe = exe.substr(slash + 1);
    return exe;
}

bool is_kittytune_host_exe(const std::wstring& exe)
{
    return is_kittytune_process_name(exe) || exe == L"java.exe" || exe == L"javaw.exe";
}

// KittyTune's WinRtSmtc creates a hidden STATIC window titled "KittyTune" in the audio-owning process.
DWORD find_kittytune_smtc_pid()
{
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"STATIC", L"KittyTune")) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid && is_kittytune_host_exe(process_exe_name(pid))) {
            return pid;
        }
    }
    return 0;
}

bool is_kittytune_running()
{
    if (find_kittytune_smtc_pid() != 0) return true;
    HWND main_w = nullptr;
    while ((main_w = FindWindowExW(nullptr, main_w, nullptr, L"KittyTune")) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(main_w, &pid);
        if (pid && is_kittytune_host_exe(process_exe_name(pid))) {
            return true;
        }
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (is_kittytune_process_name(pe.szExeFile)) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

bool minimize_kittytune_if_stole_focus(DWORD game_pid, DWORD kt_pid)
{
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD fg_pid = 0;
    GetWindowThreadProcessId(fg, &fg_pid);
    if (!fg_pid || fg_pid == game_pid || fg_pid == GetCurrentProcessId()) return false;
    const bool matches_pid = kt_pid != 0 && fg_pid == kt_pid;
    const bool matches_exe = is_kittytune_process_name(process_exe_name(fg_pid));
    if (!matches_pid && !matches_exe) return false;
    ShowWindowAsync(fg, SW_MINIMIZE);
    L("kittytune: minimized KittyTune window to keep game focus");
    return true;
}

bool is_regular_file(const std::wstring& path)
{
    if (path.empty()) return false;
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring read_env_var(const wchar_t* name)
{
    const DWORD need = GetEnvironmentVariableW(name, nullptr, 0);
    if (need == 0) return {};
    std::wstring val(need, L'\0');
    const DWORD got = GetEnvironmentVariableW(name, val.data(), need);
    if (got == 0 || got >= need) return {};
    val.resize(got);
    return val;
}

std::wstring read_kittytune_protocol_command()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\kittytune\\shell\\open\\command", 0, KEY_QUERY_VALUE,
                      &key) != ERROR_SUCCESS) {
        return {};
    }
    DWORD type = 0;
    DWORD bytes = 0;
    LSTATUS st = RegQueryValueExW(key, nullptr, nullptr, &type, nullptr, &bytes);
    if (st != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || bytes < sizeof(wchar_t)) {
        RegCloseKey(key);
        return {};
    }
    std::wstring buf(bytes / sizeof(wchar_t) + 1, L'\0');
    st = RegQueryValueExW(key, nullptr, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &bytes);
    RegCloseKey(key);
    if (st != ERROR_SUCCESS) return {};
    const size_t nul = buf.find(L'\0');
    if (nul != std::wstring::npos) buf.resize(nul);
    if (type == REG_EXPAND_SZ && !buf.empty()) {
        const DWORD exp_need = ExpandEnvironmentStringsW(buf.c_str(), nullptr, 0);
        if (exp_need > 0) {
            std::wstring expanded(exp_need, L'\0');
            const DWORD exp_got = ExpandEnvironmentStringsW(buf.c_str(), expanded.data(), exp_need);
            if (exp_got > 0 && exp_got <= exp_need) {
                const size_t enul = expanded.find(L'\0');
                if (enul != std::wstring::npos) expanded.resize(enul);
                buf = std::move(expanded);
            }
        }
    }
    return buf;
}

bool launch_kittytune()
{
    LaunchEnv env;
    env.custom_exe_path = widen(g_cfg.kittytune_path);
    env.registry_open_cmd = read_kittytune_protocol_command();
    env.local_app_data = read_env_var(L"LOCALAPPDATA");
    env.program_files = read_env_var(L"ProgramFiles");
    for (const std::wstring& path : kittytune_exe_candidates(env)) {
        if (!is_regular_file(path)) continue;
        const INT_PTR rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWMINNOACTIVE));
        if (rc > 32) {
            L("kittytune: starting %s", narrow(path).c_str());
            return true;
        }
    }

    const std::wstring proto_exe = extract_exe_from_shell_command(env.registry_open_cmd);
    if (!proto_exe.empty() && is_regular_file(proto_exe)) {
        const INT_PTR rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", L"kittytune://", nullptr, nullptr, SW_SHOWMINNOACTIVE));
        if (rc > 32) {
            L("kittytune: starting KittyTune via kittytune://");
            return true;
        }
    }

    L("kittytune: KittyTune not found (checked kittytune_path, kittytune://, and standard install paths)");
    return false;
}

// Sets (or, with restore, puts back) the volume of the player's audio sessions.
void set_mixer_volume(const std::vector<std::wstring>& names, DWORD target_pid, float v)
{
    if (target_pid == 0 && names.empty()) return;
    IMMDeviceEnumerator* en = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&en))))
        return;
    IMMDevice* dev = nullptr;
    if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev))) {
        IAudioSessionManager2* mgr = nullptr;
        if (SUCCEEDED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&mgr)))) {
            IAudioSessionEnumerator* list = nullptr;
            if (SUCCEEDED(mgr->GetSessionEnumerator(&list))) {
                int count = 0;
                list->GetCount(&count);
                for (int i = 0; i < count; ++i) {
                    IAudioSessionControl* ctl = nullptr;
                    if (FAILED(list->GetSession(i, &ctl))) continue;
                    IAudioSessionControl2* ctl2 = nullptr;
                    if (SUCCEEDED(ctl->QueryInterface(__uuidof(IAudioSessionControl2), reinterpret_cast<void**>(&ctl2)))) {
                        DWORD pid = 0;
                        ctl2->GetProcessId(&pid);
                        bool match = false;
                        if (target_pid != 0) {
                            match = (pid == target_pid);
                        } else {
                            const std::wstring exe = process_exe_name(pid);
                            match = !exe.empty() && std::find(names.begin(), names.end(), exe) != names.end();
                        }
                        if (match) {
                            ISimpleAudioVolume* vol = nullptr;
                            if (SUCCEEDED(ctl->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&vol)))) {
                                vol->SetMasterVolume(std::clamp(v, 0.0f, 1.0f), nullptr);
                                vol->Release();
                            }
                        }
                        ctl2->Release();
                    }
                    ctl->Release();
                }
                list->Release();
            }
            mgr->Release();
        }
        dev->Release();
    }
    en->Release();
}

// Picks the SMTC session for the requested target using pure-C++ resolution rules.
GlobalSystemMediaTransportControlsSession pick(GlobalSystemMediaTransportControlsSessionManager const& mgr,
                                               SmtcTarget target)
{
    if (target == SmtcTarget::None) return GlobalSystemMediaTransportControlsSession{nullptr};
    std::vector<GlobalSystemMediaTransportControlsSession> sessions;
    std::vector<std::wstring> aumids;
    for (auto const& s : mgr.GetSessions()) {
        sessions.push_back(s);
        aumids.push_back(std::wstring{s.SourceAppUserModelId()});
    }
    const int idx = pick_smtc_session_index(target, g_cfg.player, aumids);
    if (idx < 0 || idx >= static_cast<int>(sessions.size())) {
        return GlobalSystemMediaTransportControlsSession{nullptr};
    }
    return sessions[static_cast<size_t>(idx)];
}

bool start_helper();

void run(DWORD game_pid)
{
    GlobalSystemMediaTransportControlsSessionManager mgr{nullptr};
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
    } catch (winrt::hresult_error const& e) {
        L("smtc: Windows media controls unavailable in this process (0x%08X)", (unsigned)e.code().value);
    } catch (...) {
        L("smtc: Windows media controls unavailable in this process");
    }
    if (!mgr && g_in_helper) {
        // Error 0x80070422 = a Windows service this needs is disabled: list the disabled services.
        if (SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE)) {
            DWORD need = 0, count = 0, resume = 0;
            EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32 | SERVICE_USER_SERVICE, SERVICE_STATE_ALL, nullptr, 0,
                                  &need, &count, &resume, nullptr);
            std::vector<BYTE> buf(need + 4096);
            resume = 0;
            if (EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32 | SERVICE_USER_SERVICE, SERVICE_STATE_ALL,
                                      buf.data(), (DWORD)buf.size(), &need, &count, &resume, nullptr)) {
                auto* e = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
                std::string off;
                for (DWORD i = 0; i < count; ++i) {
                    SC_HANDLE sv = OpenServiceW(scm, e[i].lpServiceName, SERVICE_QUERY_CONFIG);
                    if (!sv) continue;
                    DWORD n2 = 0;
                    QueryServiceConfigW(sv, nullptr, 0, &n2);
                    std::vector<BYTE> cb(n2 + 16);
                    auto* qc = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(cb.data());
                    if (QueryServiceConfigW(sv, qc, (DWORD)cb.size(), &n2) && qc->dwStartType == SERVICE_DISABLED) {
                        std::string n = narrow(e[i].lpServiceName);
                        if (off.size() + n.size() > 150) { L("smtc: disabled services: %s", off.c_str()); off.clear(); }
                        off += (off.empty() ? "" : ", ") + n;
                    }
                    CloseServiceHandle(sv);
                }
                if (!off.empty()) L("smtc: disabled services: %s", off.c_str());
            }
            CloseServiceHandle(scm);
        }
    }
    if (!mgr) {
        // The game runner blocks them here: run the controller in a small helper process instead.
        if (!g_in_helper && start_helper()) return;
        L("smtc: Windows media controls aren't available, so Spotify/KittyTune can't be controlled");
        return;
    }
    std::wstring last_key, last_aumid, prev_aumid;
    DWORD prev_pid = 0;
    unsigned song_id = 0;
    bool launched_spotify = false, launched_kittytune = false, logged_none = false;
    bool auto_launch_focus_handled = false;
    ULONGLONG auto_launch_ms = 0, first_smtc_after_launch_ms = 0;
    ULONGLONG play_activate_ms = 0, last_play_retry_ms = 0;
    float applied_vol = -1.f;
    int last_play = -1;
    ULONGLONG next_poll = 0;
    SmtcTarget prev_target = SmtcTarget::None;
    GlobalSystemMediaTransportControlsSession prev_session{nullptr};

    while (!g_quit) {
        Sleep(50);
        const bool active = g_active.load();
        const SmtcTarget cur_target = active ? static_cast<SmtcTarget>(g_target.load()) : SmtcTarget::None;

        if (cur_target != prev_target) {
            if (prev_session) {
                try { prev_session.TryPauseAsync().get(); } catch (...) {}
                if (prev_pid != 0 || !prev_aumid.empty()) {
                    set_mixer_volume(mixer_names(prev_aumid), prev_pid, 1.0f);
                }
            }
            if (prev_target == SmtcTarget::KittyTune && cur_target != SmtcTarget::KittyTune) {
                launched_kittytune = false;
                auto_launch_ms = 0;
                first_smtc_after_launch_ms = 0;
                auto_launch_focus_handled = false;
            }
            if (prev_target == SmtcTarget::Spotify && cur_target != SmtcTarget::Spotify) {
                launched_spotify = false;
            }
            prev_session = nullptr;
            prev_aumid.clear();
            prev_pid = 0;
            last_aumid.clear();
            last_key.clear();
            applied_vol = -1.f;
            last_play = -1;
            play_activate_ms = 0;
            last_play_retry_ms = 0;
            logged_none = false;
            next_poll = 0;
            {
                std::lock_guard<std::mutex> lk(g_mu);
                g_state = SpotifyState{};
                g_state.state_target = cur_target;
                g_cmds.clear();
            }
            g_seek_ms.store(0);
            prev_target = cur_target;
        }

        if (cur_target == SmtcTarget::None) continue;

        GlobalSystemMediaTransportControlsSession s{nullptr};
        try { s = pick(mgr, cur_target); } catch (...) {}

        if (!s) {
            if (prev_session) {
                if (prev_pid != 0 || !prev_aumid.empty()) {
                    set_mixer_volume(mixer_names(prev_aumid), prev_pid, 1.0f);
                }
                prev_session = nullptr;
                prev_aumid.clear();
                prev_pid = 0;
                last_aumid.clear();
                applied_vol = -1.f;
                last_play = -1;
                play_activate_ms = 0;
                last_play_retry_ms = 0;
            }
            const bool kt_running = cur_target == SmtcTarget::KittyTune && is_kittytune_running();
            if (!logged_none) {
                logged_none = true;
                if (cur_target == SmtcTarget::KittyTune) {
                    L(kt_running ? "kittytune: KittyTune is running, waiting for an active track"
                                 : "kittytune: KittyTune is not running or has no active media session");
                } else {
                    L("spotify: no Spotify player is open (start the Spotify app, or play something in the web player)");
                }
            }
            if (cur_target == SmtcTarget::KittyTune) {
                if (g_cfg.kittytune_launch && !launched_kittytune && !kt_running) {
                    launched_kittytune = true;
                    if (launch_kittytune()) {
                        auto_launch_ms = GetTickCount64();
                        first_smtc_after_launch_ms = 0;
                        auto_launch_focus_handled = false;
                    }
                }
            } else if (cur_target == SmtcTarget::Spotify) {
                if (g_cfg.launch && !launched_spotify && g_cfg.player != "browser") {
                    launched_spotify = true;
                    ShellExecuteW(nullptr, L"open", L"spotify:", nullptr, nullptr, SW_SHOWMINNOACTIVE);
                    L("spotify: starting the Spotify app");
                }
            }
            std::lock_guard<std::mutex> lk(g_mu);
            g_state = SpotifyState{};
            g_state.player_running = kt_running;
            g_state.state_target = cur_target;
            g_cmds.clear();
            continue;
        }
        logged_none = false;
        const std::wstring aumid{s.SourceAppUserModelId()};
        const DWORD target_pid = (cur_target == SmtcTarget::KittyTune) ? find_kittytune_smtc_pid() : 0;
        if (cur_target == SmtcTarget::KittyTune && g_cfg.kittytune_keep_focus && !auto_launch_focus_handled &&
            auto_launch_ms != 0) {
            const ULONGLONG now = GetTickCount64();
            if (!first_smtc_after_launch_ms) first_smtc_after_launch_ms = now;
            if (now - auto_launch_ms <= 15000ull && now - first_smtc_after_launch_ms <= 2000ull) {
                if (minimize_kittytune_if_stole_focus(game_pid, target_pid)) {
                    auto_launch_focus_handled = true;
                }
            } else {
                auto_launch_focus_handled = true;
            }
        }
        if (aumid != last_aumid || target_pid != prev_pid) {
            if (prev_session && (prev_pid != 0 || !prev_aumid.empty()) && prev_aumid != aumid) {
                try { prev_session.TryPauseAsync().get(); } catch (...) {}
                set_mixer_volume(mixer_names(prev_aumid), prev_pid, 1.0f);
            }
            last_aumid = aumid;
            L("%s: using the player '%s'",
              cur_target == SmtcTarget::KittyTune ? "kittytune" : "spotify",
              narrow(aumid).c_str());
            applied_vol = -1.f;
            if (aumid != prev_aumid) {
                last_play = -1;
                play_activate_ms = 0;
                last_play_retry_ms = 0;
            }
            next_poll = 0;
        }
        prev_session = s;
        prev_aumid = aumid;
        prev_pid = target_pid;
        const auto names = mixer_names(aumid);

        try {
            // Commands from the game (next, previous, shuffle).
            std::deque<std::function<void(GlobalSystemMediaTransportControlsSession&)>> cmds;
            {
                std::lock_guard<std::mutex> lk(g_mu);
                cmds.swap(g_cmds);
            }
            for (auto& c : cmds) c(s);
            // Play / pause with the game, the car and the radio.
            const int want = g_want_play ? 1 : 0;
            if (want != last_play) {
                last_play = want;
                if (want) {
                    play_activate_ms = GetTickCount64();
                    last_play_retry_ms = 0;
                    s.TryPlayAsync().get();
                } else {
                    play_activate_ms = 0;
                    last_play_retry_ms = 0;
                    s.TryPauseAsync().get();
                }
            }
            // Scrubbing (respects playback rate so speed effects stay in sync).
            if (const int ms = g_seek_ms.exchange(0)) {
                const auto tl = s.GetTimelineProperties();
                const auto pb = s.GetPlaybackInfo();
                if (tl) {
                    const bool pb_playing = pb && pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                    double rate = 1.0;
                    if (pb) {
                        if (auto pr = pb.PlaybackRate()) rate = pr.Value();
                    }
                    double elapsed_s = 0.0;
                    if (pb_playing && tl.LastUpdatedTime().time_since_epoch().count() > 0) {
                        const auto now_tp = winrt::clock::now();
                        if (now_tp > tl.LastUpdatedTime()) {
                            elapsed_s = std::chrono::duration<double>(now_tp - tl.LastUpdatedTime()).count();
                        }
                    }
                    const double start_s = std::chrono::duration<double>(tl.StartTime()).count();
                    const double end_s = std::chrono::duration<double>(tl.EndTime()).count();
                    const double base_s = std::chrono::duration<double>(tl.Position()).count();
                    const double cur_rel_s = compute_smtc_position_s(base_s, start_s, end_s, elapsed_s, rate, pb_playing);
                    const double target_abs_s = start_s + cur_rel_s + (ms / 1000.0);
                    if (end_s > start_s && target_abs_s >= end_s) {
                        s.TrySkipNextAsync().get();
                    } else {
                        const double clamped_s = std::max(start_s, target_abs_s);
                        const int64_t ticks = static_cast<int64_t>(std::llround(clamped_s * 10000000.0));
                        if (!s.TryChangePlaybackPositionAsync(ticks).get()) {
                            L("%s: this player doesn't allow scrubbing",
                              cur_target == SmtcTarget::KittyTune ? "kittytune" : "spotify");
                        }
                    }
                }
            }
            // Volume (Custom's volume and the distance fade when you're out of the car).
            const float v = g_volume.load();
            if (std::fabs(v - applied_vol) > 0.004f) {
                applied_vol = v;
                set_mixer_volume(names, target_pid, v);
            }

            // Song info and progress for the wheel (a few times a second).
            if (GetTickCount64() >= next_poll) {
                const ULONGLONG now_ms = GetTickCount64();
                next_poll = now_ms + 200;
                const auto props = s.TryGetMediaPropertiesAsync().get();
                const auto tl = s.GetTimelineProperties();
                const auto pb = s.GetPlaybackInfo();
                const bool playing = pb && pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                if (should_retry_smtc_play(want == 1, playing, now_ms, play_activate_ms, last_play_retry_ms)) {
                    last_play_retry_ms = now_ms;
                    s.TryPlayAsync().get();
                }
                double rate = 1.0;
                if (pb) {
                    if (auto pr = pb.PlaybackRate()) rate = pr.Value();
                }
                double elapsed_s = 0.0;
                if (tl && playing && tl.LastUpdatedTime().time_since_epoch().count() > 0) {
                    const auto now_tp = winrt::clock::now();
                    if (now_tp > tl.LastUpdatedTime()) {
                        elapsed_s = std::chrono::duration<double>(now_tp - tl.LastUpdatedTime()).count();
                    }
                }
                const std::wstring title = props ? std::wstring{props.Title()} : std::wstring{};
                const std::wstring artist = props ? std::wstring{props.Artist()} : std::wstring{};
                const std::wstring album = props ? std::wstring{props.AlbumTitle()} : std::wstring{};
                if (title + L"\n" + artist + L"\n" + album != last_key) {
                    last_key = title + L"\n" + artist + L"\n" + album;
                    ++song_id;
                }
                const double start_s = tl ? std::chrono::duration<double>(tl.StartTime()).count() : 0.0;
                const double end_s = tl ? std::chrono::duration<double>(tl.EndTime()).count() : 0.0;
                const double base_s = tl ? std::chrono::duration<double>(tl.Position()).count() : 0.0;
                const double len_s = std::max(0.0, end_s - start_s);
                const double pos_s = compute_smtc_position_s(base_s, start_s, end_s, elapsed_s, rate, playing);
                std::lock_guard<std::mutex> lk(g_mu);
                g_state.found = true;
                g_state.player_running = true;
                g_state.playing = playing;
                g_state.state_target = cur_target;
                g_state.title = narrow(title);
                g_state.artist = narrow(artist);
                g_state.album = narrow(album);
                g_state.len_s = len_s;
                g_state.pos_s = pos_s;
                g_state.song_id = song_id;
            }
        } catch (...) {
            // The player closed or is busy; try again next round.
        }
    }
    if (prev_session) {
        try { prev_session.TryPauseAsync().get(); } catch (...) {}
        if (prev_pid != 0 || !prev_aumid.empty()) {
            set_mixer_volume(mixer_names(prev_aumid), prev_pid, 1.0f);
        }
    }
}

void queue(std::function<void(GlobalSystemMediaTransportControlsSession&)> f)
{
    std::lock_guard<std::mutex> lk(g_mu);
    g_cmds.push_back(std::move(f));
}

// ---- helper process (rundll32 "<this .asi>",SpotifyHelper <game pid>) ----------------------
// Shared memory: the game writes the wishes and commands, the helper writes the player state.
enum : LONG { kCmdNext = 1, kCmdPrev = 2, kCmdShuffleOn = 3, kCmdShuffleOff = 4 };
struct Shared {
    volatile LONG active, target, want_play, seek_ms;
    volatile float volume;
    volatile LONG cmd_w, cmd_r;
    LONG cmds[16];
    volatile LONG state_seq;          // odd while the helper writes the state
    LONG found, player_running, playing;
    volatile LONG state_target;
    unsigned song_id;
    double pos_s, len_s;
    char title[256], artist[256], album[256];
    LONG kittytune_keep_focus;
    wchar_t kittytune_path[520];
    volatile LONG log_w;
    char log[16][200];
    volatile ULONGLONG helper_ms;     // helper heartbeat
};
Shared* g_shm = nullptr;
HANDLE g_map = nullptr;
std::thread g_pump;
LONG g_log_r = 0;

std::wstring shm_name(DWORD pid) { return L"Local\\GTA6CustomRadio_Spotify_" + std::to_wstring(pid); }

bool map_shared(DWORD pid, bool create)
{
    g_map = create ? CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), shm_name(pid).c_str())
                   : OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, shm_name(pid).c_str());
    if (!g_map) return false;
    Shared* shm = static_cast<Shared*>(MapViewOfFile(g_map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
    if (!shm) {
        CloseHandle(g_map);
        g_map = nullptr;
        return false;
    }
    if (create) {
        memset(shm, 0, sizeof(Shared));
        shm->target = static_cast<LONG>(g_target.load());
        shm->volume = g_volume.load();
        shm->want_play = g_want_play.load() ? 1 : 0;
        shm->active = g_active.load() ? 1 : 0;
        shm->kittytune_keep_focus = g_cfg.kittytune_keep_focus ? 1 : 0;
        const std::wstring wpath = widen(g_cfg.kittytune_path);
        wcsncpy(shm->kittytune_path, wpath.c_str(), 519);
        shm->kittytune_path[519] = L'\0';
        MemoryBarrier();
    }
    g_shm = shm;
    return true;
}

bool start_helper()
{
    if (!map_shared(GetCurrentProcessId(), true)) return false;
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&start_helper), &self);
    wchar_t path[MAX_PATH * 2] = {}, sys[MAX_PATH] = {};
    GetModuleFileNameW(self, path, MAX_PATH * 2);
    GetSystemDirectoryW(sys, MAX_PATH);
    std::string player_clean = g_cfg.player;
    player_clean.erase(std::remove_if(player_clean.begin(), player_clean.end(),
                                      [](unsigned char ch) { return ch <= ' '; }),
                       player_clean.end());
    const std::wstring player_arg = player_clean.empty()
        ? L"auto"
        : std::wstring(player_clean.begin(), player_clean.end());
    std::wstring cmd = L"\"" + std::wstring(sys) + L"\\rundll32.exe\" \"" + path + L"\",SpotifyHelper " +
                       std::to_wstring(GetCurrentProcessId()) + L" " + player_arg +
                       L" " + (g_cfg.launch ? L"1" : L"0") +
                       L" " + (g_cfg.kittytune_launch ? L"1" : L"0");
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        L("smtc: could not start the helper (%lu)", GetLastError());
        Shared* shm = g_shm;
        g_shm = nullptr;
        if (shm) UnmapViewOfFile(shm);
        if (g_map) { CloseHandle(g_map); g_map = nullptr; }
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    L("smtc: controlling SMTC players through a helper process");
    // Pump: pass the helper's log lines on to radio.log.
    g_pump = std::thread([] {
        while (!g_quit) {
            Sleep(100);
            while (g_log_r < g_shm->log_w) {
                char line[201];
                memcpy(line, g_shm->log[g_log_r % 16], 200);
                line[200] = 0;
                ++g_log_r;
                L("%s", line);
            }
        }
    });
    return true;
}

void helper_log(const char* fmt, ...)
{
    if (!g_shm) return;
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    const LONG i = g_shm->log_w;
    memcpy(g_shm->log[i % 16], buf, sizeof buf);
    InterlockedIncrement(&g_shm->log_w);
}

} // namespace

void spotify_start(LogFn log, const SpotifyConfig& cfg)
{
    if (g_thread.joinable()) return;
    g_log = log;
    g_cfg = cfg;
    g_quit = false;
    g_thread = std::thread([] { run(GetCurrentProcessId()); });
}

void spotify_stop()
{
    g_active.store(false);
    g_target.store(static_cast<int>(SmtcTarget::None));
    if (g_shm) {
        InterlockedExchange(&g_shm->target, 0);
        InterlockedExchange(&g_shm->active, 0);
        Sleep(150);   // the helper pauses active player and restores its volume
    }
    g_quit = true;
    if (g_pump.joinable()) g_pump.join();
    if (g_thread.joinable()) g_thread.join();
    if (g_shm) {
        UnmapViewOfFile(g_shm);
        g_shm = nullptr;
    }
    if (g_map) {
        CloseHandle(g_map);
        g_map = nullptr;
    }
}

namespace {
void push_cmd(LONG c)
{
    const LONG w = g_shm->cmd_w;
    g_shm->cmds[w % 16] = c;
    InterlockedIncrement(&g_shm->cmd_w);
}
} // namespace

void spotify_set_target(SmtcTarget target)
{
    const LONG val = static_cast<LONG>(target);
    g_target.store(static_cast<int>(target));
    if (g_shm) InterlockedExchange(&g_shm->target, val);
}
void spotify_set_active(bool a)
{
    g_active.store(a);
    if (g_shm) InterlockedExchange(&g_shm->active, a ? 1 : 0);
}
void spotify_set_playing(bool p)
{
    g_want_play.store(p);
    if (g_shm) InterlockedExchange(&g_shm->want_play, p ? 1 : 0);
}
void spotify_next() { if (g_shm) push_cmd(kCmdNext); else queue([](auto& s) { s.TrySkipNextAsync().get(); }); }
void spotify_prev() { if (g_shm) push_cmd(kCmdPrev); else queue([](auto& s) { s.TrySkipPreviousAsync().get(); }); }
void spotify_seek_by(int ms) { if (g_shm) InterlockedExchangeAdd(&g_shm->seek_ms, ms); else g_seek_ms += ms; }
void spotify_set_shuffle(bool on)
{
    if (g_shm) push_cmd(on ? kCmdShuffleOn : kCmdShuffleOff);
    else queue([on](auto& s) { s.TryChangeShuffleActiveAsync(on).get(); });
}
void spotify_set_volume(float v)
{
    g_volume.store(v);
    if (g_shm) g_shm->volume = v;
}

SpotifyState spotify_state()
{
    const int want_target = g_target.load();
    if (!g_active.load() || want_target == static_cast<int>(SmtcTarget::None)) {
        return SpotifyState{};
    }
    if (g_shm) {
        SpotifyState st;
        bool ok = false;
        for (int tries = 0; tries < 4; ++tries) {
            const LONG a = g_shm->state_seq;
            if (a & 1) { Sleep(0); continue; }
            std::atomic_thread_fence(std::memory_order_acquire);
            st.found = g_shm->found != 0;
            st.player_running = g_shm->player_running != 0;
            st.playing = g_shm->playing != 0;
            st.state_target = static_cast<SmtcTarget>(g_shm->state_target);
            st.song_id = g_shm->song_id;
            st.pos_s = g_shm->pos_s;
            st.len_s = g_shm->len_s;
            st.title.assign(g_shm->title, strnlen(g_shm->title, 255));
            st.artist.assign(g_shm->artist, strnlen(g_shm->artist, 255));
            st.album.assign(g_shm->album, strnlen(g_shm->album, 255));
            std::atomic_thread_fence(std::memory_order_acquire);
            if (g_shm->state_seq == a) { ok = true; break; }
        }
        if (!ok || static_cast<int>(st.state_target) != want_target) {
            return SpotifyState{};
        }
        return st;
    }
    std::lock_guard<std::mutex> lk(g_mu);
    if (static_cast<int>(g_state.state_target) != want_target) {
        return SpotifyState{};
    }
    return g_state;
}

} // namespace fm

// Entry point of the helper process: rundll32 "<plugin>.asi",SpotifyHelper <game pid> <player> <spotify_launch> <kittytune_launch>.
// It runs the same controller and mirrors everything through the shared memory; it ends with the game.
extern "C" __declspec(dllexport) void CALLBACK SpotifyHelperW(HWND, HINSTANCE, LPWSTR args, int)
{
    using namespace fm;
    const DWORD pid = wcstoul(args, nullptr, 10);
    HANDLE game = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!game || !map_shared(pid, false)) {
        if (game) CloseHandle(game);
        return;
    }
    g_in_helper = true;
    g_log = &helper_log;
    // Arguments: <game pid> <player: auto|app|browser> <spotify_launch: 0|1> <kittytune_launch: 0|1>
    wchar_t player[16] = L"auto";
    int launch = 1;
    int kt_launch = 1;
    swscanf(args, L"%*lu %15ls %d %d", player, &launch, &kt_launch);
    g_cfg.player = narrow(player);
    g_cfg.launch = launch != 0;
    g_cfg.kittytune_launch = kt_launch != 0;
    g_cfg.kittytune_keep_focus = g_shm->kittytune_keep_focus != 0;
    g_shm->kittytune_path[519] = L'\0';
    g_cfg.kittytune_path = narrow(g_shm->kittytune_path);
    g_quit = false;
    std::thread worker([pid] { run(pid); });
    LONG cmd_r = 0;
    while (WaitForSingleObject(game, 30) == WAIT_TIMEOUT) {
        g_shm->helper_ms = GetTickCount64();
        const LONG tgt = g_shm->target;
        g_target.store(static_cast<int>(tgt));
        g_active.store(g_shm->active != 0);
        g_want_play.store(g_shm->want_play != 0);
        g_volume.store(g_shm->volume);
        if (const LONG ms = InterlockedExchange(&g_shm->seek_ms, 0)) g_seek_ms += ms;
        while (cmd_r < g_shm->cmd_w) {
            const LONG c = g_shm->cmds[cmd_r % 16];
            ++cmd_r;
            if (c == kCmdNext) queue([](auto& s) { s.TrySkipNextAsync().get(); });
            else if (c == kCmdPrev) queue([](auto& s) { s.TrySkipPreviousAsync().get(); });
            else if (c == kCmdShuffleOn || c == kCmdShuffleOff) {
                const bool on = c == kCmdShuffleOn;
                queue([on](auto& s) { s.TryChangeShuffleActiveAsync(on).get(); });
            }
        }
        SpotifyState st;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            st = g_state;
        }
        InterlockedIncrement(&g_shm->state_seq);
        g_shm->found = st.found ? 1 : 0;
        g_shm->player_running = st.player_running ? 1 : 0;
        g_shm->playing = st.playing ? 1 : 0;
        g_shm->state_target = static_cast<LONG>(st.state_target);
        g_shm->song_id = st.song_id;
        g_shm->pos_s = st.pos_s;
        g_shm->len_s = st.len_s;
        strncpy(g_shm->title, st.title.c_str(), 255);
        g_shm->title[255] = 0;
        strncpy(g_shm->artist, st.artist.c_str(), 255);
        g_shm->artist[255] = 0;
        strncpy(g_shm->album, st.album.c_str(), 255);
        g_shm->album[255] = 0;
        InterlockedIncrement(&g_shm->state_seq);
    }
    g_target.store(static_cast<int>(SmtcTarget::None));
    g_active.store(false);   // pause active player and give it its volume back on the way out
    Sleep(400);
    g_quit = true;
    worker.join();
    if (g_shm) {
        UnmapViewOfFile(g_shm);
        g_shm = nullptr;
    }
    if (g_map) {
        CloseHandle(g_map);
        g_map = nullptr;
    }
    CloseHandle(game);
}

namespace fm {

} // namespace fm
