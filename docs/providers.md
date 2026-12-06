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
| `motionRef` | drive a character with a performance video |
| `voice` | text to speech |
| `stt` | speech to text (dictation) |

`ModelInfo::maxRefImages` and `acceptsRefVideo` tell the prompt composer how many references fit.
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
    an input video of up to 15 s, which Director uses for graybox edits and performances.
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

Artlist does not offer a public generation API, only an MCP server tied to an Artlist account. If
it publishes one, it can be added as a new adapter.

## Adding an adapter

1. Subclass `Provider` in `src/providers/` and register it in
   `ProviderRegistry::ProviderRegistry`.
2. Long-running jobs should save what they need to keep polling with `job->setState(...)`, and
   implement `resume()`.
3. Report progress with `job->setProgress(p, message)`.
4. Download results with `download()` or `saveOutput()`, which write into the job's output folder.
5. Use `net::onFinished(reply, job, ...)` so callbacks are skipped if the job is deleted.
6. Add a test with a local fake server (see `tests/tst_chatstream.cpp`).
