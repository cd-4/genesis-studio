# Project format

A Genesis Studio project is a plain folder. Metadata is pretty-printed JSON with a `schemaVersion`, and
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
                                  dialogue, model, params (duration, resolution…), cuts,
                                  currentCut, clips (hand-edited sequence), selectedTake, order,
                                  nextTake (the next take number: numbers are never reused)
      frames/*.png                first/last frame images
      takes/
        take-001.mp4
        take-001.json             cut, prompt bundle, provider, model, params, duration, in/out;
                                  a stitched take also has base (the original take) and
                                  sections [{edit, in, out}]: which edits replace which parts
      edits/
        edit-001.json             take, instruction, tracks (graybox keyframes), rendered,
                                  sectionIn/sectionOut (optional part of the take), result
                                  {video, in, out, length} and approved for section edits
        edit-001.masked.mp4
        edit-001-result.mp4       an edited section, waiting for review or approved
  audio/voice/                    generated dialogue
  chat/history.jsonl              assistant conversation, one message per line
  templates/                      optional per-project prompt template overrides
  mcp/<server>/                   media returned by MCP tools the assistant called
  .director/                      cache, downloads, job queue and trash (undo); git-ignored
```

## Reproducibility

Every take's sidecar (`take-NNN.json`) stores the full **prompt bundle** that was sent: the final
text, the ordered reference images with their roles, the reference video, and any warnings. It also
records the provider, model and parameters, so you can always see exactly how a clip was made.

## Cuts

```json
"cuts": [
  { "id": "cut-1", "title": "Woods ride", "description": "", "params": {}, "selectedTake": "take-004" },
  { "id": "cut-2", "title": "Badge", "description": "Close on the sheriff badge bouncing at dusk.",
    "params": { "duration": 4, "firstFrame": "scenes/riding/frames/take-004-9800.png" }, "selectedTake": "take-007" }
],
"currentCut": "cut-2"
```

A scene is a run of **cuts** (shots). Each cut has its own takes (a take's sidecar names its
`cut`), its own description, length and first/last frames, and the take chosen for it
(`selectedTake`). A take is generated from the scene's description as context plus the cut's
description as the shot to make. Cut `params` override the scene's.

`currentCut` is the cut being worked on, and the scene's `selectedTake` is the take shown in the
editor (the chosen take of that cut).

A scene saved before cuts existed reads as one cut, `cut-1`, holding all its takes, its selected
take and its first/last frames. It is written out the first time the scene's cuts change. A take
without a `cut` belongs to the first cut.

Extending a take makes the continuation a new cut right after the take's cut.

## The sequence

```json
"clips": [ { "id": "c1a2b3c4", "take": "take-002", "in": 0.5, "out": 3.2 } ]
```

What a scene plays is, by default, the chosen take of each cut in order, each trimmed to that
take's own in/out points. Editing it on the Timeline (split, trim, reorder, add) writes explicit
`clips`. `out < 0` means the end of the take. Choosing another take for a cut then replaces that
cut's clips with the new take.

## Undo

Every change to project JSON is recorded. Changes made by one action form one undo step. Deleted
files and folders are moved to `.director/trash/` so undo can restore them. History is kept while
the project is open.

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

- `shape` is `rect`, `ellipse` or `brush`. Brush tracks have
  `"strokes": [{"r": 0.05, "pts": [x0, y0, x1, y1, …]}]`. Points are relative to the track's box and
  `r` is relative to the box width, so the painted shape moves and scales with the box.
- `mode` is `cover` (fill the region gray) or `reveal` (fill everything outside the region gray).
- Coordinates are fractions of the frame.
- Keys are interpolated linearly. Before the first key and after the last, the box holds still.
- The track is drawn only between `start` and `end`. `-1` means until the end of the clip.
- The fill is `#808080`.
