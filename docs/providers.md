# Providers

Every AI service is an adapter implementing `director::Provider` (`src/providers/provider.h`):

```cpp
virtual QList<ModelInfo> builtInModels() const;  // ids, capabilities, reference limits
virtual void refreshModels();                     // optional: fetch the live model list
virtual void start(Job *job);                     // asynchronous; ends in succeed/fail
virtual void resume(Job *job);                    // continue polling after an app restart
virtual ChatStream *chat(model, messages, tools); // optional, OpenAI message format
```

A job's request is provider-neutral:

- `capability`
- `prompt`
- `refs`: absolute image paths, in order. Reference image N in the prompt is `refs[N-1]`.
- `refVideo`
- `params`: `aspectRatio`, `duration`, `resolution`, `voiceId`, `text`, `audioFile`

Capabilities:

| id | meaning |
|---|---|
| `chat` | assistant conversations |
| `image` | text plus optional references to an image (character sheets, locations) |
| `imageEdit` | edit an image (outfit variants) |
| `video` | text plus references to a video (scene takes) |
| `videoEdit` | edit an input video (graybox edits) |
| `videoExtend` | continue an existing clip |
| `motionRef` | drive a character with a performance video |
| `voice` | text to speech |
| `stt` | speech to text (dictation) |

`ModelInfo::maxRefImages` and `acceptsRefVideo` tell the prompt composer how many references fit,
and `firstFrame`/`lastFrame` say whether a model can start or end on a given image (passed as
`params.firstFrame` / `params.lastFrame`).
When they don't all fit, references are dropped in priority order (character sheets, then
location images, then pose frames, then vibe images) and the prompt preview warns about it.

## Built-in adapters

The endpoints below were checked against each provider's public documentation in December 2026.
Providers change their APIs often. If something breaks, check the official docs first.

- **OpenRouter** (`openrouter.ai/api/v1`)
  - Chat: `/chat/completions` with SSE streaming and tools.
  - Images: chat completions with `modalities: ["image","text"]`. The image comes back as a data URL
    in `message.images`.
  - Video: `POST /videos`, then poll `polling_url` and download `unsigned_urls[0]`.
  - Models are fetched from `/models?output_modalities=all` and `/videos/models`.
- **Google Gemini** (AI Studio key, `x-goog-api-key`)
  - Chat: the OpenAI-compatible endpoint `/v1beta/openai/chat/completions`.
  - Images: Nano Banana models via `generateContent` with inline reference images (up to 14).
  - Video: Gemini Omni via `POST /v1beta/interactions` with text, image and video inputs. It can edit
    an input video of up to 15 s, which Genesis Studio uses for graybox edits and performances.
  - The Veo preview models were shut down in the Gemini API in October 2026; Veo remains available
    through OpenRouter.
- **xAI** (`api.x.ai/v1`)
  - Chat: `/chat/completions`.
  - Images: `/images/generations` and `/images/edits` (up to 5 input images).
  - Video: `/videos/generations` (reference images) and `/videos/edits` (input video). Poll
    `/videos/{request_id}`.
- **Runway** (`api.dev.runwayml.com/v1`, `X-Runway-Version: 2024-11-06`)
  - Video edit: `/video_to_video` (Aleph).
  - Performance: `/character_performance` (Act-Two).
  - Poll `/tasks/{id}`. Inputs are sent as data URIs, up to 16 MB.
- **Runware** (`api.runware.ai/v1`, a JSON array of tasks)
  - Images: `imageInference` with `inputs.referenceImages` (Nano Banana 2 and Pro, Seedream, FLUX.2).
  - Video: `videoInference` with `deliveryMethod: "async"`, then poll `getResponse`. First and last
    frames go in `inputs.frameImages`, and extend goes in `inputs.video` (Veo 3.1, Seedance, Kling).
    Reference sheets go in `inputs.referenceImages`, which most models do not allow together with
    frames (frames win). Kling 3 Pro (`klingai:kling-video@3-pro`) only accepts reference images for
    motion control, so it gets no sheets. Kling 3 Omni Pro (`klingai:kling-video@o3-pro`) takes up to 7,
    or 6 plus one first frame.
  - Speech: `audioInference` with `speech: {text, voice}`.
- **ElevenLabs**
  - Voice: `/v1/text-to-speech/{voice_id}`.
  - Voices: `/v2/voices`.
  - Dictation: `/v1/speech-to-text` (Scribe).
- **OpenAI-compatible** (added in Preferences with a base URL)
  - Chat: `/chat/completions`.
  - Images: `/images/generations` and `/images/edits`.
  - Voice: `/audio/speech`.
  - Dictation: `/audio/transcriptions`.
- **Mock:** an offline stand-in for every capability, used by the tests. In chat, a message of the
  form `/tool name {json}` makes it call that tool.

## MCP servers (Artlist and others)

Artlist offers generation through its hosted MCP server (`https://mcp.artlist.io/mcp`) instead of a
REST API. Genesis Studio has a general MCP client (`src/mcp/`), so it works with any remote MCP server:

- **Transport:** Streamable HTTP. JSON-RPC is POSTed to the endpoint and answered with JSON or SSE,
  and Genesis Studio follows the `Mcp-Session-Id` header.
- **Sign-in:** OAuth following the MCP authorization spec:
  1. Read the protected-resource metadata, then the authorization-server metadata.
  2. Get a client id. Genesis Studio uses dynamic client registration when the server offers it.
     Otherwise it uses a client-ID metadata document, `docs/oauth/client-metadata.json`, which must
     be served at `https://cd-4.github.io/genesis-studio/oauth/client-metadata.json` (GitHub Pages from
     `docs/`).
  3. Authorization code with PKCE in the browser, redirected to `http://127.0.0.1:47863/callback`.
  4. Refresh tokens keep you signed in.

  Tokens are stored in the OS keychain. If a server only accepts pre-approved apps, paste an access
  token instead.
- **Tools become models:** generator tools (image, video, voice, extend) appear as models, with
  capabilities inferred from names and schemas. You can adjust them by adding a custom model.
  Genesis Studio's requests are mapped onto each tool's input schema (prompt, aspect ratio, duration,
  reference images and video as data URIs). Media in results (inline data, resource links, URLs)
  are downloaded. If a tool returns a job id and the server has a status tool, Genesis Studio polls it.
- **Assistant:** the assistant can call every tool, but each call needs your confirmation.

Artlist's tool list is only visible after signing in, so the mapping is heuristic. Artlist may also
limit which apps can sign in.

## Adding an adapter

1. Subclass `Provider` in `src/providers/` and register it in
   `ProviderRegistry::ProviderRegistry`.
2. Long-running jobs should save what they need to keep polling with `job->setState(...)`, and
   implement `resume()`.
3. Report progress with `job->setProgress(p, message)`.
4. Download results with `download()` or `saveOutput()`, which write into the job's output folder.
5. Use `net::onFinished(reply, job, ...)` so callbacks are skipped if the job is deleted.
6. Add a test with a local fake server (see `tests/tst_chatstream.cpp`).
