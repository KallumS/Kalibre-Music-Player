# 0023: Very quiet numbers, and X's errors on Linux (from Kalibre)

Accepted, 29 November 2026.

Two things Kalibre found on 28 November that the player shared.

- **Denormals.** Nothing told the processor to treat very small numbers (a
  reverb's, a delay's or the EQ's tail dying away) as zero, and computed as
  they are they're many times slower. `Player::renderForTest`, which every
  block goes through, now does (`ScopedNoDenormals`), as Kalibre's audio
  threads do (Kalibre's 0142). Nothing anyone hears changes: these numbers are
  far below anything a speaker can play.
- **X's errors on Linux.** X's own handler ends the program on any error,
  such as a plug-in's window gone a moment before X is asked about it, and
  plug-ins' windows on Linux are X windows inside the player's. The player now
  sets a handler that notes the error and carries on (`keepXErrorsQuiet`), as
  it starts and whenever a plug-in's window opens (plug-ins built with JUCE
  set and restore handlers of their own), as Kalibre does (its 0139).

Tested: on Linux, an X error over a window that doesn't exist is noted and the
tests go on.
