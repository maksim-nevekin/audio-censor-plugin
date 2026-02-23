# Audio Censor – OBS Studio plugin

Audio Censor is an OBS Studio plugin that censors banned words in your live audio stream in real time.  
It uses the Vosk speech recognition engine to detect speech and then mutes or replaces detected words with a beep sound.

## Features

- Audio filter for OBS: can be added to any audio source (microphone, Desktop Audio, AUX, etc.).
- Banned words list: add, remove, edit; case-sensitive or case-insensitive; import/export from `.txt`.
- Actions: **Mute** (silence) or **Replace with beep** (WAV file).
- Settings: Vosk model path, beep WAV path, confidence threshold, processing delay (for better sync with recognition).
- Settings dialog: **Tools → Audio Censor** and a button in the filter properties.

## System requirements

- **OBS Studio** 30.0.0 or later.
- **CPU**: 4+ cores recommended (real‑time speech recognition).
- **RAM**: at least 2 GB free; for large Vosk models 4+ GB is recommended.
- **OS**: Windows 10/11, macOS Ventura/Sonoma or newer, Ubuntu 22.04/24.04 (or a similar distro with libobs and Qt).

## Installation

### Windows

You typically get a ZIP archive like `AudioCensor-Plugin-1.0.0.zip` with this structure:

- `bin/` – compiled plugin binary (`audio-censor-plugin.dll` on Windows)
- `data/` – `beep_default.wav`, `banlist_twitch.txt`
- `README.txt`, `LICENSE`, `INSTALL.txt`

**Manual installation from ZIP:**

1. Close OBS Studio.
2. Unzip the archive somewhere (e.g. your Downloads folder).
3. Create the plugin directory (if it doesn’t exist yet):
   - `%APPDATA%\obs-studio\plugins\audio-censor\bin\64bit\`
   - `%APPDATA%\obs-studio\plugins\audio-censor\data\`
4. Copy files from the ZIP:
   - From `bin/` → `audio-censor-plugin.dll` to  
     `%APPDATA%\obs-studio\plugins\audio-censor\bin\64bit\`
   - From `data/` → `beep_default.wav` and `banlist_twitch.txt` to  
     `%APPDATA%\obs-studio\plugins\audio-censor\data\`
   - Optionally copy `README.txt`, `LICENSE`, `INSTALL.txt` into  
     `%APPDATA%\obs-studio\plugins\audio-censor\` for reference.
5. Start OBS Studio.
6. Open **Filters** for your microphone (or any audio source) → **+** → you should see **Audio Censor Filter** in the list and be able to add it.

If you have the NSIS installer (`AudioCensorSetup.exe`) instead of ZIP, just run it and follow the wizard – it will place files into `%APPDATA%\obs-studio\plugins\audio-censor\...` automatically.

### macOS

1. Download `.pkg` / `.dmg` or build from source.
2. Install the package or manually copy the plugin into:
   - `~/Library/Application Support/obs-studio/plugins/audio-censor/bin/`
   - `~/Library/Application Support/obs-studio/plugins/audio-censor/data/`
3. Restart OBS Studio and check the filter list for **Audio Censor Filter**.

### Linux

1. Build from source (see below) and run:

```bash
sudo make install
```

   The plugin will be installed into `/usr/lib/obs-plugins/` (or the CMake install prefix).

2. Or copy manually:
   - `libaudio-censor-plugin.so` → `~/.config/obs-studio/plugins/audio-censor/`
   - `data/` → `~/.config/obs-studio/plugins/audio-censor/data/`

Then restart OBS.

## Vosk model

The plugin does **not** ship a speech model. You have to download it separately.

- **Model downloads (English, Russian, others):**  
  `https://alphacephei.com/vosk/models`

- Recommended examples:
  - Russian: `vosk-model-small-ru-0.22` or larger / newer.
  - English (US): `vosk-model-small-en-us-0.15` or `vosk-model-en-us-0.22`.

Steps:

1. Download and unpack the model into some folder, e.g.  
   `C:\models\vosk-model-small-en-us-0.15` or `/opt/vosk-model-small-en-us-0.15`.
2. In OBS, open **Tools → Audio Censor** or open the filter properties.
3. Set **Vosk model path** to that folder.

If the model is not found or cannot be loaded, the plugin will log a warning and simply skip recognition (no censorship applied, but OBS will not crash).

## Configuring the word list

1. Open **Tools → Audio Censor** or, in the filter properties, click **Open Audio Censor settings**.
2. Add words directly in the table or click **Import...** and select a `.txt` file:
   - one word per line;
   - lines starting with `#` are treated as comments and ignored.
3. Enable **Case sensitive** if you want exact case matching.
4. Choose the action:
   - **Mute** – replace the detected word segment with silence;
   - **Replace with beep** – replace with the sound from the configured WAV file.
5. Settings are stored in OBS profiles/scenes (via `obs_data_t`) and can be overridden per source.

The `data/banlist_twitch.txt` file in the plugin directory is an example list (Russian + English). You can import and edit it.

## Delay calibration

- The **Delay (ms)** parameter in the filter properties controls the audio buffer delay (default 500 ms).
- A **larger delay** improves synchronization between Vosk timestamps and audio, but adds latency to the output.
- If censored words are cut off or applied too late, **increase** delay (e.g. 700–1000 ms).
- If low latency is critical, **decrease** delay (e.g. 200–300 ms), watching for recognition quality.

## Building from source

```bash
git clone https://github.com/yourname/obs-audio-censor
cd obs-audio-censor/audio-censor-plugin
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
sudo make install   # Linux / macOS; on Windows copy the DLL to your OBS plugins folder
```

**Dependencies:**

- OBS Studio development files (libobs + headers; set `OBS_BUILD_DIR` or explicit include/lib paths if needed).
- Qt5 or Qt6 (Widgets).
- Vosk (optional for build in this repo: if not found, a stub is used and recognition is disabled).

Example with explicit paths:

```bash
cmake .. \
  -DCMAKE_BUILD_TYPE=Release \
  -DOBS_BUILD_DIR=/path/to/obs-build \
  -DVOSK_ROOT=/path/to/vosk
```

## Troubleshooting

| Problem | Solution |
|--------|----------|
| Plugin does not appear in the filter list | Make sure the DLL/so is in a 64‑bit `obs-plugins` location. Restart OBS. |
| Vosk model load error | Point **Vosk model path** to the **directory** containing the model files (after unpacking). Re-download from alphacephei.com if needed. |
| OBS crashes when adding filter | Ensure the model path is empty or correct. With no model, the plugin should not crash (recognition is skipped). Use the latest plugin build. |
| Words are not censored | Check case sensitivity, confidence threshold, and delay. Make sure the word is in the list and the model language matches the spoken language. |
| High audio latency | Lower **Delay (ms)** in filter properties. |
| Beep is not played | Check the WAV path and that it is 16‑bit PCM. Try `data/beep_default.wav`. |

## Feedback

- OBS Forum: [obsproject.com/forum](https://obsproject.com/forum)
- GitHub Issues / Discussions for the project repository (if published on GitHub).

## Release checklist

- [ ] Tested on Windows 10/11  
- [ ] Tested on macOS Ventura/Sonoma  
- [ ] Tested on Ubuntu 22.04/24.04  
- [ ] No memory leaks (Valgrind / Dr. Memory)  
- [ ] Safe behavior without Vosk model (no crashes)  
- [ ] Clean unload on OBS exit  

## License

GPL-2.0-or-later. See [LICENSE](LICENSE).

---

## Creating a release ZIP

After building the plugin, you can create a distributable archive:

```bash
# From the plugin root after building into build/
cd audio-censor-plugin
mkdir -p release/bin release/data
# Linux build (this repository, default):
cp build/libaudio-censor-plugin.so release/bin/

# If you build on Windows or macOS, use the corresponding library instead:
# Windows: cp build/audio-censor-plugin.dll release/bin/
# macOS:   cp build/libaudio-censor-plugin.dylib release/bin/

cp data/beep_default.wav data/banlist_twitch.txt release/data/
cp README.md release/README.txt
cp LICENSE INSTALL.txt release/
cd release
zip -r ../AudioCensor-Plugin-1.0.0.zip bin data README.txt LICENSE INSTALL.txt
```

The archive must contain:
- `bin/` – compiled plugin library
- `data/` – `beep_default.wav`, `banlist_twitch.txt`
- `README.txt` (copy of README.md)
- `LICENSE`
- `INSTALL.txt` (short installation guide)
