<p align="center">
  <a href="https://github.com/alan7383/GTA-6-Custom-Radio-Station/releases/latest" title="Download GTA6 Custom Radio v1.3.1">
    <img src="docs/banner.png" alt="GTA6 Custom Radio × KittyTune Desktop" width="100%" />
  </a>
</p>

<p align="center">
  <a href="https://github.com/alan7383/GTA-6-Custom-Radio-Station/releases/latest"><img src="https://img.shields.io/badge/Release-v1.3.1-FF8C00?style=for-the-badge&logo=github" alt="Release v1.3.1" /></a>
  <img src="https://img.shields.io/badge/GTA%20VI%20PC-1.0.2.1%20(VISE)-1E293B?style=for-the-badge" alt="GTA VI PC 1.0.2.1 VISE" />
  <a href="https://github.com/alan7383/KittyTuneDesktop"><img src="https://img.shields.io/badge/KittyTune%20Desktop-Integrated-6EA8FF?style=for-the-badge" alt="KittyTune Desktop Integrated" /></a>
  <a href="https://github.com/alan7383/GTA-6-Custom-Radio-Station/actions/workflows/build.yml"><img src="https://img.shields.io/github/actions/workflow/status/alan7383/GTA-6-Custom-Radio-Station/build.yml?style=for-the-badge&label=CI%20Build" alt="CI Build Status" /></a>
</p>

<p align="center">
  <strong>Your own Custom station on GTA VI's radio wheel (PC, game version 1.0.2.1, VISE).</strong><br/>
  Stream <strong>KittyTune Desktop</strong>, <strong>Spotify</strong>, <strong>YouTube / YouTube Music</strong>, or your own <strong>MP3 / FLAC / WAV / OGG</strong> files while you drive — complete with live track metadata, progress bar, scrubbing, and out-of-car distance fade.
</p>

<p align="center">
  <a href="https://github.com/alan7383/GTA-6-Custom-Radio-Station/releases/latest"><strong>⬇️ Download the latest release (GTA6-Custom-Radio.zip)</strong></a>
</p>

---

<p align="center">
  <img src="docs/screenshot.png" alt="The Custom station, named My Playlist, on the GTA VI radio wheel" width="880" />
  <br/><sub><em>In-game Custom station on GTA VI's radio wheel with live song info and progress bar.</em></sub>
</p>

## ✨ What's New in v1.3.x — KittyTune Desktop Integration

This fork extends upstream **GTA6 Custom Radio** with full native integration for **[KittyTune Desktop](https://github.com/alan7383/KittyTuneDesktop)** — no extra plugins, no account re-login inside GTA, and zero modifications needed inside KittyTune itself:

- **Dedicated `KittyTune` Source on Custom:** Switch between **Local Music**, **Spotify**, **KittyTune**, and your **YouTube** playlists right from the radio wheel (`X` on controller / `Page Down` on keyboard).
- **Windows SMTC Live Sync (`KittyTune.KittyTune`):** Displays live song title, artist, and album on the radio wheel (`{title}`, `{artist}`, `{album}`, `{source}`), updates the orange HUD progress bar in real time (even with KittyTune's speed/pitch DSP via `PlaybackRate`), and relays **Play/Pause**, **Next**, **Previous**, **Shuffle**, and **Timeline Scrubbing** directly to KittyTune.
- **Surgical WASAPI Per-App Volume & Distance Fade:** Targets KittyTune's exact SMTC window PID first (falling back to `KittyTune.exe` / `java.exe` / `javaw.exe`) so `./gradlew run` never touches unrelated Java apps, adjusts volume smoothly with `Y` / `B` on the wheel (or `]` / `[` on keyboard), and fades naturally outside the car. Automatically pauses and restores 100% mixer volume when switching stations.
- **Smart Auto-Launch & Focus Guard (`kittytune=1`, `kittytune_launch=1`, `kittytune_keep_focus=1`, `kittytune_path=`):** Checks if KittyTune is already running before launching, supports custom `kittytune_path=` for portable ZIP builds as well as `kittytune://` and standard folders, and automatically minimizes an auto-launched KittyTune window once a track is ready so GTA VI keeps focus.

<p align="center">
  <img src="docs/kittytune-showcase.png" alt="How GTA6 Custom Radio Steers KittyTune Desktop" width="900" />
</p>

---

## 📦 Requirements

- **GTA VI (1.0.2.1)** on a PC runner supported by VISE (`Larp` / `CNF-Larp`, `LARPSLOP`, `VIctory`, `ReVIctory`, `Vesper`).
- **VISE** installed: `xinput1_4.dll`, `vise_core.dll`, and a `plugins` folder next to your runner `.exe`.
  - *Tip:* Set `enable_overlay = true` in `vise.ini` so the progress bar, volume bar, and controls box render inside the game (and show up in recordings/clips).
- *(Optional)* **[KittyTune Desktop](https://github.com/alan7383/KittyTuneDesktop)** installed on Windows if you want to use the **KittyTune** source.

---

## 🚀 Easy Installation

1. **[Download `GTA6-Custom-Radio.zip`](https://github.com/alan7383/GTA-6-Custom-Radio-Station/releases/latest)** from the Releases page and unzip it.
2. Copy the `plugins` folder from the zip into the folder that holds your runner `.exe` (for Larp that's `Larp\bin\`). It merges cleanly with your existing `plugins` folder:

   ```text
   <runner folder>\plugins\gta6-custom-radio.asi
   <runner folder>\plugins\gta6-custom-radio\radio.ini
   <runner folder>\plugins\gta6-custom-radio\music\
   ```

3. *(Optional for local files)* Drop your `.mp3`, `.flac`, `.wav`, or `.ogg` tracks into `plugins\gta6-custom-radio\music\` (sub-folders are supported).
4. Start the game, hop in a car, open the radio wheel, select **Custom**, and press **X** (`Page Down` on keyboard) to cycle through **Local Music → Spotify → KittyTune → YouTube**.

### Updating & Uninstalling

- **Updating:** Replace `plugins\gta6-custom-radio.asi` only. Keep your existing `radio.ini` — new KittyTune settings (`kittytune=1`, `kittytune_launch=1`, `kittytune_path=`, `kittytune_keep_focus=1`) are appended to your `radio.ini` automatically on first launch.
- **Coming from the earlier test build (`gta6-fm.asi`):** Delete `plugins\gta6-fm.asi`. On first start, `plugins\gta6-fm` is migrated to `plugins\gta6-custom-radio` automatically (the mod stays inactive while `gta6-fm.asi` is still present).
- **Uninstalling:** Delete `plugins\gta6-custom-radio.asi` and the `plugins\gta6-custom-radio` folder. No game files or saves are modified; everything runs in memory.

---

## 🎮 How to Use

- **Pick Custom on the radio wheel** in any car to hear your music. Pick any other station to switch back.
- Custom **pauses** when you pause the game or alt-tab away from the game window, and resumes where it left off.
- **Getting out of the car:** The music stays on and fades naturally with distance, just like the game's radio.
- **Turning the car radio off** silences Custom too, and its playback buttons stop intercepting inputs until the radio is back on.
- **Loading a save:** The game usually puts your car back on Custom automatically; if not, simply pick Custom on the wheel again.

### Controls (defaults)

| Action | Controller | Keyboard |
| :--- | :--- | :--- |
| **Next song** | `RB + A` | `End` |
| **Previous song** *(restarts if > 3 s in)* | `RB + B` | `Home` |
| **Pause / Play** | `RB + X` | `Pause` |
| **Scrub forward / back** | Hold `D-pad Left`, then `RT` / `LT` | *(not set)* |
| **Volume up / down** *(with radio wheel open)* | `Y` / `B` | — |
| **Next / Prev music source** *(Local / Spotify / KittyTune / YouTube)* | `X` *(on Custom wheel)* | `Page Down` / `Page Up` |
| **Custom volume up / down** | *(not set)* | `]` / `[` |
| **Custom on / off without wheel** | *(not set)* | `F8` |

> **Scrubbing:** Hold **D-pad Left**, then press **RT** (forward) or **LT** (back). A half press seeks 1 second at a time; a full press seeks 5 seconds at a time.
>
> **Volume on the radio wheel:** While the wheel is open, **Y** / **B** adjusts volume by 5 per step — changing Custom's volume (or KittyTune/Spotify's Windows mixer volume) when on Custom, and the game stations' volume when on a vanilla station.

### On the Radio Wheel

- **Song title & artist:** Shown cleanly under the station name and updated live as tracks change.
- **Progress bar:** Orange bar under the song info with elapsed time on the left, track length on the right, and `LT` / `RT` prompts.
- **Volume bar:** Vertical bar under the progress bar that appears when adjusting volume with `Y` / `B` and fades out automatically.
- **Controls box:** Bottom-left controller legend while the radio wheel is open (`show_controls=0` hides it).

---

## 🎵 Music Sources

### 1. KittyTune Desktop

Pick the **KittyTune** source on Custom (`X` on the radio wheel) and the mod steers **[KittyTune Desktop](https://github.com/alan7383/KittyTuneDesktop)** straight from GTA VI:

- **Auto-launch & focus protection (`kittytune_launch=1`, `kittytune_keep_focus=1`, `kittytune_path=`):** If KittyTune isn't already running when you select the **KittyTune** source, the mod checks `kittytune_path`, `HKCU\Software\Classes\kittytune` (`kittytune://`), and standard install paths (`%LOCALAPPDATA%\KittyTune\KittyTune.exe`, `%LOCALAPPDATA%\Programs\KittyTune\KittyTune.exe`, `%ProgramFiles%\KittyTune\KittyTune.exe`) and launches it automatically — minimizing it once ready so GTA VI keeps focus. If KittyTune is already open without a track loaded, it avoids re-launching and prompts `"Start a track in KittyTune"`.
- **Live SMTC metadata & controls:** Matches Windows' SMTC session `KittyTune.KittyTune` to display Title, Artist, Album (`{album}`), and speed-aware timeline progress (`PlaybackRate`) on the radio wheel, and forwards Play/Pause, Next, Previous, Shuffle, and Seek commands (with gentle initial buffering retry).
- **Surgical WASAPI volume & distance fade:** Matches KittyTune's SMTC window PID first (falling back to `KittyTune.exe` / `java.exe` / `javaw.exe`) so `./gradlew run` never alters unrelated Java apps. Leaving the KittyTune source, switching stations, or turning off the radio pauses KittyTune and restores its volume to 100%.

### 2. Local Music

Drop `.mp3`, `.flac`, `.wav`, or `.ogg` files into `plugins\gta6-custom-radio\music\` (including sub-folders) and restart the game. Track names are read from ID3 / Vorbis / INFO tags and displayed as `Artist - Title`.

### 3. Spotify

Pick the **Spotify** source on Custom to steer either the **Spotify desktop app** or **web player** (`open.spotify.com`) via Windows' media controls and WASAPI mixer. No login or Premium required. If no player is open and `spotify_launch=1`, the mod starts Spotify for you.
*(Note: for the web player, Windows controls volume per browser process, so keep other audio tabs quiet or set `spotify_player=app`.)*

### 4. YouTube & YouTube Music

1. Start the game once so the mod creates `plugins\gta6-custom-radio\youtube.txt`.
2. Add one playlist, album, or video URL per line (optionally named, e.g. `Chill Mix=https://music.youtube.com/playlist?list=...`).
3. Restart the game. Each entry becomes a selectable source on Custom.

On first use, the mod downloads [yt-dlp](https://github.com/yt-dlp/yt-dlp), [deno](https://github.com/denoland/deno), and [ffmpeg](https://github.com/yt-dlp/FFmpeg-Builds) (~150 MB) into `plugins\gta6-custom-radio\tools\`, and caches played tracks in `cache\` (up to `youtube_cache_mb`).
*Note: Playing YouTube via `yt-dlp` violates YouTube's Terms of Service; use at your own risk.*

---

## ⚙️ Settings (`plugins\gta6-custom-radio\radio.ini`)

Settings are loaded at game startup (**restart the game after editing**). Lines starting with `;` are comments.

### General

| Setting | Default | What it does |
| :--- | :--- | :--- |
| `mode` | `wheel` | `wheel`: adds Custom to the radio wheel. `hotkey`: toggle Custom via `key_toggle`/`pad_toggle`. `radio_off`: plays when the wheel is set to OFF. |
| `station_name` | `Custom` | Station name shown on the radio wheel. |
| `station_icon` | `0` | Wheel logo (`0` = default, `1`–`22` = copy logo from another station slot). |
| `volume` | `35` | Starting volume (`0`–`100`). |
| `shuffle` | `1` | `1` = shuffle Local Music without repeats before cycling, `0` = folder order. |
| `pause_when_unfocused` | `1` | `1` = pause when switching away from the game window. |
| `play_outside_car` | `1` | `1` = keep playing and fade with distance when exiting the car. |
| `outside_range` | `35` | Maximum audible distance (metres) outside the car. |
| `outside_volume` | `0.7` | Volume multiplier just outside the car (`0`–`1`). |
| `show_controls` | `1` | `1` = show the controller hints box in the bottom-left while the wheel is open. |
| `mute_game_radio` | `1` | `1` = mute the car's underlying radio while Custom plays. |
| `silence_clone` | `1` | `1` = silence cloned game tracks on Custom so only your music plays. |
| `song_lines` | `1` | `1` = display song title & artist on the wheel's song lines (requires `custom_text=1`). |
| `show_song` | `1` | `1` = format station name using `wheel_text` while playing. |
| `wheel_text` | `"{station}"` | Wheel label template (`{station}`, `{source}`, `{title}`, `{artist}`, `{album}`, `{song}`, `~n~`). |
| `song_max_chars` | `40` | Max characters before truncating with `...` (`0` = unlimited). |
| `custom_text` | `1` | `1` = custom station/song text hooks (`0` = safe fallback mode). |

### Radio Wheel HUD

| Setting | Default | What it does |
| :--- | :--- | :--- |
| `song_bar` | `1` | `1` = show the progress bar under song info while the wheel is open. |
| `bar_x`, `bar_y` | `0.4490`, `0.2800` | Progress bar position (fraction of game window). |
| `bar_width`, `bar_height` | `0.0940`, `0.0042` | Progress bar dimensions (fraction of game window). |
| `bar_text` | `0.0190` | Timestamp font height (fraction of window height). |
| `bar_color` | `FF8C00` | Bar color in `RRGGBB` or `RRGGBBAA`. |
| `wheel_volume` | `1` | `1` = adjust volume with `Y` / `B` while the wheel is open. |
| `pad_wheel_vol_up`, `pad_wheel_vol_down` | `Y`, `B` | Controller buttons for wheel volume (avoid `A`). |
| `volume_step` | `5` | Volume increment per press. |
| `game_radio_volume` | `100` | Starting volume for vanilla stations (`0`–`100`). |
| `vol_bar_height` | `0.085` | Vertical volume bar height. |
| `vol_bar_seconds` | `2` | Seconds before the volume bar fades out. |

### Music Sources: KittyTune, Spotify & YouTube

| Setting | Default | What it does |
| :--- | :--- | :--- |
| `kittytune` | `1` | `1` = enable the **KittyTune** source on Custom. |
| `kittytune_launch` | `1` | `1` = auto-launch KittyTune when selected and not running. |
| `kittytune_path` | *(empty)* | Optional full path to `KittyTune.exe` (useful for portable ZIP installs). |
| `kittytune_keep_focus` | `1` | `1` = minimize auto-launched KittyTune once a track is ready so GTA keeps focus. |
| `spotify` | `1` | `1` = enable the **Spotify** source on Custom. |
| `spotify_player` | `auto` | `auto` (desktop app first, else browser), `app`, or `browser`. |
| `spotify_launch` | `1` | `1` = auto-launch Spotify desktop app if no player is open. |
| `pad_wheel_source` | `X` | Controller button to cycle music sources while on Custom. |
| `pad_next_source`, `pad_prev_source` | *(empty)* | Optional controller combos to switch sources at any time. |
| `key_next_source`, `key_prev_source` | `PGDN`, `PGUP` | Keyboard keys to switch sources. |
| `youtube_auto_download` | `1` | `1` = auto-download `yt-dlp`, `deno`, and `ffmpeg` into `tools\`. |
| `youtube_auto_update` | `1` | `1` = keep `yt-dlp` updated at startup. |
| `youtube_cache_mb` | `2048` | Max YouTube audio cache size in MB (`0` = disabled). |

### Scrubbing, Keyboard & Controller

| Setting | Default | Action |
| :--- | :--- | :--- |
| `pad_scrub_hold` | `LEFT` | Button held while pressing `RT` / `LT` to scrub |
| `scrub_step_seconds` | `5` | Seconds jumped on full trigger press (half press = `1` s) |
| `key_scrub_fwd`, `key_scrub_back` | *(empty)* | Optional keyboard scrub keys (e.g. `0x27` / `0x25`) |
| `key_next_track`, `key_prev_track` | `END`, `HOME` | Next / Previous track |
| `key_pause`, `key_toggle` | `PAUSE`, `F8` | Pause/Play and Hotkey-mode toggle |
| `key_vol_up`, `key_vol_down` | `]`, `[` | Custom volume up / down |
| `key_shuffle` | *(empty)* | Toggle shuffle |
| `pad_next_track`, `pad_prev_track`, `pad_pause` | `RB+A`, `RB+B`, `RB+X` | Controller playback combos |
| `pad_vol_up`, `pad_vol_down`, `pad_shuffle`, `pad_toggle` | *(empty)* | Optional controller volume / shuffle / toggle combos |

---

## 🛠️ Troubleshooting

- **KittyTune or Spotify isn't picked up** (`radio.log` reports `0x80070422`, or no media card appears in Windows Quick Settings when playing):
  Windows' **Now Playing Session Manager** service (`NPSMSvc`) was likely disabled by a Windows debloat script. In an **Administrator Command Prompt**, run:
  ```bat
  reg add "HKLM\SYSTEM\CurrentControlSet\Services\NPSMSvc" /v Start /t REG_DWORD /d 3 /f
  ```
  Repeat for the per-user service copy listed in `radio.log` (e.g. `NPSMSvc_xxxxx`), then **restart Windows**. (`3` = Manual, Windows' default.)
- **KittyTune doesn't auto-launch when picking the KittyTune source:**
  Verify `kittytune_launch=1` in `radio.ini` and check that KittyTune Desktop is installed (registering `kittytune://` under `HKCU\Software\Classes\kittytune` or located in `%LOCALAPPDATA%\KittyTune\KittyTune.exe`, `%LOCALAPPDATA%\Programs\KittyTune\KittyTune.exe`, or `%ProgramFiles%\KittyTune\KittyTune.exe`). You can also start KittyTune manually (including via `./gradlew run`) and the mod will attach immediately.
- **KittyTune runs via `./gradlew run` and volume doesn't change:**
  Make sure your Windows audio session is running under `KittyTune.exe`, `java.exe`, or `javaw.exe` (all three are targeted by `mixer_names()`), and check `plugins\gta6-custom-radio\radio.log` for WASAPI/SMTC diagnostics.
- **Custom isn't on the wheel:** Exit and re-enter the vehicle; check `wheel:` lines in `radio.log`.
- **Game hangs on a black loading screen:** Set `custom_text=0` in `radio.ini`.
- **Progress bar doesn't appear:** Ensure `enable_overlay = true` is set in `vise.ini`.
- **Saves:** Switches back cleanly in most cases; to be completely safe, switch to a vanilla station before saving.

---

## 🔧 Technical Notes & Building from Source

- **Zero game file edits:** Everything runs in memory via VISE hooks (`text`, `audio data`, `song/artist wheel lines`, and `radio mixer volume`).
- **Windows SMTC + WASAPI bridge:** Both KittyTune and Spotify use Windows' System Media Transport Controls (`GlobalSystemMediaTransportControlsSessionManager`) and WASAPI `ISimpleAudioVolume`. When a game runner blocks WinRT calls inside the game process, the mod automatically spawns a lightweight `rundll32.exe` (`SpotifyHelperW`) subprocess synced via shared memory that exits cleanly with the game.
- **Building & Testing:**
  - **Windows plugin (Visual Studio 2022, CMake 3.24+):**
    ```powershell
    git clone https://github.com/letilav0/VISE vise-sdk-src
    cmake -S . -B build -A x64 -DVISE_ROOT=vise-sdk-src
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure
    ```
    Output plugin: `build\modules\Release\gta6-custom-radio.asi`.
  - **Portable unit tests (Linux / Windows, no VISE SDK required):**
    ```bash
    cmake -S . -B build/tests -DCMAKE_BUILD_TYPE=Release
    cmake --build build/tests --parallel
    ctest --test-dir build/tests --output-on-failure
    ```
  - GitHub Actions (`.github/workflows/build.yml`) runs both `ubuntu-latest` unit tests and `windows-latest` MSVC `.asi` + `ctest` + release packaging automatically.

| Folder | Contents |
| :--- | :--- |
| `src/` | Plugin core, config parser, SMTC/WASAPI controller, radio engine, YouTube & overlay HUD |
| `tests/` | Automated CTest unit tests for `radio.ini` config, SMTC/WASAPI/launch logic, and audio tags |
| `third_party/` | `dr_mp3`, `dr_flac`, `dr_wav` (David Reid) and `stb_vorbis` (Sean Barrett) |
| `package/` | Release zip payload (`radio.ini`, `README.txt`) |

---

## 🙌 Credits & Contributors

This project builds on the awesome work of the GTA VI modding community:

| Contributor | Contribution |
| :--- | :--- |
| **[kunaiss](https://github.com/kunaiss)** | **[GTA6 Custom Radio](https://github.com/kunaiss/GTA-6-Custom-Radio-Station)**: original PC/VISE port, Spotify/YouTube sources, wheel overlay HUD |
| **[mastersword64](https://github.com/mastersword64)** | **[GTA6-FM](https://github.com/mastersword64/GTA6-FM)**: original PS5 mod, radio-wheel approach, and music player design |
| **[letilav0](https://github.com/letilav0)** | **[VISE](https://github.com/letilav0/VISE)**: the script extender and C++ SDK |
| **[gcardoso93](https://github.com/gcardoso93)** | Song title & artist on the radio wheel and save-load crash fix |
| **[alan7383](https://github.com/alan7383)** | **[KittyTune Desktop](https://github.com/alan7383/KittyTuneDesktop)** integration (SMTC, WASAPI mixer/distance fade, auto-launch, CI tests) |

*The original GTA6-FM is provided as-is for educational and personal use.*
