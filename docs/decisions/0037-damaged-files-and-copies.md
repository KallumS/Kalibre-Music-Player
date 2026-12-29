# 0037: Damaged files, and copies to go back to

Accepted, 29 December 2026. From a review of 0.5.0.

## Context

A playlists file with something unexpected in it stopped the player from
starting. One cut short was read as no playlists, and the empty list was saved
over it at the end. The library had both faults.

Saves are whole or not made (0025), so this takes a failing disk, or another
program. When it happens, it's years of playlists.

## Decision

- What's damaged inside a file is passed over and counted; nothing is thrown
  (`SafeJson.h`).
- Copies are kept in `Backups`, beside the files: the save before the last, and
  the first of each day, for seven days. `Settings.xml` has the daily ones.
- A file that isn't whole is moved into `Backups`, never written over. The
  newest copy that's whole takes its place. With none, what can be read is kept.
- The message line says what was damaged, and which copy is used.
- A file that can't be moved aside isn't saved over: the player says it can't save.

## Consequences

- A missing file comes back from its copy too. To start afresh, take away
  `Backups` as well.
- A save with nothing new in it isn't made, so the copy before stays useful.
- SQLite was considered. Made-up libraries of 10,000, 50,000 and 100,000 tracks
  took 0.03, 0.15 and 0.3 seconds to read, so it can wait for play counts.
