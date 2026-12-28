# 27 December 2026: what Kalibre 1.0.0 learned, brought to the player

## What the musician asked, in their words

> We've been making improvements to Kalibre (on the repo). Can you check the
> Kalibre Player repo to see if any improvements can be carried over to there?
> Worth checking the Kalibre OS repo too

Then, of what was found: "Fixes and extras: all five, plus the update notice,
shorter messages and GitHub checks."

## What was done

0.4.0, on a branch from 0.3.4 (pull request #7, still open). Each fix from a
test that failed first:

- **A drive that's away** keeps its tracks, and they return with it (0024).
- **Saves that fail** are said and tried again; an oddly named file in an old
  .zip no longer ends the player as it saves (0025).
- **Conversions** cut short in reading or writing are refused, in all nine
  formats, with nothing left behind (0026). Also tried on a real, nearly full disk.
- **Sound that isn't numbers**, from a file or a plug-in, is passed over (0027).
- **Changing sample rate**: a longer filter, instead of Kalibre's own
  resampler (0028).
- The **update notice** (0029), **messages** (0030) and **tests with memory
  and threads watched** (0031).

## What was found on the way

- Most WAVs lost a few samples about ten times a second when their sample rate
  wasn't the output's: the resampler was made again for every block. The new
  resampling test, counting samples, showed it. Fixed with the rest.
- The FFmpeg build doesn't work in a folder with a space in its path (LAME's
  installer): give `-DKP_FFMPEG_DIR` a path without one.
- Not changed: when the library is asked to look at one folder while it's
  still looking through them all, the first look is dropped rather than
  joined. Changes in the other folders are found at the next look.

Not taken, as the musician hadn't chosen it: not letting go of a plug-in while
its own message is open.

## Where it was left

On the branch `claude/from-kalibre-1.0`, committed on the musician's Mac. 42
core and 41 app tests pass there, and pass again with memory and with threads watched (clang).
The GitHub job for them, and the Windows and Linux builds, are unproven until
the branch is pushed.

To try by hand: unplug a real drive that has a library folder on it, and plug
it in again; and View Release…, once there's a release newer than the player.
