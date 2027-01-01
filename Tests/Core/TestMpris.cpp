// The player as a Linux desktop knows it: D-Bus messages and MPRIS (0045).
#include "Check.h"
#include "Mpris.h"

#include <random>

using namespace kp;
using dbus::Message;
using dbus::Value;

namespace
{
mpris::State soWhat()
{
    mpris::State s;
    s.playing = s.somethingToPlay = true;
    s.track = 3;
    s.length = 545000000;
    s.position = 60000000;
    s.title = "So What";
    s.artists = { "Miles Davis", "Bill Evans" };
    return s;
}
Message ask (const char* interface, const char* member, std::vector<Value> body = {})
{
    Message m;
    m.serial = 7;
    m.sender = ":1.5";
    m.path = mpris::objectPath;
    m.interface = interface;
    m.member = member;
    m.body = std::move (body);
    return m;
}
const char* const player = "org.mpris.MediaPlayer2.Player";
const char* const props = "org.freedesktop.DBus.Properties";

// Everything that was done, in order.
struct Did
{
    std::string what;
    mpris::Actions actions()
    {
        auto note = [this] (const char* s) { return [this, s] { what += s; what += ' '; }; };
        return { note ("raise"), note ("quit"), note ("next"), note ("previous"), note ("pause"), note ("playpause"), note ("stop"), note ("play"),
                 [this] (std::int64_t t) { what += "to" + std::to_string (t / 1000000) + " "; }, [this] (double v) { what += "volume" + std::to_string ((int) (v * 100)) + " "; } };
    }
};
} // namespace

TEST ("linux desktop (0045): a message is written byte for byte as the specification has it")
{
    Message m;
    m.serial = 1;
    m.path = "/org/freedesktop/DBus";
    m.interface = "org.freedesktop.DBus";
    m.member = "Hello";
    m.destination = "org.freedesktop.DBus";
    // The first thing every program sends, as libdbus sends it but for the order of the fields.
    const std::string expected (
        "l\1\0\1" "\0\0\0\0" "\1\0\0\0" "\x6d\0\0\0"
        "\1\1o\0" "\x15\0\0\0" "/org/freedesktop/DBus\0" "\0\0"
        "\2\1s\0" "\x14\0\0\0" "org.freedesktop.DBus\0" "\0\0\0"
        "\3\1s\0" "\5\0\0\0" "Hello\0" "\0\0"
        "\6\1s\0" "\x14\0\0\0" "org.freedesktop.DBus\0" "\0\0\0", 16 + 32 + 32 + 16 + 32);
    CHECK (dbus::encode (m) == expected);
    Message back;
    size_t used = 0;
    CHECK (dbus::decode (expected, back, used) == dbus::Read::done);
    CHECK_EQ (used, expected.size());
    CHECK_EQ (back.member, std::string ("Hello"));
    for (size_t n = 0; n < expected.size(); ++n) CHECK (dbus::decode (expected.substr (0, n), back, used) == dbus::Read::more);
}

TEST ("linux desktop (0045): a message read the other way round, as some computers write them")
{
    // A signal of one number, 258, its most significant byte first.
    const std::string big ("B\4\1\1" "\0\0\0\4" "\0\0\0\2" "\0\0\0\x27" "\1\1o\0" "\0\0\0\1" "/\0" "\0\0\0\0\0\0" "\3\1s\0" "\0\0\0\1" "M\0" "\0\0\0\0\0\0" "\x08\1g\0" "\1i\0" "\0" "\0\0\1\2", 60);
    Message m;
    size_t used = 0;
    CHECK (dbus::decode (big, m, used) == dbus::Read::done);
    CHECK (m.at (0, "i") != nullptr && m.at (0, "i")->number == 258);
}

TEST ("linux desktop (0045): every kind of value comes back as it went, and two messages are told apart")
{
    Message m = ask (player, "Everything");
    auto d = Value::dictionary();
    d.put ("names", Value::strings ({ "a", "", "ccc" }));
    d.put ("none", Value::strings ({}));
    d.put ("long", Value::int64 (-5000000000));
    d.put ("half", Value::number64 (0.5));
    d.put ("within", [] { auto w = Value::dictionary(); w.put ("x", Value::boolean (true)); return w; }());
    m.body = { { "y", 200, 0, {}, {} }, d, { "ay", 0, 0, std::string ("\0\1\2", 3), {} }, Value::int32 (-2), { "n", -3, 0, {}, {} }, { "a(ix)", 0, 0, {}, { { "(ix)", 0, 0, {}, { Value::int32 (1), Value::int64 (2) } } } }, Value::string ("end") };
    m.sender.clear();
    const auto one = dbus::encode (m), two = one + one;
    Message back;
    size_t used = 0;
    CHECK (dbus::decode (two, back, used) == dbus::Read::done);
    CHECK_EQ (used, one.size());
    CHECK (back.body == m.body);
    CHECK_EQ (d.get ("long")->number, (std::int64_t) -5000000000);
    CHECK (d.get ("nothing") == nullptr);
}

TEST ("linux desktop (0045): what isn't a message is refused, whatever's wrong with it")
{
    Message m = ask (player, "Seek", { Value::int64 (5), [] { auto d = Value::dictionary(); d.put ("a", Value::strings ({ "b", "c" })); return d; }() });
    const auto good = dbus::encode (m);
    std::mt19937 rng (45);
    int refused = 0;
    for (int k = 0; k < 60000; ++k)
    {
        auto bytes = good;
        for (int n = 1 + (int) (rng() % 4); --n >= 0;) bytes[rng() % bytes.size()] = (char) (rng() % 3 ? rng() % 256 : 255);
        Message back;
        size_t used = 0;
        const auto r = dbus::decode (bytes, back, used);
        if (r == dbus::Read::done) { CHECK (used > 0 && used <= bytes.size()); mpris::answer (back, soWhat(), {}); }
        else ++refused;
    }
    CHECK (refused > 1000);
    Message back;
    size_t used = 0;
    CHECK (dbus::decode ("HTTP/1.1 200 OK", back, used) == dbus::Read::bad);
    auto huge = good;
    huge[6] = '\x7f';
    CHECK (dbus::decode (huge, back, used) == dbus::Read::bad);      // it isn't waited for
}

TEST ("linux desktop (0045): tags that aren't proper text are mended: the bus throws off whoever sends them")
{
    CHECK_EQ (dbus::clean ("Beyonc\xc3\xa9 \xe6\xa1\x9c \xf0\x9f\x8e\xb5"), std::string ("Beyonc\xc3\xa9 \xe6\xa1\x9c \xf0\x9f\x8e\xb5"));
    const std::string mark = "\xEF\xBF\xBD";
    CHECK_EQ (dbus::clean ("Beyonc\xe9"), "Beyonc" + mark);                 // Latin-1
    CHECK_EQ (dbus::clean (std::string ("a\0b", 3)), "a" + mark + "b");
    CHECK_EQ (dbus::clean ("\xc0\xaf"), mark + mark);                       // longer than it need be
    CHECK_EQ (dbus::clean ("\xed\xa0\x80"), mark + mark + mark);            // half of a pair
}

TEST ("linux desktop (0045): where the bus listens, out of its address")
{
    CHECK (dbus::sockets ("unix:path=/run/user/1000/bus") == std::vector<std::string> { "/run/user/1000/bus" });
    CHECK (dbus::sockets ("tcp:host=x,port=1;unix:abstract=/tmp/dbus-a%2cb,guid=00;unix:path=/b") == (std::vector<std::string> { std::string ("\0/tmp/dbus-a,b", 14), "/b" }));
    CHECK (dbus::sockets ("").empty() && dbus::sockets ("unix:path=").empty() && dbus::sockets ("autolaunch:").empty());
}

TEST ("linux desktop (0045): the keys do what they say, and each is answered")
{
    Did did;
    const auto act = did.actions();
    for (auto* k : { "PlayPause", "Play", "Pause", "Stop", "Next", "Previous" })
    {
        const auto r = mpris::answer (ask (player, k), soWhat(), act);
        CHECK (r && r->kind == Message::answer && r->answerTo == 7 && r->destination == ":1.5" && r->body.empty());
    }
    mpris::answer (ask ("org.mpris.MediaPlayer2", "Raise"), soWhat(), act);
    mpris::answer (ask ("org.mpris.MediaPlayer2", "Quit"), soWhat(), act);
    CHECK_EQ (did.what, std::string ("playpause play pause stop next previous raise quit "));
    did.what.clear();
    auto quiet = ask (player, "Next");
    quiet.noAnswer = true;
    CHECK (! mpris::answer (quiet, soWhat(), act));
    CHECK_EQ (did.what, std::string ("next "));
    // What isn't there is refused, and does nothing.
    did.what.clear();
    for (auto& [i, m] : { std::pair { player, "Explode" }, std::pair { "org.mpris.MediaPlayer2", "Next" }, std::pair { player, "OpenUri" } })
        CHECK (mpris::answer (ask (i, m), soWhat(), act)->kind == Message::error);
    auto elsewhere = ask (player, "Next");
    elsewhere.path = "/";
    CHECK (mpris::answer (elsewhere, soWhat(), act)->errorName == "org.freedesktop.DBus.Error.UnknownObject");
    CHECK (did.what.empty());
}

TEST ("linux desktop (0045): moving within a song: on, back, to its start, past its end; never in another song")
{
    Did did;
    const auto act = did.actions();
    auto seek = [&] (std::int64_t by) { mpris::answer (ask (player, "Seek", { Value::int64 (by) }), soWhat(), act); };
    seek (5000000);
    seek (-5000000);
    seek (-90000000);
    seek (500000000);
    seek (INT64_MAX);
    seek (INT64_MIN);
    CHECK_EQ (did.what, std::string ("to65 to55 to0 next next to0 "));
    did.what.clear();
    auto set = [&] (const char* id, std::int64_t to) { mpris::answer (ask (player, "SetPosition", { Value::path (id), Value::int64 (to) }), soWhat(), act); };
    set ("/com/kallumshah/kalibreplayer/track/3", 10000000);
    set ("/com/kallumshah/kalibreplayer/track/2", 20000000);
    set ("/com/kallumshah/kalibreplayer/track/3", 600000000);
    set ("/com/kallumshah/kalibreplayer/track/3", -1);
    CHECK_EQ (did.what, std::string ("to10 "));
    CHECK (mpris::answer (ask (player, "Seek", { Value::string ("far") }), soWhat(), act)->kind == Message::error);
}

TEST ("linux desktop (0045): what's playing, asked for; the volume set, and nothing that can't be")
{
    Did did;
    const auto act = did.actions();
    const auto all = mpris::answer (ask (props, "GetAll", { Value::string (player) }), soWhat(), act);
    const auto& p = all->body.at (0);
    CHECK_EQ (p.get ("PlaybackStatus")->text, std::string ("Playing"));
    CHECK_EQ (p.get ("Position")->number, (std::int64_t) 60000000);
    const auto* meta = p.get ("Metadata");
    CHECK_EQ (meta->get ("xesam:title")->text, std::string ("So What"));
    CHECK_EQ (meta->get ("xesam:artist")->items.size(), (size_t) 2);
    CHECK_EQ (meta->get ("mpris:trackid")->type, std::string ("o"));
    CHECK (meta->get ("mpris:artUrl") == nullptr);                          // what isn't known is left out
    const auto one = mpris::answer (ask (props, "Get", { Value::string ("org.mpris.MediaPlayer2"), Value::string ("DesktopEntry") }), soWhat(), act);
    CHECK_EQ (one->body.at (0).items.at (0).text, std::string ("kalibre-player"));
    auto set = [&] (const char* name, Value v) { return mpris::answer (ask (props, "Set", { Value::string (player), Value::string (name), Value::variant (std::move (v)) }), soWhat(), act); };
    CHECK (set ("Volume", Value::number64 (0.25))->kind == Message::answer);
    CHECK (set ("Volume", Value::number64 (7))->kind == Message::answer);
    CHECK (set ("Volume", Value::string ("loud"))->kind == Message::error);
    CHECK (set ("Metadata", Value::number64 (1))->errorName == "org.freedesktop.DBus.Error.PropertyReadOnly");
    CHECK_EQ (did.what, std::string ("volume25 volume100 "));
    CHECK (mpris::answer (ask (props, "GetAll", { Value::string ("org.example") }), soWhat(), act)->kind == Message::error);
    // Nothing playing, with songs to play: it can be started, and not paused.
    mpris::State idle;
    idle.somethingToPlay = true;
    const auto asked = mpris::answer (ask (props, "GetAll", { Value::string (player) }), idle, act);
    const auto& q = asked->body.at (0);
    CHECK_EQ (q.get ("PlaybackStatus")->text, std::string ("Stopped"));
    CHECK (q.get ("CanPlay")->number == 1 && q.get ("CanPause")->number == 0 && q.get ("Metadata")->items.empty());
}

TEST ("linux desktop (0045): only what's changed is told, and never the position")
{
    const auto a = soWhat();
    auto b = a;
    b.position += 5000000;
    CHECK (! mpris::changed (a, b));
    b.paused = true;
    const auto m = mpris::changed (a, b);
    CHECK (m && m->kind == Message::signal && m->member == "PropertiesChanged" && m->body.size() == 3);
    CHECK_EQ (m->body[1].items.size(), (size_t) 1);
    CHECK_EQ (m->body[1].get ("PlaybackStatus")->text, std::string ("Paused"));
    const auto moved = mpris::seeked (5);
    CHECK_EQ (moved.body.at (0).number, (std::int64_t) 5);
    CHECK_EQ (mpris::fileUrl ("/Music/So What #1/\xc3\xa9.flac"), std::string ("file:///Music/So%20What%20%231/%C3%A9.flac"));
}
