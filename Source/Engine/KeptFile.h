/*
    KeptFile - a file written so that what couldn't be written is known
    (decisions 0025, 0026). JUCE's own stream keeps the last few KB in memory
    and writes them as it's deleted, when nobody can be told it failed; and
    its replaceWithText doesn't pass a failure on.

    Everything that saves or converts writes through here, asks close(), and
    believes the answer.
*/

#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

namespace kp
{

class KeptFile : public juce::OutputStream
{
public:
    explicit KeptFile (const juce::File&);   // replaces what's there
    ~KeptFile() override { close(); }

    bool ok() const { return ! failed; }
    // Writes what's left and closes the file: true if all of it is in the file.
    bool close();

    void flush() override;
    bool setPosition (juce::int64) override;
    juce::int64 getPosition() override { return position; }
    bool write (const void*, size_t) override;

    // For the tests: a disk with room for this many bytes in each file (-1: as it is).
    static std::atomic<std::int64_t> roomForTest;

private:
    std::unique_ptr<juce::FileOutputStream> out;
    juce::File file;
    juce::int64 position = 0, longest = 0;
    bool failed = false, closed = false;
};

// Text put in place of a file's, whole or not at all.
bool replaceText (const juce::File&, const juce::String&);

} // namespace kp
