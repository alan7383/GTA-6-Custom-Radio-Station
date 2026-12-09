// spotify.hpp  --  Spotify and KittyTune Desktop as music sources on Custom.
//
// Each player outputs its own audio; the mod controls it through Windows' media controls (SMTC)
// and sets the player's volume through Windows' per-app volume mixer.
#pragma once

#include "smtc_logic.hpp"

#include <string>

namespace fm {

using LogFn = void (*)(const char* fmt, ...);

struct SpotifyConfig {
    std::string player = "auto";      // auto | app | browser (Spotify)
    bool launch = true;               // start the Spotify app if no player is open
    bool kittytune_launch = true;     // start KittyTune if it is not running
    std::string kittytune_path;       // optional custom path to KittyTune.exe
    bool kittytune_keep_focus = true; // minimize auto-launched KittyTune once ready so GTA keeps focus
};

struct SpotifyState {
    bool found = false;            // a player session is open
    bool player_running = false;   // player process/window is running even without an active SMTC session
    bool playing = false;
    std::string title, artist, album;
    double pos_s = 0, len_s = 0;
    unsigned song_id = 0;          // changes with every new song
    SmtcTarget state_target = SmtcTarget::None;
};

void spotify_start(LogFn log, const SpotifyConfig& cfg);
void spotify_stop();

// Called by the engine while Spotify or KittyTune is Custom's source.
void spotify_set_target(SmtcTarget target);
void spotify_set_active(bool active);     // false = not the source (paused, volume restored)
void spotify_set_playing(bool playing);   // pause / resume with the game, radio, car
void spotify_next();
void spotify_prev();
void spotify_seek_by(int ms);
void spotify_set_shuffle(bool on);
void spotify_set_volume(float v);         // 0..1, the player's volume in the Windows mixer
SpotifyState spotify_state();

} // namespace fm
