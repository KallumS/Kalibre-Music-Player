# 0024: A drive that's away keeps its tracks

Accepted, 27 December 2026. From Kalibre's fixes.

## Context

A library folder on a drive that wasn't plugged in read as a folder whose
music had all been deleted: at the next look, every track in it left the
library, with the dates they were added, and left the autoplaylists. Plugged
in again, all of it was read afresh. Tracks were also taken out one at a
time, the whole index made again for each: ten thousand took five seconds,
the window frozen.

## Decision

- A folder that isn't there is **away**, not empty. Its tracks are kept in
  the library and saved, but not found by a search, an autoplaylist or a count.
- A folder with nothing at all in it, that had music, is away too: Linux
  leaves the empty folder a drive was put in.
- The scanner asks at the end of its look, so a drive unplugged halfway
  through is away as well.
- Every five seconds, while something's away, a thread of its own looks
  whether it's back (a sleeping drive or a server can take seconds to say).
  When it is, the folder is watched again and looked through.
- The message line says so once, and Preferences > Library marks the folder.
- Tracks that have really gone are taken out all at once.

## Consequences

- Emptying a library folder on purpose keeps its tracks, unseen, until
  something is put in it or the folder is removed from the library.
- A drive reached by a link inside a watched folder isn't noticed as a drive:
  its tracks still go. Add such a folder to the library itself.
