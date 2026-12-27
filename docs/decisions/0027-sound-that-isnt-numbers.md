# 0027: Sound that isn't numbers

Accepted, 27 December 2026. From Kalibre's fixes.

## Context

A floating-point file can hold "not a number" (a broken export), and a plug-in
can start giving it. One such sample stays in every filter after it: the
equaliser gave nothing more until it was changed, and the loudness meter read
nothing until it was reset.

## Decision

- The decoder gives silence for a sample that isn't a number, for playing,
  converting and measuring alike.
- Each plug-in's output is looked at. A block that isn't numbers goes past the
  plug-in as it was, and the plug-in is reset, once a second at most.
- The message line names the plug-in, once for each time the chain is made.

## Consequences

- `reset()` is called on the audio thread. For a VST3 plug-in that stops and
  starts it, which may take longer than a block: a click, where there would
  have been no sound at all.
