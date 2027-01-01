// The player on a desktop's message bus (0045): against a bus of the tests' own, and, on Linux, a real one.
#include "DesktopBus.h"
#include "AppTestHelpers.h"
#include "TagIO.h"
#include "Check.h"

#if ! JUCE_WINDOWS
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

using namespace kp;

namespace
{
// A bus with one guest: it lets it in, gives it a name, and keeps what it's sent.
struct OwnBus
{
    explicit OwnBus (bool nameTaken = false, bool refuse = false)
    {
        place = "/tmp/kp-bus-" + juce::Uuid().toString().substring (0, 12).toStdString();     // (a socket's path can't be long)
        sockaddr_un a {};
        a.sun_family = AF_UNIX;
        std::memcpy (a.sun_path, place.data(), place.size());
        listening = ::socket (AF_UNIX, SOCK_STREAM, 0);
        CHECK (::bind (listening, (const sockaddr*) &a, sizeof a) == 0 && ::listen (listening, 1) == 0);
        thread = std::thread ([this, nameTaken, refuse] { serve (nameTaken, refuse); });
    }
    ~OwnBus() { stop(); ::close (listening); ::unlink (place.c_str()); }
    void stop() { done = true; if (thread.joinable()) thread.join(); }

    void serve (bool nameTaken, bool refuse)
    {
        int s = -1;
        std::string in;
        bool begun = false;
        while (! done)
        {
            pollfd f { s < 0 ? listening : s, POLLIN, 0 };
            if (::poll (&f, 1, 5) > 0)
            {
                if (s < 0) { s = ::accept (listening, nullptr, nullptr); continue; }
                char b[4096];
                const auto n = ::recv (s, b, sizeof b, 0);
                if (n <= 0) { left = true; break; }
                in.append (b, (size_t) n);
            }
            if (s < 0) continue;
            if (! begun)
            {
                const auto end = in.find ("\r\n");
                if (end == std::string::npos) continue;
                const auto line = in.substr (0, end);
                in.erase (0, end + 2);
                if (line == "BEGIN") begun = true;
                else { hello = line; say (s, refuse ? "REJECTED EXTERNAL\r\n" : "OK 0123456789abcdef0123456789abcdef\r\n"); continue; }
            }
            dbus::Message m;
            size_t used = 0;
            auto r = dbus::Read::more;
            while ((r = dbus::decode (in, m, used)) == dbus::Read::done)
            {
                in.erase (0, used);
                if (m.member == "Hello") answer (s, m, dbus::Value::string (":1.9"));
                if (m.member == "RequestName")
                {
                    { const std::lock_guard<std::mutex> g (lock); names.push_back (m.body[0].text); }
                    answer (s, m, dbus::Value::uint32 (nameTaken && m.body[0].text == mpris::busName ? 3 : 1));
                }
                const std::lock_guard<std::mutex> g (lock);
                got.push_back (m);
            }
            if (r == dbus::Read::bad) broken = true;
            const std::lock_guard<std::mutex> g (lock);
            if (begun && ! toSay.empty()) { say (s, toSay); toSay.clear(); }
        }
        if (s >= 0) ::close (s);
    }
    static void say (int s, const std::string& b) { for (size_t at = 0; at < b.size();) { const auto n = ::write (s, b.data() + at, b.size() - at); if (n <= 0) return; at += (size_t) n; } }
    static void answer (int s, const dbus::Message& to, dbus::Value v)
    {
        dbus::Message r;
        r.kind = dbus::Message::answer;
        r.serial = to.serial;
        r.answerTo = to.serial;
        r.sender = "org.freedesktop.DBus";
        r.body = { std::move (v) };
        say (s, dbus::encode (r));
    }

    // Asked as a desktop would, and what it's answered.
    std::optional<dbus::Message> ask (const char* interface, const char* member, std::vector<dbus::Value> body = {})
    {
        dbus::Message m;
        m.serial = ++serial;
        m.path = mpris::objectPath;
        m.interface = interface;
        m.member = member;
        m.sender = ":1.2";
        m.body = std::move (body);
        { const std::lock_guard<std::mutex> g (lock); toSay += dbus::encode (m); }
        std::optional<dbus::Message> r;
        test::waitFor ([&]
        {
            const std::lock_guard<std::mutex> g (lock);
            for (auto& x : got) if (x.answerTo == m.serial && x.destination == ":1.2") r = x;
            return r.has_value();
        });
        return r;
    }
    std::vector<std::string> asked() { const std::lock_guard<std::mutex> g (lock); return names; }
    dbus::Value property (const char* name)
    {
        const auto r = ask ("org.freedesktop.DBus.Properties", "Get", { dbus::Value::string ("org.mpris.MediaPlayer2.Player"), dbus::Value::string (name) });
        return r && r->at (0, "v") ? r->body[0].items[0] : dbus::Value {};
    }
    int count (const char* member, const char* changed = nullptr)
    {
        const std::lock_guard<std::mutex> g (lock);
        return (int) std::count_if (got.begin(), got.end(), [&] (const dbus::Message& m) { return m.member == member && (! changed || (m.body.size() == 3 && m.body[1].get (changed))); });
    }

    std::string place, hello;
    std::vector<std::string> names;
    std::vector<dbus::Message> got;
    std::mutex lock;
    std::string toSay;
    std::atomic<bool> done { false }, left { false }, broken { false };
    std::uint32_t serial = 0;
    int listening = -1;
    std::thread thread;
};

const char* const playerInterface = "org.mpris.MediaPlayer2.Player";

juce::File folder (const juce::String& name) { return test::scratch().getChildFile ("bus/" + name); }

// Three songs, the first with a cover beside it.
void songs (Controller& c, const juce::String& name)
{
    c.replayGain.mode = rg::Mode::off;
    std::vector<std::string> l;
    for (const char* n : { "One", "Two", "Three" })
    {
        auto f = test::write ("bus/" + name + "-music/" + n + "/" + n + ".flac", test::fmt ("flac"), 48000, 48000 * 30, [] (int ch, int i) { return test::sine (ch, i, 48000.0); });
        l.push_back (f.getFullPathName().toStdString());
        juce::String error;
        CHECK (tagio::write (l.back(), { { "title", { n } }, { "artist", { "Air", "Beth" } }, { "tracknumber", { "2/9" } } }, error));
    }
    juce::Image art (juce::Image::RGB, 900, 300, true);
    juce::FileOutputStream os (juce::File (juce::String (l[0])).getSiblingFile ("cover.png"));
    juce::PNGImageFormat().writeImageToStream (art, os);
    os.flush();
    c.addLocations (0, l);
    test::waitFor ([&] { return c.track (l[2]).length > 0 && c.jobs.running().empty(); });
}
} // namespace

TEST ("linux desktop (0045): the player goes on the bus, the keys work it, and what changes is told")
{
    OwnBus bus;
    Controller c (folder ("keys"), false);
    songs (c, "keys");
    c.player.deviceForTest();
    int raised = 0;
    {
        DesktopPlayer p (c, { "/tmp/there-is-no-bus-here", bus.place }, [&] { ++raised; }, {});
        CHECK (test::waitFor ([&] { return p.ready(); }));
        CHECK (bus.asked() == std::vector<std::string> { mpris::busName });
        CHECK (bus.property ("PlaybackStatus").text == "Stopped");
        CHECK (bus.ask (playerInterface, "PlayPause").has_value());
        CHECK (test::waitFor ([&] { return c.nowPlayingTrack().has_value(); }));
        CHECK (test::waitFor ([&] { return bus.property ("PlaybackStatus").text == "Playing"; }));
        auto meta = bus.property ("Metadata");
        CHECK (meta.get ("xesam:title") && meta.get ("xesam:title")->text == "One");
        CHECK (meta.get ("xesam:artist") && meta.get ("xesam:artist")->items.size() == 2);
        CHECK (meta.get ("xesam:trackNumber") && meta.get ("xesam:trackNumber")->number == 2);
        CHECK (meta.get ("mpris:length") && std::abs (meta.get ("mpris:length")->number - 30000000) < 100000);
        // Its cover, as a file the desktop can read, no larger than it need be.
        CHECK (test::waitFor ([&] { meta = bus.property ("Metadata"); return meta.get ("mpris:artUrl") != nullptr; }));
        const auto art = folder ("keys").getChildFile ("Now Playing").findChildFiles (juce::File::findFiles, false);
        CHECK (art.size() == 1 && juce::ImageFileFormat::loadFrom (art[0]).getWidth() == 600);
        CHECK (meta.get ("mpris:artUrl") && meta.get ("mpris:artUrl")->text == mpris::fileUrl (art[0].getFullPathName().toStdString()));

        bus.ask (playerInterface, "Next");
        CHECK (test::waitFor ([&] { auto t = c.nowPlayingTrack(); return t && t->first ("title") == "Two"; }));
        CHECK (test::waitFor ([&] { meta = bus.property ("Metadata"); return meta.get ("xesam:title") && meta.get ("xesam:title")->text == "Two"; }));
        CHECK (meta.get ("mpris:artUrl") == nullptr);                  // (the last one's isn't left on it)
        bus.ask (playerInterface, "Pause");
        CHECK (c.paused());
        CHECK (test::waitFor ([&] { return bus.property ("PlaybackStatus").text == "Paused"; }));
        CHECK (bus.count ("PropertiesChanged", "PlaybackStatus") >= 2 && bus.count ("PropertiesChanged", "Metadata") >= 2);
        // Moved from the desktop, or here: told either way.
        const int before = bus.count ("Seeked");
        bus.ask (playerInterface, "Seek", { dbus::Value::int64 (10000000) });
        CHECK (test::waitFor ([&] { c.player.renderForTest (std::vector<float> (64).data(), std::vector<float> (64).data(), 0); return c.player.position() > 9.0 && bus.count ("Seeked") > before; }));
        bus.ask ("org.freedesktop.DBus.Properties", "Set", { dbus::Value::string (playerInterface), dbus::Value::string ("Volume"), dbus::Value::variant (dbus::Value::number64 (0.5)) });
        CHECK (std::abs (c.volume() + 30.0) < 0.01);
        c.setVolume (-6.0);
        CHECK (std::abs (bus.property ("Volume").real - 0.9) < 0.001);
        bus.ask (playerInterface, "Stop");
        CHECK (test::waitFor ([&] { return ! c.playing(); }));
        bus.ask ("org.mpris.MediaPlayer2", "Raise");
        CHECK_EQ (raised, 1);
        CHECK (! bus.broken);
    }
    // Gone, and nothing of it left.
    CHECK (test::waitFor ([&] { return bus.left.load(); }));
    CHECK (! folder ("keys").getChildFile ("Now Playing").exists());
}

TEST ("linux desktop (0045): a name that's taken, a bus that says no, one that goes away, and none at all")
{
    Controller c (folder ("trouble"), false);
    {
        OwnBus bus (true);
        DesktopPlayer p (c, { bus.place }, {}, {});
        CHECK (test::waitFor ([&] { return p.ready(); }));
        const auto asked = bus.asked();
        CHECK (asked.size() == 2 && juce::String (asked[1]).startsWith (juce::String (mpris::busName) + ".instance"));
        bus.stop();
        CHECK (test::waitFor ([&] { return ! p.ready(); }));
        c.setVolume (-12.0);                                            // told to nobody, and no harm done
        test::waitFor ([] { return false; }, 600);
    }
    {
        OwnBus bus (false, true);
        DesktopPlayer p (c, { bus.place }, {}, {});
        CHECK (test::waitFor ([&] { return bus.left.load(); }));
        CHECK (! p.ready());
    }
    DesktopPlayer none (c, {}, {}, {});
    DesktopPlayer wrong (c, { "/tmp/there-is-no-bus-here", std::string (300, 'x') }, {}, {});
    test::waitFor ([] { return false; }, 300);
    CHECK (! none.ready() && ! wrong.ready());
}

#if JUCE_LINUX
TEST ("linux desktop (0045): on a real bus, asked and told by the system's own dbus-send")
{
    const auto places = DesktopBus::usualPlaces();
    Controller c (folder ("real"), false);
    songs (c, "real");
    c.player.deviceForTest();
    DesktopPlayer p (c, places, {}, {});
    if (! test::waitFor ([&] { return p.ready(); }, 5000))
    {
        CHECK (juce::SystemStats::getEnvironmentVariable ("KP_NEEDS_BUS", {}).isEmpty());      // GitHub's has one
        std::printf ("  (no message bus here)\n");
        return;
    }
    auto run = [&] (const juce::String& rest)
    {
        juce::ChildProcess d;
        if (! d.start ("dbus-send --session --print-reply --dest=" + juce::String (mpris::busName) + " " + mpris::objectPath + " " + rest)) return juce::String ("dbus-send couldn't be run");
        test::waitFor ([&] { return ! d.isRunning(); }, 15000);
        return d.readAllProcessOutput();
    };
    const auto all = "org.freedesktop.DBus.Properties.GetAll string:" + juce::String (playerInterface);
    CHECK (run (all).contains ("\"Stopped\""));
    run (juce::String (playerInterface) + ".PlayPause");
    CHECK (test::waitFor ([&] { return c.nowPlayingTrack().has_value(); }));
    test::waitFor ([] { return false; }, 500);                          // (the changes told: the bus throws off whoever tells them wrongly)
    const auto said = run (all);
    CHECK (said.contains ("\"Playing\"") && said.contains ("\"One\"") && said.contains ("\"Beth\"") && said.contains ("mpris:trackid"));
    run (juce::String (playerInterface) + ".Next");
    CHECK (test::waitFor ([&] { auto t = c.nowPlayingTrack(); return t && t->first ("title") == "Two"; }));
    run (juce::String (playerInterface) + ".Pause");
    CHECK (c.paused());
    CHECK (run (juce::String (playerInterface) + ".Explode").containsIgnoreCase ("error") && p.ready());
    CHECK (run ("org.freedesktop.DBus.Introspectable.Introspect").contains ("PropertiesChanged"));
}
#endif
#endif
