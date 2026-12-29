# 0036: Conversions that share a name

Accepted, 29 December 2026. From a review of 0.5.0.

## Context

Songs are converted several at once. Two whose names came out the same (two
albums' "Intro") wrote into the same unfinished file, and the second to finish
deleted the first. Both were said to be made. With Replace Files Already There,
a song could also be converted over itself, and its original lost.

## Decision

- Every name is worked out before any is begun (`planConversion`). The first
  keeps a name that's shared; the others have a number: "Intro (2)". The
  Convert window says so. Capitals don't make names different, for most disks
  don't tell them apart. On a Mac, nor do the two ways of writing an accent.
- A name that's one of the originals isn't made, whatever is chosen.
- Each unfinished file has a name nothing else has.
- A file being replaced stays until the new one is whole, and is replaced in
  one step.

## Consequences

- Found on the way: songs going to a new folder at the same moment could be told
  it couldn't be made.
