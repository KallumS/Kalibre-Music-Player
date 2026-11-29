# 29 November 2026: what Kalibre learned, brought to the player

## What the musician asked, in their words

> We've also made a music player inspired by Kalibre, can I check if any of
> today's changes can go into that?

Then, of the three found: "Yes, go ahead with all three."

## What was done

Of Kalibre's work from 26 to 28 November (plug-in pictures, Linux, Join, the
arrangement's drags, Window Off, using less of the processor and memory),
three things were the player's too:

- **0.3.3: a plug-in's window closes before the plug-in goes** (decision
  0022). A window open while the chain changed (Remove, Up, Down, Bypass) was
  left on a plug-in that had gone: a crash waiting. Windows are now kept in a
  list and closed, each plug-in told first, before any new chain and when the
  player quits. A test with a plug-in made for it failed first (the plug-in
  let go of with its window open) and passes.
- **Very quiet numbers** treated as zero on every block (0023).
- **Linux: X's errors** noted and passed over (0023); tested with an error
  over a window that doesn't exist.

Not the player's: the plug-in pictures, folding headings, Join, the drags,
Window Off and the rack (no rack), the cores (one chain, one thread), undo's
shared settings (no undo), network MIDI.

## Where it was left

0.3.3 in `main` (pull request #4), built and tested on the Mac, Windows and
Linux. Then the musician set the version rule for Kalibre and the player
alike: a hot fix x.x.1, a few major features x.1.x, five or more 1.x.x. The
chat of this session is backed up in Kalibre's
`docs/sessions/2026-11-26-chat-history.md`. Still to try by hand: a
plug-in's window open while changing the chain, on the Mac, with real
plug-ins.
