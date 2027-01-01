# 0045: Media keys on Linux

Accepted, 1 January 2027. From a review of 0.5.0.

## Decision

- **Through the desktop, not the keyboard.** A Linux desktop has the media keys itself
  and hands them to the player last used, by MPRIS: messages with agreed names on the
  desktop's own bus (D-Bus). So headphones' buttons, the lock screen and the desktop's
  controls work too, and it's told the song, the artist, the cover and the position.
- **The player writes those messages itself** (`Core/DBus`), rather than load a library
  for it. The format is fixed and published, it's a few hundred lines, nothing more has
  to be installed, and it's tested on a Mac as on Linux. Everything that comes in is
  checked, and the connection's dropped if it isn't right.
- **The connection's on a thread of its own**; what's asked is answered on the window's,
  where the Controller is.
- **The cover** is copied, no larger than 600 dots, to "Now Playing" in the settings
  folder, as the desktop shows a file. It's deleted with the next song and on quitting.
- **The volume** is where the player's own slider is, 0 to 1.
- **No bus, or one that goes away: nothing's said**, and the player does without.

## Not taken up

Shuffle and repeat from the desktop (the player has more orders than MPRIS has names
for), opening files through it (the desktop starts the player with them), its list of
tracks, and other speeds.

## Consequences

- A desktop that doesn't pass keys on (a bare window manager) needs `playerctl`.
- GitHub's Linux runs have a real bus, and ask the player things with `dbus-send`.
  What GNOME and KDE make of it has to be seen by a person.
