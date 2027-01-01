# 1 January 2027: finding duplicates

"Push and fix 13", then "Start duplicate finder".

## Done (0.11.0)

- Exact output (pull request 13) had the crossfade's mend added; the output kept to
  the player (0.10.0) went up as pull request 14.
- File > Find Duplicates, by song or by sound (0044).
- On Windows, JUCE deletes for good what's on a drive with no Recycle Bin. The player
  has its own way to the Trash, which leaves such a file where it is.
- Pull request 14's Mac check failed once: a test looked before the player's next tick.
  It waits for it now.

## To be tried by hand

On a real collection: how many it finds that aren't duplicates, and how long *Same
Sound* takes. The tests have a bin of their own, so the system's Trash hasn't been
used yet; nor has the Windows one been built here, which GitHub's checks do.

## Not done, from the review

In its order: media keys on Linux; AccurateRip; and, lower, a waveform seek bar,
lyrics in time and Last.fm. Also `CONTRIBUTING.md` and newer pictures.

## Where it was left

In `main`, with pull requests 12, 13 and 14 merged before it. Not released.
