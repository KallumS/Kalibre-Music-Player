/*
    Plays - what's been listened to (decision 0040): how many times each
    track has been played, first and last, and the last few thousand plays
    in order.

    Kept apart from the library, by location, so a folder taken out and put
    back, a rescan or an edited tag loses nothing, and so files outside the
    library are counted too. A track carries its own numbers (Track::plays)
    for columns, patterns and queries: stamp() puts them there.

    No JUCE in here.
*/

#pragma once

#include "Track.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace kp
{

// How much of a song is to be heard for it to count as played: half of it, or four minutes
// of a long one; a minute if its length isn't known.
double secondsToCount (double length);

class Plays
{
public:
    struct Count
    {
        int count = 0;
        std::int64_t first = 0, last = 0;   // ms since 1970
    };
    // One play, with its names as they were, so it can be read when the file's gone.
    struct Heard
    {
        std::string location, title, artist;
        std::int64_t when = 0;              // as it began
        bool operator== (const Heard&) const = default;
    };
    static constexpr size_t longest = 5000;   // plays kept in the history; the counts have no end

    void add (const Track&, std::int64_t when);
    Count of (const std::string& location) const;
    void stamp (Track&) const;
    const std::vector<Heard>& history() const { return heard; }   // the oldest first

    // A file renamed or moved. What was at `to` before is another song's, and goes.
    void move (const std::string& from, const std::string& to);
    // A copy of `to` that's gone: its plays are added to it (0044).
    void merge (const std::string& from, const std::string& to);
    void reset (const std::string& location);     // as if never played; the history stays
    void removeFromHistory (const std::vector<Heard>&);
    void clearHistory() { heard.clear(); }        // the counts stay

    std::string toJson() const;
    // As Library::fromJson: false if it isn't this at all; what's damaged within is counted (0037).
    bool fromJson (const std::string&, int* damaged = nullptr);

private:
    std::unordered_map<std::string, Count> counts;
    std::vector<Heard> heard;
};

} // namespace kp
