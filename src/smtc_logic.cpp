// smtc_logic.cpp  --  pure-C++20 SMTC session selection, mixer matching, and launch path logic.
#include "smtc_logic.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace fm {
namespace {

std::wstring trim_ws(std::wstring s)
{
    const size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return {};
    const size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::wstring join_win_path(std::wstring base, const std::wstring& rel)
{
    base = trim_ws(std::move(base));
    if (base.empty()) return {};
    while (!base.empty() && (base.back() == L'\\' || base.back() == L'/')) {
        base.pop_back();
    }
    if (base.empty()) return {};
    return base + L"\\" + rel;
}

} // namespace

std::wstring smtc_lower(std::wstring s)
{
    for (auto& c : s) {
        if (c >= L'A' && c <= L'Z') {
            c = static_cast<wchar_t>(c + (L'a' - L'A'));
        }
    }
    return s;
}

bool is_kittytune_aumid(const std::wstring& aumid)
{
    return smtc_lower(aumid) == L"kittytune.kittytune";
}

bool is_kittytune_process_name(const std::wstring& exe_name)
{
    std::wstring base = smtc_lower(trim_ws(exe_name));
    const size_t slash = base.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        base = base.substr(slash + 1);
    }
    return base == L"kittytune.exe";
}

bool is_spotify_aumid(const std::wstring& aumid)
{
    return smtc_lower(aumid).find(L"spotify") != std::wstring::npos;
}

bool is_browser_aumid(const std::wstring& aumid)
{
    const std::wstring a = smtc_lower(aumid);
    for (const wchar_t* b : {L"chrome", L"msedge", L"firefox", L"opera", L"brave", L"vivaldi", L"308046b0af4a39cb"}) {
        if (a.find(b) != std::wstring::npos) return true;
    }
    return false;
}

std::vector<std::wstring> mixer_names(const std::wstring& aumid)
{
    const std::wstring a = smtc_lower(aumid);
    if (a == L"kittytune.kittytune") return {L"kittytune.exe", L"java.exe", L"javaw.exe"};
    if (a.find(L"spotify") != std::wstring::npos) return {L"spotify.exe"};
    if (a.find(L"msedge") != std::wstring::npos) return {L"msedge.exe"};
    if (a.find(L"firefox") != std::wstring::npos || a.find(L"308046b0af4a39cb") != std::wstring::npos) {
        return {L"firefox.exe"};
    }
    if (a.find(L"opera") != std::wstring::npos) return {L"opera.exe"};
    if (a.find(L"brave") != std::wstring::npos) return {L"brave.exe"};
    if (a.find(L"vivaldi") != std::wstring::npos) return {L"vivaldi.exe"};
    return {L"chrome.exe"};
}

int pick_smtc_session_index(SmtcTarget target, const std::string& spotify_player,
                            const std::vector<std::wstring>& aumids)
{
    if (target == SmtcTarget::None) return -1;
    if (target == SmtcTarget::KittyTune) {
        for (size_t i = 0; i < aumids.size(); ++i) {
            if (is_kittytune_aumid(aumids[i])) return static_cast<int>(i);
        }
        return -1;
    }

    int app = -1;
    int browser = -1;
    for (size_t i = 0; i < aumids.size(); ++i) {
        if (app == -1 && is_spotify_aumid(aumids[i])) {
            app = static_cast<int>(i);
        } else if (browser == -1 && is_browser_aumid(aumids[i])) {
            browser = static_cast<int>(i);
        }
    }
    if (spotify_player == "app") return app;
    if (spotify_player == "browser") return browser;
    return app != -1 ? app : browser;
}

std::wstring extract_exe_from_shell_command(const std::wstring& cmd)
{
    const std::wstring s = trim_ws(cmd);
    if (s.empty()) return {};

    if (s.front() == L'"') {
        const size_t close = s.find(L'"', 1);
        if (close == std::wstring::npos) return {};
        return trim_ws(s.substr(1, close - 1));
    }

    const std::wstring lower = smtc_lower(s);
    size_t search_pos = 0;
    while (true) {
        const size_t idx = lower.find(L".exe", search_pos);
        if (idx == std::wstring::npos) break;
        const size_t end = idx + 4;
        if (idx > 0 && s[idx - 1] != L'\\' && s[idx - 1] != L'/' &&
            (end == s.size() || s[end] == L' ' || s[end] == L'\t')) {
            return trim_ws(s.substr(0, end));
        }
        search_pos = idx + 1;
    }

    const size_t sp = s.find_first_of(L" \t");
    return sp == std::wstring::npos ? s : s.substr(0, sp);
}

std::vector<std::wstring> kittytune_exe_candidates(const LaunchEnv& env)
{
    std::vector<std::wstring> out;
    std::unordered_set<std::wstring> seen;

    auto add = [&](std::wstring candidate) {
        candidate = trim_ws(std::move(candidate));
        if (candidate.empty()) return;
        const std::wstring key = smtc_lower(candidate);
        if (seen.insert(key).second) {
            out.push_back(std::move(candidate));
        }
    };

    add(env.custom_exe_path);
    add(extract_exe_from_shell_command(env.registry_open_cmd));
    add(join_win_path(env.local_app_data, L"KittyTune\\KittyTune.exe"));
    add(join_win_path(env.local_app_data, L"Programs\\KittyTune\\KittyTune.exe"));
    add(join_win_path(env.program_files, L"KittyTune\\KittyTune.exe"));
    add(join_win_path(env.local_app_data, L"Programs\\KittyTune\\kittytune\\KittyTune.exe"));

    return out;
}

double compute_smtc_position_s(double base_pos_s, double start_s, double end_s, double elapsed_since_update_s,
                               double playback_rate, bool is_playing)
{
    double pos_s = base_pos_s;
    if (is_playing && elapsed_since_update_s > 0.0 && std::isfinite(elapsed_since_update_s)) {
        const double rate = (playback_rate > 0.0 && std::isfinite(playback_rate)) ? playback_rate : 1.0;
        pos_s += elapsed_since_update_s * rate;
    }
    double rel_s = std::max(0.0, pos_s - start_s);
    const double len_s = std::max(0.0, end_s - start_s);
    if (len_s > 0.0) {
        rel_s = std::min(rel_s, len_s);
    }
    return rel_s;
}

std::string sanitize_gta_text(std::string s)
{
    for (char& ch : s) {
        if (ch == '~') ch = '-';
    }
    return s;
}

bool should_retry_smtc_play(bool want_play, bool is_playing, unsigned long long now_ms,
                            unsigned long long activate_ms, unsigned long long last_retry_ms)
{
    if (!want_play || is_playing || activate_ms == 0 || now_ms < activate_ms) {
        return false;
    }
    // Retry briefly during the first 6 s after activation/source switch while streams (e.g. HLS/Widevine) buffer.
    if (now_ms - activate_ms > 6000ull || now_ms - activate_ms < 1500ull) {
        return false;
    }
    return last_retry_ms == 0 || (now_ms >= last_retry_ms && now_ms - last_retry_ms >= 1500ull);
}

} // namespace fm
