# 0043: The output kept to the player

Accepted, 1 January 2027. From a review of 0.5.0.

## Decision

- **Preferences > Playback > "Keep other programs off the output while music
  plays"**, on a Mac, off at first. It's Core Audio's hog mode, which JUCE has no
  way to ask for: `OutputHold` does.
- **Only while music plays.** The output's let go of as it's paused or stopped, so
  a call or a video is heard again without anything being turned off.
- **It's taken before the output's rate is changed** for a song (0042), so nothing
  else can change it back.
- **If it can't be taken**, another program having it, say, that's said and the music
  plays all the same. It's tried again the next time it's played.
- macOS may choose another output for everything else while it's held. If it did,
  the one it was is put back after.
- **Windows** has this as a kind of output, Windows Audio (Exclusive Mode), which
  Preferences already offers. There's no second way to ask for it.
- **Linux** has no such way through its sound servers, and nothing's offered.

## Consequences

- Alerts, calls and other programs' sounds aren't heard through the output while
  music plays. That's why it's off at first.
- If the player's ended by force, macOS lets go of the output by itself.
- What's sent is still the system's floating-point samples, which hold 24 bits
  exactly. Sending the output whole numbers of its own isn't done.
