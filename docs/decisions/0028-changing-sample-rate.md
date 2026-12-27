# 0028: Changing sample rate

Accepted, 27 December 2026. From Kalibre's resampling.

## Context

Kalibre was given a resampler of its own when its rate changes were found to
dull the top and add tones that weren't there. The player's, measured on tones
the same way, lost 0.5 dB at 20 kHz from 44.1 to 48 kHz and added false tones
25 dB down.

Measuring found a second fault: a file that doesn't name its channels, as most
WAVs don't, had the resampler made again for every block it was read in, and
0.4 ms lost each time, some ten times a second. FLAC, MP3 and the others name theirs.

## Decision

- libswresample stays, with a long Kaiser filter (`bestResampling`): 192 taps,
  cutoff 0.9594, beta 12.265. Kalibre's own isn't needed.
- One place sets it, for playing and converting.
- The resampler is made once for a file, whether or not it names its channels.

## Consequences

- Tones from 100 Hz to 20 kHz, between 44.1, 48, 96 and 192 kHz: levels kept
  within 0.0001 dB, and anything added 126 dB down or more. No sample is lost.
- About 1% of one processor core for 44.1 or 48 kHz files (0.2% before), and
  5% for 192 kHz ones.
