# 0026: A conversion is whole, or it isn't made

Accepted, 27 December 2026. From Kalibre's fixes.

## Context

Two ways a converted file could be cut short and called done:

- **Reading**: a drive unplugged partway read as the end of the file.
- **Writing**: a disk that filled in the file's last few KB, in all nine formats.

Tags that couldn't be written were passed over too. The music lost is only
noticed later, perhaps after the original is deleted.

## Decision

- The decoder remembers how long the file was when it was opened. Nothing more
  to read before then is a failure (`Decoder::failed`), and a conversion or a
  ReplayGain scan that meets one fails.
- Encoders write through `KeptFile` (0025), and `finish()` says whether all of
  it was written.
- Tags and covers are written by TagLib, which doesn't say when a disk fills:
  there has to be room to spare before they are. Tags that can't be written
  fail the conversion.
- What fails leaves nothing behind, and the message says why.

## Consequences

- Playback goes on to the next track when a file is cut short, as before.
