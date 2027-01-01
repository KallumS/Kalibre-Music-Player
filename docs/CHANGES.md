# What changed, version by version

The version is in Kalibre Player > About Kalibre Player. Every change raises
it, as for Kalibre: a hot fix the last number (0.3.4), a few major features
the middle one (0.4.0), an update with five or more major features the first
(1.0.0).

## 0.12.0 (1 January 2027)

- **Media keys on Linux.** The keyboard's keys, headphones' buttons and the desktop's
  own controls play, pause and skip, and the desktop shows what's playing with its
  cover (0045).

## 0.11.0 (1 January 2027)

- **File > Find Duplicates** shows the songs the library has more than once: by
  title, artist and length, or by what's heard, whatever the tags. Tick the copies
  not wanted, and they're moved to the Trash; playlists and play counts go over to
  the copy that's kept (0044).

## 0.10.0 (1 January 2027)

- **On a Mac, the output can be kept to the player** while music plays
  (Preferences > Playback), so no other program's sound is mixed with it. Off at
  first; it's let go of when the music's paused or stopped (0043).

## 0.9.0 (1 January 2027)

- **The output can change to each song's sample rate** (Preferences > Playback),
  so nothing's converted. Off at first; the output's own rate is put back when
  the player quits (0042).
- **Preferences says what changes the sound** of the song playing, or that nothing
  does.
- Changing the output's rate in the middle of a song no longer moves it to
  another place.
- The volume put back to 0 dB leaves the sound exactly as it is in the file; it
  stopped a hair short.
- A song played the moment it's added from outside the library shows its tags, and
  has its ReplayGain, once they've been read.
- A crossfade begins exactly when it should. It could begin up to a tenth of a
  second late, and the song before ended before it had quite faded away.

## 0.8.0 (31 December 2026)

- **Undo and Redo** (Edit menu, Command-Z and Command-Shift-Z) for tag changes
  and for files renamed or moved, however many at once, even after the player's
  been closed. What's been changed since isn't overwritten (0041).
- A play is timed from the song's start, even when the computer's busy.

## 0.7.0 (31 December 2026)

- **Play counts**: a Plays column, and `play_count`, `first_played` and
  `last_played` in searches, patterns and add-ons. A song counts once half of it,
  or four minutes, has been heard (0040).
- **The History panel** (View > History, Command-Y): what's been played, the
  latest first. Play one again, queue it, or take it out.
- **Ready-made autoplaylists** (File menu): Most Played, Recently Played and Not
  Played Yet.
- Fixed: with Shuffle on, changing another playlist made songs come again before
  the rest had been heard.
- Fixed: tracks chosen in an autoplaylist stay chosen when its order changes.

## 0.6.0 (31 December 2026)

- **The Queue panel** (View > Queue, Command-U) shows what's queued to play
  next, in order. Drag to change the order, drag tracks in from the playlist,
  double-click to play one now, and take out any or all (0039).
- Fixed: going back in a song's last second could show the next song for a
  moment, or lose it from the queue (0039).

## 0.5.1 (29 December 2026)

What a review of the player found, mended.

- Fixed: of several songs queued with Play Next, only the last was heard. They
  all play now, in turn, and Next goes to them (0035).
- Fixed: Stop After This Track stopped one song late (0035).
- Fixed: a playlist put in another order as a song plays changes what follows
  at once, and never what's queued (0035).
- Fixed: converting two songs that came out with the same name lost one of
  them. The second has a number now, and an original is never replaced (0036).
- Fixed: a damaged playlists or library file could stop the player from
  starting, or be replaced by an empty one. The player keeps copies, goes
  back to the newest that's whole, and says so (0037).
- Fixed: tags that a format can't hold were said to be written. The message
  line names the files and the tags, and Tags from File Names says which files
  failed (0038).
- Fixed: a song cut short by an unplugged drive seemed to have ended. It's
  said now, as is a place in a song that can't be gone to (0038).
- Fixed: one damaged spot in a FLAC or AAC file ended the song, and left a
  conversion of it half as long. The rest plays now (0038).

## 0.5.0 (28 December 2026)

Kalibre 1.1.0's themes, brought over.

- Twenty themes in place of twelve, the same as Kalibre's; the earlier ones
  are more unlike each other than they were, and Porcelain is gone (0032).
- View > Theme Manager… shows each as a small picture. It takes the place of
  View > Theme (0033).
- The Theme Creator makes a theme of your own, from colours you pick. Its file
  works in Kalibre too, and Kalibre's works here (0033).
- What's chosen in a list, and what's playing, can be read in every theme.
- Fixed: of two library folders added quickly, one could show no music until the
  library was looked through again (0034).
- Fixed: the transport's times, and warnings in the message line, were a little
  hard to read in some themes.

## 0.4.0 (27 December 2026)

What Kalibre 1.0.0 learned, brought over.

- Fixed: unplugging a drive with a library folder on it took its music out of
  the library. Its tracks are kept now, out of sight, and come back with the
  drive (0024).
- Fixed: an oddly named file in an old .zip could end the player whenever it
  saved. A save that fails (a full disk) is said now, and tried again (0025).
- Fixed: a conversion or rip cut short by an unplugged drive or a full disk
  was said to be done. It's refused now, says why, and leaves nothing half
  made. Tags that can't be written are said too (0026).
- Fixed: a broken sample in a file, or from a plug-in, silenced the equaliser
  and stopped the loudness meter. The player passes over it, and names the
  plug-in (0027).
- Fixed: most WAVs lost a few samples ten times a second when their sample
  rate wasn't the output's. Every change of sample rate is cleaner too: the
  highest notes keep their level, and no false tones are added (0028).
- The message line says when there's a newer version, with View Release…
  Preferences > Appearance turns this off (0029).
- Messages are shorter, and say what to do. "Look Through the Library Again"
  is now Rescan Library (0030).
- GitHub runs the tests with memory and threads watched as well (0031).

## 0.3.4 (23 December 2026)

- Fixed: importing an add-on from a damaged .zip, or one without a main.lua,
  deleted the add-on of that name already installed. The new one is opened
  beside it now, and takes its place only once it's known to be good.
- Add-ons can no longer run other programs or load machine code (os.execute
  and package.loadlib had been left in), nor take off their own time limit.
  Reading and writing files works as before (0012).

## 0.3.3 (29 November 2026)

- Fixed: a plug-in's window left open while the chain was changed (Remove,
  Up, Down, Bypass) could crash the player. Every plug-in window now closes,
  the plug-in told first, before the chain is made again, and when the player
  quits (0022).
- Very quiet sound (a reverb or EQ tail dying away) no longer slows the
  plug-ins and the EQ down (0023).
- Linux: an X error (a plug-in's window gone at the wrong moment) is noted
  and passed over, never the end of the player (0023).

## 0.3.2 (26 November 2026)

- An icon of its own: Kalibre's K on a bluer tile, its calibration ticks
  become level bars, as a meter shows sound (0021).

## 0.3.1 (26 November 2026)

- Preferences' tabs sit on the theme's ground (beside them showed white on
  some systems).
- The user guide is rewritten for all three systems, with pictures of the
  tag editor, converter, Move Files, Preferences and add-ons.

## 0.3.0 (25 November 2026)

- Kalibre Player for Windows (a .zip: KalibrePlayer-Windows) and Linux (a
  .tar.gz with an installer: KalibrePlayer-Linux), from the same code as
  the Mac's.
- Audio CDs on Windows and Linux are read straight from the drive, played
  and ripped as on the Mac.
- The library's folders are watched on Windows and Linux as on the Mac: a
  change is noticed within seconds.
- The keyboard's media keys on Windows, even when the player isn't in front.
- Keys and places are named as each system names them (Ctrl+E, Show in File
  Explorer).
- FFmpeg 9.0.2 everywhere.
- Fixed on the Mac: a library folder reached through a link (or under
  /var, /tmp) wasn't noticed changing.
- Fixed: quitting while a track's loudness was being measured, or the
  library looked through, could crash the player.

## 0.2.0 (25 November 2026)

- The mini player: View > Mini Player (Command-Shift-M) makes the window a
  small strip with the cover, what's playing, the seek bar and Previous,
  Play and Next, kept in front of other windows. Drag it anywhere;
  right-click to keep it in front or not. Its expand button, a
  double-click, or Command-Shift-M again brings back the full window where
  it was. The player opens as it was left.

## 0.1.1 (25 November 2026)

- Crossfade always lasts as long as it's set to: on a fast Mac the next
  track's fade could start late, when the playlist answered after the
  decoder had passed the point where it should begin.
- The player counts as playing from the moment Play is pressed, not a
  moment later when the file has opened (the window and add-ons could see
  "stopped" in between).

## 0.1.0 (25 November 2026)

The first Kalibre Player, made from Kalibre 1.1.0:

- Plays MP1, MP2, MP3, Musepack, AAC, WMA, Ogg Vorbis, FLAC and Ogg FLAC,
  ALAC, WavPack, WAV, AIFF, AU, SND, Speex and Opus (and more), through FFmpeg.
- Audio CDs; music inside ZIP, RAR, 7-Zip, tar and gzip archives.
- Gapless playback; crossfade; ReplayGain by track, album or both, measured
  on the fly for tracks without tags.
- A ten-band equaliser, and AU and VST3 effects in a chain.
- Oscilloscope, goniometer, spectrum, peak meter and loudness meter.
- A library that watches its folders, searched with words or queries,
  browsed by any field; autoplaylists.
- Tag editor, tags from file names, renaming, moving and copying by pattern,
  title formatting.
- Converter (FLAC, ALAC, WavPack, WAV, AIFF, MP3, AAC, Opus, Vorbis) and CD
  ripping named from MusicBrainz; ReplayGain scanning.
- A layout to rearrange, Kalibre's themes, keyboard shortcuts to change.
- Add-ons in Lua, with four examples.
