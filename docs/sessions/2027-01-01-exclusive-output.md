# 1 January 2027: the output kept to the player

"Push and fix 12", then "Start exclusive output".

## Done (0.10.0)

- Undo (pull request 12) had the play-timing mend added; exact output (0.9.0) went
  up as pull request 13.
- On a Mac, the output can be kept to the player while music plays (0043).
- A crossfade could begin late. One of pull request 13's runs on GitHub failed by
  it, now and then; it's an older fault, mended
  in that one (0.9.0).

## To be tried by hand

With a real output: music plays, another program's sound isn't heard; paused, it
is; and the Mac's chosen output is the same after. A test takes the real output,
in silence, at each of its rates, only when it's asked for:
`KP_TRY_OUTPUT=1 KPAppTests "a real output"`.
It hasn't been run yet: something else was using this Mac's speakers.

## Not done, from the review

In its order: finding duplicates; media keys on Linux; AccurateRip; and, lower, a
waveform seek bar, lyrics in time and Last.fm. Also `CONTRIBUTING.md` and newer
pictures.

## Where it was left

On `claude/exclusive-output`, with a pull request of its own, which follows `claude/exact-output` (pull request
13), which follows `claude/undo` (pull request 12).
