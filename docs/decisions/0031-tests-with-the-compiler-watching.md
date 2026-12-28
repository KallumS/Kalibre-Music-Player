# 0031: Tests with the compiler watching

Accepted, 27 December 2026. From Kalibre's 0220.

GitHub runs the core's and the app's tests twice more on Linux: built to stop
at memory read after it's let go or past its end, and at sums that mean
nothing (address, undefined); and built to notice two threads at the same
thing at once (thread). The player's threads (decoding, scanning, jobs, the
audio thread) are in the engine, so the app's tests are the ones that matter here.

FFmpeg and the system's libraries aren't built to be watched. What's found
there and known to be harmless goes in `tools/thread_checks.txt`, with the reason.

JUCE carries its own copies of FLAC, Ogg, Vorbis and Opus, built with the player,
so its sound-format files are told not to be watched for sums that mean nothing
(`cmake/App.cmake`). Vorbis's encoder reads one number past a table at the top
frequency, then multiplies it by nought: nothing heard changes. The same goes for
TagLib, which hands a length of nought and no address to the system, and libarchive.
Memory is still watched in all of them.
