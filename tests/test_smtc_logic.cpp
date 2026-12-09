#include "smtc_logic.hpp"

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

} // namespace

int main()
{
    test_aumid_matchers();
    test_mixer_names();
    test_pick_smtc_session_index();
    test_extract_exe_from_shell_command();
    test_kittytune_exe_candidates();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed in test_smtc_logic\n";
        return 1;
    }
    std::cout << "test_smtc_logic: all checks passed\n";
    return 0;
}
