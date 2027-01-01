# 1 January 2027: the output at each song's own rate

"Merge 11, push undo", then "Start exact output".

## Done (0.9.0)

- Pull request 11 was merged, and undo (0.8.0) went up as pull request 12.
- The output changed to each song's rate, and what changes the sound said in
  Preferences (0042). Two faults found on the way are mended: the place in the
  song when the output's rate changes, and the volume never quite back at 0 dB.
- Two more, from tests that failed now and then: a song played the moment it's
  added never learned its tags, and a play was timed from when the window noticed
  it. The second failed two of pull request 12's runs on GitHub, and is mended in
  that one (0.8.0).

## To be tried by hand

With a real output: the change between songs at 44.1 and 96 kHz, that no song's
start or end is lost, and that the rate's put back after. Outputs differ in how
long they take.

## Not done, from the review

In its order: exclusive output on a Mac; finding duplicates; media keys on Linux;
AccurateRip; and, lower, a waveform seek bar, lyrics in time and Last.fm. Also
`CONTRIBUTING.md` and newer pictures.

## Where it was left

On `claude/exact-output`, with a pull request of its own, which follows
`claude/undo` (pull request 12): that one's merged first.
