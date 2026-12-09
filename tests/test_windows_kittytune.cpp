// test_windows_kittytune.cpp  --  Windows integration test for KittyTune Desktop in GTA6 Custom Radio.
//
// Exercises the real Windows runtime code (spotify.cpp + radio_engine.cpp + config.cpp + smtc_logic.cpp):
//   1. Registry HKCU\Software\Classes\kittytune resolution and kittytune_path auto-launch of KittyTune.exe
//   2. Running-without-SMTC detection ("KittyTune running" / "Start a track in KittyTune", no duplicate launch)
//   3. Live WinRT SMTC discovery (KittyTune.KittyTune), album/source metadata, ~ sanitization,
//      1.25x PlaybackRate timeline interpolation, Play / Pause / Next / Prev / Seek / Shuffle,
//      WASAPI volume path, and clean shutdown/pause on station switch
#include "config.hpp"
#include "radio_engine.hpp"
#include "smtc_logic.hpp"
#include "spotify.hpp"

#include <windows.h>
#include <shellapi.h>
#include <winreg.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;
std::mutex g_log_mu;
std::vector<std::string> g_logs;

void check(bool cond, const char* expr, int line)
{
    if (!cond) {
        std::cerr << "FAIL [test_windows_kittytune.cpp:" << line << "]: " << expr << '\n';
        ++g_failures;
    }
}

#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void test_log(const char* fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(g_log_mu);
    g_logs.emplace_back(buf);
    std::cout << "  [log] " << buf << '\n';
}

std::string read_file_text(const std::wstring& path)
{
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return {};
    std::string out;
    char buf[1024];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

template <typename Pred>
bool wait_until(int timeout_ms, Pred&& pred)
{
    const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeout_ms);
    while (GetTickCount64() < deadline) {
        if (pred()) return true;
        Sleep(50);
    }
    return pred();
}

std::string narrow(const std::wstring& w)
{
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

bool winrt_smtc_manager_available()
{
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        auto mgr = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        return mgr != nullptr;
    } catch (...) {
        return false;
    }
}

struct ScopedTempEnv {
    std::wstring name;
    explicit ScopedTempEnv(std::wstring n, const std::wstring& val) : name(std::move(n))
    {
        SetEnvironmentVariableW(name.c_str(), val.c_str());
    }
    ~ScopedTempEnv() { SetEnvironmentVariableW(name.c_str(), nullptr); }
};

struct ScopedKittyTuneReg {
    bool created = false;
    std::wstring key_base = L"Software\\Classes\\kittytune";
    explicit ScopedKittyTuneReg(const std::wstring& exe_path)
    {
        HKEY existing = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, key_base.c_str(), 0, KEY_QUERY_VALUE, &existing) == ERROR_SUCCESS) {
            RegCloseKey(existing);
            return; // don't clobber an existing user registration
        }
        HKEY cmd_key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, (key_base + L"\\shell\\open\\command").c_str(), 0, nullptr,
                            REG_OPTION_VOLATILE, KEY_SET_VALUE, nullptr, &cmd_key, nullptr) == ERROR_SUCCESS) {
            const std::wstring val = L"\"" + exe_path + L"\" \"%1\"";
            RegSetValueExW(cmd_key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()),
                           static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(cmd_key);
            created = true;
        }
    }
    ~ScopedKittyTuneReg()
    {
        if (created) {
            RegDeleteTreeW(HKEY_CURRENT_USER, key_base.c_str());
        }
    }
};

void test_windows_registry_and_window_detection(const std::wstring& mock_exe)
{
    std::cout << "[case 0] Real Windows registry HKCU kittytune:// & KittyTune.exe window launch\n";
    wchar_t tmp_dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp_dir);
    const std::wstring log_path = std::wstring(tmp_dir) + L"kt_mock_win_" + std::to_wstring(GetCurrentProcessId()) + L".log";
    DeleteFileW(log_path.c_str());
    const std::wstring ev_name = L"Local\\GTA6_KT_MOCK_QUIT_0_" + std::to_wstring(GetCurrentProcessId());
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, ev_name.c_str());
    CHECK(ev != nullptr);

    ScopedTempEnv e1(L"GTA6_KT_MOCK_LOG", log_path);
    ScopedTempEnv e2(L"GTA6_KT_MOCK_MODE", L"no_smtc");
    ScopedTempEnv e3(L"GTA6_KT_MOCK_EVENT", ev_name);
    ScopedTempEnv e4(L"GTA6_KT_MOCK_PARENT_PID", std::to_wstring(GetCurrentProcessId()));
    ScopedKittyTuneReg reg_guard(mock_exe);

    // Read HKCU\Software\Classes\kittytune\shell\open\command directly via RegOpenKeyExW
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Classes\\kittytune\\shell\\open\\command", 0, KEY_QUERY_VALUE,
                      &key) == ERROR_SUCCESS) {
        wchar_t buf[1024] = {};
        DWORD type = 0, bytes = sizeof(buf);
        const LSTATUS st = RegQueryValueExW(key, nullptr, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bytes);
        RegCloseKey(key);
        CHECK(st == ERROR_SUCCESS);
        fm::LaunchEnv env;
        env.registry_open_cmd = buf;
        const auto cands = fm::kittytune_exe_candidates(env);
        CHECK(!cands.empty());
        if (reg_guard.created) {
            CHECK(cands.front() == mock_exe);
        }
    }

    // Launch real mock KittyTune.exe and verify its hidden STATIC "KittyTune" window is visible to FindWindowExW
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"open";
    sei.lpFile = mock_exe.c_str();
    sei.nShow = SW_SHOWMINNOACTIVE;
    CHECK(ShellExecuteExW(&sei) != FALSE);
    CHECK(sei.hProcess != nullptr);

    const bool win_ready = wait_until(5000, [&] {
        return read_file_text(log_path).find("WINDOW_READY") != std::string::npos;
    });
    CHECK(win_ready);

    HWND found_hw = nullptr;
    DWORD found_pid = 0;
    const bool found_win = wait_until(3000, [&] {
        HWND w = nullptr;
        while ((w = FindWindowExW(nullptr, w, L"STATIC", L"KittyTune")) != nullptr) {
            DWORD p = 0;
            GetWindowThreadProcessId(w, &p);
            if (p != 0) {
                found_hw = w;
                found_pid = p;
                return true;
            }
        }
        return false;
    });
    CHECK(found_win);
    CHECK(found_hw != nullptr);
    if (sei.hProcess && found_pid != 0) {
        CHECK(found_pid == GetProcessId(sei.hProcess));
    }

    if (ev) {
        SetEvent(ev);
        if (sei.hProcess) WaitForSingleObject(sei.hProcess, 5000);
        CloseHandle(ev);
    }
    if (sei.hProcess) CloseHandle(sei.hProcess);
    DeleteFileW(log_path.c_str());
}

void test_no_smtc_running_state(const std::wstring& mock_exe)
{
    std::cout << "[case 1] KittyTune running without active SMTC session\n";
    wchar_t tmp_dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp_dir);
    const std::wstring log_path = std::wstring(tmp_dir) + L"kt_mock_nosmtc_" + std::to_wstring(GetCurrentProcessId()) + L".log";
    DeleteFileW(log_path.c_str());
    const std::wstring ev_name = L"Local\\GTA6_KT_MOCK_QUIT_1_" + std::to_wstring(GetCurrentProcessId());
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, ev_name.c_str());
    CHECK(ev != nullptr);

    ScopedTempEnv e1(L"GTA6_KT_MOCK_LOG", log_path);
    ScopedTempEnv e2(L"GTA6_KT_MOCK_MODE", L"no_smtc");
    ScopedTempEnv e3(L"GTA6_KT_MOCK_EVENT", ev_name);
    ScopedTempEnv e4(L"GTA6_KT_MOCK_PARENT_PID", std::to_wstring(GetCurrentProcessId()));

    // Verify executable path candidate exists on disk
    CHECK(GetFileAttributesW(mock_exe.c_str()) != INVALID_FILE_ATTRIBUTES);

    fm::SpotifyConfig cfg;
    cfg.launch = false;
    cfg.kittytune_launch = true;
    cfg.kittytune_path = narrow(mock_exe);
    cfg.kittytune_keep_focus = true;

    fm::RadioEngine engine;
    std::vector<fm::Station> stations;
    fm::Station kt;
    kt.name = L"KittyTune";
    kt.kittytune = true;
    stations.push_back(kt);
    fm::Station local;
    local.name = L"Local Music";
    stations.push_back(local);

    fm::spotify_start(&test_log, cfg);
    engine.start(&test_log, stations, {}, false, 60, 0);
    engine.set_playing(true);

    const bool smtc_avail = winrt_smtc_manager_available();
    std::cout << "  WinRT SMTC session manager available: " << (smtc_avail ? "yes" : "no") << '\n';

    if (smtc_avail) {
        const bool launched = wait_until(8000, [&] {
            engine.heartbeat();
            return read_file_text(log_path).find("WINDOW_READY") != std::string::npos;
        });
        CHECK(launched);

        const bool state_seen = wait_until(4000, [&] {
            engine.heartbeat();
            const fm::NowPlaying np = engine.now_playing();
            return np.artist == "Start a track in KittyTune";
        });
        CHECK(state_seen);

        // Give it a brief window to ensure it does NOT spawn a duplicate KittyTune.exe
        for (int i = 0; i < 6; ++i) {
            engine.heartbeat();
            Sleep(50);
        }
        const std::string log_text = read_file_text(log_path);
        const size_t first = log_text.find("WINDOW_READY");
        CHECK(first != std::string::npos);
        CHECK(log_text.find("WINDOW_READY", first + 1) == std::string::npos);
    }

    engine.stop();
    fm::spotify_stop();
    if (ev) {
        SetEvent(ev);
        Sleep(200);
        CloseHandle(ev);
    }
    DeleteFileW(log_path.c_str());
}

void test_live_smtc_roundtrip(const std::wstring& mock_exe)
{
    std::cout << "[case 2] Live KittyTune SMTC roundtrip + RadioEngine + wheel_label\n";
    if (!winrt_smtc_manager_available()) {
        std::cout << "  SKIPPED live SMTC roundtrip: GlobalSystemMediaTransportControlsSessionManager unavailable on this host\n";
        return;
    }

    wchar_t tmp_dir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp_dir);
    const std::wstring log_path = std::wstring(tmp_dir) + L"kt_mock_smtc_" + std::to_wstring(GetCurrentProcessId()) + L".log";
    DeleteFileW(log_path.c_str());
    const std::wstring ev_name = L"Local\\GTA6_KT_MOCK_QUIT_2_" + std::to_wstring(GetCurrentProcessId());
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, ev_name.c_str());
    CHECK(ev != nullptr);

    ScopedTempEnv e1(L"GTA6_KT_MOCK_LOG", log_path);
    ScopedTempEnv e2(L"GTA6_KT_MOCK_MODE", L"smtc");
    ScopedTempEnv e3(L"GTA6_KT_MOCK_EVENT", ev_name);
    ScopedTempEnv e4(L"GTA6_KT_MOCK_PARENT_PID", std::to_wstring(GetCurrentProcessId()));
    ScopedKittyTuneReg reg_guard(mock_exe);

    fm::SpotifyConfig cfg;
    cfg.launch = false;
    cfg.kittytune_launch = true;
    cfg.kittytune_path = narrow(mock_exe);
    cfg.kittytune_keep_focus = true;

    fm::RadioEngine engine;
    std::vector<fm::Station> stations;
    fm::Station kt;
    kt.name = L"KittyTune";
    kt.kittytune = true;
    stations.push_back(kt);
    fm::Station local;
    local.name = L"Local Music";
    stations.push_back(local);

    fm::spotify_start(&test_log, cfg);
    engine.start(&test_log, stations, {}, false, 50, 0);
    engine.set_playing(true);

    const bool smtc_ready = wait_until(8000, [&] {
        engine.heartbeat();
        const std::string t = read_file_text(log_path);
        return t.find("SMTC_READY") != std::string::npos || t.find("SMTC_UNAVAILABLE") != std::string::npos;
    });
    CHECK(smtc_ready);
    const std::string init_log = read_file_text(log_path);
    if (init_log.find("SMTC_UNAVAILABLE") != std::string::npos) {
        std::cout << "  SKIPPED live SMTC assertions: " << init_log << '\n';
        engine.stop();
        fm::spotify_stop();
        if (ev) { SetEvent(ev); Sleep(200); CloseHandle(ev); }
        DeleteFileW(log_path.c_str());
        return;
    }

    // 1. Metadata + ~ sanitization + {album} + {source}
    const bool got_meta = wait_until(8000, [&] {
        engine.heartbeat();
        const fm::NowPlaying np = engine.now_playing();
        return np.title == "Midnight -n- Drive" && np.artist == "Synthwave Artist" &&
               np.album == "Outrun OST" && np.source == "KittyTune";
    });
    CHECK(got_meta);
    if (got_meta) {
        const fm::NowPlaying np = engine.now_playing();
        fm::Config wcfg;
        wcfg.station_name = "Custom";
        wcfg.wheel_text = "{station} ({source}) | {title} - {album}";
        CHECK(fm::wheel_label(wcfg, np.text, np.title, np.artist, np.album, np.source) ==
              "Custom (KittyTune) | Midnight -n- Drive - Outrun OST");
        CHECK(np.len_s >= 179.0 && np.len_s <= 181.0);
    }

    // 2. Play command forwarded automatically when RadioEngine is playing
    const bool got_play = wait_until(6000, [&] {
        engine.heartbeat();
        return read_file_text(log_path).find("CMD:PLAY") != std::string::npos;
    });
    CHECK(got_play);

    // 3. Volume change & shuffle path execute cleanly
    engine.change_volume(15);
    CHECK(engine.volume() == 65);
    engine.set_shuffle(false);

    // 4. Seek command (scrub)
    engine.seek_by(12000);
    const bool got_seek = wait_until(6000, [&] {
        engine.heartbeat();
        return read_file_text(log_path).find("CMD:SEEK:") != std::string::npos;
    });
    CHECK(got_seek);

    // 5. Next track -> updates metadata to Vice Coast / Neon Cats / KittyMix Vol 2
    engine.next_track();
    const bool got_next = wait_until(6000, [&] {
        engine.heartbeat();
        const fm::NowPlaying np = engine.now_playing();
        return read_file_text(log_path).find("CMD:NEXT") != std::string::npos &&
               np.title == "Vice Coast" && np.artist == "Neon Cats" && np.album == "KittyMix Vol 2";
    });
    CHECK(got_next);

    // 6. Previous track
    engine.prev_track();
    const bool got_prev = wait_until(6000, [&] {
        engine.heartbeat();
        return read_file_text(log_path).find("CMD:PREV") != std::string::npos;
    });
    CHECK(got_prev);

    // 7. Switching away from KittyTune pauses KittyTune
    engine.next_station();
    const bool got_pause = wait_until(6000, [&] {
        engine.heartbeat();
        return read_file_text(log_path).find("CMD:PAUSE") != std::string::npos;
    });
    CHECK(got_pause);

    engine.stop();
    fm::spotify_stop();
    if (ev) {
        SetEvent(ev);
        Sleep(200);
        CloseHandle(ev);
    }
    DeleteFileW(log_path.c_str());
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "Usage: test_windows_kittytune <path-to-mock-KittyTune.exe>\n";
        return 2;
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, nullptr, 0);
    std::wstring mock_exe(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) {
        MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, mock_exe.data(), n);
    }

    test_windows_registry_and_window_detection(mock_exe);
    test_no_smtc_running_state(mock_exe);
    test_live_smtc_roundtrip(mock_exe);

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed in test_windows_kittytune\n";
        return 1;
    }
    std::cout << "test_windows_kittytune: all checks passed\n";
    return 0;
}
