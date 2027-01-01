/*
    Changes - what's been changed in the music files, so it can be undone
    and redone (decision 0041): tags, field by field, and files renamed or
    moved. It only remembers; the controller changes the files.

    No JUCE in here.
*/

#pragma once

#include "Track.h"

#include <cstdint>
#include <string>
#include <vector>

namespace kp
{

// One file's tags: only the fields that changed, with the values before and after. A field it
// didn't have has none.
struct TagChange
{
    std::string location;
    Tags before, after;
    bool operator== (const TagChange&) const = default;
};
TagChange tagChange (const std::string& location, const Tags& before, const Tags& after);
// The change made (or, `back`, unmade) in a file's tags as they are now. A field that's no longer as
// the change left it was changed since: it's left alone, taken out of the change, and named here.
std::vector<std::string> applyChange (TagChange&, Tags& now, bool back);

struct FileMove
{
    std::string from, to;
    bool operator== (const FileMove&) const = default;
};

// What one command did: tags or moves, for one file or thousands.
struct ChangeStep
{
    std::string title;             // the command's name: "Edit Tags"
    std::int64_t when = 0;         // ms since 1970
    std::vector<TagChange> tags;
    std::vector<FileMove> moves;   // in the order they were made
    size_t size() const { return tags.size() + moves.size(); }
};

class Changes
{
public:
    static constexpr size_t longest = 50, most = 50000;   // steps, and files in all of them (the last is always kept)

    // `join`: part of the last step, if it has the same title (an add-on writing to one file after another).
    void add (ChangeStep, bool join = false);
    // A file's name changed: what was changed in its tags is still found.
    void follow (const std::string& from, const std::string& to);

    std::vector<ChangeStep> undo, redo;   // the last is the next

    std::string toJson() const;
    // As Library::fromJson (0037).
    bool fromJson (const std::string&, int* damaged = nullptr);
};

} // namespace kp
