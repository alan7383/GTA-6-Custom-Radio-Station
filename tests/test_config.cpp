#include "config.hpp"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line)
{
    if (!cond) {
        std::cerr << "FAIL [test_config.cpp:" << line << "]: " << expr << '\n';
        ++g_failures;
    }
}

#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void test_defaults()
{
    const fm::Config cfg;
    CHECK(cfg.radio_off_mode == false);
    CHECK(cfg.wheel_mode == true);
    CHECK(cfg.station_name == "Custom");
    CHECK(cfg.silence_clone == true);
    CHECK(cfg.custom_text == true);
    CHECK(cfg.station_icon == 0);
    CHECK(cfg.mute_game_radio == true);
    CHECK(cfg.shuffle == true);
    CHECK(cfg.volume == 35);
    CHECK(cfg.start_station == 0);
    CHECK(cfg.pause_unfocused == true);
    CHECK(cfg.show_song == true);
    CHECK(cfg.song_lines == true);
    CHECK(cfg.wheel_text == "{station}");
    CHECK(cfg.song_max_chars == 40);

    CHECK(cfg.key_toggle == fm::kVkF8);
    CHECK(cfg.key_pause == fm::kVkPause);
    CHECK(cfg.key_next == fm::kVkNext);
    CHECK(cfg.key_prev == fm::kVkPrior);
    CHECK(cfg.key_next_track == fm::kVkEnd);
    CHECK(cfg.key_prev_track == fm::kVkHome);
    CHECK(cfg.key_vol_up == fm::kVkOem6);
    CHECK(cfg.key_vol_down == fm::kVkOem4);

    CHECK(cfg.pad_toggle == 0);
    CHECK(cfg.pad_pause == (fm::kPadRightShoulder | fm::kPadX));
    CHECK(cfg.pad_next_track == (fm::kPadRightShoulder | fm::kPadA));
    CHECK(cfg.pad_prev_track == (fm::kPadRightShoulder | fm::kPadB));
    CHECK(cfg.pad_next == 0);
    CHECK(cfg.pad_prev == 0);
    CHECK(cfg.pad_vol_up == 0);
    CHECK(cfg.pad_vol_down == 0);
    CHECK(cfg.pad_shuffle == 0);
    CHECK(cfg.pad_scrub_hold == fm::kPadDpadLeft);
    CHECK(cfg.scrub_step == 5);
    CHECK(cfg.key_scrub_fwd == 0);
    CHECK(cfg.key_scrub_back == 0);
    CHECK(cfg.key_shuffle == 0);

    CHECK(cfg.song_bar == true);
    CHECK(cfg.bar_color == 0xFF8C00FFu);
    CHECK(cfg.wheel_volume == true);
    CHECK(cfg.show_controls == true);
    CHECK(cfg.pad_wheel_vol_up == fm::kPadY);
    CHECK(cfg.pad_wheel_vol_down == fm::kPadB);
    CHECK(cfg.pad_wheel_source == fm::kPadX);
    CHECK(cfg.volume_step == 5);
    CHECK(cfg.game_radio_volume == 100);
    CHECK(cfg.play_outside == true);
    CHECK(cfg.yt_auto_download == true);
    CHECK(cfg.yt_auto_update == true);
    CHECK(cfg.yt_cache_mb == 2048);

    CHECK(cfg.spotify == true);
    CHECK(cfg.spotify_player == "auto");
    CHECK(cfg.spotify_launch == true);
    CHECK(cfg.kittytune == true);
    CHECK(cfg.kittytune_launch == true);
    CHECK(cfg.kittytune_path.empty());
    CHECK(cfg.kittytune_keep_focus == true);
}

void test_default_ini_matches_defaults()
{
    const fm::Config def;
    const fm::Config parsed = fm::load_config_from_string(fm::kDefaultIni);

    CHECK(parsed.radio_off_mode == def.radio_off_mode);
    CHECK(parsed.wheel_mode == def.wheel_mode);
    CHECK(parsed.station_name == def.station_name);
    CHECK(parsed.silence_clone == def.silence_clone);
    CHECK(parsed.custom_text == def.custom_text);
    CHECK(parsed.station_icon == def.station_icon);
    CHECK(parsed.mute_game_radio == def.mute_game_radio);
    CHECK(parsed.shuffle == def.shuffle);
    CHECK(parsed.volume == def.volume);
    CHECK(parsed.pause_unfocused == def.pause_unfocused);
    CHECK(parsed.show_song == def.show_song);
    CHECK(parsed.song_lines == def.song_lines);
    CHECK(parsed.wheel_text == def.wheel_text);
    CHECK(parsed.song_max_chars == def.song_max_chars);

    CHECK(parsed.key_toggle == def.key_toggle);
    CHECK(parsed.key_pause == def.key_pause);
    CHECK(parsed.key_next == def.key_next);
    CHECK(parsed.key_prev == def.key_prev);
    CHECK(parsed.key_next_track == def.key_next_track);
    CHECK(parsed.key_prev_track == def.key_prev_track);
    CHECK(parsed.key_vol_up == def.key_vol_up);
    CHECK(parsed.key_vol_down == def.key_vol_down);

    CHECK(parsed.pad_toggle == def.pad_toggle);
    CHECK(parsed.pad_pause == def.pad_pause);
    CHECK(parsed.pad_next_track == def.pad_next_track);
    CHECK(parsed.pad_prev_track == def.pad_prev_track);
    CHECK(parsed.pad_next == def.pad_next);
    CHECK(parsed.pad_prev == def.pad_prev);
    CHECK(parsed.pad_vol_up == def.pad_vol_up);
    CHECK(parsed.pad_vol_down == def.pad_vol_down);
    CHECK(parsed.pad_shuffle == def.pad_shuffle);
    CHECK(parsed.pad_scrub_hold == def.pad_scrub_hold);
    CHECK(parsed.scrub_step == def.scrub_step);
    CHECK(parsed.key_scrub_fwd == def.key_scrub_fwd);
    CHECK(parsed.key_scrub_back == def.key_scrub_back);
    CHECK(parsed.key_shuffle == def.key_shuffle);

    CHECK(parsed.song_bar == def.song_bar);
    CHECK(parsed.bar_color == def.bar_color);
    CHECK(parsed.wheel_volume == def.wheel_volume);
    CHECK(parsed.show_controls == def.show_controls);
    CHECK(parsed.pad_wheel_vol_up == def.pad_wheel_vol_up);
    CHECK(parsed.pad_wheel_vol_down == def.pad_wheel_vol_down);
    CHECK(parsed.pad_wheel_source == def.pad_wheel_source);
    CHECK(parsed.volume_step == def.volume_step);
    CHECK(parsed.game_radio_volume == def.game_radio_volume);
    CHECK(parsed.play_outside == def.play_outside);
    CHECK(parsed.yt_auto_download == def.yt_auto_download);
    CHECK(parsed.yt_auto_update == def.yt_auto_update);
    CHECK(parsed.yt_cache_mb == def.yt_cache_mb);

    CHECK(parsed.spotify == def.spotify);
    CHECK(parsed.spotify_player == def.spotify_player);
    CHECK(parsed.spotify_launch == def.spotify_launch);
    CHECK(parsed.kittytune == def.kittytune);
    CHECK(parsed.kittytune_launch == def.kittytune_launch);
    CHECK(parsed.kittytune_path == def.kittytune_path);
    CHECK(parsed.kittytune_keep_focus == def.kittytune_keep_focus);

    const std::string def_str(fm::kDefaultIni);
    CHECK(def_str.find("\nkittytune=1\n") != std::string::npos);
    CHECK(def_str.find("\nkittytune_launch=1\n") != std::string::npos);
    CHECK(def_str.find("\nkittytune_path=\n") != std::string::npos);
    CHECK(def_str.find("\nkittytune_keep_focus=1\n") != std::string::npos);
}

void test_parse_ini_overrides_and_formatting()
{
    // UTF-8 BOM + CRLF + comments + inline comments + whitespace
    const std::string ini =
        "\xEF\xBB\xBF"
        "; leading comment\r\n"
        "# hash comment\r\n"
        "  mode = hotkey ; switch on hotkey\r\n"
        "station_name = Vice FM\r\n"
        "kittytune = 0\r\n"
        "kittytune_launch = 0\r\n"
        "kittytune_path = \"D:\\Portable\\KittyTune\\KittyTune.exe\"\r\n"
        "kittytune_keep_focus = 0\r\n"
        "spotify = 0\r\n"
        "spotify_player = Browser\r\n"
        "spotify_launch = 0\r\n"
        "key_toggle = F5\r\n"
        "key_next_source = PAGEDOWN\r\n"
        "key_prev_source = pageup\r\n"
        "key_scrub_fwd = 0x27\r\n"
        "key_shuffle = M\r\n"
        "pad_toggle = LB + B\r\n"
        "pad_pause = START+BACK+LS+RS\r\n"
        "pad_next_source = UP+DOWN+RIGHT\r\n"
        "wheel_text = \"{station} | {song}\"\r\n"
        "bar_color = #112233\r\n"
        "game_radio_volume = 150\r\n";

    const fm::Config cfg = fm::load_config_from_string(ini);
    CHECK(cfg.wheel_mode == false);
    CHECK(cfg.radio_off_mode == false);
    CHECK(cfg.station_name == "Vice FM");
    CHECK(cfg.kittytune == false);
    CHECK(cfg.kittytune_launch == false);
    CHECK(cfg.kittytune_path == "D:\\Portable\\KittyTune\\KittyTune.exe");
    CHECK(cfg.kittytune_keep_focus == false);
    CHECK(cfg.spotify == false);
    CHECK(cfg.spotify_player == "browser");
    CHECK(cfg.spotify_launch == false);

    CHECK(cfg.key_toggle == fm::kVkF1 + 4);
    CHECK(cfg.key_next == fm::kVkNext);
    CHECK(cfg.key_prev == fm::kVkPrior);
    CHECK(cfg.key_scrub_fwd == 0x27);
    CHECK(cfg.key_shuffle == 'M');
    CHECK(cfg.pad_toggle == (fm::kPadLeftShoulder | fm::kPadB));
    CHECK(cfg.pad_pause == (fm::kPadStart | fm::kPadBack | fm::kPadLeftThumb | fm::kPadRightThumb));
    CHECK(cfg.pad_next == (fm::kPadDpadUp | fm::kPadDpadDown | fm::kPadDpadRight));
    CHECK(cfg.wheel_text == "{station} | {song}");
    CHECK(cfg.bar_color == 0x112233FFu);
    CHECK(cfg.game_radio_volume == 100);

    // Explicitly re-enable kittytune & kittytune_launch + radio_off + RGBA bar_color
    // Also verify unknown keys (such as state.ini's custom_source=KittyTune) are safely ignored.
    const std::string cfg2_src =
        "mode=radio_off\n"
        "custom_source=KittyTune\n"
        "kittytune=1\n"
        "kittytune_launch=1\n"
        "kittytune_path=C:\\Apps\\KittyTune.exe\n"
        "kittytune_keep_focus=1\n"
        "bar_color=12345678\n"
        "game_radio_volume=-5\n";
    const fm::Config cfg2 = fm::load_config_from_string(cfg2_src);
    CHECK(cfg2.radio_off_mode == true);
    CHECK(cfg2.wheel_mode == false);
    CHECK(cfg2.kittytune == true);
    CHECK(cfg2.kittytune_launch == true);
    CHECK(cfg2.kittytune_path == "C:\\Apps\\KittyTune.exe");
    CHECK(cfg2.kittytune_keep_focus == true);
    CHECK(cfg2.bar_color == 0x12345678u);
    CHECK(cfg2.game_radio_volume == 0);
}

void test_key_and_pad_parsers()
{
    CHECK(fm::parse_key("") == 0);
    CHECK(fm::parse_key("   ") == 0);
    CHECK(fm::parse_key("f1") == fm::kVkF1);
    CHECK(fm::parse_key("F8") == fm::kVkF8);
    CHECK(fm::parse_key("F12") == fm::kVkF1 + 11);
    CHECK(fm::parse_key("pgup") == fm::kVkPrior);
    CHECK(fm::parse_key("PGDN") == fm::kVkNext);
    CHECK(fm::parse_key("HOME") == fm::kVkHome);
    CHECK(fm::parse_key("END") == fm::kVkEnd);
    CHECK(fm::parse_key("PAUSE") == fm::kVkPause);
    CHECK(fm::parse_key("INSERT") == fm::kVkInsert);
    CHECK(fm::parse_key("DELETE") == fm::kVkDelete);
    CHECK(fm::parse_key("NUMPLUS") == fm::kVkAdd);
    CHECK(fm::parse_key("NUMMINUS") == fm::kVkSubtract);
    CHECK(fm::parse_key("[") == fm::kVkOem4);
    CHECK(fm::parse_key("]") == fm::kVkOem6);
    CHECK(fm::parse_key("-") == fm::kVkOemMinus);
    CHECK(fm::parse_key("=") == fm::kVkOemPlus);
    CHECK(fm::parse_key(",") == fm::kVkOemComma);
    CHECK(fm::parse_key(".") == fm::kVkOemPeriod);
    CHECK(fm::parse_key("a") == 'A');
    CHECK(fm::parse_key("9") == '9');
    CHECK(fm::parse_key("0x77") == 0x77);
    CHECK(fm::parse_key("INVALID_KEY") == 0);

    CHECK(fm::parse_pad("") == 0);
    CHECK(fm::parse_pad("RB+X") == (fm::kPadRightShoulder | fm::kPadX));
    CHECK(fm::parse_pad(" rb + a ") == (fm::kPadRightShoulder | fm::kPadA));
    CHECK(fm::parse_pad("Y+B") == (fm::kPadY | fm::kPadB));
    CHECK(fm::parse_pad("LEFT") == fm::kPadDpadLeft);
    CHECK(fm::parse_pad("UNKNOWN") == 0);
}

void test_compute_missing_ini_keys()
{
    // Feeding kDefaultIni back yields no missing keys.
    CHECK(fm::compute_missing_ini_keys(fm::kDefaultIni).empty());

    // Build a v1.2.0 INI by stripping the kittytune keys from kDefaultIni.
    std::string v120;
    {
        const std::string full(fm::kDefaultIni);
        size_t pos = 0;
        while (pos < full.size()) {
            size_t e = full.find('\n', pos);
            if (e == std::string::npos) e = full.size();
            const std::string line = full.substr(pos, e - pos);
            pos = e + 1;
            if (line.rfind("kittytune=", 0) == 0 || line.rfind("kittytune_launch=", 0) == 0 ||
                line.rfind("kittytune_path=", 0) == 0 || line.rfind("kittytune_keep_focus=", 0) == 0) {
                continue;
            }
            v120 += line + "\n";
        }
    }
    const std::string missing = fm::compute_missing_ini_keys(v120);
    CHECK(missing == "kittytune=1\nkittytune_launch=1\nkittytune_path=\nkittytune_keep_focus=1\n");

    // Existing lowercase kittytune=0 must NOT be duplicated.
    const std::string with_lower = v120 + "kittytune=0\n";
    CHECK(fm::compute_missing_ini_keys(with_lower) == "kittytune_launch=1\nkittytune_path=\nkittytune_keep_focus=1\n");

    // Existing uppercase keys and CRLF + BOM must NOT be duplicated.
    const std::string with_upper_crlf = "\xEF\xBB\xBF" + v120 +
                                        "KITTYTUNE=0\r\nKITTYTUNE_LAUNCH=0\r\nKITTYTUNE_PATH=\r\nKITTYTUNE_KEEP_FOCUS=0\r\n";
    CHECK(fm::compute_missing_ini_keys(with_upper_crlf).empty());

    // Commented-out key is NOT considered present.
    const std::string commented = v120 + "; kittytune=0\n";
    CHECK(fm::compute_missing_ini_keys(commented) ==
          "kittytune=1\nkittytune_launch=1\nkittytune_path=\nkittytune_keep_focus=1\n");
}

void test_cut_text_and_wheel_label()
{
    CHECK(fm::cut_text("Hello", 0) == "Hello");
    CHECK(fm::cut_text("Hello", 10) == "Hello");
    CHECK(fm::cut_text("Hello World", 5) == "Hello...");
    CHECK(fm::cut_text("Hello World", 6) == "Hello...");

    // UTF-8 multi-byte safety: "Café🎵" -> C(1) a(2) f(3) é(2 bytes, char 4) 🎵(4 bytes, char 5)
    const std::string utf8 = "Caf\xC3\xA9\xF0\x9F\x8E\xB5";
    CHECK(fm::cut_text(utf8, 4) == "Caf\xC3\xA9...");
    CHECK(fm::cut_text(utf8, 3) == "Caf...");
    CHECK(fm::cut_text(utf8, 5) == utf8);

    // 3-byte UTF-8: "A€B"
    const std::string eur = "A\xE2\x82\xAC" "B";
    CHECK(fm::cut_text(eur, 2) == "A\xE2\x82\xAC...");

    fm::Config cfg;
    cfg.station_name = "Custom";
    cfg.wheel_text = "{station} | {artist} - {title}";
    cfg.song_max_chars = 20;

    CHECK(fm::wheel_label(cfg, "", "Title", "Artist") == "Custom");
    CHECK(fm::wheel_label(cfg, "Artist - Title", "Title", "Artist") == "Custom | Artist - Title");

    // Empty artist leaves dangling separator/space which should be stripped if at end
    cfg.wheel_text = "{station}~n~{title}~n~{artist}";
    CHECK(fm::wheel_label(cfg, "Title", "Title", "") == "Custom~n~Title");

    // New {source} and {album} placeholders
    cfg.station_name = "Custom";
    cfg.wheel_text = "{station} ({source})~n~{title} - {album}";
    CHECK(fm::wheel_label(cfg, "Artist - Song", "Song", "Artist", "Night Drive", "KittyTune") ==
          "Custom (KittyTune)~n~Song - Night Drive");
    CHECK(fm::wheel_label(cfg, "Artist - Song", "Song", "Artist", "", "KittyTune") ==
          "Custom (KittyTune)~n~Song");

    cfg.station_name = "";
    cfg.wheel_text = "{station}";
    CHECK(fm::wheel_label(cfg, "Song", "Title", "Artist") == "Custom");
}

} // namespace

int main()
{
    test_defaults();
    test_default_ini_matches_defaults();
    test_parse_ini_overrides_and_formatting();
    test_key_and_pad_parsers();
    test_compute_missing_ini_keys();
    test_cut_text_and_wheel_label();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed in test_config\n";
        return 1;
    }
    std::cout << "test_config: all checks passed\n";
    return 0;
}
