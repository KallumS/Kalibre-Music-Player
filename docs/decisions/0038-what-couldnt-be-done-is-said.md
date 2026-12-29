# 0038: What couldn't be done is said: tags and playing

Accepted, 29 December 2026. From a review of 0.5.0.

## Context

- Some formats can't hold every tag. TagLib said so, and the player counted the
  file as written.
- A song cut short by a drive unplugged seemed to have ended.
- A move to another place in a song was shown even when it hadn't worked.
- One damaged spot in a FLAC or AAC file ended the song there, and a
  conversion of it was half as long and said to be done.

## Decision

- Everything that writes tags to several files does it through
  `tagio::Report`, which tells written, written in part, and not written apart.
- `Player` tells the window of a song cut short (`cutShort`) and a place that
  can't be gone to (`cantSeek`). After the first, the next song plays. After the
  second, the sound goes on, and the position shown is where it is.
- Of several songs in a row that can't be played, the message keeps the first's
  reason. Fifty in a row stops playing.
- The decoder passes over a damaged piece and reads on.

## Consequences

- A long message names the first three files and counts the rest.
