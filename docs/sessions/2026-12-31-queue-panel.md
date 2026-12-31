# 31 December 2026: the queue panel

The musician asked to "start on the review's new features". Of those the review
put highest, copies of the library and playlists came with 0.5.1; the queue
panel was the next.

## Done (0.6.0)

- The Queue panel, and View > Queue (0039).
- The tests' listener reads as a device does, so the thread checker's warning
  about `Player::flush` should be gone. Only CI's Linux check can show it: Apple's
  checker doesn't see `std::copy_n`. The same lines are in a pull request of their
  own, from `claude/thread-check-tests`.
- Found by repeating the tests: going back in a song's last second could say the
  next song had come. A test of its own had it 40 times in 40 before it was mended.
- Each run of the app tests has a folder of its own. Two begun in the same
  millisecond shared one.

## Not done, from the review

In its order: play counts and listening history; undo for tags and renaming;
exact output with the device's rate changed to the song's; exclusive output;
finding duplicates; media keys on Linux; AccurateRip; and, lower, a waveform
seek bar, lyrics in time and Last.fm. Also `CONTRIBUTING.md` and newer pictures.

## Where it was left

On `claude/queue-panel`.
