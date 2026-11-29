/*
    XErrors - on Linux, an X error noted, never the end of the player
    (decision 0023, from Kalibre's 0139).

    X's own handler ends the program on any error, such as a plug-in's window
    gone a moment before X is asked about it. Plug-ins' windows are X windows
    inside the player's, and plug-ins built with JUCE set and restore error
    handlers of their own: this one is set as the player starts, and again
    whenever a plug-in's window opens.
*/

#pragma once

namespace kp
{
#if defined (__linux__)
void keepXErrorsQuiet();
// Errors noted since the player started (tests).
int xErrorsNoted();
#else
inline void keepXErrorsQuiet() {}
inline int xErrorsNoted() { return 0; }
#endif
} // namespace kp
