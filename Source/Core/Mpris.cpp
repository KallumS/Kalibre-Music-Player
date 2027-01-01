#include "Mpris.h"

#include <algorithm>

namespace kp::mpris
{
using dbus::Message;
using dbus::Value;

namespace
{
const std::string root = "org.mpris.MediaPlayer2", player = "org.mpris.MediaPlayer2.Player",
                  properties = "org.freedesktop.DBus.Properties", introspectable = "org.freedesktop.DBus.Introspectable", peer = "org.freedesktop.DBus.Peer";

const char* const description = R"(<!DOCTYPE node PUBLIC "-//freedesktop//DTD D-BUS Object Introspection 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd">
<node>
  <interface name="org.freedesktop.DBus.Introspectable"><method name="Introspect"><arg name="xml" type="s" direction="out"/></method></interface>
  <interface name="org.freedesktop.DBus.Peer"><method name="Ping"/></interface>
  <interface name="org.freedesktop.DBus.Properties">
    <method name="Get"><arg name="interface" type="s" direction="in"/><arg name="name" type="s" direction="in"/><arg name="value" type="v" direction="out"/></method>
    <method name="GetAll"><arg name="interface" type="s" direction="in"/><arg name="values" type="a{sv}" direction="out"/></method>
    <method name="Set"><arg name="interface" type="s" direction="in"/><arg name="name" type="s" direction="in"/><arg name="value" type="v" direction="in"/></method>
    <signal name="PropertiesChanged"><arg name="interface" type="s"/><arg name="changed" type="a{sv}"/><arg name="invalidated" type="as"/></signal>
  </interface>
  <interface name="org.mpris.MediaPlayer2">
    <method name="Raise"/><method name="Quit"/>
    <property name="CanQuit" type="b" access="read"/><property name="CanRaise" type="b" access="read"/><property name="HasTrackList" type="b" access="read"/>
    <property name="Identity" type="s" access="read"/><property name="DesktopEntry" type="s" access="read"/>
    <property name="SupportedUriSchemes" type="as" access="read"/><property name="SupportedMimeTypes" type="as" access="read"/>
  </interface>
  <interface name="org.mpris.MediaPlayer2.Player">
    <method name="Next"/><method name="Previous"/><method name="Pause"/><method name="PlayPause"/><method name="Stop"/><method name="Play"/>
    <method name="Seek"><arg name="Offset" type="x" direction="in"/></method>
    <method name="SetPosition"><arg name="TrackId" type="o" direction="in"/><arg name="Position" type="x" direction="in"/></method>
    <method name="OpenUri"><arg name="Uri" type="s" direction="in"/></method>
    <signal name="Seeked"><arg name="Position" type="x"/></signal>
    <property name="PlaybackStatus" type="s" access="read"/><property name="Rate" type="d" access="readwrite"/>
    <property name="MinimumRate" type="d" access="read"/><property name="MaximumRate" type="d" access="read"/>
    <property name="Metadata" type="a{sv}" access="read"/><property name="Volume" type="d" access="readwrite"/>
    <property name="Position" type="x" access="read"><annotation name="org.freedesktop.DBus.Property.EmitsChangedSignal" value="false"/></property>
    <property name="CanGoNext" type="b" access="read"/><property name="CanGoPrevious" type="b" access="read"/><property name="CanPlay" type="b" access="read"/>
    <property name="CanPause" type="b" access="read"/><property name="CanSeek" type="b" access="read"/><property name="CanControl" type="b" access="read"/>
  </interface>
</node>
)";

std::string trackId (const State& s) { return "/com/kallumshah/kalibreplayer/track/" + std::to_string (s.track); }

Value metadata (const State& s)
{
    auto m = Value::dictionary();
    if (! s.playing) return m;
    m.put ("mpris:trackid", Value::path (trackId (s)));
    if (s.length > 0) m.put ("mpris:length", Value::int64 (s.length));
    if (! s.artUrl.empty()) m.put ("mpris:artUrl", Value::string (s.artUrl));
    if (! s.title.empty()) m.put ("xesam:title", Value::string (s.title));
    if (! s.album.empty()) m.put ("xesam:album", Value::string (s.album));
    if (! s.artists.empty()) m.put ("xesam:artist", Value::strings (s.artists));
    if (! s.albumArtists.empty()) m.put ("xesam:albumArtist", Value::strings (s.albumArtists));
    if (! s.genres.empty()) m.put ("xesam:genre", Value::strings (s.genres));
    if (s.trackNumber > 0) m.put ("xesam:trackNumber", Value::int32 (s.trackNumber));
    if (! s.url.empty()) m.put ("xesam:url", Value::string (s.url));
    return m;
}

Value rootProperties()
{
    auto p = Value::dictionary();
    p.put ("CanQuit", Value::boolean (true));
    p.put ("CanRaise", Value::boolean (true));
    p.put ("HasTrackList", Value::boolean (false));
    p.put ("Identity", Value::string ("Kalibre Player"));
    p.put ("DesktopEntry", Value::string ("kalibre-player"));
    p.put ("SupportedUriSchemes", Value::strings ({}));     // files are opened by starting the player with them
    p.put ("SupportedMimeTypes", Value::strings ({}));
    return p;
}

Value playerProperties (const State& s)
{
    auto p = Value::dictionary();
    p.put ("PlaybackStatus", Value::string (! s.playing ? "Stopped" : s.paused ? "Paused" : "Playing"));
    p.put ("Metadata", metadata (s));
    p.put ("Volume", Value::number64 (s.volume));
    p.put ("Rate", Value::number64 (1));
    p.put ("MinimumRate", Value::number64 (1));
    p.put ("MaximumRate", Value::number64 (1));
    p.put ("CanGoNext", Value::boolean (s.playing || s.somethingToPlay));
    p.put ("CanGoPrevious", Value::boolean (s.playing));
    p.put ("CanPlay", Value::boolean (s.playing || s.somethingToPlay));
    p.put ("CanPause", Value::boolean (s.playing));
    p.put ("CanSeek", Value::boolean (s.playing && s.length > 0));
    p.put ("CanControl", Value::boolean (true));
    return p;
}
} // namespace

std::optional<Message> answer (const Message& m, const State& s, const Actions& act)
{
    if (m.kind != Message::call) return {};
    Message r;
    r.kind = Message::answer;
    r.noAnswer = true;
    r.answerTo = m.serial;
    r.destination = m.sender;
    auto refuse = [&] (const char* name, const std::string& why)
    {
        r.kind = Message::error;
        r.errorName = std::string ("org.freedesktop.DBus.Error.") + name;
        r.body = { Value::string (why) };
    };
    auto is = [&] (const std::string& interface, const char* member) { return m.member == member && (m.interface == interface || m.interface.empty()); };
    auto run = [] (const std::function<void()>& f) { if (f) f(); };
    auto moveTo = [&] (std::int64_t to) { if (act.seek) act.seek (to); };

    if (is (peer, "Ping")) {}
    else if (is (introspectable, "Introspect"))
    {
        std::string below;      // the way down to the object, for those that look for it from the top
        for (auto [at, next] : { std::pair { "/", "org" }, std::pair { "/org", "mpris" }, std::pair { "/org/mpris", "MediaPlayer2" } }) if (m.path == at) below = next;
        r.body = { Value::string (below.empty() ? std::string (description) : "<node><node name=\"" + below + "\"/></node>") };
    }
    else if (m.path != objectPath) refuse ("UnknownObject", "There's nothing at " + m.path);
    else if (is (root, "Raise")) run (act.raise);
    else if (is (root, "Quit")) run (act.quit);
    else if (is (player, "Next")) run (act.next);
    else if (is (player, "Previous")) run (act.previous);
    else if (is (player, "Pause")) run (act.pause);
    else if (is (player, "PlayPause")) run (act.playPause);
    else if (is (player, "Stop")) run (act.stop);
    else if (is (player, "Play")) run (act.play);
    else if (is (player, "Seek"))
    {
        const auto* by = m.at (0, "x");
        if (! by) refuse ("InvalidArgs", "How far to move is missing");
        else if (s.playing && s.length > 0)
        {
            // (Added with care: the number can be anything.)
            const auto far = std::clamp (by->number, -s.length, s.length);
            if (s.position + far > s.length) run (act.next);          // past the end: the next song
            else moveTo (std::max<std::int64_t> (0, s.position + far));
        }
    }
    else if (is (player, "SetPosition"))
    {
        const auto *id = m.at (0, "o"), *to = m.at (1, "x");
        if (! id || ! to) refuse ("InvalidArgs", "The song and the position are needed");
        // One meant for a song that's gone since, or that's outside this one, does nothing.
        else if (s.playing && id->text == trackId (s) && to->number >= 0 && to->number <= s.length) moveTo (to->number);
    }
    else if (is (player, "OpenUri")) refuse ("NotSupported", "Files are opened by starting the player with them");
    else if (is (properties, "GetAll") || is (properties, "Get") || is (properties, "Set"))
    {
        const auto *which = m.at (0, "s"), *name = m.at (1, "s");
        const bool all = m.member == "GetAll";
        if (! which || (! all && ! name)) { refuse ("InvalidArgs", "The interface and the property are needed"); }
        else if (which->text != root && which->text != player) refuse ("UnknownInterface", "There's no " + which->text);
        else
        {
            auto p = which->text == root ? rootProperties() : playerProperties (s);
            if (which->text == player) p.put ("Position", Value::int64 (s.position));
            const auto* value = all ? nullptr : p.get (name->text);
            if (all) r.body = { std::move (p) };
            else if (! value) refuse ("UnknownProperty", "There's no " + name->text);
            else if (m.member == "Get") r.body = { Value::variant (*value) };
            else if (which->text != player || (name->text != "Volume" && name->text != "Rate")) refuse ("PropertyReadOnly", name->text + " can't be set");
            else
            {
                const auto* to = m.at (2, "v");
                if (! to || to->items.at (0).type != "d") refuse ("InvalidArgs", "A number is needed");
                else if (const auto d = to->items[0].real; name->text == "Volume") { if (d == d && act.setVolume) act.setVolume (std::clamp (d, 0.0, 1.0)); }
                else if (d == 0.0) run (act.pause);                     // (as the specification has it; other speeds aren't taken up)
            }
        }
    }
    else refuse ("UnknownMethod", "There's no " + m.member);

    if (m.noAnswer) return {};
    return r;
}

std::optional<Message> changed (const State& before, const State& now)
{
    const auto was = playerProperties (before), is = playerProperties (now);
    auto what = Value::dictionary();
    for (size_t k = 0; k < is.items.size(); ++k) if (! (is.items[k] == was.items[k])) what.items.push_back (is.items[k]);
    if (what.items.empty()) return {};
    Message m;
    m.kind = Message::signal;
    m.noAnswer = true;
    m.path = objectPath;
    m.interface = properties;
    m.member = "PropertiesChanged";
    m.body = { Value::string (player), std::move (what), Value::strings ({}) };
    return m;
}

Message seeked (std::int64_t position)
{
    Message m;
    m.kind = Message::signal;
    m.noAnswer = true;
    m.path = objectPath;
    m.interface = player;
    m.member = "Seeked";
    m.body = { Value::int64 (position) };
    return m;
}

std::string fileUrl (const std::string& path)
{
    std::string out = "file://";
    for (char c : path)
    {
        const auto b = (unsigned char) c;
        if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || (b != 0 && std::string_view ("/-._~").find (c) != std::string_view::npos)) out += c;
        else { out += '%'; out += "0123456789ABCDEF"[b >> 4]; out += "0123456789ABCDEF"[b & 15]; }
    }
    return out;
}

} // namespace kp::mpris
