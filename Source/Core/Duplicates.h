/*
    Duplicates - songs that are in the library more than once (decision
    0044), found in two ways:

      - the same song: one title and artist, and as good as one length;
      - the same sound: what's heard is the same to the last sample, whatever
        the files are called, tagged or packed as (a FLAC and a WAV of it).

    No JUCE in here.
*/

#pragma once

#include "Track.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace kp::duplicates
{

// Two or more copies, the best first.
using Group = std::vector<const Track*>;

// A name as it's compared: capitals, accents, punctuation, spaces and a leading "the" don't count.
std::string plain (const std::string& name);

// The copy more worth keeping: nothing lost in packing it, then bits, rate, kb/s, the fuller tags, and the one had for longer.
bool better (const Track&, const Track&);

// In order of artist and title.
std::vector<Group> bySong (const std::vector<const Track*>&);

// Those that could be the same sound, going by what's known without reading them: the rest needn't be read.
std::vector<const Track*> worthHearing (const std::vector<const Track*>&);
// By the print of each one's sound (see soundPrint), by location; one without a print is in no group.
std::vector<Group> bySound (const std::vector<const Track*>&, const std::unordered_map<std::string, std::string>& prints);

} // namespace kp::duplicates
