# 28 December 2026: Kalibre 1.1.0's themes

The musician asked: "Ensure the repo is updated then carry the changes over to
KalibreOS and KalibrePlayer".

## Done (0.5.0)

- Kalibre's twenty themes (0032). There were twenty-one until the musician had
  Porcelain taken out, the same day.
- The Theme Manager and Theme Creator (0033), with seven tests of their own.
- Chosen rows and the mark for what's playing can be read in every theme.

## Found on the way

- The transport's times and the message line's small words sat at 6.6:1 in
  Midnight Yellow, under the rule of 7:1, since the start. Mended, with a test.
- The Theme Manager wouldn't open again in the instant after it was closed.
- GitHub's memory check stopped at a harmless read in JUCE's Ogg Vorbis code. That
  one check no longer covers JUCE's sound formats, TagLib or libarchive (0031).
- A scan of the library forgot the folders of the one it stopped (0034). A test had
  failed once on GitHub's Mac because of it.

Kalibre 1.1.0's other work, instruments that come in with a DAWproject, is for
a DAW and has no place here.

## Where it was left

On `claude/from-kalibre-1.0`, with 0.4.0, on top of pull request #7. Built and
tested on the Mac; Windows and Linux by GitHub's checks. The musician
asked for it to be merged and released once they pass.

FFmpeg's build needs `pkg-config`, which the musician's Mac doesn't have. A
small script that answers for Opus stood in for it, for this build only.

To try by hand: making a theme, saving it, and quitting halfway through one.
