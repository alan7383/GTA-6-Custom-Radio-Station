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

void launch_kittytune()
{
    LaunchEnv env;
    env.registry_open_cmd = read_kittytune_protocol_command();
    const std::wstring proto_exe = extract_exe_from_shell_command(env.registry_open_cmd);
    if (!proto_exe.empty() && is_regular_file(proto_exe)) {
        const INT_PTR rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", L"kittytune://", nullptr, nullptr, SW_SHOWMINNOACTIVE));
        if (rc > 32) {
            L("kittytune: starting KittyTune via kittytune://");
            return;
        }
    }

    env.local_app_data = read_env_var(L"LOCALAPPDATA");
    env.program_files = read_env_var(L"ProgramFiles");
    for (const std::wstring& path : kittytune_exe_candidates(env)) {
        if (!is_regular_file(path)) continue;
        const INT_PTR rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWMINNOACTIVE));
        if (rc > 32) {
            L("kittytune: starting %s", narrow(path).c_str());
            return;
        }
    }

    L("kittytune: KittyTune not found (checked kittytune:// and standard install paths)");
}

// Sets (or, with restore, puts back) the volume of the player's audio sessions.
void set_mixer_volume(const std::vector<std::wstring>& names, float v)
{
    if (names.empty()) return;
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
                        wchar_t path[MAX_PATH] = {};
                        if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                            DWORD n = MAX_PATH;
                            QueryFullProcessImageNameW(h, 0, path, &n);
                            CloseHandle(h);
                        }
                        std::wstring exe = smtc_lower(path);
                        const size_t slash = exe.find_last_of(L'\\');
                        if (slash != std::wstring::npos) exe = exe.substr(slash + 1);
                        if (!exe.empty() && std::find(names.begin(), names.end(), exe) != names.end()) {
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

void run()
{
    GlobalSystemMediaTransportControlsSessionManager mgr{nullptr};
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
    } catch (winrt::hresult_error const& e) {
        L("spotify: Windows media controls unavailable in this process (0x%08X)", (unsigned)e.code().value);
    } catch (...) {
        L("spotify: Windows media controls unavailable in this process");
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
                        if (off.size() + n.size() > 150) { L("spotify: disabled services: %s", off.c_str()); off.clear(); }
                        off += (off.empty() ? "" : ", ") + n;
                    }
                    CloseServiceHandle(sv);
                }
                if (!off.empty()) L("spotify: disabled services: %s", off.c_str());
            }
            CloseServiceHandle(scm);
        }
    }
    if (!mgr) {
        // The game runner blocks them here: run the controller in a small helper process instead.
        if (!g_in_helper && start_helper()) return;
        L("spotify: Windows media controls aren't available, so Spotify/KittyTune can't be controlled");
        return;
    }
    std::wstring last_key, last_aumid, prev_aumid;
    unsigned song_id = 0;
    bool launched_spotify = false, launched_kittytune = false, logged_none = false;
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
                if (!prev_aumid.empty()) set_mixer_volume(mixer_names(prev_aumid), 1.0f);
            }
            prev_session = nullptr;
            prev_aumid.clear();
            last_aumid.clear();
            last_key.clear();
            applied_vol = -1.f;
            last_play = -1;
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
                if (!prev_aumid.empty()) set_mixer_volume(mixer_names(prev_aumid), 1.0f);
                prev_session = nullptr;
                prev_aumid.clear();
                last_aumid.clear();
                applied_vol = -1.f;
                last_play = -1;
            }
            if (!logged_none) {
                logged_none = true;
                if (cur_target == SmtcTarget::KittyTune) {
                    L("kittytune: KittyTune is not running or has no active media session");
                } else {
                    L("spotify: no Spotify player is open (start the Spotify app, or play something in the web player)");
                }
            }
            if (cur_target == SmtcTarget::KittyTune) {
                if (g_cfg.kittytune_launch && !launched_kittytune) {
                    launched_kittytune = true;
                    launch_kittytune();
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
            g_state.state_target = cur_target;
            g_cmds.clear();
            continue;
        }
        logged_none = false;
        const std::wstring aumid{s.SourceAppUserModelId()};
        if (aumid != last_aumid) {
            if (prev_session && !prev_aumid.empty() && prev_aumid != aumid) {
                try { prev_session.TryPauseAsync().get(); } catch (...) {}
                set_mixer_volume(mixer_names(prev_aumid), 1.0f);
            }
            last_aumid = aumid;
            L("%s: using the player '%s'",
              cur_target == SmtcTarget::KittyTune ? "kittytune" : "spotify",
              narrow(aumid).c_str());
            applied_vol = -1.f;
            last_play = -1;
            next_poll = 0;
        }
        prev_session = s;
        prev_aumid = aumid;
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
                if (want) s.TryPlayAsync().get(); else s.TryPauseAsync().get();
            }
            // Scrubbing.
            if (const int ms = g_seek_ms.exchange(0)) {
                const auto tl = s.GetTimelineProperties();
                const auto pb = s.GetPlaybackInfo();
                if (tl) {
                    auto pos = tl.Position();
                    if (pb && pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing &&
                        tl.LastUpdatedTime().time_since_epoch().count() > 0) {
                        pos += winrt::clock::now() - tl.LastUpdatedTime();
                    }
                    auto target = pos + std::chrono::milliseconds(ms);
                    if (target < tl.StartTime()) target = tl.StartTime();
                    if (tl.EndTime() > tl.StartTime() && target >= tl.EndTime()) {
                        s.TrySkipNextAsync().get();
                    } else if (!s.TryChangePlaybackPositionAsync(target.count()).get()) {
                        L("%s: this player doesn't allow scrubbing",
                          cur_target == SmtcTarget::KittyTune ? "kittytune" : "spotify");
                    }
                }
            }
            // Volume (Custom's volume and the distance fade when you're out of the car).
            const float v = g_volume.load();
            if (std::fabs(v - applied_vol) > 0.004f) {
                applied_vol = v;
                set_mixer_volume(names, v);
            }

            // Song info and progress for the wheel (a few times a second).
            if (GetTickCount64() >= next_poll) {
                next_poll = GetTickCount64() + 200;
                const auto props = s.TryGetMediaPropertiesAsync().get();
                const auto tl = s.GetTimelineProperties();
                const auto pb = s.GetPlaybackInfo();
                const bool playing = pb && pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                auto pos = tl ? tl.Position() : winrt::Windows::Foundation::TimeSpan{};
                if (tl && playing && tl.LastUpdatedTime().time_since_epoch().count() > 0) {
                    pos += winrt::clock::now() - tl.LastUpdatedTime();
                }
                const std::wstring title = props ? std::wstring{props.Title()} : std::wstring{};
                const std::wstring artist = props ? std::wstring{props.Artist()} : std::wstring{};
                if (title + L"\n" + artist != last_key) { last_key = title + L"\n" + artist; ++song_id; }
                const double len_s = tl ? std::max(0.0, std::chrono::duration<double>(tl.EndTime() - tl.StartTime()).count()) : 0.0;
                double pos_s = tl ? std::max(0.0, std::chrono::duration<double>(pos - tl.StartTime()).count()) : 0.0;
                if (len_s > 0.0) pos_s = std::min(pos_s, len_s);
                std::lock_guard<std::mutex> lk(g_mu);
                g_state.found = true;
                g_state.playing = playing;
                g_state.state_target = cur_target;
                g_state.title = narrow(title);
                g_state.artist = narrow(artist);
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
        if (!prev_aumid.empty()) set_mixer_volume(mixer_names(prev_aumid), 1.0f);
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
    LONG found, playing;
    volatile LONG state_target;
    unsigned song_id;
    double pos_s, len_s;
    char title[256], artist[256];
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
        L("spotify: could not start the helper (%lu)", GetLastError());
        Shared* shm = g_shm;
        g_shm = nullptr;
        if (shm) UnmapViewOfFile(shm);
        if (g_map) { CloseHandle(g_map); g_map = nullptr; }
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    L("spotify: controlling SMTC players through a helper process");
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
    g_thread = std::thread(run);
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
            st.playing = g_shm->playing != 0;
            st.state_target = static_cast<SmtcTarget>(g_shm->state_target);
            st.song_id = g_shm->song_id;
            st.pos_s = g_shm->pos_s;
            st.len_s = g_shm->len_s;
            st.title.assign(g_shm->title, strnlen(g_shm->title, 255));
            st.artist.assign(g_shm->artist, strnlen(g_shm->artist, 255));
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
    g_quit = false;
    std::thread worker(run);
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
        g_shm->playing = st.playing ? 1 : 0;
        g_shm->state_target = static_cast<LONG>(st.state_target);
        g_shm->song_id = st.song_id;
        g_shm->pos_s = st.pos_s;
        g_shm->len_s = st.len_s;
        strncpy(g_shm->title, st.title.c_str(), 255);
        g_shm->title[255] = 0;
        strncpy(g_shm->artist, st.artist.c_str(), 255);
        g_shm->artist[255] = 0;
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
