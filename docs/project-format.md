# Project format

A Director project is a plain folder. Metadata is pretty-printed JSON with a `schemaVersion`, and
media are ordinary files. Paths inside JSON are **relative to the project root**. Folder names are
the ids ("slugs") of characters, outfits, locations and scenes.

```
My Film/
  project.json                    name, aspectRatio, per-project default models
  vibe.json                       { text, refs: [...] }
  vibe/refs/                      mood-board images
  characters/
    bill/
      character.json              name, aliases, description, sheet, history, inspiration, voice
      history/*.png               every generated or imported style sheet
      inspiration/*               optional images sent with the sheet prompt
      outfits/
        courtroom-attire/
          outfit.json             name, prompt, sheet, history
          history/*.png
  locations/
    courthouse/
      location.json               name, description, refs
      refs/*.png
  performances/
    shrug/
      performance.json            name, video, in, out, character, frames
      source.mp4
      frames/frame-01.png         pose frames for models without video input
  scenes/
    opening/
      scene.json                  title, description, cast, location, performances,
                                  dialogue, model, params, selectedTake, order
      takes/
        take-001.mp4
        take-001.json             prompt bundle, provider, model, params, duration, in/out
      edits/
        edit-001.json             take, instruction, tracks (graybox keyframes), rendered
        edit-001.masked.mp4
  audio/voice/                    generated dialogue
  chat/history.jsonl              assistant conversation, one message per line
  templates/                      optional per-project prompt template overrides
  .director/                      cache, downloads and job queue; safe to delete (git-ignored)
```

## Reproducibility

Every take's sidecar (`take-NNN.json`) stores the full **prompt bundle** that was sent: the final
text, the ordered reference images with their roles, the reference video, and any warnings. It also
records the provider, model and parameters, so you can always see exactly how a clip was made.

## Graybox tracks

```json
{
  "id": "a1b2c3d4",
  "mode": "cover",
  "shape": "rect",
  "start": 0,
  "end": -1,
  "keys": [ { "t": 0.0, "x": 0.35, "y": 0.3, "w": 0.3, "h": 0.4 } ]
}
```

- `mode` is `cover` (fill the region gray) or `reveal` (fill everything outside the region gray).
- Coordinates are fractions of the frame.
- Keys are interpolated linearly. Before the first key and after the last, the box holds still.
- The track is drawn only between `start` and `end`. `-1` means until the end of the clip.
- The fill is `#808080`.
