// smtc_logic.hpp  --  pure-C++20 SMTC session selection, mixer matching, and launch path logic.
#pragma once

#include <string>
#include <vector>

namespace fm {

enum class SmtcTarget : int { None = 0, Spotify = 1, KittyTune = 2 };

struct LaunchEnv {
    std::wstring custom_exe_path;
    std::wstring local_app_data;
    std::wstring program_files;
    std::wstring registry_open_cmd;
};

std::wstring smtc_lower(std::wstring s);
bool is_kittytune_aumid(const std::wstring& aumid);
bool is_kittytune_process_name(const std::wstring& exe_name);
bool is_spotify_aumid(const std::wstring& aumid);
bool is_browser_aumid(const std::wstring& aumid);
std::vector<std::wstring> mixer_names(const std::wstring& aumid);
int pick_smtc_session_index(SmtcTarget target, const std::string& spotify_player,
                            const std::vector<std::wstring>& aumids);
std::wstring extract_exe_from_shell_command(const std::wstring& cmd);
std::vector<std::wstring> kittytune_exe_candidates(const LaunchEnv& env);
double compute_smtc_position_s(double base_pos_s, double start_s, double end_s, double elapsed_since_update_s,
                               double playback_rate, bool is_playing);
std::string sanitize_gta_text(std::string s);
bool should_retry_smtc_play(bool want_play, bool is_playing, unsigned long long now_ms,
                            unsigned long long activate_ms, unsigned long long last_retry_ms);

} // namespace fm
