// What a review of 0.5.0 found (decisions 0035 to 0038): the queue, stopping after a track,
// conversions that share a name, damaged files, tags a format can't hold, and drives that go.
#include "AppTestHelpers.h"
#include "Check.h"
#include "Commands.h"
#include "Controller.h"
#include "Jobs.h"
#include "MainComponent.h"
#include "Sources.h"
#include "TagIO.h"

#include <exception>
#include <thread>

using namespace kp;

namespace
{
std::string at (const juce::File& f) { return f.getFullPathName().toStdString(); }
juce::File place (const juce::String& name) { return test::scratch().getChildFile ("reliable/" + name); }

// Songs of so many seconds, "A", "B"..., each named by its letter.
std::vector<std::string> songs (int count, double seconds)
{
    std::vector<std::string> out;
    for (int k = 0; k < count; ++k)
    {
        const auto name = "reliable/" + juce::String (seconds) + "/" + juce::String::charToString ((juce::juce_wchar) ('A' + k)) + ".wav";
        auto f = test::scratch().getChildFile (name);
        if (! f.existsAsFile()) f = test::write (name, test::fmt ("wav"), 48000, (int) (seconds * 48000), [] (int c, int i) { return test::sine (c, i, 48000.0); });
        out.push_back (at (f));
    }
    return out;
}

// Plays as an output device would, only sooner, writing down each song as it's heard: "ABC".
struct Listening
{
    explicit Listening (Controller& x) : c (x) { c.player.deviceForTest(); }
    Controller& c;
    juce::String heard;
    std::vector<float> l = std::vector<float> (512), r = std::vector<float> (512);

    void note()
    {
        auto t = c.nowPlayingTrack();
        if (! t) return;
        const auto name = juce::File (juce::String::fromUTF8 (t->location.c_str())).getFileNameWithoutExtension();
        if (! heard.endsWith (name)) heard += name;
    }
    // Given up on when no sound comes for so long, not when it takes long: GitHub's Macs play these slower than they'd be heard.
    bool until (std::function<bool()> done, int ms = 20000)
    {
        const auto start = juce::Time::getMillisecondCounter();
        auto last = start;
        while (! done())
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (now - last > (juce::uint32) ms || now - start > 180000) return false;
            if (c.player.bufferedFrames() > 0) last = now;
            c.player.renderForTest (l.data(), r.data(), 512);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (2);
            note();
        }
        return true;
    }
    // Heard as far as this in the song playing; then everything settles, with nothing more heard.
    bool to (const char* song, double seconds)
    {
        const bool there = until ([&] { return heard.endsWith (song) && c.player.position() >= seconds; });
        settle();
        return there;
    }
    // (Rendering nothing still empties the buffer when it's asked, as a device would.)
    void settle() { test::waitFor ([this] { c.player.renderForTest (l.data(), r.data(), 0); return false; }, 150); note(); }
    bool toTheEnd() { return until ([&] { return ! c.playing(); }); }
};

struct ThePlayer
{
    explicit ThePlayer (const juce::String& name, int count, double seconds = 2.5) : c (place (name), false), main (c), ear (c)
    {
        c.replayGain.mode = rg::Mode::off;
        c.addLocations (0, songs (count, seconds));
    }
    Controller c;
    MainComponent main;
    Listening ear;
    void press (int command) { main.commands.invokeDirectly (command, false); }
};
} // namespace

//==============================================================================
TEST ("queue (0035): three songs queued while one plays are all heard, in turn, then the playlist goes on")
{
    ThePlayer p ("queue-three", 8);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.selected = { 3, 4, 5 };
    p.press (cmd::queueSelected);
    CHECK_EQ (p.c.upNext.size(), (size_t) 3);     // numbered 1 to 3 in the playlist until they're heard
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("ADEFGH"));
    CHECK (p.c.upNext.empty());
}

TEST ("queue (0035): ten queued are all heard; Next goes to the queued song")
{
    ThePlayer p ("queue-ten", 12, 1.0);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.05));
    p.c.selected = { 11, 10, 9, 8, 7, 6, 5, 4, 3, 2 };
    p.press (cmd::queueSelected);
    p.c.next();
    CHECK (p.ear.until ([&] { return p.ear.heard == "AL"; }));
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 11; }));
    CHECK_EQ (p.ear.heard, juce::String ("ALKJIHGFEDC"));
}

TEST ("queue (0035): a queued song is followed when the playlist is put in another order, or it's taken out of it")
{
    ThePlayer p ("queue-moved", 6);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.selected = { 2, 3 };
    p.press (cmd::queueSelected);
    p.c.moveItems (0, { 5 }, 1);   // A F B C D E
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("ACDE"));

    // Taken out of the playlist (as a search in the library does), it's still heard; the playlist's own next follows the list as it is now.
    p.ear.heard = {};
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.moveItems (0, { 5 }, 1);   // A E F B C D
    CHECK (p.ear.until ([&] { return p.ear.heard == "AE"; }));
    CHECK (p.ear.to ("E", 0.5));
    p.c.selected = { 5 };
    p.press (cmd::queueSelected);
    p.c.removeItems (0, { 5 });
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 3; }));
    CHECK_EQ (p.ear.heard, juce::String ("AED"));
}

TEST ("queue (0035): a playlist changed a hundred times as a song plays (a library being scanned) still goes on after it")
{
    ThePlayer p ("queue-many", 4);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.addToQueue (0, 2);
    for (int k = 0; k < 100; ++k) p.c.moveItems (0, { 3 }, k % 2 == 0 ? 1 : 4);
    CHECK (p.ear.toTheEnd());
    CHECK (p.ear.heard.startsWith ("AC"));
    CHECK_EQ (p.c.playingIndex(), -1);
}

TEST ("queue (0035): taking a playlist away takes only what was queued from it")
{
    ThePlayer p ("queue-list-gone", 4);
    const int other = p.c.newPlaylist ("Other"), third = p.c.newPlaylist ("Third");
    p.c.addLocations (other, songs (2, 2.5));
    p.c.addLocations (third, songs (4, 2.5));
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.addToQueue (other, 1);
    p.c.addToQueue (third, 3);
    p.c.addToQueue (third, 99);    // no such place
    p.c.removePlaylist (other);
    CHECK_EQ (p.c.upNext.size(), (size_t) 1);
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 2; }));
    CHECK_EQ (p.ear.heard, juce::String ("AD"));
    CHECK_EQ (p.c.playingPlaylist(), 1);
}

TEST ("queue (0035): a song queued in the playlist's last moments is still heard")
{
    ThePlayer p ("queue-last", 3);
    p.c.playItem (0, 2);
    CHECK (p.ear.to ("C", 2.2));
    p.c.selected = { 0 };
    p.press (cmd::queueSelected);
    CHECK (p.ear.until ([&] { return p.ear.heard == "CA"; }));
}

TEST ("queue (0035): changing the order, or going back in the song, loses nothing queued")
{
    ThePlayer p ("queue-order", 5);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.c.selected = { 3, 2 };
    p.press (cmd::queueSelected);
    p.c.setOrder (Order::repeatPlaylist);
    CHECK (p.ear.to ("A", 2.2));    // the next is already being read
    p.c.seek (0.2);
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 4; }));
    CHECK_EQ (p.ear.heard, juce::String ("ADCD"));
}

//==============================================================================
TEST ("stopping (0035): Stop After This Track, chosen as a song plays, stops after that song, once")
{
    ThePlayer p ("stop-after", 4);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    p.press (cmd::stopAfterCurrent);
    CHECK (p.c.stopAfterCurrent);
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("A"));
    CHECK (! p.c.stopAfterCurrent);
    // Changed the mind: it goes on.
    p.ear.heard = {};
    p.c.playItem (0, 2);
    CHECK (p.ear.to ("C", 0.5));
    p.press (cmd::stopAfterCurrent);
    p.press (cmd::stopAfterCurrent);
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("CD"));
}

TEST ("stopping (0035): Stop After This Track in a song's last moments, when the next is already being read")
{
    for (const float crossfade : { 0.0f, 1.0f })
    {
        ThePlayer p ("stop-late-" + juce::String (crossfade), 4);
        p.c.setCrossfade (crossfade);
        p.c.playItem (0, 0);
        CHECK (p.ear.to ("A", crossfade > 0 ? 1.2 : 2.1));
        CHECK_EQ (p.ear.heard, juce::String ("A"));
        p.press (cmd::stopAfterCurrent);
        CHECK (p.ear.toTheEnd());
        CHECK_EQ (p.ear.heard, juce::String ("A"));
    }
}

//==============================================================================
namespace
{
// A file's bytes, the last of them given only once everyone has got that far.
struct Together : public juce::InputStream
{
    Together (const juce::File& f, std::atomic<int>& n, int all) : waiting (n), wanted (all) { f.loadFileAsData (data); in = std::make_unique<juce::MemoryInputStream> (data, false); }
    juce::int64 getTotalLength() override { return (juce::int64) data.getSize(); }
    bool isExhausted() override { return in->isExhausted(); }
    int read (void* to, int n) override
    {
        if (! here && in->getPosition() + n >= getTotalLength())
        {
            here = true;
            ++waiting;
            for (int k = 0; k < 3000 && waiting.load() < wanted; ++k) juce::Thread::sleep (1);
        }
        return in->read (to, n);
    }
    juce::int64 getPosition() override { return in->getPosition(); }
    bool setPosition (juce::int64 p) override { return in->setPosition (p); }
    juce::MemoryBlock data;
    std::unique_ptr<juce::MemoryInputStream> in;
    std::atomic<int>& waiting;
    int wanted;
    bool here = false;
};
double lengthOf (const juce::File& f) { Track t; juce::String e; return tagio::read (at (f), t, e) ? t.length : -1.0; }
int filesIn (const juce::File& f) { return f.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*"); }
} // namespace

TEST ("converting (0036): two songs of one name at the same moment: what's said to be made is there, whole")
{
    ConvertOptions o;
    o.encode = test::fmt ("wav");
    o.folder = place ("same-name");
    o.pattern = "%title%";
    std::atomic<int> waiting { 0 };
    bool made[2] {};
    const std::string from[2] { songs (2, 2.0)[0], songs (2, 5.0)[1] };
    std::thread both[2];
    for (int k = 0; k < 2; ++k)
        both[k] = std::thread ([&, k]
        {
            const auto src = juce::File (juce::String (from[k]));
            Track t;
            t.location = at (src);
            t.tags["title"] = { "Intro" };
            juce::File out;
            juce::String e;
            made[k] = convert (std::make_unique<Together> (src, waiting, 2), t, o, out, e);
            if (! made[k]) CHECK (e.contains ("already exists"));
        });
    for (auto& t : both) t.join();
    CHECK_EQ ((int) made[0] + (int) made[1], 1);
    CHECK_EQ (filesIn (o.folder), 1);
    CHECK (std::abs (lengthOf (o.folder.getChildFile ("Intro.wav")) - (made[0] ? 2.0 : 5.0)) < 0.01);
}

TEST ("converting (0036): a song is never converted over itself, even with Replace Files Already There")
{
    const auto src = place ("over").getChildFile ("Song.wav");
    src.getParentDirectory().createDirectory();
    CHECK (juce::File (juce::String (songs (1, 1.0)[0])).copyFileTo (src));
    const auto bytes = [&src] { juce::MemoryBlock m; src.loadFileAsData (m); return m; };
    const auto before = bytes();
    Track t;
    t.location = at (src);
    t.tags["title"] = { "Song" };
    ConvertOptions o;
    o.encode = test::fmt ("wav", 24);
    o.folder = src.getParentDirectory();
    o.pattern = "%title%";
    o.overwrite = true;
    juce::File out;
    juce::String e;
    CHECK (! convert (t, o, out, e));
    CHECK (e.isNotEmpty());
    CHECK (before == bytes());
    CHECK_EQ (filesIn (o.folder), 1);
   #if ! JUCE_WINDOWS
    // By another way to the same folder.
    const auto link = place ("over-link");
    CHECK (o.folder.createSymbolicLink (link, true));
    o.folder = link;
    CHECK (! convert (t, o, out, e));
    CHECK (before == bytes());
   #endif
}

TEST ("converting (0036): songs that would share a name are each given their own before any is begun, and originals are kept")
{
    ConvertOptions o;
    o.encode = test::fmt ("wav");
    o.folder = place ("planned");
    o.pattern = "%title%";
    std::vector<Track> tracks;
    for (auto* title : { "Intro", "INTRO", "Intro (2)", "Outro", "Caf\xc3\xa9", "Cafe\xcc\x81" })
    {
        Track t;
        t.location = songs (1, 1.0)[0];
        t.tags["title"] = { title };
        tracks.push_back (t);
    }
    auto plan = planConversion (tracks, o);
    juce::StringArray names;
    for (auto& f : plan.targets) names.add (f.getFileNameWithoutExtension());
    CHECK_EQ (names[0], juce::String ("Intro"));
    CHECK_EQ (names[1], juce::String ("INTRO (3)"));    // not (2): that's another's own
    CHECK_EQ (names[2], juce::String ("Intro (2)"));
   #if JUCE_MAC
    CHECK (names[5].endsWith (" (2)"));     // one name to a Mac's disk, two to the others'
    CHECK_EQ (plan.numbered, 2);
   #else
    CHECK_EQ (plan.numbered, 1);
   #endif
    CHECK (std::count (plan.overOriginal.begin(), plan.overOriginal.end(), true) == 0);
    // All made, whole, every one.
    Jobs jobs;
    bool finished = false;
    std::atomic<int> made { 0 };
    jobs.run ("Converting", (int) tracks.size(), [&] (int i, Job&)
    {
        auto mine = o;
        mine.target = plan.targets[(size_t) i];
        juce::File out;
        juce::String e;
        if (convert (tracks[(size_t) i], mine, out, e) && out == mine.target) ++made;
        else check::fail (__FILE__, __LINE__, mine.target.getFileName().toStdString() + ": " + e.toStdString());
    }, [&] (Job&) { finished = true; });
    CHECK (test::waitFor ([&] { return finished; }));
    CHECK_EQ (made.load(), 6);
    CHECK_EQ (filesIn (o.folder), 6);
    // Named as another of the songs being converted, beside it: said before it starts.
    tracks[0].tags["title"] = { "A" };
    o.folder = juce::File (juce::String (tracks[0].location)).getParentDirectory();
    plan = planConversion (tracks, o);
    CHECK (plan.overOriginal[0] && ! plan.overOriginal[1]);
}

TEST ("converting (0036): Replace Files Already There replaces it whole, and one that fails leaves what was there")
{
    ConvertOptions o;
    o.encode = test::fmt ("wav");
    o.folder = place ("replaced");
    o.pattern = "Song";
    Track one, two, none;
    one.location = songs (1, 1.0)[0];
    two.location = songs (1, 2.0)[0];
    none.location = at (place ("not-there.wav"));
    juce::File out;
    juce::String e;
    CHECK (convert (one, o, out, e));
    CHECK (! convert (two, o, out, e));
    o.overwrite = true;
    CHECK (! convert (none, o, out, e));
    CHECK (std::abs (lengthOf (out) - 1.0) < 0.01);
    CHECK (convert (two, o, out, e));
    CHECK (std::abs (lengthOf (out) - 2.0) < 0.01);
    CHECK_EQ (filesIn (o.folder), 1);
}

//==============================================================================
TEST ("tags (0038): a field the format can't hold is said, and the rest are written")
{
    auto f = test::write ("reliable/tags/odd.flac", test::fmt ("flac"), 44100, 4410, [] (int c, int i) { return test::sine (c, i); });
    const Tags odd { { "title", { "Song" } }, { "caf\xc3\xa9", { "x" } } };   // FLAC's names of fields are plain letters
    tagio::Report report;
    CHECK (report.write (at (f), odd));
    CHECK_EQ (report.written, 1);
    CHECK_EQ (report.partly.size(), 1);
    CHECK (report.troubled());
    const auto m = report.message ("Tags written to");
    CHECK (m.startsWith ("Tags written to 1 file. ") && m.contains ("odd.flac") && m.containsIgnoreCase ("caf"));
    Track t;
    juce::String e;
    CHECK (tagio::read (at (f), t, e));
    CHECK_EQ (t.first ("title"), std::string ("Song"));
    // Plain fields: nothing to say. A file that isn't there: not counted.
    tagio::Report plain;
    CHECK (plain.write (at (f), { { "title", { "Song" } } }));
    CHECK (! plain.troubled());
    CHECK_EQ (plain.message ("Tags written to"), juce::String ("Tags written to 1 file."));
    for (int k = 0; k < 5; ++k) CHECK (! plain.write (at (place ("no" + juce::String (k) + ".flac")), odd));
    CHECK_EQ (plain.written, 1);
    CHECK (plain.message ("Tags written to").contains ("and 2 more"));
    // Converting says it too.
    Track from;
    from.location = songs (1, 1.0)[0];
    from.tags = odd;
    ConvertOptions o;
    o.encode = test::fmt ("flac");
    o.folder = place ("tags-lost");
    o.pattern = "%title%";
    juce::File out;
    juce::StringArray lost;
    CHECK (convert (from, o, out, e, nullptr, &lost));
    CHECK_EQ (lost.size(), 1);
}

//==============================================================================
namespace
{
// What a playlist file damaged in some way leaves: the names of the playlists, after a start and a quit.
juce::String namesAfter (const juce::File& dir, const juce::String& file, const juce::String& damaged, juce::String& said)
{
    CHECK (dir.getChildFile (file).replaceWithText (damaged));
    try
    {
        { Controller c (dir, false); said = c.messageText; c.saveAll(); }
        Controller again (dir, false);
        juce::StringArray names;
        for (auto& l : again.playlists.lists) names.add (juce::String (l.name) + " " + juce::String ((int) l.items.size()));
        return names.joinIntoString (", ") + "; " + juce::String ((int) again.library.folders.size()) + " folders, " + juce::String ((int) again.library.size()) + " tracks";
    }
    catch (const std::exception& e) { return juce::String ("the player ended: ") + e.what(); }
}
} // namespace

TEST ("damaged files (0037): the playlists and the library come back from the last good copy, and it's said")
{
    const auto dir = place ("damaged");
    const auto music = place ("damaged-music");
    music.createDirectory();
    CHECK (juce::File (juce::String (songs (1, 1.0)[0])).copyFileTo (music.getChildFile ("A.wav")));
    {
        Controller c (dir, false);
        c.newPlaylist ("Mornings");
        c.addLocations (1, songs (3, 1.0));
        c.addFolder (music);
        CHECK (test::waitFor ([&] { return c.library.size() == 1 && ! c.scanning(); }));
    }
    { Controller c (dir, false); CHECK (c.messageText.isEmpty()); }
    const juce::String whole ("Default 0, Mornings 3; 1 folders, 1 tracks");
    for (const juce::String file : { "Playlists.json", "Library.json" })
    {
        const auto good = dir.getChildFile (file).loadFileAsString();
        const juce::String damaged[] = { good.substring (0, good.length() / 2), "", "[1, 2]", "\0\0\0",
                                         good.replace ("\"Mornings\"", "5").replace ("\"len\":1.0", "\"len\":\"x\"") };
        for (auto& d : damaged)
        {
            juce::String said;
            CHECK_EQ (namesAfter (dir, file, d, said), whole);
            CHECK (said.contains (file) && said.contains ("damaged"));
        }
    }
    // Nothing damaged is thrown away; a copy a day is kept.
    const auto backups = dir.getChildFile ("Backups");
    CHECK_EQ (backups.getNumberOfChildFiles (juce::File::findFiles, "* damaged *"), 10);
    CHECK_EQ (backups.getNumberOfChildFiles (juce::File::findFiles, "Playlists 2*-*-*.json"), 1);
    // The file gone altogether.
    CHECK (dir.getChildFile ("Playlists.json").deleteFile());
    { Controller c (dir, false); CHECK_EQ (c.playlists.lists.size(), (size_t) 2); CHECK (c.messageText.contains ("missing")); }
    // With no copy that's whole, what can be read is kept.
    CHECK (backups.deleteRecursively());
    juce::String said;
    CHECK_EQ (namesAfter (dir, "Playlists.json", dir.getChildFile ("Playlists.json").loadFileAsString().replace ("\"Default\"", "5"), said),
              juce::String ("Playlist 0, Mornings 3; 1 folders, 1 tracks"));
    CHECK (said.contains ("left out"));
}

TEST ("damaged files (0037): seven days of copies are kept, the save before the last, and the settings themselves come back")
{
    const auto dir = place ("copies");
    const auto backups = dir.getChildFile ("Backups");
    backups.createDirectory();
    for (int k = 10; k < 20; ++k) backups.getChildFile ("Playlists 2020-01-" + juce::String (k) + ".json").replaceWithText ("{}");
    {
        Controller c (dir, false);
        c.setCrossfade (7.0);
        c.newPlaylist ("First");
        c.saveAll();
        c.newPlaylist ("Second");
        c.saveAll();
        c.saveAll();   // nothing new: the copy before stays as it is
    }
    const auto before = backups.getChildFile ("Playlists previous.json").loadFileAsString();
    CHECK (before.contains ("First") && ! before.contains ("Second"));
    CHECK_EQ (backups.getNumberOfChildFiles (juce::File::findFiles, "Playlists 2*-*-*.json"), 7);
    CHECK (! backups.getChildFile ("Playlists 2020-01-13.json").exists() && backups.getChildFile ("Playlists 2020-01-14.json").exists());
    { Controller c (dir, false); }   // the settings copied as they're read
    CHECK (dir.getChildFile ("Settings.xml").replaceWithText ("<PROPERTIES><VAL"));
    Controller c (dir, false);
    CHECK_EQ (c.player.crossfadeSeconds.load(), 7.0f);
    CHECK (c.messageText.contains ("Settings.xml"));
}

//==============================================================================
TEST ("playback (0038): a song whose file is cut short as it plays is said to have stopped, and the next follows")
{
    ThePlayer p ("cut-short", 0);
    const auto f = place ("cut/A.wav");
    f.getParentDirectory().createDirectory();
    CHECK (juce::File (juce::String (songs (1, 5.0)[0])).copyFileTo (f));
    p.c.addLocations (0, { at (f), songs (2, 2.5)[1] });
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.5));
    { juce::FileOutputStream o (f); o.setPosition (48000 * 4 * 2); o.truncate(); }
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("AB"));
    CHECK (p.c.messageText.contains ("A.wav") && p.c.messageText.contains ("before its end"));
}

TEST ("playback (0038): a place that can't be gone to is said, and the song goes on from where it was")
{
    // A stream that can only be read on.
    struct Forward : public juce::InputStream
    {
        Forward (const juce::File& f, std::atomic<bool>& s) : in (f), stuck (s) {}
        juce::int64 getTotalLength() override { return in.getTotalLength(); }
        bool isExhausted() override { return in.isExhausted(); }
        int read (void* to, int n) override { return in.read (to, n); }
        juce::int64 getPosition() override { return in.getPosition(); }
        bool setPosition (juce::int64 p) override { return ! stuck && in.setPosition (p); }
        juce::FileInputStream in;
        std::atomic<bool>& stuck;
    };
    static std::atomic<bool> stuck { false };
    {
        ThePlayer p ("cant-seek", 0);
        p.c.addLocations (0, songs (2, 5.0));
        sources::openForTest = [] (const std::string& l) { return std::make_unique<Forward> (juce::File (juce::String (l)), stuck); };
        p.c.playItem (0, 0);
        CHECK (p.ear.to ("A", 3.0));
        stuck = true;
        const auto was = p.c.player.position();
        p.c.seek (0.5);   // (forward, the decoder can read its way there)
        p.ear.settle();
        CHECK (p.c.messageText.contains ("A.wav"));
        CHECK (std::abs (p.c.player.position() - was) < 0.1);
        stuck = false;
        p.c.seek (4.0);
        CHECK (p.ear.until ([&] { return p.c.player.position() >= 4.0; }, 3000));
        CHECK (p.ear.toTheEnd());
        CHECK_EQ (p.ear.heard, juce::String ("AB"));
    }
    sources::openForTest = nullptr;
}

TEST ("playback (0038): a list that repeats with none of it there stops, and says why")
{
    ThePlayer p ("all-gone", 1);
    std::vector<std::string> gone;
    for (int k = 0; k < 5; ++k) gone.push_back (at (place ("gone/" + juce::String (k) + ".wav")));
    p.c.addLocations (0, gone);
    p.c.removeItems (0, { 0 });
    p.c.addLocations (0, songs (1, 1.0), 0);
    p.c.setOrder (Order::repeatPlaylist);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.02));
    p.c.removeItems (0, { 0 });
    CHECK (p.ear.toTheEnd());
    if (! (p.c.messageText.contains ("0.wav") && p.c.messageText.contains ("in a row"))) check::fail (__FILE__, __LINE__, "said: " + p.c.messageText.toStdString());
}

TEST ("playback (0038): a song damaged in the middle plays on past the damage, to its end")
{
    for (auto* id : { "flac", "mp3", "aac", "opus" })
    {
        const auto f = test::write (juce::String ("reliable/damaged-sound/") + id + "." + encodeFormat (id)->extension, test::fmt (id), 48000, 48000 * 6,
                                    [] (int c, int i) { return test::sine (c, i, 48000.0); });
        juce::MemoryBlock data;
        f.loadFileAsData (data);
        juce::Random r (5);
        for (size_t k = data.getSize() / 2; k < data.getSize() / 2 + 3000; ++k) data[k] = (char) r.nextInt (256);
        CHECK (f.replaceWithData (data.getData(), data.getSize()));
        juce::String e;
        auto in = sources::open (at (f), e);
        auto d = Decoder::open (std::move (in), f.getFileName(), e);
        CHECK (d != nullptr);
        if (! d) continue;
        std::vector<float> x (8192);
        int total = 0;
        for (int got; (got = d->read (x.data(), 4096)) > 0;) total += got;
        if (total < 48000 * 5) check::fail (__FILE__, __LINE__, std::string (id) + ": " + std::to_string (total / 48000.0) + " of 6 seconds");
    }
}
