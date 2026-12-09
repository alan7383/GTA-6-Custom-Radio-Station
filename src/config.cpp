// config.cpp  --  pure-C++20 configuration parsing, defaults, and wheel label formatting.
#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace fm {
namespace {

void strip_utf8_bom(std::string& s)
{
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
}

template <typename F>
void for_each_line(std::string_view text, F&& fn)
{
    size_t pos = 0;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string_view::npos) e = text.size();
        std::string line(text.substr(pos, e - pos));
        pos = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        fn(line);
    }
}

void replace_all(std::string& s, const std::string& from, const std::string& to)
{
    for (size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size()) {
        s.replace(p, from.size(), to);
    }
}

struct KeyEntry {
    const char* name;
    int vk;
};

constexpr KeyEntry kKeyTable[] = {
    {"PGUP", kVkPrior},     {"PAGEUP", kVkPrior}, {"PGDN", kVkNext},      {"PAGEDOWN", kVkNext},
    {"HOME", kVkHome},      {"END", kVkEnd},      {"PAUSE", kVkPause},    {"INSERT", kVkInsert},
    {"DELETE", kVkDelete},  {"NUMPLUS", kVkAdd},  {"NUMMINUS", kVkSubtract},
    {"[", kVkOem4},         {"]", kVkOem6},       {"-", kVkOemMinus},     {"=", kVkOemPlus},
    {",", kVkOemComma},     {".", kVkOemPeriod},
};

struct PadEntry {
    const char* name;
    uint16_t bit;
};

constexpr PadEntry kPadTable[] = {
    {"RB", kPadRightShoulder}, {"LB", kPadLeftShoulder},
    {"A", kPadA},              {"B", kPadB},            {"X", kPadX},         {"Y", kPadY},
    {"UP", kPadDpadUp},        {"DOWN", kPadDpadDown},  {"LEFT", kPadDpadLeft}, {"RIGHT", kPadDpadRight},
    {"BACK", kPadBack},        {"START", kPadStart},
    {"LS", kPadLeftThumb},     {"RS", kPadRightThumb},
};

} // namespace

const char kDefaultIni[] =
    "; GTA6 Custom Radio - settings\n"
    ";\n"
    "; mode = wheel      adds a Custom station to the radio wheel (the toggle key also works)\n"
    "; mode = hotkey     press the toggle key/button in a vehicle to switch the Custom radio on/off\n"
    "; mode = radio_off  Custom plays whenever the game radio is set to OFF on the radio wheel\n"
    "mode=wheel\n"
    "; wheel mode: name shown on the radio wheel\n"
    "station_name=Custom\n"
    "; 1 = remove the copied station's songs so only your music plays on Custom\n"
    "silence_clone=1\n"
    "; 1 = give Custom its own name via a text hook (0 = safe mode, borrows a hidden station's name)\n"
    "custom_text=1\n"
    "; wheel mode: logo. 0 = default, or 1-22 = use the logo of that station on the wheel\n"
    "; (numbered in the order the game lists its stations; try a few)\n"
    "station_icon=0\n"
    "; silence the car's own radio while Custom is on\n"
    "mute_game_radio=1\n"
    "shuffle=1\n"
    "volume=35\n"
    "pause_when_unfocused=1\n"
    "; wheel mode: 1 = show the song title and artist on the radio wheel's own song lines\n"
    "; (the smaller text under the station name), like the game's stations. Needs custom_text=1.\n"
    "song_lines=1\n"
    "; wheel mode: 1 = also put the song in Custom's name on the wheel (see wheel_text).\n"
    "; Needs custom_text=1.\n"
    "show_song=1\n"
    "; Custom's name on the wheel while a song plays. {station} = station_name,\n"
    "; {title} / {artist} / {album} = track metadata, {song} = Artist - Title, {source} = active music source.\n"
    "; ~n~ = new line. With song_lines=0, try wheel_text=\"{station} | {song}\" or \"{station}~n~{title}~n~{artist}\"\n"
    "wheel_text=\"{station}\"\n"
    "; longest title / artist / song on the wheel, in characters (0 = no limit)\n"
    "song_max_chars=40\n"
    ";\n"
    "; Keyboard: F1-F12, PGUP, PGDN, HOME, END, INSERT, DELETE, PAUSE, NUMPLUS, NUMMINUS,\n"
    "; a letter/digit, [ ] - = , or a hex virtual-key code like 0x77. Leave empty to disable.\n"
    "key_toggle=F8\n"
    "key_pause=PAUSE\n"
    "key_next_track=END\n"
    "key_prev_track=HOME\n"
    "key_vol_up=]\n"
    "key_vol_down=[\n"
    ";\n"
    "; Controller (XInput): RB LB A B X Y UP DOWN LEFT RIGHT BACK START LS RS joined with +\n"
    "; (toggle is only needed in hotkey mode, e.g. pad_toggle=LB+B)\n"
    "pad_toggle=\n"
    "pad_pause=RB+X\n"
    "pad_next_track=RB+A\n"
    "pad_prev_track=RB+B\n"
    "; volume / shuffle on the controller (empty = not bound), e.g. LB+RIGHT\n"
    "pad_vol_up=\n"
    "pad_vol_down=\n"
    "pad_shuffle=\n"
    "; scrubbing: hold pad_scrub_hold, then RT = forward, LT = back.\n"
    "; half press = 1-second steps, full press = scrub_step_seconds steps\n"
    "pad_scrub_hold=LEFT\n"
    "scrub_step_seconds=5\n"
    "; keyboard scrubbing (held keys repeat), e.g. key_scrub_fwd=0x27 for the right arrow\n"
    "key_scrub_fwd=\n"
    "key_scrub_back=\n"
    "key_shuffle=\n"
    ";\n"
    "; progress bar under the song title/artist while the radio wheel is open, with the\n"
    "; position on the left and the song length on the right. Position/size are fractions of\n"
    "; the game window (0.5 = middle); bar_text = height of the times.\n"
    "song_bar=1\n"
    "bar_x=0.4490\n"
    "bar_y=0.2800\n"
    "bar_width=0.0940\n"
    "bar_height=0.0042\n"
    "bar_text=0.0190\n"
    "; RRGGBB or RRGGBBAA\n"
    "bar_color=FF8C00\n"
    ";\n"
    "; volume on the radio wheel: while the wheel is open, Y/B changes the volume of the\n"
    "; station playing (Custom's own volume, or the game radio's). A vertical bar under the song\n"
    "; bar shows it for vol_bar_seconds, then fades.\n"
    "wheel_volume=1\n"
    "; 1 = show the controller controls in the bottom-left corner while the radio wheel is open\n"
    "show_controls=1\n"
    "pad_wheel_vol_up=Y\n"
    "pad_wheel_vol_down=B\n"
    "volume_step=5\n"
    "; game stations' volume, 0-100 (changed in game with Y/B on the wheel; this is the start value)\n"
    "game_radio_volume=100\n"
    "vol_bar_height=0.085\n"
    "vol_bar_seconds=2\n"
    ";\n"
    "; keep Custom playing from the car after you get out while the engine and radio stay on,\n"
    "; fading out with distance like the game's radio (range in metres; level just outside, 0-1)\n"
    "play_outside_car=1\n"
    "outside_range=35\n"
    "outside_volume=0.7\n"
    ";\n"
    "; YouTube / YouTube Music: put video, album or playlist links in youtube.txt (one per line).\n"
    "; Each link becomes a music source on Custom, after Local Music; switch with the source buttons.\n"
    "; The first time, the mod downloads the tools it needs (yt-dlp, deno, ffmpeg; about 150 MB)\n"
    "; into the tools folder. 0 = don't download them (put yt-dlp.exe, deno.exe and ffmpeg.exe there yourself)\n"
    "youtube_auto_download=1\n"
    "; 1 = update yt-dlp at each start (YouTube changes often; an old yt-dlp stops working)\n"
    "youtube_auto_update=1\n"
    "; songs are kept in the cache folder after their first play, up to this many MB (0 = no cache)\n"
    "youtube_cache_mb=2048\n"
    "; switch music source on Custom (Local Music / each YouTube link): X with the radio wheel open,\n"
    "; or these buttons / keys at any time\n"
    "pad_wheel_source=X\n"
    "pad_next_source=\n"
    "pad_prev_source=\n"
    "key_next_source=PGDN\n"
    "key_prev_source=PGUP\n"
    ";\n"
    "; Spotify: a \"Spotify\" music source on Custom that steers the Spotify app or the web player\n"
    "; (play / pause, next, previous, scrubbing, song info, volume) through Windows' media controls.\n"
    "; No login or Premium needed. spotify_player: auto (app first, else a browser), app, or browser\n"
    "spotify=1\n"
    "spotify_player=auto\n"
    "; 1 = start the Spotify app when you pick the Spotify source and no player is open\n"
    "spotify_launch=1\n"
    ";\n"
    "; KittyTune: a \"KittyTune\" music source on Custom that steers KittyTune Desktop\n"
    "; (play / pause, next, previous, scrubbing, shuffle, song info, volume) through Windows' media controls.\n"
    "kittytune=1\n"
    "; 1 = start KittyTune when you pick the KittyTune source and it is not running\n"
    "kittytune_launch=1\n"
    "; optional full path to KittyTune.exe for portable installs (empty = auto-detect via kittytune:// and standard folders)\n"
    "kittytune_path=\n"
    "; 1 = minimize auto-launched KittyTune once a track is ready so GTA keeps window focus\n"
    "kittytune_keep_focus=1\n";

std::string trim(std::string s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const size_t b = s.find_last_not_of(" \t\r\n");
    s = s.substr(a, b - a + 1);
    const size_t c = s.find(" ;");
    if (c != std::string::npos) s = trim(s.substr(0, c));
    return s;
}

std::string upper(std::string s)
{
    for (auto& c : s) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return s;
}

int parse_key(std::string v)
{
    v = upper(trim(std::move(v)));
    if (v.empty()) return 0;
    if (v.rfind("0X", 0) == 0) return static_cast<int>(std::strtol(v.c_str(), nullptr, 16));
    if (v[0] == 'F' && v.size() >= 2 && std::isdigit(static_cast<unsigned char>(v[1]))) {
        const int n = std::atoi(v.c_str() + 1);
        if (n >= 1 && n <= 24) return kVkF1 + n - 1;
    }
    for (const auto& n : kKeyTable) {
        if (v == n.name) return n.vk;
    }
    if (v.size() == 1 && std::isalnum(static_cast<unsigned char>(v[0]))) {
        return static_cast<unsigned char>(v[0]);
    }
    return 0;
}

uint16_t parse_pad(std::string v)
{
    v = upper(trim(std::move(v)));
    uint16_t bits = 0;
    size_t pos = 0;
    while (pos <= v.size()) {
        size_t e = v.find('+', pos);
        if (e == std::string::npos) e = v.size();
        const std::string t = trim(v.substr(pos, e - pos));
        pos = e + 1;
        for (const auto& n : kPadTable) {
            if (t == n.name) bits |= n.bit;
        }
    }
    return bits;
}

Config load_config_from_string(const std::string& text)
{
    Config c;
    std::string clean = text;
    strip_utf8_bom(clean);
    for_each_line(clean, [&](const std::string& raw) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == ';' || line[0] == '#') return;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) return;
        const std::string k = upper(trim(line.substr(0, eq)));
        const std::string v = trim(line.substr(eq + 1));
        if (k == "MODE") {
            c.radio_off_mode = upper(v) == "RADIO_OFF";
            c.wheel_mode = upper(v) == "WHEEL";
        }
        else if (k == "STATION_NAME") c.station_name = v;
        else if (k == "CUSTOM_TEXT") c.custom_text = std::atoi(v.c_str()) != 0;
        else if (k == "SILENCE_CLONE") c.silence_clone = std::atoi(v.c_str()) != 0;
        else if (k == "STATION_ICON") c.station_icon = std::atoi(v.c_str());
        else if (k == "MUTE_GAME_RADIO") c.mute_game_radio = std::atoi(v.c_str()) != 0;
        else if (k == "SHUFFLE") c.shuffle = std::atoi(v.c_str()) != 0;
        else if (k == "VOLUME") c.volume = std::atoi(v.c_str());
        else if (k == "START_STATION") c.start_station = std::atoi(v.c_str());
        else if (k == "PAUSE_WHEN_UNFOCUSED") c.pause_unfocused = std::atoi(v.c_str()) != 0;
        else if (k == "SHOW_SONG") c.show_song = std::atoi(v.c_str()) != 0;
        else if (k == "SONG_LINES") c.song_lines = std::atoi(v.c_str()) != 0;
        else if (k == "WHEEL_TEXT")
            c.wheel_text = v.size() >= 2 && v.front() == '"' && v.back() == '"' ? v.substr(1, v.size() - 2) : v;
        else if (k == "SONG_MAX_CHARS") c.song_max_chars = std::atoi(v.c_str());
        else if (k == "KEY_TOGGLE") c.key_toggle = parse_key(v);
        else if (k == "KEY_NEXT" || k == "KEY_NEXT_SOURCE") c.key_next = parse_key(v);
        else if (k == "KEY_PREV" || k == "KEY_PREV_SOURCE") c.key_prev = parse_key(v);
        else if (k == "KEY_PAUSE") c.key_pause = parse_key(v);
        else if (k == "KEY_NEXT_TRACK" || k == "KEY_SKIP") c.key_next_track = parse_key(v);
        else if (k == "KEY_PREV_TRACK") c.key_prev_track = parse_key(v);
        else if (k == "KEY_VOL_UP") c.key_vol_up = parse_key(v);
        else if (k == "KEY_VOL_DOWN") c.key_vol_down = parse_key(v);
        else if (k == "PAD_TOGGLE") c.pad_toggle = parse_pad(v);
        else if (k == "PAD_NEXT" || k == "PAD_NEXT_SOURCE") c.pad_next = parse_pad(v);
        else if (k == "PAD_PREV" || k == "PAD_PREV_SOURCE") c.pad_prev = parse_pad(v);
        else if (k == "PAD_WHEEL_SOURCE") c.pad_wheel_source = parse_pad(v);
        else if (k == "SPOTIFY") c.spotify = std::atoi(v.c_str()) != 0;
        else if (k == "SPOTIFY_PLAYER") {
            c.spotify_player = v;
            for (auto& ch : c.spotify_player) {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
        }
        else if (k == "SPOTIFY_LAUNCH") c.spotify_launch = std::atoi(v.c_str()) != 0;
        else if (k == "KITTYTUNE") c.kittytune = std::atoi(v.c_str()) != 0;
        else if (k == "KITTYTUNE_LAUNCH") c.kittytune_launch = std::atoi(v.c_str()) != 0;
        else if (k == "KITTYTUNE_PATH") {
            c.kittytune_path = v.size() >= 2 && v.front() == '"' && v.back() == '"' ? v.substr(1, v.size() - 2) : v;
        }
        else if (k == "KITTYTUNE_KEEP_FOCUS") c.kittytune_keep_focus = std::atoi(v.c_str()) != 0;
        else if (k == "YOUTUBE_AUTO_DOWNLOAD") c.yt_auto_download = std::atoi(v.c_str()) != 0;
        else if (k == "YOUTUBE_AUTO_UPDATE") c.yt_auto_update = std::atoi(v.c_str()) != 0;
        else if (k == "YOUTUBE_CACHE_MB") c.yt_cache_mb = std::atoi(v.c_str());
        else if (k == "PAD_PAUSE") c.pad_pause = parse_pad(v);
        else if (k == "PAD_NEXT_TRACK" || k == "PAD_SKIP") c.pad_next_track = parse_pad(v);
        else if (k == "PAD_PREV_TRACK") c.pad_prev_track = parse_pad(v);
        else if (k == "PAD_VOL_UP") c.pad_vol_up = parse_pad(v);
        else if (k == "PAD_VOL_DOWN") c.pad_vol_down = parse_pad(v);
        else if (k == "PAD_SHUFFLE") c.pad_shuffle = parse_pad(v);
        else if (k == "PAD_SCRUB_HOLD") c.pad_scrub_hold = parse_pad(v);
        else if (k == "SCRUB_STEP_SECONDS") c.scrub_step = std::atoi(v.c_str());
        else if (k == "KEY_SCRUB_FWD") c.key_scrub_fwd = parse_key(v);
        else if (k == "KEY_SCRUB_BACK") c.key_scrub_back = parse_key(v);
        else if (k == "KEY_SHUFFLE") c.key_shuffle = parse_key(v);
        else if (k == "SONG_BAR") c.song_bar = std::atoi(v.c_str()) != 0;
        else if (k == "BAR_X") c.bar_x = static_cast<float>(std::atof(v.c_str()));
        else if (k == "BAR_Y") c.bar_y = static_cast<float>(std::atof(v.c_str()));
        else if (k == "BAR_WIDTH") c.bar_w = static_cast<float>(std::atof(v.c_str()));
        else if (k == "BAR_HEIGHT") c.bar_h = static_cast<float>(std::atof(v.c_str()));
        else if (k == "BAR_TEXT") c.bar_text = static_cast<float>(std::atof(v.c_str()));
        else if (k == "WHEEL_VOLUME") c.wheel_volume = std::atoi(v.c_str()) != 0;
        else if (k == "SHOW_CONTROLS") c.show_controls = std::atoi(v.c_str()) != 0;
        else if (k == "PAD_WHEEL_VOL_UP") c.pad_wheel_vol_up = parse_pad(v);
        else if (k == "PAD_WHEEL_VOL_DOWN") c.pad_wheel_vol_down = parse_pad(v);
        else if (k == "VOLUME_STEP") c.volume_step = std::atoi(v.c_str());
        else if (k == "GAME_RADIO_VOLUME") c.game_radio_volume = std::clamp(std::atoi(v.c_str()), 0, 100);
        else if (k == "VOL_BAR_HEIGHT") c.vol_bar_height = static_cast<float>(std::atof(v.c_str()));
        else if (k == "VOL_BAR_SECONDS") c.vol_bar_seconds = static_cast<float>(std::atof(v.c_str()));
        else if (k == "MEDIA_SLIDER") c.media_slider = std::atoi(v.c_str());
        else if (k == "PLAY_OUTSIDE_CAR") c.play_outside = std::atoi(v.c_str()) != 0;
        else if (k == "OUTSIDE_RANGE") c.outside_range = static_cast<float>(std::atof(v.c_str()));
        else if (k == "OUTSIDE_VOLUME") c.outside_volume = static_cast<float>(std::atof(v.c_str()));
        else if (k == "BAR_COLOR") {
            std::string h = v;
            if (!h.empty() && h[0] == '#') h.erase(0, 1);
            uint32_t col = static_cast<uint32_t>(std::strtoul(h.c_str(), nullptr, 16));
            if (h.size() <= 6) col = (col << 8) | 0xFF;
            c.bar_color = col;
        }
    });
    return c;
}

std::string compute_missing_ini_keys(const std::string& existing_ini, const char* default_ini)
{
    if (!default_ini) return {};
    std::string have = existing_ini;
    strip_utf8_bom(have);
    const std::string have_upper = "\n" + upper(std::move(have));
    std::string add;
    for_each_line(default_ini, [&](const std::string& raw) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == ';') return;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) return;
        const std::string key = upper(trim(line.substr(0, eq)));
        if (have_upper.find("\n" + key + "=") == std::string::npos) {
            add += raw + "\n";
        }
    });
    return add;
}

std::string cut_text(std::string s, int max_chars)
{
    if (max_chars > 0) {
        size_t chars = 0, i = 0;
        for (; i < s.size(); ++i) {
            if ((static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) continue; // UTF-8 continuation byte
            if (chars == static_cast<size_t>(max_chars)) break;
            ++chars;
        }
        if (i < s.size()) {
            s.resize(i);
            while (!s.empty() && s.back() == ' ') s.pop_back();
            s += "...";
        }
    }
    return s;
}

std::string wheel_label(const Config& cfg, const std::string& np_text, const std::string& np_title,
                        const std::string& np_artist, const std::string& np_album, const std::string& np_source)
{
    const std::string name = cfg.station_name.empty() ? std::string("Custom") : cfg.station_name;
    if (np_text.empty() || cfg.wheel_text.empty()) return name;
    std::string out = cfg.wheel_text;
    replace_all(out, "{station}", name);
    replace_all(out, "{source}", cut_text(np_source, cfg.song_max_chars));
    replace_all(out, "{title}", cut_text(np_title, cfg.song_max_chars));
    replace_all(out, "{artist}", cut_text(np_artist, cfg.song_max_chars));
    replace_all(out, "{album}", cut_text(np_album, cfg.song_max_chars));
    replace_all(out, "{song}", cut_text(np_text, cfg.song_max_chars));
    // Missing metadata (e.g. empty artist or album) leaves trailing separators or line breaks: drop them.
    for (bool changed = true; changed;) {
        changed = false;
        while (!out.empty() && (out.back() == ' ' || out.back() == '|' || out.back() == '-' || out.back() == '/')) {
            out.pop_back();
            changed = true;
        }
        if (out.size() >= 3 && out.compare(out.size() - 3, 3, "~n~") == 0) {
            out.resize(out.size() - 3);
            changed = true;
        }
    }
    return out.empty() ? name : out;
}

} // namespace fm
