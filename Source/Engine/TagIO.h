/*
    TagIO - reading and writing tags with TagLib (decision 0009), the same
    for every format: ID3 in MP3s, Vorbis comments in FLAC, Ogg and Opus,
    MP4 atoms, APE tags in Musepack and WavPack, ASF in WMA, and the RIFF
    and AIFF chunks.

    Tags are named as foobar2000 names them ("album artist", "tracknumber",
    "totaltracks"), whatever each format calls them. Files inside archives
    are read, never written.
*/

#pragma once

#include "Track.h"

#include <juce_graphics/juce_graphics.h>

namespace kp::tagio
{

// The track's tags and what its file says about itself. False if it isn't audio.
bool read (const std::string& location, Track&, juce::String& error);
// Writes every tag the track has, taking out those it hasn't. True when the file is written;
// `refused`, if given, is told the fields its format can't hold, which aren't in it (0038).
bool write (const std::string& location, const Tags&, juce::String& error, juce::StringArray* refused = nullptr);
bool canWrite (const std::string& location);

// Tags written to many files, and what there is to say of it: every file is written whole,
// written in part, or not written, and none is counted as what it isn't (0038).
struct Report
{
    int written = 0;                    // whole or in part
    juce::StringArray partly, failed;   // "song.wma: MOOD", "song.mp3: the file can't be changed"
    bool write (const std::string& location, const Tags&);   // false: not written
    bool troubled() const { return ! partly.isEmpty() || ! failed.isEmpty(); }
    // `did`: "Tags written to", "ReplayGain written to".
    juce::String message (const juce::String& did) const;
};
// The first few of a list, for the message line: "a; b; c; and 9 more".
juce::String few (const juce::StringArray&);

// The cover: the picture inside the file, or cover.jpg, folder.jpg and the like beside it.
juce::Image cover (const std::string& location);
// The picture's bytes inside the file (for copying into a converted file).
juce::MemoryBlock embeddedCover (const std::string& location, juce::String& mimeType);
bool writeCover (const std::string& location, const juce::MemoryBlock&, const juce::String& mimeType);

} // namespace kp::tagio
