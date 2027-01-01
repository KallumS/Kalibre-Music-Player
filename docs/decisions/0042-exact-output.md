# 0042: The output at each song's own rate

Accepted, 1 January 2027. From a review of 0.5.0.

## Decision

- **Preferences > Playback > "Change the output to each song's sample rate"**, off
  at first: the rate is the whole computer's, and other programs hear the change.
- **The player holds the song, and the window changes the output.** A song whose
  rate isn't the output's waits until the one before has been heard to its end
  (the buffer empty, and the device's own delay past). The window is then asked
  (`Event::wantsRate`), changes it, and answers (`rateSettled`).
- **Songs at one rate still follow without a gap**, and crossfade. Between two rates
  there's a short pause: an output can't play both at once.
- **A quarter of a second of silence** comes before the first song at a new rate.
  Many converters lose the first moment while they change.
- **A rate that isn't offered** goes to a multiple of it, or the next above, so nothing's
  lost; only with none above, to one below (`bestRate`).
- **An output that refuses** a rate it says it has isn't asked for it again until
  another output's chosen. Songs at it are converted, and that's said.
- **The rate is put back** when the player quits or the choice is turned off,
  unless it's been changed by hand since.
- **Preferences says what changes the sound** of the song playing: conversion,
  ReplayGain, the equaliser, plug-ins, the volume; or that nothing does.

## Mended with it

- The output's rate changed in the middle of a song sent it to another place:
  what had been heard was counted at the new rate.
- The volume, moved and put back to 0 dB, stopped about 0.0001 dB short, so the
  sound was never again exactly the file's.

## Consequences

- "Not changed" is up to where the player hands the sound to the system. The
  system's volume, and other programs' sounds, come after it.
- On Windows, an output shared with other programs offers one rate: Windows Audio
  (Exclusive Mode) is needed. On Linux it depends on the sound server.
- Keeping the output to the player alone, on a Mac, isn't done: it's the next on
  the review's list.
