// What a review of 0.5.0 found (decisions 0035 to 0038): the queue, stopping after a track,
// conversions that share a name, damaged files, tags a format can't hold, and drives that go.
#include "AppTestHelpers.h"
#include "Check.h"
#include "Commands.h"
#include "Controller.h"
#include "HistoryView.h"
#include "Jobs.h"
#include "MainComponent.h"
#include "QueueView.h"
#include "Sources.h"
#include "TagIO.h"

#include <exception>
#include <set>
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
namespace
{
// The queue's songs by their letters, in order: "CDE".
juce::String queued (Controller& c)
{
    juce::String s;
    for (auto& q : c.upNext) s += juce::File (juce::String::fromUTF8 (q.location.c_str())).getFileNameWithoutExtension();
    return s;
}
juce::DragAndDropTarget::SourceDetails dragged (const juce::String& what, juce::Component& to, int row)
{
    auto& list = dynamic_cast<QueueView&> (to).listForTests();
    return { what, &to, { 20, list.getY() + row * list.getRowHeight() + 2 } };
}
} // namespace

TEST ("queue panel (0039): put in another order, taken out of, added to in the middle and cleared, it's heard as it's shown")
{
    ThePlayer p ("panel-order", 8, 1.5);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.2));
    p.c.addToQueue (0, { 2, 3, 4, 5 });
    CHECK_EQ (queued (p.c), juce::String ("CDEF"));
    p.c.moveInQueue ({ p.c.upNext[2].id, p.c.upNext[3].id }, 0);
    CHECK_EQ (queued (p.c), juce::String ("EFCD"));
    p.c.moveInQueue ({ p.c.upNext[0].id }, 3);              // before the one at 3
    CHECK_EQ (queued (p.c), juce::String ("FCED"));
    p.c.removeFromQueue ({ p.c.upNext[1].id });
    p.c.addToQueue (0, { 6 }, 1);
    CHECK_EQ (queued (p.c), juce::String ("FGED"));
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 3; }));
    CHECK_EQ (p.ear.heard, juce::String ("AFG"));
    p.c.clearQueue();
    CHECK (p.c.upNext.empty());
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("AFGH"));          // the playlist goes on after the one heard
}

TEST ("queue panel (0039): changed in a song's last moments, when the queued one is already being read, it's still heard as it's shown")
{
    for (int what = 0; what < 3; ++what)
    {
        ThePlayer p ("panel-late-" + juce::String (what), 5);
        p.c.playItem (0, 0);
        CHECK (p.ear.to ("A", 0.5));
        p.c.addToQueue (0, { 2, 3 });
        CHECK (p.ear.to ("A", 2.2));
        if (what == 0) p.c.moveInQueue ({ p.c.upNext[1].id }, 0);
        if (what == 1) p.c.removeFromQueue ({ p.c.upNext[0].id });
        if (what == 2) p.c.clearQueue();
        p.ear.settle();
        // The song heard goes on from where it was (a slow machine may still be opening it again).
        CHECK (test::waitFor ([&] { p.c.player.renderForTest (p.ear.l.data(), p.ear.r.data(), 0); return std::abs (p.c.player.position() - 2.2) < 0.1; }));
        CHECK (p.ear.toTheEnd());
        CHECK_EQ (p.ear.heard, juce::String (what == 0 ? "ADCDE" : what == 1 ? "ADE" : "ABCDE"));
    }
}

TEST ("queue panel (0039): Play Now plays that one, and the rest wait on")
{
    ThePlayer p ("panel-now", 6, 1.0);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.05));
    p.c.addToQueue (0, { 1, 2, 3 });
    p.c.playQueued (p.c.upNext[1].id);
    CHECK (p.ear.until ([&] { return p.ear.heard.length() >= 4; }));
    CHECK_EQ (p.ear.heard, juce::String ("ACBD"));
}

TEST ("queue panel (0039): View > Queue shows it beside the playlist and takes it out; tracks are dropped in, moved and deleted")
{
    ThePlayer p ("panel-view", 6);
    p.main.setSize (1280, 800);
    auto first = p.main.layoutView().current();
    layout::tidy (first);
    const auto before = layout::toJson (first);
    p.press (cmd::showQueue);
    auto* view = dynamic_cast<QueueView*> (p.main.layoutView().find ("queue"));
    CHECK (view != nullptr);
    if (! view) return;
    CHECK (view->getWidth() > 150 && view->getHeight() > 200);
    auto& list = view->listForTests();

    p.c.setSelection ({ 1, 2, 3 });
    CHECK (view->isInterestedInDragSource (dragged (playlistRows, *view, 0)));
    view->itemDropped (dragged (playlistRows, *view, 0));
    CHECK_EQ (queued (p.c), juce::String ("BCD"));
    p.c.setSelection ({ 5 });
    view->itemDropped (dragged (playlistRows, *view, 1));
    CHECK_EQ (queued (p.c), juce::String ("BFCD"));

    // The last dragged to the top; it stays chosen where it's gone.
    list.selectRow (3);
    view->itemDropped (dragged ("kalibre-player-queue", *view, 0));
    CHECK_EQ (queued (p.c), juce::String ("DBFC"));
    CHECK_EQ (list.getSelectedRow(), 0);
    CHECK (list.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    CHECK_EQ (queued (p.c), juce::String ("BFC"));
    CHECK_EQ ((int) p.c.active().items.size(), 6);
    // With nothing chosen in it, Delete isn't the playlist's either.
    list.deselectAllRows();
    CHECK (view->keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    CHECK_EQ (queued (p.c), juce::String ("BFC"));

    p.press (cmd::showQueue);
    CHECK (p.main.layoutView().find ("queue") == nullptr);
    CHECK_EQ (layout::toJson (p.main.layoutView().current()), before);
    CHECK_EQ (queued (p.c), juce::String ("BFC"));          // out of sight, still queued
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

//==============================================================================
namespace
{
// The history's songs, the oldest first: "ABB".
juce::String played (Controller& c)
{
    juce::String out;
    for (auto& h : c.plays.history()) out << juce::File (juce::String::fromUTF8 (h.location.c_str())).getFileNameWithoutExtension();
    return out;
}
int countOf (Controller& c, int item) { return c.track (c.playlists.lists[0].items[(size_t) item]).plays; }
} // namespace

TEST ("plays (0040): a song counts once half of it's been heard; skipping, moving on in it and pausing don't count it")
{
    ThePlayer p ("plays-half", 4);
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("A", 0.6));           // too little of it
    p.c.next();
    CHECK (p.ear.to ("B", 0.3));
    p.c.seek (2.0);                        // near the end, most of it passed over
    CHECK (p.ear.until ([&] { return p.ear.heard.endsWith ("C"); }));
    CHECK_EQ (played (p.c), juce::String());
    CHECK (p.ear.to ("C", 0.5));
    p.c.pause();
    for (int k = 0; k < 200; ++k) p.c.player.renderForTest (p.ear.l.data(), p.ear.r.data(), 512);   // two seconds of nothing
    p.ear.settle();
    CHECK_EQ (played (p.c), juce::String());
    p.c.play();
    CHECK (p.ear.to ("C", 1.7));
    CHECK_EQ (played (p.c), juce::String ("C"));
    p.c.seek (0.0);                        // the same play, however much of it's heard again
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (played (p.c), juce::String ("CD"));
    CHECK_EQ (countOf (p.c, 2), 1);
    CHECK_EQ (countOf (p.c, 0), 0);
}

TEST ("plays (0040): a repeated song counts each time; the counts are kept, through a restart, a new tag and a new name")
{
    const auto dir = place ("plays-kept");
    const auto song = place ("plays-kept-music").getChildFile ("Song.flac");
    song.getParentDirectory().createDirectory();
    CHECK (test::write ("reliable/plays-kept-music/Song.flac", test::fmt ("flac"), 48000, 48000, [] (int c, int i) { return test::sine (c, i, 48000.0); }).existsAsFile());
    const auto renamed = song.getSiblingFile ("Renamed.flac");
    {
        Controller c (dir, false);
        c.replayGain.mode = rg::Mode::off;
        c.addFolder (song.getParentDirectory());
        CHECK (test::waitFor ([&] { return c.library.size() == 1 && ! c.scanning(); }));
        c.addLocations (0, { at (song) });
        c.setOrder (Order::repeatTrack);
        Listening ear (c);
        c.playItem (0, 0);
        CHECK (ear.until ([&] { return c.plays.of (at (song)).count >= 3; }));
        c.stop();
        CHECK (c.writeTags (at (song), { { "title", { "Another Title" } } }));
        CHECK (c.library.find (at (song))->plays >= 3);
    }
    Controller c (dir, false);
    CHECK (c.messageText.isEmpty());
    CHECK (c.library.find (at (song))->plays >= 3);
    CHECK (c.library.search (Query ("play_count GREATER 2 AND last_played DURING LAST 1 HOUR")).size() == 1);
    CHECK (song.moveFileTo (renamed));
    c.fileMoved (at (song), at (renamed));
    CHECK (c.library.find (at (renamed))->plays >= 3);
    // Its folder taken out of the library and put back.
    c.removeFolder (song.getParentDirectory().getFullPathName());
    CHECK_EQ (c.library.size(), (size_t) 0);
    c.addFolder (song.getParentDirectory());
    CHECK (test::waitFor ([&] { return c.library.size() == 1 && ! c.scanning(); }));
    CHECK (c.library.tracks()[0].plays >= 3);
    c.resetPlays ({ at (renamed) });
    CHECK_EQ (c.library.tracks()[0].plays, 0);
    CHECK (! c.plays.history().empty());
}

TEST ("plays (0040): an autoplaylist of what's played isn't put in another order by its own songs until it's over")
{
    const auto music = place ("plays-auto-music");
    music.createDirectory();
    for (auto& s : songs (4, 1.0)) CHECK (juce::File (juce::String (s)).copyFileTo (music.getChildFile (juce::File (juce::String (s)).getFileName())));
    ThePlayer p ("plays-auto", 1, 1.0);
    p.c.addFolder (music);
    CHECK (test::waitFor ([&] { return p.c.library.size() == 4 && ! p.c.scanning(); }));
    juce::int64 when = juce::Time::currentTimeMillis() - 86400000;
    for (const char* name : { "D", "C", "B", "A" })
    {
        const auto l = at (music.getChildFile (juce::String (name) + ".wav"));
        p.c.plays.add (p.c.track (l), when += 60000);
        p.c.resetPlays ({});
        Track t = p.c.track (l);
        p.c.plays.stamp (t);
        p.c.library.setPlays (t);
    }
    const int recent = p.c.newAutoPlaylist ("Recently Played", "last_played PRESENT SORT DESCENDING BY %last_played%");
    const int often = p.c.newAutoPlaylist ("Twice", "play_count GREATER 1");
    p.c.choosePlaylist (recent);
    auto order = [&] (int list)
    {
        juce::String out;
        for (auto& l : p.c.playlists.lists[(size_t) list].items) out << juce::File (juce::String (l)).getFileNameWithoutExtension();
        return out;
    };
    CHECK_EQ (order (recent), juce::String ("ABCD"));
    p.c.playItem (recent, 1);
    CHECK (p.ear.until ([&] { return p.ear.heard == "BC" && p.c.player.position() > 0.7; }));
    CHECK_EQ (order (recent), juce::String ("ABCD"));    // as it was, though B is the latest
    p.ear.settle();
    CHECK_EQ (order (often), juce::String ("BC"));       // the others are brought up to date
    p.c.setSelection ({ 0 });                            // A
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (p.ear.heard, juce::String ("BCD"));
    p.ear.settle();
    CHECK (order (recent) != juce::String ("ABCD"));
    CHECK (order (recent).endsWith ("A"));
    CHECK (p.c.selected == std::vector<int> { 3 });      // still A
}

TEST ("plays (0040): shuffled, every song's heard before any is heard again, though another playlist changes with each")
{
    const auto music = place ("plays-shuffle-music");
    music.createDirectory();
    for (auto& s : songs (8, 1.0)) CHECK (juce::File (juce::String (s)).copyFileTo (music.getChildFile (juce::File (juce::String (s)).getFileName())));
    ThePlayer p ("plays-shuffle", 1, 1.0);
    p.c.addFolder (music);
    CHECK (test::waitFor ([&] { return p.c.library.size() == 8 && ! p.c.scanning(); }));
    std::vector<std::string> all;
    for (auto& t : p.c.library.tracks()) all.push_back (t.location);
    const int list = p.c.newPlaylist ("All"), often = p.c.newAutoPlaylist ("Played", "play_count GREATER 0");
    p.c.addLocations (list, all);
    p.c.setOrder (Order::shuffleTracks);
    p.c.playItem (list, 0);
    CHECK (p.ear.until ([&] { return p.c.plays.history().size() >= 8; }));
    p.c.stop();
    p.ear.settle();
    std::set<std::string> different;
    for (size_t k = 0; k < 8; ++k) different.insert (p.c.plays.history()[k].location);
    CHECK_EQ (different.size(), (size_t) 8);
    CHECK_EQ (p.c.playlists.lists[(size_t) often].items.size(), (size_t) 8);
}

TEST ("plays (0040): View > History lists them, the latest first; played again, taken out, cleared; off, nothing's kept")
{
    ThePlayer p ("plays-panel", 3, 1.0);
    p.press (cmd::showHistory);
    auto* view = dynamic_cast<HistoryView*> (p.main.layoutView().find ("history"));
    CHECK (view != nullptr);
    if (! view) return;
    auto& list = view->listForTests();
    p.c.playItem (0, 0);
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (played (p.c), juce::String ("ABC"));
    CHECK_EQ (list.getListBoxModel()->getNumRows(), 3);
    CHECK (list.getListBoxModel()->getTooltipForRow (0).endsWith ("C.wav"));

    list.selectRow (2);                                  // A stays chosen as another comes above it
    p.ear.heard = {};
    list.getListBoxModel()->returnKeyPressed (1);        // B, again
    CHECK (p.ear.until ([&] { return played (p.c).length() == 4; }));
    p.c.stop();
    CHECK (p.ear.heard.startsWith ("B"));
    CHECK_EQ (list.getSelectedRow(), 3);
    list.getListBoxModel()->deleteKeyPressed (3);
    CHECK_EQ (played (p.c), juce::String ("BCB"));
    CHECK_EQ (countOf (p.c, 0), 1);                      // the count stays

    // One that isn't in the playlist shown is added to it.
    p.ear.settle();
    p.c.newPlaylist ("Other");
    p.c.queueAgain ({ songs (3, 1.0)[2] });
    CHECK_EQ (p.c.active().items.size(), (size_t) 1);
    CHECK_EQ (p.c.upNext.size(), (size_t) 1);
    p.c.clearQueue();

    p.c.clearHistory();
    CHECK_EQ (list.getListBoxModel()->getNumRows(), 0);
    p.c.setCountingPlays (false);
    p.ear.heard = {};
    p.c.playItem (0, 0);
    CHECK (p.ear.toTheEnd());
    CHECK_EQ (played (p.c), juce::String());
    CHECK_EQ (countOf (p.c, 0), 1);

    const juce::Time now (2026, 0, 1, 9, 0);
    CHECK_EQ (HistoryView::whenText (juce::Time (2026, 0, 1, 8, 5), now), juce::String ("08:05"));
    CHECK_EQ (HistoryView::whenText (juce::Time (2025, 11, 31, 23, 5), now), juce::String ("Yesterday 23:05"));
    CHECK_EQ (HistoryView::whenText (juce::Time (2025, 11, 30, 23, 5), now), juce::String ("30 Dec 2025"));
    CHECK_EQ (HistoryView::whenText (juce::Time (2026, 0, 1, 8, 5), juce::Time (2026, 4, 1, 9, 0)), juce::String ("1 Jan 08:05"));
}

//==============================================================================
namespace
{
struct Files   // three tagged songs in a folder of their own, in the library, and a player
{
    explicit Files (const juce::String& name) : dir (place (name)), music (place (name + "-music")), c (std::make_unique<Controller> (dir, false))
    {
        for (int k = 1; k <= 3; ++k)
        {
            const auto file = "reliable/" + name + "-music/" + juce::String (k) + ".flac";
            f.push_back (at (test::write (file, test::fmt ("flac"), 48000, 24000, [] (int ch, int i) { return test::sine (ch, i, 48000.0); })));
            juce::String error;
            CHECK (tagio::write (f.back(), { { "title", { "Song " + std::to_string (k) } }, { "artist", { "One", "Two" } }, { "genre", { "Jazz" } } }, error));
        }
        c->addFolder (music);
        CHECK (test::waitFor ([&] { return c->library.size() == 3 && ! c->scanning(); }));
        c->addLocations (0, f);
    }
    static Tags on (const std::string& l) { Track t; juce::String e; tagio::read (l, t, e); return t.tags; }
    static std::string one (const std::string& l, const char* field) { Track t; juce::String e; tagio::read (l, t, e); return t.first (field); }
    // Every title set, as the tag editor does.
    void title (const std::string& to)
    {
        std::vector<std::pair<std::string, Tags>> wanted;
        for (auto& l : f) { auto t = c->track (l).tags; t["title"] = { to }; t.erase ("genre"); t["mood"] = { "Calm" }; wanted.emplace_back (l, t); }
        CHECK_EQ (c->changeTags ("Edit Tags", wanted).written, 3);
    }
    void start() { c.reset(); c = std::make_unique<Controller> (dir, false); }
    juce::File dir, music;
    std::vector<std::string> f;
    std::unique_ptr<Controller> c;
};
} // namespace

TEST ("undo (0041): tags written to many files go back, and forward again, also after the player's been closed")
{
    Files x ("undo-tags");
    const auto was = Files::on (x.f[0]);
    x.title ("Wrong");
    const auto became = Files::on (x.f[0]);
    CHECK_EQ (x.c->nextChange (true), juce::String ("Edit Tags (3 Files)"));
    CHECK_EQ (x.c->nextChange (false), juce::String());
    x.start();
    CHECK (x.c->messageText.isEmpty());
    x.c->undoChange();
    CHECK (Files::on (x.f[0]) == was);
    CHECK_EQ (Files::one (x.f[2], "title"), std::string ("Song 3"));
    CHECK_EQ (x.c->library.find (x.f[1])->first ("title"), std::string ("Song 2"));   // the library knows
    CHECK_EQ (x.c->messageText, juce::String ("Edit Tags undone in 3 files."));
    CHECK_EQ (x.c->nextChange (true), juce::String());
    x.c->redoChange();
    CHECK (Files::on (x.f[0]) == became);
    CHECK_EQ (x.c->nextChange (true), juce::String ("Edit Tags (3 Files)"));
}

TEST ("undo (0041): what's been changed since by something else is left as it is, and said")
{
    Files x ("undo-since");
    x.title ("Wrong");
    juce::String error;
    auto t = Files::on (x.f[1]);
    t["title"] = { "By another program" };
    t["comment"] = { "Added since" };
    CHECK (tagio::write (x.f[1], t, error));
    x.c->undoChange();
    CHECK_EQ (Files::one (x.f[0], "title"), std::string ("Song 1"));
    const auto now = Files::on (x.f[1]);
    CHECK_EQ (now.at ("title")[0], std::string ("By another program"));
    CHECK_EQ (now.at ("comment")[0], std::string ("Added since"));
    CHECK_EQ (now.at ("genre")[0], std::string ("Jazz"));
    CHECK (x.c->messageText.contains ("2.flac: TITLE") && x.c->messageImportant);

    // All of it changed since: nothing's undone, and it isn't said to be.
    auto u = Files::on (x.f[2]);
    u["title"] = { "Mine" };
    CHECK_EQ (x.c->changeTags ("Edit Tags", { { x.f[2], u } }).written, 1);
    u["title"] = { "Theirs" };
    CHECK (tagio::write (x.f[2], u, error));
    x.c->undoChange();
    CHECK_EQ (Files::one (x.f[2], "title"), std::string ("Theirs"));
    CHECK (x.c->messageText.startsWith ("Edit Tags not undone.") && x.c->messageText.contains ("3.flac: TITLE"));
}

TEST ("undo (0041): files renamed and moved go back where they were, their playlists and tags with them")
{
    Files x ("undo-names");
    x.title ("Before");
    auto to = [&] (const juce::String& name) { return at (x.music.getChildFile (name)); };
    juce::StringArray failed;
    // Each takes the name the one before it left.
    CHECK_EQ (x.c->moveFiles ("Rename Files", { { x.f[2], to ("4.flac") }, { x.f[1], to ("3.flac") }, { x.f[0], to ("2.flac") } }, failed), 3);
    CHECK_EQ (x.c->moveFiles ("Move Files", { { to ("4.flac"), to ("New/Folder/4.flac") } }, failed), 1);
    CHECK (failed.isEmpty());
    CHECK_EQ (x.c->playlists.lists[0].items[2], to ("New/Folder/4.flac"));
    CHECK_EQ (x.c->nextChange (true), juce::String ("Move Files (1 File)"));
    x.c->undoChange();
    CHECK (! x.music.getChildFile ("New").exists());   // the folder made for it goes too
    x.c->undoChange();
    CHECK (x.c->playlists.lists[0].items == x.f);
    for (auto& l : x.f) CHECK (juce::File (juce::String (l)).existsAsFile());
    CHECK (! x.music.getChildFile ("4.flac").exists());
    x.c->undoChange();                                  // the tags, changed under the first names
    CHECK_EQ (Files::one (x.f[2], "title"), std::string ("Song 3"));
    CHECK_EQ (Files::one (x.f[0], "title"), std::string ("Song 1"));
    x.c->redoChange();
    x.c->redoChange();
    x.c->redoChange();
    CHECK_EQ (x.c->playlists.lists[0].items[2], to ("New/Folder/4.flac"));
    CHECK_EQ (Files::one (to ("2.flac"), "title"), std::string ("Before"));
    CHECK (x.c->messageText.contains ("redone"));
}

TEST ("undo (0041): a file that isn't there waits to be tried again; nothing's written over")
{
    Files x ("undo-gone");
    x.title ("Wrong");
    const juce::File second (juce::String (x.f[1])), away (x.dir.getChildFile ("away.flac"));
    CHECK (second.moveFileTo (away));
    x.c->undoChange();
    CHECK_EQ (Files::one (x.f[0], "title"), std::string ("Song 1"));
    CHECK (x.c->messageText.contains ("Not undone: 2.flac"));
    CHECK_EQ (x.c->nextChange (true), juce::String ("Edit Tags (1 File)"));
    CHECK (away.moveFileTo (second));
    x.c->undoChange();
    CHECK_EQ (Files::one (x.f[1], "title"), std::string ("Song 2"));

    // A name that's been taken since: the file there stays as it is. Tried twice, it's passed over.
    x.title ("Wrong again");
    juce::StringArray failed;
    CHECK_EQ (x.c->moveFiles ("Rename Files", { { x.f[0], at (x.music.getChildFile ("Other.flac")) } }, failed), 1);
    CHECK (juce::File (juce::String (x.f[0])).replaceWithText ("somebody else's"));
    x.c->undoChange();
    CHECK (x.c->messageText.contains ("not undone") && x.c->messageText.contains ("already exists"));
    CHECK_EQ (x.c->nextChange (true), juce::String ("Rename Files (1 File)"));
    x.c->undoChange();
    CHECK (x.c->messageText.contains ("passed over"));
    CHECK_EQ (x.c->nextChange (true), juce::String ("Edit Tags (3 Files)"));
    CHECK_EQ (juce::File (juce::String (x.f[0])).loadFileAsString(), juce::String ("somebody else's"));
    CHECK (x.music.getChildFile ("Other.flac").existsAsFile());
}

TEST ("undo (0041): the Edit menu says what; an add-on's many are one; one from a while ago is asked about first")
{
    Files x ("undo-menu");
    MainComponent main (*x.c);
    auto named = [&] (int id) { juce::ApplicationCommandInfo i (id); main.getCommandInfo (id, i); return i.shortName + ((i.flags & juce::ApplicationCommandInfo::isDisabled) ? " (off)" : ""); };
    CHECK_EQ (named (cmd::undo), juce::String ("Undo (off)"));
    for (auto& l : x.f) CHECK (x.c->writeTags (l, { { "mood", { "Calm" } }, { "genre", {} } }));
    CHECK_EQ (named (cmd::undo), juce::String ("Undo Add-on's Tag Changes (3 Files)"));
    main.commands.invokeDirectly (cmd::undo, false);
    CHECK_EQ (Files::on (x.f[2]).count ("mood"), (size_t) 0);
    CHECK_EQ (Files::one (x.f[2], "genre"), std::string ("Jazz"));
    CHECK_EQ (named (cmd::redo), juce::String ("Redo Add-on's Tag Changes (3 Files)"));
    main.commands.invokeDirectly (cmd::redo, false);
    CHECK_EQ (Files::one (x.f[0], "mood"), std::string ("Calm"));

    x.c->changes.undo.back().when -= 3600 * 1000;
    main.commands.invokeDirectly (cmd::undo, false);
    CHECK_EQ (Files::one (x.f[0], "mood"), std::string ("Calm"));   // not yet
    auto* asked = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
    CHECK (asked != nullptr);
    if (! asked) return;
    asked->exitModalState (1);
    CHECK (test::waitFor ([&] { return Files::on (x.f[0]).count ("mood") == 0; }));
}

//==============================================================================
TEST ("exact output (0042): the output takes each song's rate, and it's put back at the end; one it refuses is converted, and that's said once")
{
    std::vector<int> changes;
    std::vector<std::string> f;
    for (int rate : { 44100, 96000, 88200, 88200 })
        f.push_back (at (test::write ("reliable/exact/" + juce::String ((int) f.size() + 1) + ".wav", test::fmt ("wav", 24), rate, rate / 2, [rate] (int c, int i) { return test::sine (c, i, (double) rate); })));
    const auto dir = place ("exact-output");
    auto outputOf = [&] (Controller& c)
    {
        c.replayGain.mode = rg::Mode::off;
        c.outputRates = [] { return std::vector<int> { 44100, 48000, 88200, 96000 }; };
        c.changeOutput = [&] (int rate) { changes.push_back (rate); if (rate == 88200) return false; c.player.prepareForTest (rate, 512); return true; };
    };
    {
        Controller c (dir, false);
        outputOf (c);
        Listening ear (c);
        c.addLocations (0, f);
        // Off, as it is at first: nothing's changed.
        CHECK (! c.matchingRates());
        c.playItem (0, 0);
        CHECK (ear.toTheEnd());
        CHECK_EQ (ear.heard, juce::String ("1234"));
        CHECK (changes.empty());

        c.setMatchingRates (true);
        ear.heard.clear();
        int said = 0;
        juce::String last;
        juce::String exact, converted;
        c.playItem (0, 0);
        CHECK (ear.until ([&]
        {
            if (c.messageText != last) { last = c.messageText; if (last.contains ("88.2 kHz")) ++said; }
            if (ear.heard.endsWith ("2") && c.player.sampleRate() == 96000) exact = c.soundPath();
            if (ear.heard.endsWith ("4") && c.nowPlayingTrack()) converted = c.soundPath();
            return ! c.playing();
        }));
        CHECK_EQ (ear.heard, juce::String ("1234"));
        CHECK (changes == (std::vector<int> { 44100, 96000, 88200 }));   // the last isn't asked for again
        CHECK_EQ (said, 1);
        CHECK_EQ (exact, juce::String ("Playing: PCM, 24-bit, 96 kHz. Output: 96 kHz. The sound isn't changed on the way out."));
        CHECK_EQ (converted, juce::String ("Playing: PCM, 24-bit, 88.2 kHz. Output: 96 kHz. Changed by conversion to 96 kHz."));
    }
    CHECK_EQ (changes.back(), 48000);   // as it was before
    changes.clear();
    Controller again (dir, false);
    CHECK (again.matchingRates());
}

TEST ("exact output (0042): chosen, and given up, as a song plays, it goes on from where it is; what else changes the sound is said")
{
    ThePlayer p ("exact-toggle", 0);
    p.c.outputRates = [] { return std::vector<int> { 44100, 48000, 96000 }; };
    std::vector<int> changes;
    p.c.changeOutput = [&] (int rate) { changes.push_back (rate); p.c.player.prepareForTest (rate, 512); return true; };
    auto f = test::write ("reliable/toggle.wav", test::fmt ("wav", 24), 96000, 96000 * 4, [] (int c, int i) { return test::sine (c, i, 96000.0); });
    p.c.addLocations (0, { at (f) });
    p.c.playItem (0, 0);
    CHECK (p.ear.to ("toggle", 1.0));
    CHECK (p.c.soundChanges() == juce::StringArray { "conversion to 48 kHz" });
    p.c.setMatchingRates (true);
    CHECK (p.ear.until ([&] { return p.c.player.sampleRate() == 96000 && p.c.player.bufferedFrames() > 4096; }));
    CHECK (std::abs (p.c.player.position() - 1.0) < 0.35);
    CHECK (p.ear.to ("toggle", 2.0));
    CHECK (p.c.soundChanges().isEmpty());
    p.c.setVolume (-3);
    p.c.player.eq.enabled = true;
    CHECK (p.c.soundChanges() == juce::StringArray { "the volume" });   // a flat equaliser changes nothing
    p.c.player.eq.gainDb[3] = 2;
    CHECK (p.c.soundChanges() == (juce::StringArray { "the equaliser", "the volume" }));
    p.c.setMatchingRates (false);
    CHECK_EQ (changes.back(), 48000);
    p.ear.settle();
    CHECK (std::abs (p.c.player.position() - 2.0) < 0.35);
    CHECK (p.ear.toTheEnd());
}

TEST ("plays (0040): a play is timed from the song's start, however late the window hears of it")
{
    ThePlayer p ("plays-late", 1, 2.0);
    p.c.playItem (0, 0);
    // Nearly a third of it's heard while the window is busy with something else: nothing's dispatched.
    for (int k = 0; k < 2000 && p.c.player.bufferedFrames() <= 30000; ++k) { p.c.player.renderForTest (p.ear.l.data(), p.ear.r.data(), 0); juce::Thread::sleep (2); }
    CHECK (p.c.player.bufferedFrames() > 30000);
    const auto l = p.c.playlists.lists[0].items[0];
    for (int k = 0; k < 60; ++k) p.c.player.renderForTest (p.ear.l.data(), p.ear.r.data(), 512);
    p.ear.settle();
    CHECK (test::waitFor ([&] { return p.c.player.bufferedFrames() > 30000; }));
    for (int k = 0; k < 45; ++k) p.c.player.renderForTest (p.ear.l.data(), p.ear.r.data(), 512);   // 1.1 s of 2 now
    p.ear.settle();
    CHECK_EQ (p.c.track (l).plays, 1);
}

TEST ("playback (0042): a song played the moment it's added shows its tags, and has its ReplayGain, once they've been read")
{
    Controller c (place ("added-and-played"), false);
    Listening ear (c);
    c.replayGain.mode = rg::Mode::track;
    c.replayGain.scanMissing = false;
    std::vector<std::string> f;
    for (int k = 0; k < 150; ++k)   // enough to still be being read as the first begins
    {
        auto file = test::write ("reliable/added/" + juce::String (k) + ".flac", test::fmt ("flac"), 48000, k == 0 ? 48000 * 4 : 4800, [] (int, int) { return 0.4f; });
        f.push_back (at (file));
    }
    juce::String error;
    CHECK (tagio::write (f[0], { { "title", { "First" } }, { "replaygain_track_gain", { "-6.02 dB" } } }, error));
    c.addLocations (0, f);
    c.playItem (0, 0);
    CHECK (ear.until ([&] { return ear.heard.isNotEmpty() && c.track (f.back()).length > 0 && c.player.position() > 1.0; }));
    ear.settle();
    CHECK_EQ (c.nowPlayingTrack()->first ("title"), std::string ("First"));
    CHECK (ear.until ([&] { return c.player.position() > 2.5; }));
    CHECK (std::abs (ear.l[0] - 0.2f) < 0.002f);
}

//==============================================================================
TEST ("exclusive output (0043): the output's taken as music plays, kept from song to song, and let go of when it's paused, stopped or the player's closed")
{
    juce::String did;
    bool refuse = false;
    {
        ThePlayer p ("exclusive", 3, 1.0);
        p.c.outputRates = [] { return std::vector<int> { 44100, 48000 }; };
        p.c.changeOutput = [&] (int rate) { did << (rate == 44100 ? "r" : "b"); p.c.player.prepareForTest (rate, 512); return true; };
        p.c.holdOutput = [&] (bool take) { did << (take ? "T" : "L"); return take && refuse ? juce::String ("another program is keeping it to itself") : juce::String(); };
        p.c.playItem (0, 0);
        CHECK (p.ear.until ([&] { return p.ear.heard == "A"; }));
        CHECK_EQ (did, juce::String());                 // off at first
        p.c.setExclusive (true);
        // (A system without it never takes it up by itself from the settings; asked outright, it's as here.)
        CHECK_EQ (did, juce::String ("T"));
        CHECK (p.c.holdingOutput() && p.c.soundPath().endsWith ("Kept to this player."));
        CHECK (p.ear.until ([&] { return p.ear.heard == "AB"; }));
        CHECK_EQ (did, juce::String ("T"));
        p.c.pause();
        p.ear.settle();
        test::waitFor ([&] { return did == "TL"; });   // at the player's next tick, however busy the computer
        CHECK_EQ (did, juce::String ("TL"));
        p.c.play();
        p.ear.settle();
        test::waitFor ([&] { return did == "TLT"; });   // at the player's next tick, however busy the computer
        CHECK_EQ (did, juce::String ("TLT"));
        p.c.stop();
        p.ear.settle();
        test::waitFor ([&] { return did == "TLTL"; });   // at the player's next tick, however busy the computer
        CHECK_EQ (did, juce::String ("TLTL"));

        // One that can't be taken: said, once for each time it's played, and the music's heard.
        refuse = true;
        did = {};
        p.ear.heard.clear();
        p.c.playItem (0, 1);
        CHECK (p.ear.toTheEnd());
        p.ear.settle();
        CHECK_EQ (p.ear.heard, juce::String ("BC"));
        CHECK_EQ (did, juce::String ("T"));
        CHECK (p.c.messageText.contains ("another program is keeping it to itself") && p.c.messageImportant);

        // Closed as it plays: the output's rate is put back while it's still held.
        refuse = false;
        auto f = test::write ("reliable/at44.wav", test::fmt ("wav"), 44100, 44100 * 2, [] (int c, int i) { return test::sine (c, i, 44100.0); });
        p.c.addLocations (0, { at (f) });
        p.c.setMatchingRates (true);
        did = {};
        p.c.playItem (0, 3);
        CHECK (p.ear.until ([&] { return p.c.player.sampleRate() == 44100 && p.c.player.position() > 0.2; }));
        CHECK_EQ (did, juce::String ("Tr"));
    }
    CHECK_EQ (did, juce::String ("TrbL"));
}

TEST ("exclusive output (0043): an output that isn't there can't be taken")
{
    OutputHold h;
    CHECK (h.take ("No Such Output").isNotEmpty());
    CHECK (! h.held());
}

#if JUCE_MAC
// Takes this Mac's real output for a moment, in silence: only when it's asked for (KP_TRY_OUTPUT=1).
TEST ("exclusive output (0043): a real output, taken and let go of, at every rate it has (only when asked for)")
{
    if (juce::SystemStats::getEnvironmentVariable ("KP_TRY_OUTPUT", {}).isEmpty()) return;
    juce::AudioDeviceManager devices;
    Player player;
    CHECK_EQ (devices.initialise (0, 2, nullptr, true), juce::String());
    devices.addAudioCallback (&player);
    auto setup = devices.getAudioDeviceSetup();
    const auto was = setup;
    OutputHold h;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    CHECK_EQ (h.take (setup.outputDeviceName), juce::String());
    CHECK (h.held());
    std::printf ("%s taken in %.0f ms\n", setup.outputDeviceName.toRawUTF8(), juce::Time::getMillisecondCounterHiRes() - start);
    for (double rate : devices.getCurrentAudioDevice()->getAvailableSampleRates())
    {
        const auto t = juce::Time::getMillisecondCounterHiRes();
        setup.sampleRate = rate;
        CHECK_EQ (devices.setAudioDeviceSetup (setup, false), juce::String());
        CHECK_EQ (devices.getCurrentAudioDevice()->getCurrentSampleRate(), rate);
        CHECK_EQ (player.sampleRate(), rate);
        CHECK (h.held());
        std::printf ("%.0f Hz in %.0f ms, latency %d\n", rate, juce::Time::getMillisecondCounterHiRes() - t, devices.getCurrentAudioDevice()->getOutputLatencyInSamples());
    }
    CHECK_EQ (devices.setAudioDeviceSetup (was, false), juce::String());
    h.release();
    CHECK (! h.held());
    CHECK_EQ (devices.getAudioDeviceSetup().outputDeviceName, was.outputDeviceName);
    CHECK (devices.getCurrentAudioDevice() != nullptr && devices.getCurrentAudioDevice()->isPlaying());
    devices.removeAudioCallback (&player);
}
#endif

//==============================================================================
#include "DuplicatesView.h"

namespace
{
// A library with copies in it, and a bin of its own in place of the Trash.
struct Copies
{
    explicit Copies (const juce::String& name) : music (place (name + "-music")), bin (place (name + "-bin")), c (place (name), false)
    {
        bin.createDirectory();
        c.moveToTrash = [this] (const juce::File& f) { return f.moveFileTo (bin.getChildFile (f.getFileName())); };
        make (name, "best.flac", "flac", 16, 0, "So What");
        make (name, "again.wav", "wav", 16, 0, "Something else");      // the same sound, under another name
        make (name, "small.mp3", "mp3", 16, 0, "so what!");            // the same song, packed smaller
        make (name, "other.flac", "flac", 16, 1, "Blue in Green");     // as long, and not the same
        c.addFolder (music);
        CHECK (test::waitFor ([&] { return c.library.size() == 4 && ! c.scanning(); }));
    }
    void make (const juce::String& name, const juce::String& file, const char* format, int bits, int which, const char* title)
    {
        const auto l = at (test::write ("reliable/" + name + "-music/" + file, test::fmt (format, bits), 48000, 96000,
                                        [which] (int ch, int i) { return test::sine (ch, i + which * 7, 48000.0) * 0.5f; }));
        juce::String error;
        CHECK (tagio::write (l, { { "title", { title } }, { "artist", { "Miles Davis" } } }, error));
    }
    std::string file (const char* name) { return at (music.getChildFile (name)); }
    juce::String names (const DuplicatesView& v)
    {
        juce::StringArray out;
        for (auto& g : v.groups) { juce::StringArray s; for (auto& l : g) s.add (juce::File (juce::String (l)).getFileName()); out.add (s.joinIntoString (" ")); }
        return out.joinIntoString ("; ");
    }
    juce::File music, bin;
    Controller c;
};
} // namespace

TEST ("duplicates (0044): found by title, artist and length, and by what's heard, whatever the tags")
{
    Copies x ("dup-find");
    MainComponent main (x.c);
    DuplicatesView v (main.ctx);
    CHECK_EQ (x.names (v), juce::String ("best.flac small.mp3"));
    CHECK_EQ (v.statusText(), juce::String ("1 song, 1 extra copy."));
    CHECK (v.ticked().empty());          // nothing's ticked until it's asked for
    v.look (DuplicatesView::By::sound);
    CHECK (v.looking());
    CHECK (test::waitFor ([&] { return ! v.looking(); }, 20000));
    CHECK_EQ (x.names (v), juce::String ("again.wav best.flac"));
    // Heard once, it isn't read again.
    v.look (DuplicatesView::By::song);
    v.look (DuplicatesView::By::sound);
    CHECK (! v.looking());
    CHECK_EQ (x.names (v), juce::String ("again.wav best.flac"));
}

TEST ("duplicates (0044): a print is the same only for the same sound, and a file cut short has none")
{
    auto wave = [] (int c, int i) { return test::sine (c, i, 48000.0); };
    juce::String error;
    auto print = [&] (const juce::File& f) { std::string p; soundPrint (at (f), p, error); return p; };
    const auto flac = print (test::write ("reliable/print/a.flac", test::fmt ("flac"), 48000, 30000, wave));
    CHECK (! flac.empty());
    CHECK_EQ (print (test::write ("reliable/print/a.wav", test::fmt ("wav"), 48000, 30000, wave)), flac);
    CHECK (print (test::write ("reliable/print/b.wav", test::fmt ("wav"), 48000, 30001, wave)) != flac);
    CHECK (print (test::write ("reliable/print/c.wav", test::fmt ("wav"), 48000, 30000, [&] (int c, int i) { return wave (c, i) + (i == 29999 && c == 1 ? 0.001f : 0.0f); })) != flac);
    CHECK (print (place ("print/none.wav")).empty());
}

TEST ("duplicates (0044): the copies ticked go to the Trash; playlists and plays go over to the one that's kept")
{
    Copies x ("dup-trash");
    MainComponent main (x.c);
    const auto best = x.file ("best.flac"), small = x.file ("small.mp3"), other = x.file ("other.flac");
    x.c.addLocations (0, { other, small, best });
    x.c.plays.add (x.c.track (small), 1000);
    x.c.plays.add (x.c.track (best), 2000);
    DuplicatesView v (main.ctx);
    v.tickAllButBest();
    CHECK (v.ticked() == std::set<std::string> { small });
    v.trashTicked();                     // asked about first
    CHECK (juce::File (juce::String (small)).existsAsFile());
    auto* asked = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
    CHECK (asked != nullptr);
    if (! asked) return;
    asked->exitModalState (1);
    CHECK (test::waitFor ([&] { return ! juce::File (juce::String (small)).exists(); }));
    CHECK (x.bin.getChildFile ("small.mp3").existsAsFile());
    CHECK (juce::File (juce::String (best)).existsAsFile());
    CHECK (x.c.playlists.lists[0].items == (std::vector<std::string> { other, best, best }));
    CHECK_EQ (x.c.track (best).plays, 2);
    CHECK_EQ (x.c.library.size(), (size_t) 3);
    CHECK (x.c.library.find (small) == nullptr);
    CHECK (v.groups.empty() && v.ticked().empty());
    CHECK (x.c.messageText.startsWith ("1 file moved to ") && ! x.c.messageImportant);
}

TEST ("duplicates (0044): nothing goes that's been changed since, or whose kept copy is gone, or is the same file")
{
    Copies x ("dup-safe");
    const auto best = x.file ("best.flac"), small = x.file ("small.mp3");
    const auto t = x.c.track (small);
    auto attempt = [&] (const std::string& l, const std::string& kept, std::int64_t size) { return x.c.trashCopies ({ { l, kept, size, t.modified } }); };
    CHECK_EQ (attempt (small, best, t.fileSize + 1), 0);
    CHECK (x.c.messageText.contains ("it's been changed since") && x.c.messageImportant);
    CHECK_EQ (attempt (small, x.file ("gone.flac"), t.fileSize), 0);
    CHECK (x.c.messageText.contains ("the copy to be kept isn't there"));
    CHECK_EQ (attempt (small, small, t.fileSize), 0);
    CHECK (x.c.messageText.contains ("it's the same file"));
   #if ! JUCE_WINDOWS
    const auto link = x.music.getSiblingFile ("dup-safe-link");
    CHECK (x.music.createSymbolicLink (link, true));
    CHECK_EQ (attempt (small, at (link.getChildFile ("small.mp3")), t.fileSize), 0);
    CHECK (x.c.messageText.contains ("it's the same file"));
   #endif
    x.c.moveToTrash = [] (const juce::File&) { return false; };
    CHECK_EQ (attempt (small, best, t.fileSize), 0);
    CHECK (x.c.messageText.contains ("can't be moved"));
    CHECK (juce::File (juce::String (small)).existsAsFile());
    CHECK_EQ (x.c.library.size(), (size_t) 4);
    CHECK_EQ (x.bin.getNumberOfChildFiles (juce::File::findFiles), 0);
}
