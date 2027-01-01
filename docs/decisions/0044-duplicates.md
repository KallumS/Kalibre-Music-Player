# 0044: Finding duplicates

Accepted, 1 January 2027. From a review of 0.5.0.

## Decision

- **File > Find Duplicates** shows the library's songs that are there more than once,
  in groups, in a window of its own.
- **Two ways of finding them**, as they answer two questions:
  - *Same Song*: one title and artist, compared without capitals, accents,
    punctuation or a leading "The", and lengths within two seconds of the
    shortest's. At once, from what the library knows.
  - *Same Sound*: every sample the same once decoded, whatever the file's called,
    tagged or packed as. Only songs of one length, rate and channels are read.
    What's been listened to is remembered until the player's closed.
- **The best copy is first**: lossless, then bits, rate, kb/s, the fuller tags, then
  the one that's been there longest.
- **Nothing's ticked until it's asked for**, and nothing is deleted: what's ticked goes
  to the Trash, after a question that says how many files, how large, and whether any
  song would be left with no copy.
- **Each file is looked at again just before it goes.** It stays if it's changed since
  it was found, if the copy to be kept isn't there, or if the two are one file (a
  link, or a folder that's in the library twice).
- **A drive with no Trash keeps its files**, and it's said. JUCE's own way, on Windows,
  deletes them for good there without a word, so `kp::moveToTrash` is used.
- **Playlists, the queue and play counts go over to the copy that's kept.**

## Consequences

- "(Live)" and "(Remastered)" are other songs to *Same Song*. So is a name spelt
  another way: a copy missed is better than a song lost.
- An MP3 isn't the same sound as the FLAC it was made from. Telling that they're one
  recording needs fingerprints (AcoustID), which isn't done.
- Edit > Undo doesn't bring files back from the Trash: the system does.
