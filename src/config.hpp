// config.hpp  --  pure-C++20 configuration parsing, defaults, and wheel label formatting.
#pragma once

#include <cstdint>
#include <string>

namespace fm {

// Win32 virtual-key constants (kept in namespace fm to avoid macro collisions with <windows.h>).
inline constexpr int kVkPause = 0x13;
inline constexpr int kVkPrior = 0x21;
inline constexpr int kVkNext = 0x22;
inline constexpr int kVkEnd = 0x23;
inline constexpr int kVkHome = 0x24;
inline constexpr int kVkInsert = 0x2D;
inline constexpr int kVkDelete = 0x2E;
inline constexpr int kVkAdd = 0x6B;
inline constexpr int kVkSubtract = 0x6D;
inline constexpr int kVkF1 = 0x70;
inline constexpr int kVkF8 = 0x77;
inline constexpr int kVkOemPlus = 0xBB;
inline constexpr int kVkOemComma = 0xBC;
inline constexpr int kVkOemMinus = 0xBD;
inline constexpr int kVkOemPeriod = 0xBE;
inline constexpr int kVkOem4 = 0xDB;
inline constexpr int kVkOem6 = 0xDD;

// XInput gamepad button bitmasks (kept in namespace fm to avoid macro collisions with <xinput.h>).
inline constexpr uint16_t kPadDpadUp = 0x0001;
inline constexpr uint16_t kPadDpadDown = 0x0002;
inline constexpr uint16_t kPadDpadLeft = 0x0004;
inline constexpr uint16_t kPadDpadRight = 0x0008;
inline constexpr uint16_t kPadStart = 0x0010;
inline constexpr uint16_t kPadBack = 0x0020;
inline constexpr uint16_t kPadLeftThumb = 0x0040;
inline constexpr uint16_t kPadRightThumb = 0x0080;
inline constexpr uint16_t kPadLeftShoulder = 0x0100;
inline constexpr uint16_t kPadRightShoulder = 0x0200;
inline constexpr uint16_t kPadA = 0x1000;
inline constexpr uint16_t kPadB = 0x2000;
inline constexpr uint16_t kPadX = 0x4000;
inline constexpr uint16_t kPadY = 0x8000;

struct Config {
    bool radio_off_mode = false;          // mode=radio_off
    bool wheel_mode = true;               // mode=wheel: Custom station on the radio wheel
    std::string station_name = "Custom";
    bool silence_clone = true;
    bool custom_text = true;
    int  station_icon = 0;
    bool mute_game_radio = true;
    bool shuffle = true;
    int  volume = 35;
    int  start_station = 0;
    bool pause_unfocused = true;
    bool show_song = true;                // put the song playing on Custom in its wheel label
    bool song_lines = true;               // the wheel's own song title / artist lines for Custom
    std::string wheel_text = "{station}"; // Custom's wheel label while a song plays
    int  song_max_chars = 40;             // longest title / artist / song text on the wheel (0 = no limit)
    int  key_toggle = kVkF8, key_pause = kVkPause, key_next = kVkNext, key_prev = kVkPrior;
    int  key_next_track = kVkEnd, key_prev_track = kVkHome;
    int  key_vol_up = kVkOem6, key_vol_down = kVkOem4;
    uint16_t pad_toggle = 0;              // not needed in wheel mode
    uint16_t pad_pause = kPadRightShoulder | kPadX;
    uint16_t pad_next_track = kPadRightShoulder | kPadA;
    uint16_t pad_prev_track = kPadRightShoulder | kPadB;
    uint16_t pad_next = 0;                // next music source (Local / YouTube links), any time; X on the open wheel does it too
    uint16_t pad_prev = 0;
    uint16_t pad_vol_up = 0, pad_vol_down = 0, pad_shuffle = 0;
    uint16_t pad_scrub_hold = kPadDpadLeft; // hold this, then RT/LT scrub
    int  scrub_step = 5;                  // seconds per step
    int  key_scrub_fwd = 0, key_scrub_back = 0;
    int  key_shuffle = 0;
    bool song_bar = true;                 // progress bar (needs the .luau script)
    float bar_x = 0.4490f, bar_y = 0.2800f, bar_w = 0.0940f, bar_h = 0.0042f, bar_text = 0.0190f;
    uint32_t bar_color = 0xFF8C00FF;      // RRGGBBAA
    bool wheel_volume = true;             // Y/B on the open radio wheel = volume
    bool show_controls = true;            // controls box in the bottom-left while the wheel is open
    uint16_t pad_wheel_vol_up = kPadY, pad_wheel_vol_down = kPadB;
    uint16_t pad_wheel_source = kPadX;    // next music source while the wheel is open
    int  volume_step = 5;
    int  game_radio_volume = 100;         // game stations, 0..100
    float vol_bar_height = 0.085f;
    float vol_bar_seconds = 2.0f;
    int  media_slider = 1;                // which game volume slider is Media (radio)
    bool play_outside = true;             // keep playing from the car after getting out
    float outside_range = 35.0f;          // metres until it fades out
    float outside_volume = 0.7f;          // level just outside the car
    bool yt_auto_download = true, yt_auto_update = true;
    int  yt_cache_mb = 2048;
    bool spotify = true;                  // "Spotify" source on Custom
    std::string spotify_player = "auto";  // auto | app | browser
    bool spotify_launch = true;
    bool kittytune = true;                // "KittyTune" source on Custom
    bool kittytune_launch = true;
    std::string kittytune_path;           // optional custom path to KittyTune.exe (portable installs)
    bool kittytune_keep_focus = true;     // minimize auto-launched KittyTune once ready so GTA keeps focus
};

extern const char kDefaultIni[];

std::string trim(std::string s);
std::string upper(std::string s);
int parse_key(std::string v);
uint16_t parse_pad(std::string v);
Config load_config_from_string(const std::string& text);
std::string compute_missing_ini_keys(const std::string& existing_ini, const char* default_ini = kDefaultIni);
std::string cut_text(std::string s, int max_chars);
std::string wheel_label(const Config& cfg, const std::string& np_text, const std::string& np_title,
                        const std::string& np_artist, const std::string& np_album = {},
                        const std::string& np_source = {});

} // namespace fm
