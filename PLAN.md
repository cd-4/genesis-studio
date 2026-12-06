# Director: Implementation Plan

> **Status (2026-12-05):** milestones M0–M8 are implemented. A few decisions differ from the
> first draft:
> - The "setting" section is called **Locations** in the UI and on disk (`locations/`), so it
>   is not confused with app preferences.
> - Google shut down Veo in the Gemini API in October 2026. The Google adapter uses
>   **Gemini Omni** (Interactions API) for video and video editing; Veo is still available
>   through OpenRouter.
> - **Runway** (Aleph video-to-video, Act-Two performance) was added for graybox edits and
>   face/body mapping.
> - **Artlist** has no public generation API, so there is no adapter. The custom
>   OpenAI-compatible provider covers other services.
> - The license is **MIT**. Release builds bundle LGPL ffmpeg executables on Linux and Windows;
>   on macOS Director uses Homebrew's ffmpeg.
>
> See README.md, docs/project-format.md and docs/providers.md for the current state.

This plan implements the app described in `APP.md`: a desktop video editor built for AI generation. Users define a vibe, characters (with outfit variants), and settings. They compose scenes from those, generate images, video and voice with models they choose, play back the results, and send graybox edits back to the generator.

---

## 1. Tech stack

**Recommendation: C++20 + Qt 6 (Qt Quick / QML) + FFmpeg, built with CMake.**

| Need | How Qt covers it |
|---|---|
| Mac, Windows, Linux from one codebase | First-class support for all three, plus deploy tools (`macdeployqt`, `windeployqt`, linuxdeploy) |
| Playing video, scrubbing, frame stepping | `QtMultimedia` (`MediaPlayer` + `VideoOutput`), which uses an FFmpeg backend on every platform since Qt 6.5 |
| Graybox overlays drawn on top of video | QML items layered over `VideoOutput`; drag handles and keyframes are simple QML |
| Chat UI, galleries, forms, drag & drop | Qt Quick Controls, `ListView`/`GridView`, `DropArea` |
| HTTP to AI providers, streaming, uploads | `QNetworkAccessManager` (HTTP/2, multipart, SSE for chat streaming) |
| API keys stored securely | QtKeychain (macOS Keychain, Windows Credential Manager, libsecret/KWallet) |
| Microphone dictation | `QAudioSource` records audio, which goes to a speech-to-text provider |
| Licensing | LGPL. Dynamic linking is enough for a closed or open app |

No TypeScript or web runtime is involved: QML is a declarative UI language with a little inline JS for bindings. All logic lives in C++.

**Alternatives considered**
- *Rust + egui/iced/Slint:* nice language, but none has mature built-in video playback. We would need to embed libmpv or GStreamer and write our own overlay compositing. This is the runner-up if Rust is a hard preference.
- *Python + PySide6:* fastest to prototype on the same Qt foundation, but packaging and performance across three OSes are weaker. A reasonable fallback if iteration speed matters more than distribution.
- *Tauri/Electron:* ruled out (web/TS frontend).

**Video processing** (graybox rendering, trimming, frame extraction, thumbnails, audio muxing): ship a pinned LGPL **`ffmpeg`/`ffprobe` binary** per platform and drive it through `QProcess`. This is simpler and more robust than linking libav* directly. We can move hot paths to libav later if needed.

---

## 2. Project format on disk ("easy structure")

A project is a plain folder that people can read, diff and back up. Metadata is JSON; media are normal files.

```
MyFilm.director/
  project.json              # name, version, default models, aspect ratio, fps
  vibe.json                 # vibe text + optional reference images
  vibe/refs/*.png
  characters/
    bill/
      character.json        # name, aliases, description, voice id, base sheet
      sheet.png             # base style sheet (front/side/back, no background)
      outfits/
        sunny-day/
          outfit.json       # outfit prompt delta, derived-from, chosen sheet
          sheet.png
          history/*.png     # earlier generations, kept for undo/compare
        courtroom/...
        snow/...
  locations/
    courthouse/
      location.json
      refs/*.png
  performances/             # face/body reference videos ("face mapping")
    bill-shrug.mp4
    bill-shrug.json         # which character, trims, notes
  scenes/
    001-opening/
      scene.json            # description, cast (character+outfit), setting, model, params
      takes/
        take-001.mp4
        take-001.json       # exact prompt + refs + model + seed sent; job id; cost
      edits/
        edit-001.json       # graybox tracks + edit instruction
        edit-001.masked.mp4 # rendered graybox video sent to the model
        edit-001.result.mp4
  audio/
    voice/*.wav             # generated dialogue/VO
  chat/
    history.jsonl
  .director/                # cache: thumbnails, proxies, job queue state (not essential)
```

Rules:
- Slugs are folder names, and `character.json` has the display name plus **aliases**. Both feed the @mention resolver.
- Every generated asset has a sidecar JSON with the **full prompt and references actually sent**, so any take can be reproduced or regenerated.
- Each JSON file has a `schemaVersion` so we can migrate it later.
- API keys are **never** stored in the project. They go in the OS keychain.

---

## 3. Architecture

```
┌──────────────────────── QML UI ────────────────────────┐
│ Sidebar (Vibe / Characters / Settings / Performances / │
│ Scenes)  ·  Viewer + Timeline  ·  Inspector  ·  Chat   │
└───────────────▲────────────────────────────────────────┘
                │ Q_PROPERTY / QAbstractListModel / signals
┌───────────────┴──────────── C++ core ──────────────────┐
│ ProjectStore    load/save/watch the folder, models     │
│ PromptComposer  templates + vibe + refs → PromptBundle │
│ MentionResolver "@Bill in courtroom" → cast + sheets   │
│ JobQueue        async gen jobs, polling, retry, persist│
│ ProviderRegistry  → IProvider implementations          │
│ MediaService    ffmpeg/ffprobe wrapper (graybox render,│
│                 thumbnails, trims, mux, frame grab)    │
│ SecretStore     QtKeychain                             │
└────────────────────────────────────────────────────────┘
```

### 3.1 Provider abstraction ("free rein on models")

```cpp
enum class Capability { Chat, Image, ImageEdit, Video, VideoEdit,
                        VideoFromMotionRef, Voice, SpeechToText };

struct ModelInfo { QString provider, id, displayName;
                   QSet<Capability> caps;
                   int maxRefImages; bool acceptsRefVideo; /* limits, durations, aspect ratios */ };

class IProvider {
  virtual QList<ModelInfo> models() = 0;              // static list + live fetch where an API offers one
  virtual JobHandle submit(const GenRequest&) = 0;    // returns immediately
  virtual void poll(JobHandle) = 0;                   // long video jobs are async on every provider
  virtual void cancel(JobHandle) = 0;
};
```

- `GenRequest` is provider-neutral: prompt text, ordered reference images (with roles: character sheet, setting, style), optional reference video (performance or graybox), duration, aspect ratio, seed, and extra per-model params.
- Each adapter maps that onto its API and **reports what it can't honor**, e.g. "this model takes at most 3 reference images", so the UI can warn before anything is sent.
- Adapters to build first: **OpenRouter** (chat plus whatever image models it routes), **Google** (Gemini chat, Imagen/Gemini image, Veo video), **xAI/Grok** (chat, image, video), **ElevenLabs** (voice, STT). Then **Artlist** and others. *Check each provider's current public API and terms before building its adapter, especially Artlist, since availability and endpoints change quickly.*
- A **"Custom HTTP" provider** defined by a JSON config (endpoint, auth header, request/response mapping) lets users add services without a new build.
- Models are chosen per task (default in `project.json`, override per scene or per generation).

### 3.2 Prompt system

Templates are text files with placeholders. Built-in ones ship with the app, and users can override or copy them (stored per project and per user).

- `scene.video.tmpl`, the main structure from `APP.md`:
  ```
  VIBE:
  {{vibe}}

  CHARACTERS:
  {{#cast}}- {{name}} ({{outfit}}): {{description}} — see reference image {{refIndex}}
  {{/cast}}

  SETTING:
  {{setting.description}} — see reference image(s) {{setting.refIndices}}

  SCENE:
  {{scene}}
  ```
- `character.sheet.tmpl`: fixed layout instructions (one image, plain/transparent background, front, side and back views, consistent proportions, labeled turnaround). The user fills in only the **appearance**. The vibe is always injected.
- `character.outfit.tmpl`: an image-edit prompt. "Keep this exact character, same turnaround layout, change clothing to: {{outfit}}." It uses the base sheet as the reference, and preset outfits (Sunny Day, Courtroom, Snow, …) are one click.
- `setting.tmpl`, `edit.graybox.tmpl` ("Regenerate only the gray regions: {{instruction}}"), `edit.graybox-inverse.tmpl`, `performance.tmpl` ("Match the motion and facial expressions in the reference video for {{character}}"), `voice.tmpl`.

**PromptComposer** turns (template + project state + scene) into a `PromptBundle`: final text plus an **ordered, numbered list of reference files**. Indices in the text match image order. The bundle is always shown in a **preview/edit pane** before sending, and saved with the take.

**MentionResolver / prefill hook:**
1. Explicit cast: a dropdown list of character and outfit rows on the scene.
2. Implicit: scan the scene text for character names and aliases (`@Bill` or plain "Bill"). Add any matches to the cast, choosing the outfit by explicit `@Bill:courtroom`, the scene default, or the base sheet.
3. Add the setting's refs. Trim to the model's max references in priority order, and warn about anything dropped.

### 3.3 Job queue

- Everything is async. A job panel shows state, elapsed time, provider and cost estimate when known.
- Jobs are saved to `.director/jobs.json`, so closing the app during a 3-minute video generation resumes polling on next launch.
- Results download into the right folder and get a sidecar JSON, and the UI updates through the file watcher and model signals.

---

## 4. Feature breakdown

### 4.1 Vibe
- A text field plus optional reference images. A **dictate** button records from the mic, transcribes it through the chosen STT model, and an optional LLM pass tidies it into a vibe description.
- Preset chips (Noir, Cartoony, Anime, Claymation, Documentary, …) insert starter text.
- Injected into **every** prompt template through `{{vibe}}`. Scenes may add a vibe override or addition.

### 4.2 Characters & outfits
- Characters list → character page: appearance text, aliases, voice selection, base sheet gallery (generate N, pick one, keep history).
- Outfit variants are children of a character. Each is generated as an *edit of the base sheet* to keep identity consistent. Presets plus custom outfits.
- Import an existing image as a sheet (skip generation).

### 4.3 Settings (locations)
- Description plus generated or imported reference images, the same gallery and pick flow as characters.

### 4.4 Scenes & video generation
- Scene editor: description text with @mention autocomplete, cast table (character → outfit dropdown), setting dropdown, performance reference picker, model, duration, aspect ratio.
- "Preview prompt" shows the composed bundle with thumbnails of each numbered reference. Generate makes a new take.
- Takes list per scene; the user can pick a "selected take".

### 4.5 Face/body mapping (performances)
- Import a video or **record from webcam** (`QCamera` + `QMediaRecorder`). Trim with in/out points.
- Attach a performance to a cast member in a scene. It is sent as the reference video only to models with `VideoFromMotionRef`/`acceptsRefVideo`. For models without it, offer to extract key frames as pose reference images instead.

### 4.6 Viewer & timeline
- Video player: play/pause, scrub, frame step (←/→), loop in/out, speed, volume.
- Simple timeline: scenes in order using their selected takes, plus a voice/audio track. **Export** concatenates and muxes with ffmpeg. (A full NLE is out of scope for v1; the timeline only orders and trims clips.)

### 4.7 Grayboxing (video editing)
- Edit mode on a take: add **graybox tracks**. Each track is a rectangle (an ellipse can come later) with **keyframes** (time → x, y, w, h, normalized 0–1). Values are interpolated linearly between keyframes, and the user drags or resizes on the viewer to set a keyframe.
- Track mode: **Cover** (gray over the region) or **Reveal** (gray everything except the region(s)). Several tracks can be combined.
- Live preview is a QML overlay on the player. The **rendered** version comes from ffmpeg: generate a per-frame mask (an expression-driven `drawbox`/`geq`, or render mask PNGs from C++ via `QPainter` and overlay them, which is more reliable for interpolated keyframes), then composite a mid-gray (#808080) fill.
- The user enters an edit instruction, and `edit.graybox.tmpl` builds the prompt. The masked video (plus the original, if the model accepts both) goes to the chosen `VideoEdit` model, and the result becomes a new take linked to its parent.

### 4.8 Voice
- Per-character voice selection from the provider's voice list. A dialogue line becomes a generated audio file, previewed in the app and placed on the timeline audio track.

### 4.9 Chat assistant
- A docked chat panel using any `Chat` model, streaming. Project context goes in the system prompt: vibe, characters, settings, current scene.
- **Tool calls** into the app: `create_character`, `add_outfit`, `create_setting`, `draft_scene`, `compose_prompt`, `generate_take`. Each shows a confirm card before any action that costs money. This makes "chat-first" workflows possible without hiding the structured data.

---

## 5. Milestones

| # | Milestone | Done when |
|---|---|---|
| **M0** | Skeleton & CI | CMake + Qt 6 app opens a window on all 3 OSes. GitHub Actions matrix (ubuntu, macos, windows) builds and runs tests, and offscreen QML smoke test passes |
| **M1** | Project store + player | New/open project folder; sidebar sections with list models; import and play video with scrub and frame step; ffmpeg bundled; thumbnails |
| **M2** | Providers + jobs | Provider interface, keychain-backed settings page, job queue with persistence, a **mock provider** (returns canned images/videos) for tests, and the first real adapters: OpenRouter + Google |
| **M3** | Vibe, characters, outfits, settings | Templates + composer; sheet generation, gallery and picking; outfit edits from the base sheet; settings refs; dictation |
| **M4** | Scenes & video generation | Scene editor, mention resolver and prefill, prompt preview, takes, Veo/Grok video adapters |
| **M5** | Grayboxing | Keyframed tracks, Cover/Reveal, overlay preview, ffmpeg mask render, edit request, results linked as takes |
| **M6** | Performances + voice | Webcam record/import/trim, motion-ref routing and keyframe fallback, voice generation, ElevenLabs adapter |
| **M7** | Chat assistant + timeline export | Streaming chat with tool calls; assemble scenes and audio, export MP4 |
| **M8** | Packaging & release | Signed and notarized macOS `.dmg` (universal), Windows installer (MSIX or Inno Setup, signed), Linux AppImage (+ Flatpak later); auto-update check |

M1–M4 is the minimum product loop: define the vibe and characters, generate a scene, watch it.

---

## 6. Repository layout

```
director/
  CMakeLists.txt
  cmake/                   # deploy helpers, ffmpeg fetch script per platform
  src/
    app/                   # main.cpp, QML engine setup
    core/                  # ProjectStore, models, schema migration
    prompt/                # templates, composer, mention resolver
    providers/             # IProvider, registry, openrouter/, google/, xai/, elevenlabs/, custom_http/, mock/
    jobs/
    media/                 # ffmpeg wrapper, graybox renderer, thumbnails
    secrets/
  qml/                     # Main.qml, views/, components/, theme/
  resources/templates/     # built-in prompt templates
  tests/                   # Qt Test: composer, resolver, graybox interpolation, project round-trip, mock-provider job flow
  .github/workflows/ci.yml
```

Dependencies are Qt 6.8 LTS (Quick, Multimedia, Network, Test) and QtKeychain through vcpkg or CMake `FetchContent`, plus prebuilt LGPL ffmpeg per platform downloaded in CI. Anything public (repo, bundle id `io.github.cd-4.director`, package metadata) uses the `cd-4` identity.

---

## 7. Testing

- **Unit:** prompt composition snapshots, mention resolution (aliases, outfit syntax, reference-limit trimming), keyframe interpolation, project JSON round-trip and migration.
- **Integration:** a mock provider drives the full flow (sheet → outfit → scene → take → graybox edit) with no network.
- **UI smoke:** load every QML view offscreen (`QT_QPA_PLATFORM=offscreen`) in CI on all three OSes.
- **Provider contract tests:** run manually or nightly against real APIs with keys from CI secrets, kept out of PR CI.

---

## 8. Risks & open questions

1. **Provider APIs move fast.** Reference-image limits, motion-ref support and video-edit endpoints vary by model and change often. The capability flags plus the Custom HTTP provider handle this, but expect to keep adapters updated.
2. **Graybox editing depends on the model.** It only works with models that accept a video input for editing. The UI should show which selected models support it.
3. **Character consistency** across outfits and scenes is a model limitation. Keeping sheet history and allowing re-rolls helps.
4. **Cost visibility:** show estimates where providers expose pricing, and require confirmation for expensive video jobs.
5. **Code signing** for macOS and Windows needs paid certificates before public release.
6. **Resolved:** Qt/C++ was used. The v1 timeline is basic (order, trim and voice lines). The
   project is open source under MIT.
