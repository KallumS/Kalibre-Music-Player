# 0035: One queue, and what's next can be changed until it's heard

Accepted, 29 December 2026. From a review of 0.5.0.

## Context

What follows a song is made ready as the song starts (0014). Three things
didn't allow for that:

- **Play Next** took the song out of the queue and gave it to the player, so
  the next one queued took its place. Of three, only the last was heard.
- **Next** passed over a song queued that way.
- **Stop After This Track** was only looked at as the next song was made
  ready, so it stopped one song late.

The queue also kept places in a playlist, not songs: putting the playlist in
another order changed what was queued.

## Decision

- `Controller::upNext` is the one queue. A song leaves it when it's heard, or
  when it can't be opened. The player is only told of the first.
- Each has a number of its own, so it's known however often it's made ready.
  It follows its song when a playlist is changed or a file renamed.
- `Controller::prepareNext` is the one place that says what follows. It's asked
  again when the queue, the order, the playlist or Stop After This Track changes.
- Stop After This Track takes back what was made ready (`Player::endAfter`). In
  the last moments, when the next song is in the sound already, this one is read
  again from where it's heard.

## Consequences

- A song queued stays queued when it's taken out of its playlist. Deleting the
  playlist takes it out.
- Once a crossfade has begun, the song faded into can't be changed.
- Stop After This Track is off again once it has stopped, or when Stop is chosen.
