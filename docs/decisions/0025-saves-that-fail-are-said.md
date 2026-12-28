# 0025: Saves that fail are said, and odd names don't stop one

Accepted, 27 December 2026. From Kalibre's fixes.

## Context

- A name that isn't UTF-8 (in an old zip, made on a PC) stopped the library
  from being written as JSON, with an error nothing caught: the player ended.
- A save that failed (a full disk, a folder without permission) said nothing,
  and counted as done. JUCE's `File::replaceWithText` doesn't pass on that its
  writing failed, and its file stream writes its last few KB as it's deleted,
  when nobody can be told.

## Decision

- Names in archives become UTF-8 as they're read, the same when listing and
  when opening. Text that still isn't is saved with the replacement character.
- **`KeptFile`** is what the player writes files through: it knows whether all
  of it reached the file, and `close()` says. `replaceText` writes beside and
  puts in place only what's whole.
- A save that fails is said once, and tried again every minute until it works.

Tested with a disk made to look full (`KeptFile::roomForTest`).
