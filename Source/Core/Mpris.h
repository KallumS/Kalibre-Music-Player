/*
    Mpris - the player as a Linux desktop knows it (decision 0045): what's
    playing and what can be done, asked for and told of in D-Bus messages
    (MPRIS 2.2, which GNOME, KDE and the others use for the media keys,
    headphones' buttons and their own controls).

    No JUCE in here.
*/

#pragma once

#include "DBus.h"

#include <functional>
#include <optional>

namespace kp::mpris
{

inline constexpr const char* busName = "org.mpris.MediaPlayer2.KalibrePlayer";
inline constexpr const char* objectPath = "/org/mpris/MediaPlayer2";

struct State
{
    bool playing = false, paused = false;      // paused: playing too
    bool somethingToPlay = false;              // a list with songs in it
    double volume = 1;                         // 0 to 1
    std::int64_t position = 0, length = 0;     // microseconds; a length of 0 isn't known
    int track = 0;                             // goes up with each song
    std::string title, album, url, artUrl;
    std::vector<std::string> artists, albumArtists, genres;
    int trackNumber = 0;
};

struct Actions
{
    std::function<void()> raise, quit, next, previous, pause, playPause, stop, play;
    std::function<void (std::int64_t)> seek;   // to there, in microseconds
    std::function<void (double)> setVolume;    // 0 to 1
};

// What's answered to a call, having done what it asks; nothing if no answer's wanted.
std::optional<dbus::Message> answer (const dbus::Message&, const State&, const Actions&);
// What's told to whoever's listening when something's changed; nothing if nothing has.
std::optional<dbus::Message> changed (const State& before, const State& now);
// The song's been moved to another place in it: nobody's told of the position otherwise.
dbus::Message seeked (std::int64_t position);

// "file:///Music/So%20What.flac"
std::string fileUrl (const std::string& path);

} // namespace kp::mpris
