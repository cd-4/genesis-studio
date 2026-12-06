# Director

This is an AI-forward video editing software. Designed from the gorund up for AI video gneeration. It should be able to open and play videos, offer a chat experience, and have image generation for style sheets, video generation for videos, and voice generation for audio.

ALl of this should be stored in an easy structure. There should be a "characters" section, a "setting" section, etc.


# Workflow

## Vibe 

The user should be able to dictate or specific a type of vibe that it's going for. Noir, cartoony, etc. This should be included in every other prompt.

## Character Creation

A user generates a style sheet with a template. No background, front, side, back all on the same image. There should be pre-built prompts that describe the layout of the style sheet so the user can just enter how the character looks. 

#### Outfit Changes

Then there should be additional propts/settings built in that modify those style sheets for each character. For example, we could have it like this

- characters
  - Bill
    - Sunny Day Attire
    - Courtroom Attire
    - Snow Attire
  ETC


## Video Generation

Then the user should be able to fill in the description of their scene, reference characters, and there should be a hook that prefills the sample references with the appropriate character sheets. Users should be able to have a dropdown of what character is which, or they can just reference them by name and the prompt will be generated beforehand.


### Face Mapping

Users should be able to provide a video of their own face or body doing certain actions, to illustrate to the generator what poses/faces the characters should be making in the videos.

### Video Editing

#### Grayboxing

In terms of editing videos that have alredy been generated, it's been shown that grayboxing undesireable stuff out of a scene works. There need to be features that allow the user to either have a gray box over one or more sections (they can move) over the course of the video, or graybox everything except certain sections (reverse of the before). This video can then be sent back to the generator for editing with an additional message


# Prompt

Ultimately, for a basic video the prompt should come down into a structure sort of like this:

```
```
```
```
````
```
VIBE:
**Description about the vibe of the video**

CHARATERS:
**List of characters and references to their style sheets**

SETTING:
**Setting description, with reference images as well**

SCENE:
** Scene describing what is happening in the clip**
```

Then there should obviously be separate prompts for like the editing or the face/body mapping. Does this make sense? In terms of which AI models are used users should have pretty free reign on choosing which models they wish to use. Artlist, OpenRouter, Google, Grok, etc.
