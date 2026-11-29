/*
    PluginWindows - a plug-in's own window, opened from Preferences > Plug-ins
    (decision 0022).

    Every one is kept in a list, so that before a change to the chain lets
    the old plug-ins go, and before the player quits, they're all closed, each
    plug-in told first. One window a plug-in.
*/

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace kp::pluginwindows
{

// Opens the plug-in's window (its own, or a generic one), or brings it to the front.
void open (juce::AudioPluginInstance&);
// Closes every plug-in's window, each plug-in told first; the windows go a moment later.
void closeAll();
// How many are open (tests).
int openCount();

} // namespace kp::pluginwindows
