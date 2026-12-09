GTA6 Custom Radio adds your own **Custom** station to GTA VI's radio wheel (PC, game version 1.0.2.1, VISE).
Play your own music (MP3, FLAC, WAV, OGG), YouTube / YouTube Music playlists, Spotify, or **KittyTune Desktop** on it.

### New in 1.3.1
- **KittyTune Desktop parity & polish (without modifying KittyTune):**
  - **Shuffle & buffering sync:** forwards `key_shuffle` / `pad_shuffle` commands to SMTC sources including KittyTune (`is_smtc`), and gently retries `TryPlayAsync` during initial HLS / Widevine buffering.
  - **Surgical WASAPI PID targeting:** detects KittyTune's exact SMTC window PID first (so running `./gradlew run` via `java.exe` / `javaw.exe` never adjusts volume on unrelated Java apps).
  - **Smart auto-launch & focus protection (`kittytune_keep_focus=1`, `kittytune_path=`):** checks if KittyTune is already running before launching (avoiding focus-stealing `kittytune://` window raises when already open without a track), supports custom `kittytune_path=` for portable ZIP installs, and automatically minimizes auto-launched KittyTune once playback is ready so GTA VI keeps focus.
  - **Speed DSP timeline & safe text:** interpolates SMTC progress and scrubbing using `PlaybackRate` (for KittyTune's speed/Nightcore/Slowed+Reverb effects), sanitizes `~` in SMTC metadata, and adds `{album}` + `{source}` placeholders to `wheel_text`.

### New in 1.3.0
- **KittyTune Desktop integration:** pick the **KittyTune** source on Custom (`X` on the radio wheel) to steer [KittyTune Desktop](https://github.com/alan7383/KittyTuneDesktop) straight from GTA VI:
  - **Windows SMTC (`KittyTune.KittyTune`):** live song title & artist on the radio wheel, full track timeline/progress bar, play/pause, next/previous track, and scrubbing/seek.
  - **WASAPI volume & distance fade:** adjusts KittyTune's Windows mixer volume (`Y` / `B` on the wheel, `]` / `[` on keyboard, and out-of-car distance fade) for `KittyTune.exe` as well as `java.exe` / `javaw.exe` (for Gradle dev runs), restoring full volume and pausing when you switch away.
  - **Auto-launch:** when `KittyTune` is selected and not yet running, automatically launches KittyTune via the `kittytune://` URL protocol or standard Windows install paths (`%LOCALAPPDATA%\KittyTune`, `%LOCALAPPDATA%\Programs\KittyTune`, `%ProgramFiles%\KittyTune`).
  - **Settings:** `kittytune=1` and `kittytune_launch=1` enabled by default in `radio.ini` (appended automatically when updating).

### New in 1.2.0
- **YouTube and YouTube Music:** put playlist, album or video links in `youtube.txt`; each becomes a
  music source on Custom, with song info, progress bar, scrubbing, next / previous and shuffle.
  The tools it needs (yt-dlp, deno, ffmpeg) are downloaded on first use; songs are cached after they play.
- **Spotify** (desktop app or web player): controlled from the game with all the usual controls,
  song info, progress bar, volume and the fade outside the car. No login or Premium needed.
- **Music sources:** switch between Local Music, Spotify and your YouTube links with **X** on the
  radio wheel; Custom remembers the last one.
- **Controls box:** the controller buttons in the bottom-left corner while the radio wheel is open.
- Overlay text in a cleaner font, sized to your screen.

If Spotify isn't picked up, see Troubleshooting in `README.txt` (Windows' NPSMSvc service).
YouTube playback uses yt-dlp, which YouTube's terms of service don't allow; use it at your own risk.

### 1.1.2 (hotfix)
- The progress and volume bars are now drawn inside the game through VISE's overlay, so they show up
  in recordings and clips. Needs `enable_overlay = true` in `vise.ini`; without it they fall back to
  the old see-through window.
- LT / RT button prompts at the ends of the progress bar.
- Other plugins that draw with VISE's overlay (like `speedometer.asi`) and `.luau` scripts keep working.

### 1.1.1 (hotfix)
- Fixed: Custom stopped when you got out of the car with the engine still running. It now stays on
  and fades with distance, like the game's radio.

### New in 1.1.0
- **Song title and artist** on the radio wheel, from your files' tags (thanks to gcardoso93).
- **Progress bar** under the song info while the wheel is open, with your place in the song and its length.
- **Scrubbing:** hold D-pad Left, then RT / LT (half press = 1 s steps, full press = 5 s).
- **Volume on the radio wheel:** Y / B with the wheel open, for Custom and for the game's stations
  (separate from the Media volume setting), with a volume bar that fades out.
- Getting out of the car: the music now stays on and fades with distance, like the game's radio.
- Custom stays silent while the car radio is turned off.
- Fixed a crash after loading a save (thanks to gcardoso93).

The progress and volume bars need `enable_overlay = true` in `vise.ini` to appear in recordings.

**Install:** unzip, then copy the `plugins` folder into the folder that holds your runner `.exe`
(for Larp that's `Larp\bin\`). **Updating:** replace `gta6-custom-radio.asi`; new settings are added
to your `radio.ini` automatically. Full instructions and every setting are in `README.txt`.

Built on [GTA6-FM](https://github.com/mastersword64/GTA6-FM) by mastersword64. Runs on [VISE](https://github.com/letilav0/VISE).
