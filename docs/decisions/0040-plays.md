# 0040: Play counts and the history

Accepted, 31 December 2026. From a review of 0.5.0.

## Decision

- **A song counts once half of it has been heard**, or four minutes of a long
  one (a minute if its length isn't known). What's heard is measured where the
  sound goes out (`Player::secondsHeard`), so pausing, skipping and moving on in
  a song add nothing. Each play counts once, however much is heard again.
- **Plays are kept apart from the library**, in `Plays.json`, by where the file
  is. A rescan, an edited tag, or a folder taken out and put back loses nothing,
  and files outside the library count too. It has copies, as the others do (0037).
- Nothing is written in the music files.
- **A track carries its own numbers** (`Track::plays`), put there by
  `Plays::stamp` wherever the controller takes a track in. So columns, patterns,
  queries, autoplaylists and add-ons have them: `play_count`, `first_played` and
  `last_played`, as foobar2000 names them.
- The history keeps the last 5,000 plays, with their names as they were. The
  counts have no end.
- **An autoplaylist isn't changed by its own songs as it plays.** One in order of
  when it was played would put each song first as it's heard, and go round the
  same two for ever. It's brought up to date when it's over.

## Consequences

- A file renamed by the player keeps its plays. Renamed by something else, it's a
  new file, and starts from 0.
- Another playlist's change no longer makes a shuffle forget what's been heard.
  It did before, on any edit; now that a song's end can change a playlist, it
  would have been at nearly every song.
- Clearing the history leaves it in the copies until they're replaced.
- It can be turned off in Preferences > Library.
