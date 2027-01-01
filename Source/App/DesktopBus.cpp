#include "DesktopBus.h"
#include "TagIO.h"
#include "TitleFormat.h"

#include <cerrno>
#include <cstddef>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace kp
{
namespace
{
constexpr size_t mostWaiting = 4 << 20;     // bytes; a bus that reads none of it is let go

int join (const std::string& place)
{
    sockaddr_un a {};
    a.sun_family = AF_UNIX;
    if (place.empty() || place.size() >= sizeof a.sun_path) return -1;
    std::memcpy (a.sun_path, place.data(), place.size());
    const int s = ::socket (AF_UNIX, SOCK_STREAM, 0);
    if (s < 0) return -1;
    ::fcntl (s, F_SETFD, FD_CLOEXEC);
    ::fcntl (s, F_SETFL, O_NONBLOCK);
   #ifdef SO_NOSIGPIPE
    const int on = 1;
    ::setsockopt (s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
   #endif
    // An abstract name is as long as it is; a path ends in a nought.
    const auto size = (socklen_t) (offsetof (sockaddr_un, sun_path) + place.size() + (place[0] == '\0' ? 0 : 1));
    if (::connect (s, (const sockaddr*) &a, size) == 0) return s;
    ::close (s);
    return -1;
}

dbus::Message toTheBus (std::uint32_t serial, const char* member, std::vector<dbus::Value> body = {})
{
    dbus::Message m;
    m.serial = serial;
    m.path = "/org/freedesktop/DBus";
    m.interface = m.destination = "org.freedesktop.DBus";
    m.member = member;
    m.body = std::move (body);
    return m;
}
constexpr std::uint32_t hello = 1, askName = 2, askOtherName = 3;
} // namespace

std::vector<std::string> DesktopBus::usualPlaces()
{
    if (const auto given = juce::SystemStats::getEnvironmentVariable ("DBUS_SESSION_BUS_ADDRESS", {}); given.isNotEmpty()) return dbus::sockets (given.toStdString());
    if (const auto run = juce::SystemStats::getEnvironmentVariable ("XDG_RUNTIME_DIR", {}); run.isNotEmpty()) return { run.toStdString() + "/bus" };
    return {};
}

DesktopBus::DesktopBus (std::vector<std::string> p, std::string n, std::function<void (const dbus::Message&)> h)
    : places (std::move (p)), name (std::move (n)), heard (std::move (h))
{
    if (places.empty() || ::pipe (wake) != 0) { closed = true; return; }
    for (int f : wake) { ::fcntl (f, F_SETFL, O_NONBLOCK); ::fcntl (f, F_SETFD, FD_CLOEXEC); }
    thread = std::thread ([this] { run(); });
}

DesktopBus::~DesktopBus()
{
    *alive = false;
    leaving = true;
    nudge();
    if (thread.joinable()) thread.join();
    for (int f : wake) if (f >= 0) ::close (f);
}

void DesktopBus::nudge()
{
    if (wake[1] < 0) return;
    const char c = 0;
    if (::write (wake[1], &c, 1) < 0) {}        // full: it's been nudged enough
}

void DesktopBus::send (dbus::Message m)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (closed) return;
        m.serial = ++serial == 0 ? serial = 101 : serial;
        waiting += dbus::encode (m);
    }
    nudge();
}

void DesktopBus::run()
{
    int s = -1;
    for (auto& p : places) if (s = join (p); s >= 0) break;
    std::string in, out;
    bool let = false;                           // in: it's asked who this is, and said yes
    if (s >= 0)
    {
        // Who this is: the bus checks it against who opened the socket.
        out += '\0';
        out += "AUTH EXTERNAL ";
        for (char c : std::to_string (::getuid())) { out += "0123456789abcdef"[c >> 4]; out += "0123456789abcdef"[c & 15]; }
        out += "\r\n";
    }
    while (s >= 0 && ! leaving)
    {
        if (let)
        {
            const std::lock_guard<std::mutex> g (lock);
            out += waiting;
            waiting.clear();
            if (out.size() > mostWaiting) break;
        }
        pollfd f[2] { { s, (short) (POLLIN | (out.empty() ? 0 : POLLOUT)), 0 }, { wake[0], POLLIN, 0 } };
        if (::poll (f, 2, -1) < 0) { if (errno == EINTR) continue; break; }
        if (f[1].revents) { char c[64]; while (::read (wake[0], c, sizeof c) > 0) {} }
        if (f[0].revents & POLLOUT)
        {
           #ifdef MSG_NOSIGNAL
            const auto n = ::send (s, out.data(), out.size(), MSG_NOSIGNAL);
           #else
            const auto n = ::send (s, out.data(), out.size(), 0);
           #endif
            if (n > 0) out.erase (0, (size_t) n);
            else if (n < 0 && errno != EAGAIN && errno != EINTR) break;
        }
        if (! (f[0].revents & (POLLIN | POLLHUP | POLLERR))) continue;
        char bytes[8192];
        const auto n = ::recv (s, bytes, sizeof bytes, 0);
        if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) break;      // it's gone
        if (n > 0) in.append (bytes, (size_t) n);

        if (! let)
        {
            const auto end = in.find ("\r\n");
            if (end == std::string::npos) { if (in.size() > 4096) break; continue; }
            if (in.rfind ("OK ", 0) != 0) break;
            in.erase (0, end + 2);
            out += "BEGIN\r\n" + dbus::encode (toTheBus (hello, "Hello"))
                 + dbus::encode (toTheBus (askName, "RequestName", { dbus::Value::string (name), dbus::Value::uint32 (4) }));     // 4: no waiting for it
            let = true;
        }
        dbus::Message m;
        size_t used = 0;
        auto r = dbus::Read::more;
        while ((r = dbus::decode (in, m, used)) == dbus::Read::done)
        {
            in.erase (0, used);
            if (m.kind == dbus::Message::answer && (m.answerTo == askName || m.answerTo == askOtherName))
            {
                const auto* got = m.at (0, "u");
                if (got && (got->number == 1 || got->number == 4)) named = true;
                // Another copy of the player has it: one of its own, as MPRIS asks.
                else if (m.answerTo == askName)
                    out += dbus::encode (toTheBus (askOtherName, "RequestName", { dbus::Value::string (name + ".instance" + std::to_string (::getpid())), dbus::Value::uint32 (4) }));
            }
            else if (m.kind == dbus::Message::call)
                juce::MessageManager::callAsync ([this, still = alive, m] { if (*still) heard (m); });
        }
        if (r == dbus::Read::bad) break;
    }
    if (s >= 0) ::close (s);
    named = false;
    const std::lock_guard<std::mutex> g (lock);
    closed = true;
    waiting.clear();
}

//==============================================================================
DesktopPlayer::DesktopPlayer (Controller& x, std::vector<std::string> sockets, std::function<void()> raise, std::function<void()> quit)
    : c (x), covers (x.settings.folder().getChildFile ("Now Playing")),
      bus (std::move (sockets), mpris::busName, [this] (const dbus::Message& m)
      {
          // What's asked about is as it is now.
          update();
          if (auto r = mpris::answer (m, told, actions)) bus.send (std::move (*r));
          update();
      })
{
    actions = { std::move (raise), std::move (quit), [this] { c.next(); }, [this] { c.previous(); }, [this] { c.pause(); }, [this] { c.playPause(); }, [this] { c.stop(); },
                [this] { c.play(); }, [this] (std::int64_t to) { c.seek ((double) to / 1e6); }, [this] (double v) { c.setVolume (v * 60.0 - 60.0); } };   // (as the player's own slider)
    covers.deleteRecursively();
    told = now();
    c.addListener (this);
    startTimerHz (4);
    update();
}

DesktopPlayer::~DesktopPlayer()
{
    *alive = false;
    stopTimer();
    c.removeListener (this);
    reading.removeAllJobs (true, 10000);
    covers.deleteRecursively();
}

mpris::State DesktopPlayer::now()
{
    mpris::State s;
    s.playing = c.playing();
    s.paused = c.paused();
    s.somethingToPlay = ! c.active().items.empty();
    s.volume = juce::jlimit (0.0, 1.0, (c.volume() + 60.0) / 60.0);
    s.track = told.track;
    const auto t = c.nowPlayingTrack();
    if (! t) { s.playing = s.paused = false; return s; }
    s.position = (std::int64_t) (c.player.position() * 1e6);
    s.length = (std::int64_t) (c.player.length() * 1e6);
    s.title = tf::format ("%title%", *t);
    auto all = [&t] (const char* name) { auto it = t->tags.find (name); return it == t->tags.end() ? std::vector<std::string>() : it->second; };
    s.album = t->joined ("album");
    s.artists = all ("artist");
    s.albumArtists = all ("album artist");
    s.genres = all ("genre");
    s.trackNumber = juce::String (t->first ("tracknumber")).getIntValue();
    if (t->location.rfind ('/', 0) == 0) s.url = mpris::fileUrl (t->location);
    return s;
}

void DesktopPlayer::update()
{
    auto s = now();
    const auto t = c.nowPlayingTrack();
    const auto at = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    const bool another = (t ? t->location : std::string()) != location;
    if (another)
    {
        location = t ? t->location : std::string();
        ++s.track;
        findCover();
    }
    else
    {
        s.artUrl = told.artUrl;
        // Moved by whatever means: it isn't where playing on would have brought it.
        const auto expected = told.position + (told.playing && ! told.paused ? (std::int64_t) ((at - heardAt) * 1e6) : 0);
        if (s.playing && std::abs (s.position - expected) > 1500000) bus.send (mpris::seeked (s.position));
    }
    heardAt = at;
    if (auto m = mpris::changed (told, s)) bus.send (std::move (*m));
    told = std::move (s);
}

// Read and written on a thread of its own: a large one takes a while.
void DesktopPlayer::findCover()
{
    const auto before = covers.getChildFile (juce::String (cover) + ".png"), file = covers.getChildFile (juce::String (++cover) + ".png");
    reading.addJob ([this, still = alive, before, file, wanted = location, n = cover]
    {
        before.deleteFile();
        if (wanted.empty()) return;
        auto image = tagio::cover (wanted);
        if (! image.isValid()) return;
        if (const int most = juce::jmax (image.getWidth(), image.getHeight()); most > 600)
            image = image.rescaled (juce::jmax (1, image.getWidth() * 600 / most), juce::jmax (1, image.getHeight() * 600 / most), juce::Graphics::highResamplingQuality);
        file.getParentDirectory().createDirectory();
        juce::FileOutputStream os (file);
        if (! os.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, os)) return;
        os.flush();
        juce::MessageManager::callAsync ([this, still, file, n]
        {
            if (! *still || n != cover) return;
            auto s = told;
            s.artUrl = mpris::fileUrl (file.getFullPathName().toStdString());
            if (auto m = mpris::changed (told, s)) bus.send (std::move (*m));
            told = std::move (s);
        });
    });
}

} // namespace kp
