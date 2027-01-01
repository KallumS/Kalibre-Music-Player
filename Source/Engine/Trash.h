/*
    Trash - a file to the system's Trash, or nowhere (0044). JUCE's own, on
    Windows, deletes for good what's on a drive with no Recycle Bin (a network
    drive, a USB stick) and says nothing; here it stays and false is returned.
*/

#pragma once

#include <juce_core/juce_core.h>

namespace kp
{
bool moveToTrash (const juce::File&);
}
