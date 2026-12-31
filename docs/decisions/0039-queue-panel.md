# 0039: The queue as a panel

Accepted, 31 December 2026. From a review of 0.5.0.

## Context

What Play Next queued could only be seen as numbers in the playlist's first
column. It couldn't be put in another order, and nothing could be taken out.

## Decision

- **Queue** is a panel like the others (0011). View > Queue (Command-U) puts it
  beside the playlist, or takes it out and gives its room back.
- It shows `Controller::upNext` and keeps no list of its own (0035). Rows are
  known by the queue's own names for them, so one stays chosen as it moves up.
- Every change goes through `Controller::queueChanged`, which has what follows
  made ready again if the first has changed.
- The next song is read up to three quarters of a second before it's heard. If
  it's taken out or moved down then, the song heard is read again from where it
  is, as for Stop After This Track (`Controller::takeBack`).
- Emptying the buffer isn't hearing it. `Player::flush` holds what's heard
  (`heldAt`) until it's done. Before, the window could look in between, and take
  the next song, or the end, as come.

## Consequences

- What's shown is what's heard, up to the last moment of a song.
- It isn't in the ready-made layouts: most of the time the queue is empty.
- The queue isn't kept when the player quits.
- The tests' listener empties the buffer itself, as a device does, so that the
  thread checker on CI has nothing to say of `Player::flush`.
