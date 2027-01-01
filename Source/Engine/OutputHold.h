/*
    OutputHold - a Mac's output kept to this player alone (decision 0043):
    Core Audio's "hog mode". Other programs aren't heard through it while
    it's held. macOS lets go of it by itself if the player's ended by force.

    Windows has this as a kind of output (Windows Audio, Exclusive Mode), so
    nothing's needed there; on Linux it's for the sound server to say.

    The window's thread only.
*/

#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace kp
{

class OutputHold
{
public:
    OutputHold() = default;
    ~OutputHold() { release(); }

    static constexpr bool available()
    {
       #if JUCE_MAC
        return true;
       #else
        return false;
       #endif
    }

    // The output JUCE calls this; "" if it's now held, or why it isn't.
    juce::String take (const juce::String& outputName);
    void release();
    bool held() const { return device != 0; }

private:
    juce::uint32 device = 0;
    // The Mac's own choices of output before it was taken: it may choose others while it's held.
    juce::uint32 mainBefore = 0, alertsBefore = 0;
    JUCE_DECLARE_NON_COPYABLE (OutputHold)
};

} // namespace kp
