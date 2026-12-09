#include "smtc_logic.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line)
{
    if (!cond) {
        std::cerr << "FAIL [test_smtc_logic.cpp:" << line << "]: " << expr << '\n';
        ++g_failures;
    }
}

#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void test_aumid_matchers()
{
    CHECK(fm::smtc_lower(L"KittyTune.KittyTune") == L"kittytune.kittytune");
    CHECK(fm::smtc_lower(L"AbC123!_") == L"abc123!_");

    CHECK(fm::is_kittytune_aumid(L"KittyTune.KittyTune"));
    CHECK(fm::is_kittytune_aumid(L"kittytune.kittytune"));
    CHECK(fm::is_kittytune_aumid(L"KITTYTUNE.KITTYTUNE"));
    CHECK(!fm::is_kittytune_aumid(L"KittyTune.KittyTune.Extra"));
    CHECK(!fm::is_kittytune_aumid(L"Prefix.KittyTune.KittyTune"));
    CHECK(!fm::is_kittytune_aumid(L"KittyTune"));
    CHECK(!fm::is_kittytune_aumid(L"Spotify.exe"));
    CHECK(!fm::is_kittytune_aumid(L""));

    CHECK(fm::is_kittytune_process_name(L"KittyTune.exe"));
    CHECK(fm::is_kittytune_process_name(L"C:\\Apps\\KittyTune\\kittytune.exe"));
    CHECK(!fm::is_kittytune_process_name(L"java.exe"));
    CHECK(!fm::is_kittytune_process_name(L"Spotify.exe"));

    CHECK(fm::is_spotify_aumid(L"Spotify.exe"));
    CHECK(fm::is_spotify_aumid(L"SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify"));
    CHECK(!fm::is_spotify_aumid(L"KittyTune.KittyTune"));

    CHECK(fm::is_browser_aumid(L"Chrome"));
    CHECK(fm::is_browser_aumid(L"MSEdge"));
    CHECK(fm::is_browser_aumid(L"Firefox-308046B0AF4A39CB"));
    CHECK(fm::is_browser_aumid(L"308046B0AF4A39CB"));
    CHECK(fm::is_browser_aumid(L"OperaStable"));
    CHECK(fm::is_browser_aumid(L"BraveSoftware.Brave"));
    CHECK(fm::is_browser_aumid(L"Vivaldi"));
    CHECK(!fm::is_browser_aumid(L"KittyTune.KittyTune"));
}

void test_mixer_names()
{
    const std::vector<std::wstring> expected_kt{L"kittytune.exe", L"java.exe", L"javaw.exe"};
    CHECK(fm::mixer_names(L"KittyTune.KittyTune") == expected_kt);
    CHECK(fm::mixer_names(L"KITTYTUNE.KITTYTUNE") == expected_kt);

    CHECK(fm::mixer_names(L"Spotify.exe") == std::vector<std::wstring>{L"spotify.exe"});
    CHECK(fm::mixer_names(L"SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify") ==
          std::vector<std::wstring>{L"spotify.exe"});

    CHECK(fm::mixer_names(L"MSEdge") == std::vector<std::wstring>{L"msedge.exe"});
    CHECK(fm::mixer_names(L"Firefox") == std::vector<std::wstring>{L"firefox.exe"});
    CHECK(fm::mixer_names(L"308046B0AF4A39CB") == std::vector<std::wstring>{L"firefox.exe"});
    CHECK(fm::mixer_names(L"Opera") == std::vector<std::wstring>{L"opera.exe"});
    CHECK(fm::mixer_names(L"Brave") == std::vector<std::wstring>{L"brave.exe"});
    CHECK(fm::mixer_names(L"Vivaldi") == std::vector<std::wstring>{L"vivaldi.exe"});
    CHECK(fm::mixer_names(L"Chrome") == std::vector<std::wstring>{L"chrome.exe"});
    CHECK(fm::mixer_names(L"UnknownBrowser") == std::vector<std::wstring>{L"chrome.exe"});
}

void test_pick_smtc_session_index()
{
    const std::vector<std::wstring> mixed{
        L"Spotify.exe",
        L"Chrome",
        L"KittyTune.KittyTune",
    };

    // KittyTune selects KittyTune.KittyTune even when Spotify/Chrome come first
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::KittyTune, "auto", mixed) == 2);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::KittyTune, "app", {L"kittytune.kittytune"}) == 0);

    // KittyTune NEVER falls back to Spotify or Chrome when KittyTune is absent
    const std::vector<std::wstring> no_kt{
        L"Spotify.exe",
        L"Chrome",
        L"KittyTune.KittyTune.Extra",
        L"KittyTune",
    };
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::KittyTune, "auto", no_kt) == -1);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::KittyTune, "auto", {}) == -1);

    // Spotify modes
    const std::vector<std::wstring> browser_then_app{
        L"KittyTune.KittyTune",
        L"Chrome",
        L"Spotify.exe",
    };
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "auto", browser_then_app) == 2);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "app", browser_then_app) == 2);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "browser", browser_then_app) == 1);

    const std::vector<std::wstring> browser_only{L"KittyTune.KittyTune", L"MSEdge"};
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "auto", browser_only) == 1);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "app", browser_only) == -1);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "browser", browser_only) == 1);

    const std::vector<std::wstring> app_only{L"KittyTune.KittyTune", L"Spotify.exe"};
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "browser", app_only) == -1);
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::Spotify, "app", app_only) == 1);

    // None always returns -1
    CHECK(fm::pick_smtc_session_index(fm::SmtcTarget::None, "auto", mixed) == -1);
}

void test_extract_exe_from_shell_command()
{
    CHECK(fm::extract_exe_from_shell_command(L"\"C:\\Apps\\KittyTune\\KittyTune.exe\" \"%1\"") ==
          L"C:\\Apps\\KittyTune\\KittyTune.exe");
    CHECK(fm::extract_exe_from_shell_command(L"  \"C:\\Program Files\\KittyTune\\KittyTune.exe\"  ") ==
          L"C:\\Program Files\\KittyTune\\KittyTune.exe");
    CHECK(fm::extract_exe_from_shell_command(L"C:\\Program Files\\KittyTune\\KittyTune.exe %1") ==
          L"C:\\Program Files\\KittyTune\\KittyTune.exe");
    CHECK(fm::extract_exe_from_shell_command(L"C:\\KittyTune\\KittyTune.exe --minimized") ==
          L"C:\\KittyTune\\KittyTune.exe");
    CHECK(fm::extract_exe_from_shell_command(L"C:\\KittyTune\\KittyTune.exe   ") ==
          L"C:\\KittyTune\\KittyTune.exe");
    CHECK(fm::extract_exe_from_shell_command(L"   ") == L"");
    CHECK(fm::extract_exe_from_shell_command(L"") == L"");
    CHECK(fm::extract_exe_from_shell_command(L"\"C:\\Unclosed\\KittyTune.exe") == L"");
}

void test_kittytune_exe_candidates()
{
    fm::LaunchEnv env;
    env.local_app_data = L"C:\\Users\\Alice\\AppData\\Local\\";
    env.program_files = L"C:\\Program Files\\";
    env.registry_open_cmd = L"\"D:\\Custom\\KittyTune.exe\" \"%1\"";

    const std::vector<std::wstring> got = fm::kittytune_exe_candidates(env);
    const std::vector<std::wstring> expected{
        L"D:\\Custom\\KittyTune.exe",
        L"C:\\Users\\Alice\\AppData\\Local\\KittyTune\\KittyTune.exe",
        L"C:\\Users\\Alice\\AppData\\Local\\Programs\\KittyTune\\KittyTune.exe",
        L"C:\\Program Files\\KittyTune\\KittyTune.exe",
        L"C:\\Users\\Alice\\AppData\\Local\\Programs\\KittyTune\\kittytune\\KittyTune.exe",
    };
    CHECK(got == expected);

    fm::LaunchEnv custom_env = env;
    custom_env.custom_exe_path = L"E:\\Portable\\KittyTune\\KittyTune.exe";
    const std::vector<std::wstring> got_custom = fm::kittytune_exe_candidates(custom_env);
    CHECK(!got_custom.empty() && got_custom.front() == L"E:\\Portable\\KittyTune\\KittyTune.exe");
    CHECK(got_custom.size() == 6);

    // Ensure no double backslashes anywhere
    for (const auto& p : got) {
        CHECK(p.find(L"\\\\") == std::wstring::npos);
    }

    // Case-insensitive deduplication preserving order:
    // registry points to %LOCALAPPDATA%\Programs\KittyTune\KittyTune.exe in lowercase
    fm::LaunchEnv dedup_env;
    dedup_env.local_app_data = L"C:\\Users\\Alice\\AppData\\Local";
    dedup_env.program_files = L"C:\\Program Files";
    dedup_env.registry_open_cmd =
        L"\"c:\\users\\alice\\appdata\\local\\programs\\kittytune\\kittytune.exe\" \"%1\"";
    const std::vector<std::wstring> dedup = fm::kittytune_exe_candidates(dedup_env);
    const std::vector<std::wstring> expected_dedup{
        L"c:\\users\\alice\\appdata\\local\\programs\\kittytune\\kittytune.exe",
        L"C:\\Users\\Alice\\AppData\\Local\\KittyTune\\KittyTune.exe",
        L"C:\\Program Files\\KittyTune\\KittyTune.exe",
        L"C:\\Users\\Alice\\AppData\\Local\\Programs\\KittyTune\\kittytune\\KittyTune.exe",
    };
    CHECK(dedup == expected_dedup);

    // Empty environment handling
    CHECK(fm::kittytune_exe_candidates(fm::LaunchEnv{}).empty());

    fm::LaunchEnv pf_only;
    pf_only.program_files = L"C:\\Program Files";
    CHECK(fm::kittytune_exe_candidates(pf_only) ==
          std::vector<std::wstring>{L"C:\\Program Files\\KittyTune\\KittyTune.exe"});
}

void test_position_sanitize_and_retry()
{
    auto approx = [](double a, double b) { return std::fabs(a - b) < 1e-6; };

    // Paused: does not extrapolate
    CHECK(approx(fm::compute_smtc_position_s(10.0, 0.0, 120.0, 4.0, 1.5, false), 10.0));
    // Playing at 1.0x
    CHECK(approx(fm::compute_smtc_position_s(10.0, 0.0, 120.0, 2.5, 1.0, true), 12.5));
    // Playing with KittyTune speed effect (1.25x Nightcore)
    CHECK(approx(fm::compute_smtc_position_s(10.0, 0.0, 120.0, 2.0, 1.25, true), 12.5));
    // Non-zero StartTime and EndTime clamp
    CHECK(approx(fm::compute_smtc_position_s(15.0, 5.0, 25.0, 10.0, 1.0, true), 20.0));
    CHECK(approx(fm::compute_smtc_position_s(24.0, 5.0, 25.0, 5.0, 1.0, true), 20.0));

    // GTA text sanitization for SoundCloud/SMTC titles containing ~
    CHECK(fm::sanitize_gta_text("Track ~n~ Remix ~r~") == "Track -n- Remix -r-");
    CHECK(fm::sanitize_gta_text("Clean Title") == "Clean Title");

    // Soft play retry during initial HLS/Widevine buffering
    CHECK(!fm::should_retry_smtc_play(true, false, 1000, 500, 0));     // too early (<1.5s)
    CHECK(fm::should_retry_smtc_play(true, false, 2000, 500, 0));      // 1.5s elapsed -> retry
    CHECK(!fm::should_retry_smtc_play(true, false, 2500, 500, 2000));  // cooldown (<1.5s since last)
    CHECK(fm::should_retry_smtc_play(true, false, 3600, 500, 2000));   // cooldown met
    CHECK(!fm::should_retry_smtc_play(true, false, 7000, 500, 3600));  // past 6s window
    CHECK(!fm::should_retry_smtc_play(true, true, 2000, 500, 0));      // already playing
    CHECK(!fm::should_retry_smtc_play(false, false, 2000, 500, 0));    // want_play=false
}

} // namespace

int main()
{
    test_aumid_matchers();
    test_mixer_names();
    test_pick_smtc_session_index();
    test_extract_exe_from_shell_command();
    test_kittytune_exe_candidates();
    test_position_sanitize_and_retry();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed in test_smtc_logic\n";
        return 1;
    }
    std::cout << "test_smtc_logic: all checks passed\n";
    return 0;
}
