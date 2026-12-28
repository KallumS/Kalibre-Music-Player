/*
    LibraryScanner - looks through the watched folders for music (decision
    0006), on a thread of its own: new files and those changed since are
    read (their tags and what they are); those gone are reported gone, unless
    the whole folder is (a drive unplugged): then the folder is reported away.
    Files inside archives are listed and read as tracks of their own.

    What it finds is handed to the window's thread in batches, which puts
    it in the library.
*/

#pragma once

#include "Track.h"

#include <juce_events/juce_events.h>

#include <functional>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace kp
{

class LibraryScanner : private juce::Thread
{
public:
    LibraryScanner();
    ~LibraryScanner() override;

    struct Known { std::int64_t modified = 0, size = 0; };
    struct Batch
    {
        std::vector<Track> found;          // new or changed
        std::vector<std::string> gone;     // no longer there
        std::vector<std::string> away, here;   // of the folders looked through: those that aren't there now, and those that are (0024)
        juce::String status;               // "Reading 1,204 of 5,000"
        bool finished = false;
    };
    // Called on the window's thread.
    std::function<void (Batch)> onBatch;

    // Whether a library folder isn't there now: gone, or left with nothing at all in it, as
    // Linux leaves the folder a drive was put in. (A drive that has gone to sleep can take a
    // while to say: not asked on the window's thread.)
    static bool isAway (const juce::String& folder);

    // Looks through these folders, knowing what the library has (location -> modified, size).
    void scan (const juce::StringArray& folders, std::unordered_map<std::string, Known> known);
    void cancel();
    // Stops the scan going, if there is one; the folders it hadn't finished with (0034).
    juce::StringArray stop();
    bool busy() const { return isThreadRunning(); }

private:
    juce::StringArray folders;
    std::unordered_map<std::string, Known> known;
    std::atomic<bool> finished { true };
    std::mutex lock;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    void run() override;
    void deliver (Batch);
};

} // namespace kp
