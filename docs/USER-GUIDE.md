# Kalibre Player: the guide

<img src="../Resources/Icon.png" width="96" alt="Kalibre Player's icon" align="right">

Kalibre Player plays, organises, tags and converts your music, on an Apple
silicon Mac, Windows or Linux. This guide covers every part of it, as of
version 0.12.0. Its icon is Kalibre's K on a blue tile, with level bars down
its side.

The keys are written as a Mac has them. **On Windows and Linux, Command is
Ctrl and Option is Alt** (Command-O is Ctrl+O), and Preferences is in the
File menu rather than the Kalibre Player menu.

![The window: the library on the left, the playlist, and the cover, Now Playing and meters on the right](guide/library-and-playlist.png)

**Contents**

1. [Getting it and starting](#1-getting-it-and-starting)
2. [The window](#2-the-window)
3. [Playing](#3-playing)
4. [Playlists](#4-playlists)
5. [The library](#5-the-library)
6. [Tags](#6-tags)
7. [Renaming, moving and copying files](#7-renaming-moving-and-copying-files)
8. [Converting](#8-converting)
9. [Audio CDs](#9-audio-cds)
10. [ReplayGain](#10-replaygain)
11. [Sound: equaliser, crossfade, plug-ins, output](#11-sound-equaliser-crossfade-plug-ins-output)
12. [Meters](#12-meters)
13. [The mini player](#13-the-mini-player)
14. [The layout and themes](#14-the-layout-and-themes)
15. [Keyboard shortcuts](#15-keyboard-shortcuts)
16. [Add-ons](#16-add-ons)
17. [Preferences](#17-preferences)
18. [Where things are kept](#18-where-things-are-kept)
19. [When something's wrong](#19-when-somethings-wrong)

---

## 1. Getting it and starting

Download the latest build from the project's **Actions** page (Build > the
latest run > Artifacts), or from a release.

| System | Download | Installing |
|---|---|---|
| Mac (Apple silicon, macOS 12 or later) | **KalibrePlayer-macOS** (.dmg) | Open it and drag Kalibre Player into Applications. The first time, right-click it and choose **Open**, then Open again (it isn't signed with an Apple Developer ID yet). |
| Windows 10 or 11 (64-bit) | **KalibrePlayer-Windows** (.zip) | Unzip it anywhere and run **Kalibre Player.exe**; nothing else to install. If Windows says it protected your PC, click **More info** then **Run anyway**. |
| Linux (64-bit; Ubuntu 24.04, Fedora 40 or newer) | **KalibrePlayer-Linux** (.tar.gz) | `tar -xzf KalibrePlayer-Linux.tar.gz`, then run `install.sh` inside: it's in your applications menu after, and `kalibre-player` starts it. No administrator needed. |

The first time it opens, the message line at the top says how to begin:

1. **Add your music**: click **Add a Folder…** in the library (left). The
   library reads it and watches it from then on.
2. **Double-click a track** to play it. **Space** plays and pauses.

You can also drop files, folders, archives or playlists straight onto the
playlist, or open them with **File > Open…** (Command-O).

**Which version you have**: Kalibre Player > About Kalibre Player on a Mac,
Help > About Kalibre Player on Windows and Linux. What changed in each
version is in [CHANGES.md](CHANGES.md). When there's a newer one, the message
line says so as the player starts, with **View Release…** to open its page.
(It asks GitHub, and sends nothing about you or your music. Preferences >
Appearance turns it off.)

**Updating**: download the new version the same way and put it in place of
the old (on a Mac, drag it into Applications and choose Replace; on Windows,
unzip it over the old folder; on Linux, run the new `install.sh`). Your
library, playlists and settings are kept apart from the app
([section 18](#18-where-things-are-kept)), so they carry over.

## 2. The window

From the top:

- **The menus** (on a Mac, in the menu bar at the top of the screen).
- **The message line** says what just happened ("12 tracks added") and, on
  the right, any work going on ("Converting 3 of 40") with a **Stop**
  button. Click a message to dismiss it.
- **The panels**, laid out as you choose ([section 14](#14-the-layout-and-themes)).
  The first layout has the library on the left; the playlist in the middle;
  and on the right the cover, Now Playing and the meters as tabs.
- **The transport** at the bottom: Previous, Play/Pause, Stop and Next; the
  seek bar with the time played and left; what's playing; the volume
  (double-click it for 0 dB); and the order.

**Now Playing** shows the title, artist, album, format and time. Right-click
it to change what it shows (a [title-formatting](TITLE-FORMATTING.md) pattern;
`$crlf()` starts a new line).

**Album art** shows the cover inside the file, or a cover.jpg, folder.jpg or
front.jpg beside it.

## 3. Playing

- **Double-click** a track, or choose it and press **Return**.
- **Space**: play and pause. **Command-.**: stop.
- **Command-Right / Command-Left**: next and previous. Previous goes back to
  the start of the track first if more than 3 seconds have played.
- **Command-Shift-Right / Command-Shift-Left**: 5 seconds on or back. Or
  click or drag anywhere on the seek bar.
- **Command-Up / Command-Down**: louder and quieter. **Command-Option-Down**:
  mute.
- **The media keys** on your keyboard, AirPods and the Mac's Control Centre also
  play, pause and skip. On Linux the desktop passes the keys on, and its own controls
  show what's playing: GNOME, KDE and most others do. On a desktop that doesn't, a
  small program called `playerctl` can be set to the keys.
- **Q** (Edit > Play Next) queues the chosen tracks to play straight after
  this one, in turn. The playlist's first column numbers them until they're
  heard. They stay queued if the playlist changes.
- **View > Queue** (Command-U) shows the queue beside the playlist, with how
  long it lasts. Choose it again to put it away; what's queued stays queued.
  - **Drag** tracks up and down to change the order, or **drag them in** from the
    playlist, to wherever you want them.
  - **Double-click** one (or press Return) to play it now; the rest wait on.
  - **Delete** takes out the chosen ones, and **Clear** all of them. The
    playlist then goes on after the song you're hearing. Your files and
    playlists aren't touched.
  - The queue is empty again when you next open the player.

![The queue beside the playlist](guide/queue.png)

- **View > History** (Command-Y) shows what's been played, the latest first.
  - **Double-click** one (or press Return) to play it again. If it isn't in the
    playlist shown, it's added to its end.
  - **Right-click** for Play Next, Add to the Playlist Shown and Remove from the
    History. **Clear…** empties the list; play counts stay.
  - It keeps the last 5,000 plays.

![The history beside the playlist](guide/history.png)

- **The order** (the transport's menu, or Playback > Order):

  | Order | What plays next |
  |---|---|
  | Default | The next in the playlist; it stops at the end |
  | Repeat Playlist | The next, and back to the start at the end |
  | Repeat Track | The same track again (Next still moves on) |
  | Shuffle Tracks | A random track, each heard once before any is heard again; Previous goes back through them |
  | Shuffle Albums | A random album, its tracks in their own order |
  | Random | Any track, at random |

- **Playback > Stop After This Track** stops when the song you're hearing
  ends, then turns itself off. **Play a Random Track** plays any.
- Tracks follow one another **without a gap** (a live album plays as one),
  unless you set a crossfade ([section 11](#11-sound-equaliser-crossfade-plug-ins-output)).

**What it plays**: MP1, MP2, MP3, Musepack, AAC, WMA (and WMA Pro and
Lossless), Ogg Vorbis, FLAC and Ogg FLAC, ALAC, WavPack, WAV, AIFF, AU, SND,
Speex and Opus; also Monkey's Audio, TTA, TAK, AC-3, DTS, DSD and Matroska
audio. And music **inside ZIP, RAR, 7-Zip, tar and gzip files**, without
unpacking them: drop the archive on the playlist or keep it in a library
folder.

## 4. Playlists

- Playlists are **tabs** along the top of the playlist; **+** makes a new
  one (Command-N). The tab playing shows ▶.
- **Right-click a tab**: Rename…, Save as M3U…, Remove.
- **File > Load Playlist…** opens M3U, M3U8 and PLS files as new playlists;
  **File > Save Playlist…** (Command-S) saves the one shown as M3U8.
- **Drop** files, folders or archives from the Finder or File Explorer onto
  the playlist, where you want them. **Drag** tracks to move them.
- **Click a column's header** to sort by it (again for the other way).
  **Right-click the header** to add a column of any field or pattern (such as
  `%genre%` or `%codec% %bitrate%`), change one or remove one. Drag headers
  to reorder, and their edges to resize.
- **Right-click tracks**: Play, Play Next, Edit Tags, Files (rename, move,
  copy, show in the Finder or File Explorer, copy their paths), Convert,
  ReplayGain, the add-ons' items, Remove.
- **Edit menu**: Select All, Remove from Playlist (Delete), Keep Only the
  Chosen, Remove Duplicates, Remove Missing Files, Sort (by artist, album,
  title, file path, or shuffled).

**Autoplaylists** (File > New Autoplaylist…, Command-Shift-N) hold whatever
a search query finds, and follow the library as it changes: "genre IS jazz",
"added DURING LAST 2 WEEKS", "rating GREATER 3". Right-click the tab and
choose **Make It a Playlist of Its Own** to freeze one.

**File > Ready-Made Autoplaylists** has three: **Most Played**, **Recently
Played** and **Not Played Yet**. While you play from one, its order stays as it
is; it catches up when you stop or play from another.

**Play counts**: the **Plays** column says how often each track has been played.
(If you've changed your columns, right-click the header and choose **Add Plays**
or **Add Last Played**.)

- A song counts once you've heard **half of it**, or four minutes of a long one.
  Skipping, pausing and jumping ahead don't count.
- The player keeps the counts itself. Nothing is written in your music files.
- Rename and move files **in the player** and their counts follow. Renamed in the
  Finder or File Explorer, a file starts again from 0.
- **Edit > Reset Play Counts…** puts the chosen tracks back to 0.
- To stop counting, turn off **Count plays and keep a listening history** in
  Preferences > Library.

## 5. The library

- **Add a folder**: **Add a Folder…** in the library panel, or
  Preferences > Library. Add as many as you like. The library **watches**
  them: music added, changed or removed there shows up within seconds.
  **File > Rescan Library** looks for changes at once.
- **Music on another drive**: unplug it and its tracks leave the library's
  lists until it's back, a few seconds after you plug it in. Nothing about
  them is lost. Preferences > Library shows such a folder as not available.
- **Search** (Command-F): type words to find tracks with all of them
  anywhere ("miles blue"), or a query to find exactly:

  ```
  genre IS jazz AND date BEFORE 1965
  artist HAS beatles
  rating GREATER 3
  comment MISSING
  added DURING LAST 2 WEEKS
  play_count GREATER 5
  NOT last_played DURING LAST 4 WEEKS
  %album artist% IS %artist%
  ALL SORT BY %date%
  ```

  Help > Search Queries, or [QUERIES.md](QUERIES.md), lists them all.
- **Browse**: under the search are three columns, by default **Genre**,
  **Album Artist** and **Album**. Choose a value in one and the next narrows
  to it. Each column's menu at its top changes its field (Artist, Year,
  Composer, Date, Codec, Folder, or **Other Field…** for any tag or pattern).
  Command-click to choose several values.
- What you choose fills the **Library Selection** playlist. **Double-click**
  (or Return) plays it. **Right-click** a value: Play, Add to the Playlist
  Shown, Send to a New Playlist, Play Next.

### Songs you have more than once

**File > Find Duplicates…** lists the songs the library has more than one copy of,
with the best copy of each first. Choose how they're found at the top:

- **Same Song**: one title and artist, and lengths within two seconds. Capitals,
  accents and punctuation don't matter. It can find one song on two albums, so look
  before you tick.
- **Same Sound**: what's heard is the same to the last sample, whatever the files
  are called or tagged. It finds a FLAC and a WAV of one recording. An MP3 never
  matches the FLAC it was made from. It has to listen to the songs first, which
  takes a while in a large library.

Nothing is ticked at first. Tick the copies you don't want, or press **Tick All but
the Best**, then **Move to Trash…**. Double-click a copy to hear it; right-click it
for more.

- Playlists and the queue use the copy you keep, and play counts are added to it.
- The files are in the Trash until you empty it. Put one back from there and the
  library finds it again, but playlists stay with the copy you kept.
- A file that's changed since it was found stays where it is, and so does one whose
  other copy is gone. Files inside archives can't be moved, nor those on a drive that
  has no Trash (some network drives and USB sticks).

## 6. Tags

**Edit Tags** (Command-I, or right-click > Edit Tags…) shows every field of
the chosen tracks.

![The tag editor with three tracks chosen](guide/tag-editor.png)

- A field that differs between the tracks shows **<multiple values>** and
  stays as each track has it unless you change it.
- **Double-click** a value (or a field's name) to change it. For several
  values in one field, put `; ` between them ("Rock; Pop").
- **Add Field** for any field (mood, label, rating); **Remove Field** takes
  one out of every chosen track.
- **Number the Tracks** gives them 1, 2, 3… in the playlist's order, with
  the total.
- **Apply** writes the tags. Files inside archives can be read but not
  changed. If a file's format can't hold a field, the message line says so.

**Tags from File Names** (Edit menu) reads tags from the files' names with a
pattern such as `%tracknumber% - %artist% - %title%`, or with folders:
`%artist%/%album%/%tracknumber% %title%`. The preview shows what each file
gives before you apply it.

The tags work the same in every format: ID3 in MP3, Vorbis comments in FLAC,
Ogg and Opus, MP4 atoms in AAC and ALAC, APE tags, WMA's and WAV's and
AIFF's own.

**Made a mistake?** **Edit > Undo** (Command-Z) puts back the last change to tags
or file names, however many files it was in. The menu says what it is: "Undo Edit
Tags (12 Files)". Choose it again for the one before. **Redo** (Command-Shift-Z)
makes the change again.

- It covers tag edits, tags from file names, ReplayGain tags, add-ons' tag
  changes, and files renamed or moved. It doesn't cover playlists, the queue,
  play counts, or files you've copied or converted.
- It still works after you've quit and opened the player again. It keeps the
  last 50 changes.
- A field you've changed since, here or in another program, is left as it is. The
  message at the top says which.
- If a file can't be found (its drive is unplugged, say), plug it in and choose
  Undo again. If none can be found the second time, that change is passed over.
- For a change more than ten minutes old, the player asks first.

## 7. Renaming, moving and copying files

**Edit > Rename Files…, Move Files…, Copy Files…** (or right-click > Files)
use a [title-formatting](TITLE-FORMATTING.md) pattern for each file's new
name (rename) or place (move and copy; `/` makes folders):

```
%album artist%/[%date% - ]%album%/[%discnumber%-]%tracknumber% - %title%
```

![Moving files into folders by artist and album](guide/move-files.png)

The preview shows every file's new name before anything changes. A name is
never given to a file already there. Characters a file name can't hold
(`/ : ? *`) become `_`, so "AC/DC" makes a folder "AC_DC". Playlists and the
library follow the files to their new places; a folder left empty by a move
is taken away.

## 8. Converting

**Edit > Convert…** (Command-Shift-K) converts the chosen tracks.

![The converter](guide/convert.png)

- **Format**: FLAC, Apple Lossless (ALAC), WavPack, WAV or AIFF (16 or
  24-bit); MP3 (LAME: VBR V0 to V6, or a constant 128 to 320 kb/s); AAC,
  Opus (64 to 320 kb/s); Ogg Vorbis (quality 0 to 10).
- **Folder**, and **File Names**: a pattern, as for moving files.
- **Apply ReplayGain to the Sound** levels the files themselves (and leaves
  the ReplayGain tags out). **Replace Files Already There** overwrites, but
  never the song being converted.
- Songs whose names come out the same are given a number: "Intro (2)". The
  window says how many before you start.
- Tags and covers go with the files. It uses every core; the message line
  shows how far it's got, with **Stop**.
- A file that can't be read to its end, or written whole (a drive unplugged,
  a full disk), isn't made at all, and the message line names it and says why.

## 9. Audio CDs

Put a CD in the drive, then:

- **File > Play Audio CD** makes a playlist of the disc and plays it.
- **File > Rip Audio CD…** asks MusicBrainz for the album and its tracks.
  Change any name before you rip (double-click a title or artist). Then
  choose a format, folder and names as for converting, and click **Rip**.

On a Mac the CD is read as macOS shows it; on Windows and Linux the player
reads the drive itself. On some Linux systems you need to be in the "cdrom"
group to read CDs.

## 10. ReplayGain

ReplayGain plays every track at the same loudness, so you don't reach for
the volume between a quiet old record and a loud new one.

- **Playback > ReplayGain**: **by Track**, **by Album** (an album's quiet and
  loud songs stay so), or **by Album When Playing Albums** (album gain when an
  album plays in order, track gain when shuffling).
- **Tracks without ReplayGain** are measured as they're queued, so they're
  levelled too, without writing anything to the files.
- **Scanning**: Edit > ReplayGain > **Scan per Track** or **Scan as Albums**
  (grouped by their album tags) measures the chosen tracks and writes the
  tags. **Remove ReplayGain Tags** takes them out.
- Preferences > Playback has the **preamps** (louder or quieter overall,
  with and without ReplayGain) and **Prevent clipping**.

## 11. Sound: equaliser, crossfade, plug-ins, output

- **Equaliser**: add the Equaliser panel with View > Edit Layout (the
  Mastering Desk layout has it). Ten bands from 31 Hz to 16 kHz, each ±12 dB,
  a preamp, **Presets** (Bass Boost, Vocal, Loudness, Headphones…) and **On**.
  Double-click a slider for 0 dB. Playback > Equaliser On turns it on and off.
- **Each song at its own sample rate**: Preferences > Playback > Change the output
  to each song's sample rate. A 96 kHz song then plays with the output at 96 kHz,
  not converted. It's off at first, because the rate is the whole computer's:
  other programs are heard through it too. It goes back to what it was when you
  quit.
  - Songs at the same rate still follow on without a gap. Between two different
    rates there's a short pause, and no crossfade.
  - The line below it says what, if anything, changes the sound of the song that's
    playing: conversion, ReplayGain, the equaliser, plug-ins or the volume. For
    the sound exactly as it is in the file, turn those off, leave the volume at
    0 dB, and turn your computer's own volume all the way up.
  - On Windows, choose **Windows Audio (Exclusive Mode)** as the device type
    first. Otherwise Windows offers only one rate.
- **The output to itself** (Mac): Preferences > Playback > Keep other programs off
  the output while music plays. No other sound is then mixed with the music. It's
  off at first, because you won't hear alerts, calls or videos through that output
  while music plays. Pause or stop, and they're heard again.
  - If another program already has the output to itself, the player says so, and
    the music plays as usual.
  - On Windows, choose **Windows Audio (Exclusive Mode)** as the device type
    instead.
- **Crossfade**: Preferences > Playback > Crossfade, 0 to 12 seconds. At 0,
  tracks follow without a gap.
- **Plug-ins** (AU on the Mac, VST3 everywhere): Preferences > Plug-ins.
  Scan once (the **Options** button > Scan for New or Updated…); a plug-in
  that crashes while scanning is skipped next time. Then **Add…** puts an
  effect in the chain; **Open…** (or double-click) shows its window; **Bypass**,
  **Up**, **Down**, **Remove**. The sound passes through the equaliser, then the
  plug-ins top to bottom, then the volume. The chain and its settings are kept.
  A plug-in's window open while you change the chain (Bypass, Up, Down,
  Remove) closes by itself: the chain is made again; open it again with
  **Open…**.
- **Output**: Preferences > Playback chooses the device and its buffer.

![Preferences: Playback](guide/preferences-playback.png)

## 12. Meters

Each is a panel (add them with View > Edit Layout, or choose the
**Visualisers** layout). They show what you hear, after the equaliser,
plug-ins and volume.

![The Visualisers layout](guide/visualisers.png)

| Meter | What it shows |
|---|---|
| Oscilloscope | The waveform, left above and right below. Right-click: 10 to 250 ms across. |
| Goniometer | Left against right: mono is a vertical line, wide sound a cloud, out-of-phase sound lies sideways. Under it, the correlation from -1 (out of phase) to +1 (mono). |
| Spectrum | 20 Hz to 20 kHz, with peaks held a moment. Right-click: bars or a line. |
| Peak Meter | Each channel's peak (light) and RMS (solid), the held peak (a line) and a red mark if it clipped. Click to clear them. |
| Loudness | EBU R128: momentary, short-term and integrated LUFS, loudness range and true peak, with -14 LUFS (streaming's level) marked. Right-click to start the integrated reading again. |

## 13. The mini player

**View > Mini Player** (Command-Shift-M) makes the window a small strip:
the cover, title and artist, the seek bar and time, and Previous,
Play/Pause and Next.

![The mini player](guide/mini-player.png)

- It stays **in front** of other windows. Right-click it and untick **Keep
  in Front** to stop that.
- **Drag** it by its background to move it; it opens there next time.
- The **button on its right**, a double-click, or Command-Shift-M again
  brings back the full window, where and as it was.
- Every key still works while it's small. If you quit while it's small, the
  player opens small.

## 14. The layout and themes

**View > Edit Layout** (Command-E) shows each panel's name with a
**Change…** button:

![Editing the layout](guide/editing-the-layout.png)

- **Replace With**: any other panel.
- **Add to the Left / Right, Add Above / Below**: a new panel beside it.
- **Add as a Tab**: the two share the place, as tabs.
- **Remove**.

Drag the dividers between panels to resize them. Press Command-E again when
it's done; the layout is kept.

The panels: Playlist, Queue, History, Library, Album Art, Now Playing, Transport, Equaliser,
Oscilloscope, Goniometer, Spectrum, Peak Meter, Loudness, Add-on Console.

**View > Layout** has five ready-made layouts: **Library and Playlist**,
**Playlist Only**, **Visualisers**, **Album Art** and **Mastering Desk**.

![The Album Art layout](guide/album-art.png)

**View > Theme Manager…** has Kalibre's twenty themes, each as a small
picture. Click one to use it.

![The Theme Manager](guide/theme-manager.png)

**To make your own**, choose the theme that's nearest, then **New Theme…**.
Choose a part (Window, Buttons, Highlight…), then pick its colour, or type its
code. The player shows it as you go. **Save** keeps it, under Your Themes, where
**Edit…** and **Delete…** work on it too. Words always stay readable: a shade
that would hide them is moved a little.

![The Theme Creator](guide/theme-creator.png)

Each theme you make is a file, and the same file works in Kalibre.

**Command-=** and **Command--**
make the text bigger and smaller (also in Preferences > Appearance).

![The Silver Lagoon theme](guide/theme-silver-lagoon.png)

## 15. Keyboard shortcuts

Change any of them in **Preferences > Keyboard Shortcuts**: click **+** beside
a command and press the keys. They're kept.

| Command | Mac | Windows and Linux |
|---|---|---|
| Play/Pause | Space | Space |
| Stop | Command-. | Ctrl+. |
| Next / Previous | Command-Right / Command-Left | Ctrl+Right / Ctrl+Left |
| Forward / back 5 seconds | Command-Shift-Right / Left | Ctrl+Shift+Right / Left |
| Louder / quieter | Command-Up / Command-Down | Ctrl+Up / Ctrl+Down |
| Mute | Command-Option-Down | Ctrl+Alt+Down |
| Play Next (queue) | Q | Q |
| Open… / Add Files… | Command-O / Command-Shift-O | Ctrl+O / Ctrl+Shift+O |
| New Playlist / New Autoplaylist… | Command-N / Command-Shift-N | Ctrl+N / Ctrl+Shift+N |
| Save Playlist… | Command-S | Ctrl+S |
| Remove Playlist | Command-W | Ctrl+W |
| Select All | Command-A | Ctrl+A |
| Remove from Playlist | Delete | Delete |
| Undo / Redo (tags and file names) | Command-Z / Command-Shift-Z | Ctrl+Z / Ctrl+Shift+Z |
| Search the Library | Command-F | Ctrl+F |
| Edit Tags… | Command-I | Ctrl+I |
| Convert… | Command-Shift-K | Ctrl+Shift+K |
| Show in Finder / File Explorer | Command-Shift-R | Ctrl+Shift+R |
| Copy File Paths | Command-Option-C | Ctrl+Alt+C |
| Edit Layout | Command-E | Ctrl+E |
| Mini Player | Command-Shift-M | Ctrl+Shift+M |
| Queue | Command-U | Ctrl+U |
| History | Command-Y | Ctrl+Y |
| Bigger / smaller text | Command-= / Command-- | Ctrl+= / Ctrl+- |
| Preferences… | Command-, | Ctrl+, |

## 16. Add-ons

Add-ons are small programs in Lua that add to the player: menu items,
things that happen when a track starts, playlists made by rules, tags
written for you.

![The add-ons](guide/add-ons.png)

- **File > Import Add-on…** adds one: a `.lua` file, a folder with
  `main.lua`, or a `.zip` of one.
- Their items are in the **Add-ons** menu and the playlist's right-click menu.
- **View > Add-ons** lists them: **Turn On or Off**, **Load Again** (after
  editing one), **Show the Folder**. An add-on that goes wrong shows its error
  there, and one that runs for too long is stopped.
- **View > Add-on Console** shows what they print.

Four come with the player (in the download's **Add-on Examples** folder):

| Add-on | What it does |
|---|---|
| Rate Tracks | Rate the chosen tracks 1 to 5 stars (a RATING tag: search "rating GREATER 3") |
| Sleep Timer | Stop the music in 15, 30 or 60 minutes, fading out |
| Now Playing File | Write what's playing to Music/Now Playing.txt, for streaming software |
| Listening Log | Log each track heard past its middle (Music/Listening Log.tsv) and count plays |

Writing your own: Help > Writing Add-ons, or [ADD-ONS.md](ADD-ONS.md).

## 17. Preferences

Kalibre Player > Preferences on a Mac, File > Preferences on Windows and
Linux (Command-,).

| Tab | What's in it |
|---|---|
| Library | The folders the library watches (Add a Folder…, Remove, Rescan), which of them aren't available, and whether choosing in the library fills the Library Selection playlist; and whether plays are counted |
| Playback | The output device, and whether its rate follows each song's, and whether it's kept to the player; ReplayGain (which gain, preamps, clipping, measuring tracks without it); crossfade |
| Plug-ins | The effect chain, and the plug-ins found (scan here) |
| Keyboard Shortcuts | Every command's keys |
| Appearance | The theme in use, with Theme Manager…, the text size, and whether to check for a new version |

## 18. Where things are kept

Your library, playlists, settings, layout, keys, plug-in chain and add-ons:

| System | Folder |
|---|---|
| Mac | ~/Library/Application Support/Kalibre Player |
| Windows | %APPDATA%\Kalibre Player |
| Linux | ~/.config/Kalibre Player |

Library.json is the library, Playlists.json the playlists, Plays.json
the play counts and history, Changes.json what can be undone, Settings.xml the rest, Plug-ins.xml the plug-ins found, and Add-ons the add-ons.

**Backups** holds copies the player makes by itself: the first of each day, for
seven days, and the save before the last. If a file is damaged, the newest good
copy is used, and the damaged one is put in Backups too.

- **To go back to a day yourself**: quit the player, copy
  "Playlists 2026-12-29.json" (say) out of Backups, and name it Playlists.json.
  Library.json, Plays.json (play counts and the history) and Settings.xml work
  the same way. A history you've cleared is still in these copies until newer
  ones have taken their place.
- **To keep a backup elsewhere**, or **move to another computer**: quit the
  player and copy the whole folder. Your playlists find the music if it's in
  the same place there; if not, add its folder in Preferences > Library, and
  make the playlists again. Your music isn't in this folder: copy that too.
- **To start afresh**: quit the player and move the whole folder away.

## 19. When something's wrong

| What happens | What to do |
|---|---|
| No sound | Preferences > Playback: choose the output device and click Test. Check the volume (the transport's slider, and Mute). |
| "Can't play …" in the message line | The file is missing, or damaged, or not audio. Edit > Remove Missing Files clears missing ones from a playlist. |
| "… stopped before its end" | The rest of the file couldn't be read, most often because its drive was unplugged. The next song plays. |
| "… was damaged. The copy from … is used instead" | The player went back to its newest good copy. Check your playlists: changes made since that copy aren't in it ([section 18](#18-where-things-are-kept)). |
| "Fields the format can't hold" | The other tags were written. Those fields can't be kept in that kind of file. |
| The Mac says it can't be opened | Right-click Kalibre Player > Open, then Open (the first time only). |
| Windows says it protected your PC | More info > Run anyway (the first time only). |
| A plug-in crashed the player | Start it again: the chain is kept, so remove that plug-in in Preferences > Plug-ins. A plug-in that crashed while scanning is skipped next time. |
| The library hasn't noticed new files | File > Rescan Library. |
| A folder's tracks have gone from the library | Its drive isn't connected (Preferences > Library says "not available"). Plug it in: they come back by themselves. |
| "Library and settings not saved" | The disk is full, or the folder in [section 18](#18-where-things-are-kept) can't be written to. The player tries again every minute; what was saved before is kept. |
| "Plug-in output not valid" | That plug-in stopped giving sound. The music goes past it until it recovers; if it keeps on, remove it in Preferences > Plug-ins. |
| Tags can't be written | Files inside archives can't be changed, and nor can files you don't have permission to change. |
| Rip Audio CD finds no CD | Wait for the disc to settle; on Linux, be in the "cdrom" group. If MusicBrainz doesn't know the disc, name the tracks yourself before ripping. |
| An add-on misbehaves | View > Add-ons shows its error; Turn On or Off stops it. |
