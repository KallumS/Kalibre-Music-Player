# Features

What was asked for, and where it stands (0.12.0). ✅ done, and tested
automatically on CI; 🟡 done and built on every system, but no automated test
can reach it, and it hasn't yet been tried by hand; ⬜ not yet.

## Core playback and formats

| | |
|---|---|
| ✅ MP1, MP2, MP3, Musepack, AAC, WMA, Ogg Vorbis, FLAC, Ogg FLAC, ALAC, WavPack, WAV, AIFF, AU, SND, Speex, Opus | FFmpeg's decoders, built in (`tools/build-ffmpeg.sh`). Tests: every decoder is present; each format the converter writes decodes back (lossless exactly); AU/SND written by hand play. Also Monkey's Audio, TTA, TAK, AC-3, E-AC-3, DTS, TrueHD, DSD, MKA, CAF. |
| 🟡 Audio CD | macOS mounts a CD as AIFF files with a .TOC.plist; Windows and Linux are read from the drive (raw sectors as a WAV stream, tested with a stand-in drive). File > Play Audio CD. The TOC parsers and MusicBrainz disc ID are tested (MusicBrainz's own example). |
| ✅ ZIP, GZIP, RAR | libarchive (also 7-Zip and tar). Tests: a ZIP's tracks listed, tagged, decoded; a .gz; libarchive's own RAR test file. Archives are read-only (tags can't be written inside them). |
| ✅ Gapless | The next track is opened ahead and joined sample to sample; FFmpeg cuts encoder padding. Test: two ramps join with no jump. |
| ✅ ReplayGain | Track, album, smart; preamps; clipping prevention; tracks without tags measured on the fly (EBU R128, -18 LUFS). Scanner writes tags by track or album. Tests: R128 against EBU's sine, album gating, tag reading, gains applied in playback. |
| ✅ Equaliser | Ten bands, presets, preamp. Test: at 0 dB it leaves the sound exactly alone. |
| ✅ Crossfade | Equal-power, 0–12 s, on automatic track changes. Test: two 1 s tracks with 0.5 s crossfade last 1.5 s. Manual skips cut (with a 20 ms fade on pause). |
| 🟡 VST3 and AU | JUCE's hosting, scanned in Preferences > Plug-ins (a crashing plug-in is skipped next scan), chained after the EQ, editors in their own windows (closed, the plug-in told, before the chain changes: 0022), settings kept. One whose output stops being valid is passed over and reset (0027; tested with a made-up plug-in). |
| ✅ The output at each song's rate | Off at first (0042). Tests: songs at 44.1, 48, 96 and 192 kHz each come out exactly as they are in the file, in turn; a rate refused; the rate put back. Not tried with a real output. |
| ✅ The output kept to the player | On a Mac, off at first (0043); on Windows, by choosing Windows Audio (Exclusive Mode). Tests: taken as music plays, let go of when it's paused, stopped or closed; refused. |
| ✅ Changing sample rate | One long filter for playing and converting (0028). Test: tones to 20 kHz keep their level, and nothing audible is added. |
| ✅ Play Next, Stop After This Track | One queue, each song in it until it's heard (0035). Tested through whole songs, in their last moments and with crossfade. |
| ✅ Queue panel | What's queued, in order: dragged, added to, taken out of, played from (0039). Tested through whole songs and in their last moments; dragging with a real mouse is 🟡. |
| ✅ Oscilloscope, goniometer | Also spectrum, peak/RMS meter and R128 loudness. Seen in the renders. |

## Library, tagging and files

| | |
|---|---|
| ✅ Copies of the library and playlists | Seven days, and the save before the last; a damaged file comes back from the newest that's whole (0037). |
| ✅ Play counts and history | Counted once half a song, or four minutes, is heard; a column, queries, patterns, autoplaylists, add-ons and the History panel (0040). Tested through whole songs, skipped, paused, moved on in, repeated and shuffled; kept through a restart, new tags, a new name and a folder put back. |
| ✅ Watched folders | FSEvents on the Mac (🟡), a timer elsewhere; rescans read only what changed. Tests: a folder added is scanned into the library; one that's away (a drive unplugged) keeps its tracks and dates, and is noticed when it's back (0024). |
| ✅ Queries and browsing | foobar2000's query syntax (HAS, IS, GREATER, LESS, EQUAL, AFTER, BEFORE, MISSING, PRESENT, DURING LAST, NOT/AND/OR, SORT BY); three facet columns, each any field. Autoplaylists. 36 core tests. |
| ✅ Batch tagging | Tag editor for many tracks (<multiple values>), tags from file names, track numbering. Tags tested in nine formats. |
| ✅ Renaming and moving | By title-formatting patterns, with a preview; playlists and the library follow the file. |
| ✅ Finding duplicates | By title, artist and length, or by the sound itself (0044). Tests: a FLAC and a WAV of one sound match, a sample's difference doesn't; copies go to the Trash only if they're unchanged and the one kept is there. |
| ✅ Undo and Redo | Tags (edited, from file names, ReplayGain, add-ons') and files renamed or moved; kept after quitting (0041). Tested on files: changed since, missing, their names taken, and names passed from one to the next. |
| ✅ Format conversion | FLAC, ALAC, WavPack, WAV, AIFF, MP3 (LAME VBR/CBR), AAC, Opus (libopus), Vorbis; tags and covers copied; optional ReplayGain applied; every core. A file cut short in reading or writing isn't made (0026). Songs that share a name are numbered, and originals kept (0036). Tested, in every format. |
| 🟡 CD ripping | The CD's AIFF files converted, named and tagged from MusicBrainz (editable before ripping). |

## Customisation and add-ons

| | |
|---|---|
| ✅ Rearrangeable layout | Edit Layout: replace, split, tab, remove; dividers dragged; five presets. Tested, and in the renders. |
| ✅ Mini player | View > Mini Player: a strip with the cover, what's playing, the seek bar and Previous/Play/Next, in front of other windows. Tested; the window's behaviour on the Mac is 🟡. |
| ✅ Themes | Kalibre's twenty, and text size (0032). |
| ✅ Theme Manager, Theme Creator | Your own themes, in the same files as Kalibre's (0033). |
| ✅ Keyboard shortcuts | Every command, changed in Preferences, kept. |
| 🟡 A newer version said | GitHub asked at start; View Release… in the message line; off in Preferences (0029). Reading the answer is tested; the asking can't be until there's a release. |
| ✅ Lua add-ons | Events, menus, timers, playback, library, playlists, tags, settings; imported from .lua, folders or .zip; stopped if they run away. Tested against a fake and the real controller; four examples. |

## Systems

| | |
|---|---|
| ✅ Mac (Apple silicon) | The first; built and tested on CI. |
| ✅ Windows (64-bit) | Built and tested on CI (MSVC, FFmpeg from vcpkg). CDs read from the drive, folders watched with ReadDirectoryChangesW, media keys as hot keys: 🟡. |
| ✅ Linux (64-bit) | Built and tested on CI; a .tar.gz with an installer. CDs read from the drive (🟡); folders watched with inotify (tested); media keys and what's playing through the desktop (MPRIS, 0045), tested against a bus of the tests' own and a real one, on a desktop 🟡. |

## Asked for later

| | |
|---|---|
| ✅ Mini player (0.2.0) | View > Mini Player. Switching and its controls tested; the window's own behaviour (no title bar, in front, dragging) 🟡. |
| ✅ Windows and Linux (0.3.0) | See Systems. |
| ✅ An icon of its own (0.3.2) | Kalibre's K on a bluer tile, level bars down its side (0021). |

## To try by hand

A real drive unplugged while its music is in the library, and while a song on it plays, and plugged in again; a real audio CD (play and rip) on each system; AU and VST3 plug-ins and their
windows (one open while the chain changes, on the Mac: 0022); the media keys on each system (on Linux, in GNOME and KDE); folder watching on Windows; the mini
player on Windows and Linux.

## Not yet

- ⬜ Signing with an Apple Developer ID (first launch needs right-click > Open).
- ⬜ Crossfade on manual track changes (they cut cleanly).
- ⬜ Writing tags inside archives (they're read-only).
- ⬜ Signing on Windows (SmartScreen asks once).
- ⬜ Accurate-rip verification when ripping CDs.
