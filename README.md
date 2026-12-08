# Genesis Studio

**An open-source, AI-forward video editor for macOS, Windows and Linux.**

Genesis Studio is built around the way generative video actually gets made. You define a film's **vibe**
once, design **characters** as style sheets with **outfit** variants, describe **locations**, record
yourself acting out **performances**, and write **scenes**. Genesis Studio assembles each prompt with the
right reference images and sends it to the models you choose: OpenRouter, Google Gemini, xAI Grok,
Runware, Runway, ElevenLabs, Artlist (through its MCP server), any other MCP server, or any
OpenAI-compatible server. When a take is almost right, **graybox** the parts
you want changed and send it back for an edit.

![Scenes view](docs/screenshots/scenes.png)

## Features

- **Vibe:** a style description (typed, dictated, or started from presets such as Noir, Cartoony or
  Anime) that is injected into every prompt, plus optional mood-board images.
- **Characters and outfits:** generate a turnaround sheet (front, side and back on a plain
  background) from an appearance description using a built-in layout template. Outfit variants
  (Sunny Day, Courtroom, Snow…) are generated as edits of the base sheet so the character stays
  consistent. Every generation is kept in a history you can switch between.
- **Locations:** the "setting" section, with reference images attached to every scene set there.
- **Scenes:** describe what happens and mention characters with `@Bill` or `@Bill:courtroom`, or just
  use their names. Genesis Studio resolves the cast, picks the right outfit sheets and builds the prompt:

  ```
  VIBE:        …the project's vibe…
  CHARACTERS:  - Bill (wearing: navy suit): … Their character sheet is reference image 1
  SETTING:     Courthouse: … See reference image(s) 2, 3.
  SCENE:       Bill slams a folder on the table.
  ```

  You can review and edit the exact prompt and numbered references before anything is sent.
- **Face and body mapping:** record a performance with your webcam (or import one) and attach it
  to a scene. Models that accept a driving video (Gemini Omni, Runway Act-Two) receive it directly.
  For other models, Genesis Studio extracts pose frames and sends them as references.
- **Grayboxing:** draw boxes over a take, animate them with keyframes, and choose **cover** (gray out
  the region) or **reveal** (gray out everything else). **Brush** shapes let you paint the exact
  region; the painted shape follows the box's keyframes. Genesis Studio renders the masked video and sends it
  to a video-edit model with your instruction. The result comes back as a new take linked to the
  original.
- **Voice:** give characters a voice and generate dialogue lines (ElevenLabs or OpenAI-compatible
  TTS). **Dictation** works in every text field.
- **Assistant:** a chat panel that knows your project and can create characters, outfits, locations
  and scenes. It can also start generations, but you approve anything that costs money.
- **The cut:** each scene is cut from clips, which are ranges of its takes. Add takes to the cut,
  split at the playhead, drag clip edges to trim, drag clips and scenes to reorder, then play it
  through. Export one MP4 or **every clip as its own file** to finish in your editor of choice.
- **Continuity:** **extend** a take with a follow-on generation (it lands right after it in the cut),
  and pin a scene's **first and last frame**. For example, start a scene on the last frame of the
  previous one.
- **Undo and redo** for every change to the project (Ctrl+Z / Ctrl+Shift+Z). Deleted media can be
  restored too. Projects save automatically as you work; Ctrl+S just confirms it.
- **Bring your own models:** choose a default model per task, override it per scene, add model ids
  as providers release them, or add any OpenAI-compatible endpoint. A built-in **mock provider** lets
  you try the whole workflow offline, at no cost.
- **Plain-folder projects:** JSON plus your media, easy to back up, diff or keep in git. See
  [docs/project-format.md](docs/project-format.md).

| Graybox editor | Prompt review |
|---|---|
| ![Graybox](docs/screenshots/graybox.png) | ![Prompt preview](docs/screenshots/prompt-preview.png) |

## Install

Download a build from [Releases](https://github.com/cd-4/genesis-studio/releases):

- **Linux:** `GenesisStudio-*-linux-x86_64.AppImage` (ffmpeg included). Run `chmod +x` on it, then start it.
- **Windows:** `GenesisStudio-*-windows-x64.zip` (ffmpeg included). Unzip it and run `GenesisStudio.exe`.
- **macOS:** `GenesisStudio-*-macos.dmg`. Genesis Studio also needs ffmpeg: `brew install ffmpeg`.

Then open **Preferences → Providers & keys** and add a key for at least one provider. Keys go to the
system keychain and are never stored in project folders. Genesis Studio also reads the usual environment
variables (`OPENROUTER_API_KEY`, `GEMINI_API_KEY`, `XAI_API_KEY`, `RUNWARE_API_KEY`,
`RUNWAYML_API_SECRET`, `ELEVENLABS_API_KEY`); `DIRECTOR_KEY_<PROVIDER>` overrides everything.

## Build from source

Requirements:

- CMake 3.21 or newer and a C++20 compiler (GCC 11+, Clang 14+, MSVC 2022)
- Qt 6.8 or newer with Qt Quick, Quick Controls 2 and Qt Multimedia
- ffmpeg and ffprobe on `PATH` at runtime (or set `DIRECTOR_FFMPEG_DIR`)
- QtKeychain: the build uses an installed copy if it finds one, otherwise CMake downloads it
  (`-DDIRECTOR_WITH_KEYCHAIN=OFF` to skip)

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure   # unit, integration and UI smoke tests
./build/GenesisStudio                         # GenesisStudio.app on macOS, GenesisStudio.exe on Windows
```

Platform notes:

- **Linux:** install Qt 6 from your distribution or the Qt installer. For keychain storage, also
  install `libsecret-1-dev` (Debian/Ubuntu) or `libsecret` (Arch).
- **macOS:** `brew install qt ninja ffmpeg`, then run the commands above.
- **Windows:** use the Qt online installer (MSVC 2022 64-bit with Qt Multimedia), run the commands
  from a *Developer PowerShell for VS 2022*, and put ffmpeg on `PATH` (`choco install ffmpeg`).

Useful flags:

- `--demo <dir>` creates a sample project.
- `--view scenes` opens a specific section.
- `--smoke-test` runs the headless UI check used in CI.

## Providers

| Provider | Chat | Image / edit | Video | Video edit | Performance | Voice | Dictation |
|---|---|---|---|---|---|---|---|
| OpenRouter | ✓ | ✓ | ✓ | | | | |
| Google Gemini | ✓ | ✓ (Nano Banana, 14 refs) | ✓ (Omni) | ✓ | ✓ | | |
| xAI Grok | ✓ | ✓ | ✓ | ✓ | | | |
| Runware | | ✓ (Nano Banana, Seedream, FLUX) | ✓ (Veo, Seedance, Kling; first/last frame, extend) | | | ✓ | |
| Runway | | | | ✓ (Aleph) | ✓ (Act-Two) | | |
| Artlist / any MCP server | | ✓ | ✓ | depends on tools | | ✓ | |
| ElevenLabs | | | | | | ✓ | ✓ |
| OpenAI-compatible (custom) | ✓ | ✓ | | | | ✓ | ✓ |
| Mock (offline) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ |

Model lists are fetched from each provider when possible, and you can add any model id yourself.
Artlist is reached through its hosted MCP server: sign in with your Artlist account in Preferences.
See [docs/providers.md](docs/providers.md) for details and for how to add an adapter.

## Architecture

The app is C++20 and Qt 6, with a QML user interface. The core (`src/`) has no UI code and is fully
covered by tests:

```
src/core       Project: the on-disk project folder
src/prompt     Template engine, @mention resolver, prompt composer
src/providers  Provider interface, adapters, registry
src/jobs       Persistent job queue (long video jobs resume after a restart)
src/media      ffmpeg wrapper, graybox renderer, timeline export
src/chat       Assistant session with tool calls
src/secrets    API keys in the OS keychain
src/app        Director: the controller QML talks to
qml/           Views and components
resources/templates  Built-in prompt templates (overridable per user or per project)
```

## Contributing

Issues and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Genesis Studio is released under the [MIT License](LICENSE). Release builds bundle unmodified LGPL builds of
[FFmpeg](https://ffmpeg.org) (Linux and Windows) as separate executables, and use
[Qt](https://www.qt.io) under the LGPLv3.
