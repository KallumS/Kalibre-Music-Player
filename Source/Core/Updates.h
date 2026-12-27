/*
    Updates - whether there's a newer Kalibre Player (decision 0029): GitHub's
    answer about the newest release read, and versions compared. The asking
    itself is the window's (Controller::askAboutUpdates).

    No JUCE in here.
*/

#pragma once

#include <optional>
#include <string>

namespace kp::updates
{

struct Release { std::string version, page; };

// The address asked; nothing about the computer or the music goes with it.
inline const char* address() { return "https://api.github.com/repos/KallumS/Kalibre-Music-Player/releases/latest"; }

// GitHub's answer: a finished release with a tag "v1.2.3" and a page of this
// player's own. Anything else is nothing.
std::optional<Release> read (const std::string& json);

// Whether version `a` is newer than `b` ("0.10.0" is newer than "0.9.0"). False if either isn't x.y.z.
bool newer (const std::string& a, const std::string& b);

} // namespace kp::updates
