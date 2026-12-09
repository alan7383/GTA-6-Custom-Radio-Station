// smtc_logic.hpp  --  pure-C++20 SMTC session selection, mixer matching, and launch path logic.
#pragma once

#include <string>
#include <vector>

namespace fm {

enum class SmtcTarget : int { None = 0, Spotify = 1, KittyTune = 2 };

struct LaunchEnv {
    std::wstring local_app_data;
    std::wstring program_files;
    std::wstring registry_open_cmd;
};

std::wstring smtc_lower(std::wstring s);
bool is_kittytune_aumid(const std::wstring& aumid);
bool is_spotify_aumid(const std::wstring& aumid);
bool is_browser_aumid(const std::wstring& aumid);
std::vector<std::wstring> mixer_names(const std::wstring& aumid);
int pick_smtc_session_index(SmtcTarget target, const std::string& spotify_player,
                            const std::vector<std::wstring>& aumids);
std::wstring extract_exe_from_shell_command(const std::wstring& cmd);
std::vector<std::wstring> kittytune_exe_candidates(const LaunchEnv& env);

} // namespace fm
