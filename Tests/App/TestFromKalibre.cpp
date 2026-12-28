// What Kalibre 1.0.0 learned, brought over (decisions 0024 to 0028): a music drive that's away,
// saves and conversions that can't be finished, broken samples, and sample rate conversion.
#include "AppTestHelpers.h"
#include "Check.h"
#include "Controller.h"
#include "Decoder.h"
#include "Jobs.h"
#include "KeptFile.h"
#include "MainComponent.h"
#include "Sources.h"
#include "TagIO.h"

#include <cstdlib>
#include <limits>

using namespace kp;

namespace
{
std::string at (const juce::File& f) { return f.getFullPathName().toStdString(); }

void song (const juce::String& path, const char* title)
{
    auto f = test::write (path, test::fmt ("flac"), 44100, 4410, [] (int c, int i) { return test::sine (c, i); });
    juce::String e;
    tagio::write (at (f), { { "title", { title } }, { "artist", { "Air" } } }, e);
}

// A stream whose drive goes after so many bytes: it still says how long it was.
struct GoingStream : public juce::InputStream
{
    GoingStream (const juce::File& f, juce::int64 n) : room (n) { f.loadFileAsData (data); in = std::make_unique<juce::MemoryInputStream> (data, false); }
    juce::int64 getTotalLength() override { return gone ? 0 : (juce::int64) data.getSize(); }   // as JUCE's own file stream says once the file isn't there
    bool isExhausted() override { return in->isExhausted(); }
    int read (void* to, int n) override
    {
        if (in->getPosition() + n > room) { gone = true; return 0; }
        return in->read (to, n);
    }
    juce::int64 getPosition() override { return in->getPosition(); }
    bool setPosition (juce::int64 p) override { return in->setPosition (p); }
    juce::MemoryBlock data;
    std::unique_ptr<juce::MemoryInputStream> in;
    juce::int64 room;
    bool gone = false;
};

// A stereo WAV of 32-bit floats, written by hand: it can hold what isn't a number.
juce::File floatWav (const juce::String& name, int rate, int frames, std::function<float (int, int)> f)
{
    auto file = test::scratch().getChildFile (name);
    file.deleteFile();
    juce::FileOutputStream o (file);
    const int bytes = frames * 8;
    o.write ("RIFF", 4); o.writeInt (36 + bytes); o.write ("WAVEfmt ", 8); o.writeInt (16);
    o.writeShort (3); o.writeShort (2); o.writeInt (rate); o.writeInt (rate * 8); o.writeShort (8); o.writeShort (32);
    o.write ("data", 4); o.writeInt (bytes);
    for (int i = 0; i < frames; ++i) for (int c = 0; c < 2; ++c) o.writeFloat (f (c, i));
    return file;
}

std::unique_ptr<Decoder> opened (const juce::File& f)
{
    juce::String e;
    return Decoder::open (std::make_unique<juce::FileInputStream> (f), f.getFileName(), e);
}

// The room left on every disk, as KeptFile sees it, while this is here.
struct Room
{
    explicit Room (std::int64_t n) { KeptFile::roomForTest = n; }
    ~Room() { KeptFile::roomForTest = -1; }
};
} // namespace

//==============================================================================
TEST ("library (0034): folders added one after another are all looked through, though each scan stops the one before; one removed isn't brought back")
{
    const auto root = test::scratch().getChildFile ("queue");
    for (int k = 0; k < 4; ++k) song ("queue/" + juce::String (k) + "/a.flac", "Song");
    Controller c (test::scratch().getChildFile ("queue-settings"), false);
    for (int k = 0; k < 4; ++k) c.addFolder (root.getChildFile (juce::String (k)));
    CHECK (test::waitFor ([&] { return c.library.size() == 4 && ! c.scanning(); }, 5000));
    CHECK_EQ (c.library.size(), (size_t) 4);

    song ("queue/gone/a.flac", "Gone");
    song ("queue/last/a.flac", "Last");
    c.addFolder (root.getChildFile ("gone"));
    c.removeFolder (root.getChildFile ("gone").getFullPathName());
    c.addFolder (root.getChildFile ("last"));
    CHECK (test::waitFor ([&] { return c.library.size() == 5 && ! c.scanning(); }, 5000));
    test::waitFor ([] { return false; }, 200);
    CHECK_EQ (c.library.size(), (size_t) 5);
    CHECK (c.library.find (at (root.getChildFile ("gone/a.flac"))) == nullptr);
}

TEST ("away (0024): a library folder that isn't there keeps its tracks, unseen, and they're back when it is")
{
    song ("away/drive/one.flac", "One");
    song ("away/drive/two.flac", "Two");
    song ("away/here/three.flac", "Three");
    const auto drive = test::scratch().getChildFile ("away/drive"), here = test::scratch().getChildFile ("away/here"), other = test::scratch().getChildFile ("away/unplugged");
    const auto settings = test::scratch().getChildFile ("away-settings");
    {
        Controller c (settings, false);
        c.addFolder (drive);
        CHECK (test::waitFor ([&] { return c.library.size() == 2 && ! c.scanning(); }));
        c.addFolder (here);
        CHECK (test::waitFor ([&] { return c.library.size() == 3 && ! c.scanning(); }));
        const auto one = at (drive.getChildFile ("one.flac"));
        const auto* before = c.library.find (one);
        CHECK (before != nullptr);
        if (before == nullptr) return;
        const auto added = before->added;

        CHECK (drive.moveFileTo (other));
        c.rescan();
        CHECK (test::waitFor ([&] { return ! c.scanning() && c.library.search (Query ("ALL")).size() == 1; }));
        test::waitFor ([] { return false; }, 100);
        CHECK_EQ (c.library.search (Query ("ALL")).size(), (size_t) 1);
        CHECK_EQ (c.libraryCount(), 1);
        CHECK (c.library.find (one) != nullptr);
        CHECK_EQ (c.library.away.size(), (size_t) 1);

        // Kept so between runs.
        c.saveAll();
        {
            Controller again (settings, false);
            CHECK (again.library.find (one) != nullptr);
            CHECK_EQ (again.libraryCount(), 1);
        }

        // Back: noticed without being asked, with the date it was first added.
        CHECK (other.moveFileTo (drive));
        CHECK (test::waitFor ([&] { return c.libraryCount() == 3 && ! c.scanning(); }, 15000));
        CHECK (c.library.away.empty());
        const auto* back = c.library.find (one);
        CHECK (back != nullptr && back->added == added);
    }
}

TEST ("away (0024): a drive's folder left empty is away too; a file deleted from a folder that's there is gone")
{
    song ("mount/music/a.flac", "A");
    song ("mount/music/b.flac", "B");
    const auto dir = test::scratch().getChildFile ("mount/music"), aside = test::scratch().getChildFile ("mount-aside");
    Controller c (test::scratch().getChildFile ("mount-settings"), false);
    c.addFolder (dir);
    CHECK (test::waitFor ([&] { return c.library.size() == 2 && ! c.scanning(); }));
    dir.getChildFile ("a.flac").deleteFile();
    c.rescan();
    CHECK (test::waitFor ([&] { return c.library.size() == 1 && ! c.scanning(); }));
    // Linux leaves the folder a drive was put in, with nothing in it.
    CHECK (dir.moveFileTo (aside));
    dir.createDirectory();
    c.rescan();
    CHECK (test::waitFor ([&] { return c.libraryCount() == 0 && ! c.scanning(); }));
    test::waitFor ([] { return false; }, 100);
    CHECK_EQ (c.library.size(), (size_t) 1);
}

//==============================================================================
TEST ("saving (0025): a library that can't be saved says so, once, and is saved when it can be")
{
    const auto dir = test::scratch().getChildFile ("save-settings");
    Controller c (dir, false);
    c.newPlaylist ("Mornings");
    {
        const Room none (10);
        c.saveAll();
        CHECK (c.messageImportant && c.messageText.containsIgnoreCase ("not saved"));
        c.say ({});
        c.saveAll();
        CHECK (c.messageText.isEmpty());
    }
    c.saveAll();
    CHECK (dir.getChildFile ("Playlists.json").loadFileAsString().contains ("Mornings"));
    // The one saved before is left whole by a save that fails.
    c.newPlaylist ("Evenings");
    {
        const Room none (10);
        c.saveAll();
        CHECK (c.messageText.containsIgnoreCase ("not saved"));   // said again: one worked in between
    }
    CHECK (dir.getChildFile ("Playlists.json").loadFileAsString().contains ("Mornings"));
}

TEST ("saving (0025): a zip whose names aren't UTF-8 is listed, played and kept")
{
    song ("odd/plain.flac", "Odd");
    juce::MemoryBlock sound;
    test::scratch().getChildFile ("odd/plain.flac").loadFileAsData (sound);
    // A zip by hand, nothing squeezed, the name in an old PC's letters ("Caf\xe9.flac").
    const char name[] = "Caf\xe9.flac";
    const int n = (int) sizeof (name) - 1, size = (int) sound.getSize();
    juce::uint32 crc = 0xffffffff;
    for (size_t k = 0; k < sound.getSize(); ++k)
    {
        crc ^= (juce::uint8) sound[k];
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
    }
    crc = ~crc;
    const auto zip = test::scratch().getChildFile ("odd/old.zip");
    {
        zip.deleteFile();
        juce::FileOutputStream o (zip);
        auto common = [&] { o.writeShort (0); o.writeShort (0); o.writeInt (0x21); o.writeInt ((int) crc); o.writeInt (size); o.writeInt (size); o.writeShort ((short) n); o.writeShort (0); };
        o.writeInt (0x04034b50); o.writeShort (20); common(); o.write (name, (size_t) n); o.write (sound.getData(), sound.getSize());
        const int directory = (int) o.getPosition();
        o.writeInt (0x02014b50); o.writeShort (20); o.writeShort (20); common(); o.writeShort (0); o.writeShort (0); o.writeShort (0); o.writeInt (0); o.writeInt (0); o.write (name, (size_t) n);
        const int length = (int) o.getPosition() - directory;
        o.writeInt (0x06054b50); o.writeShort (0); o.writeShort (0); o.writeShort (1); o.writeShort (1); o.writeInt (length); o.writeInt (directory); o.writeShort (0);
    }
    juce::String e;
    const auto entries = sources::list (zip, e);
    CHECK_EQ (entries.size(), (size_t) 1);
    if (entries.empty()) return;
    CHECK (juce::CharPointer_UTF8::isValidString (entries[0].path.c_str(), (int) entries[0].path.size()));
    const auto loc = location::archive (at (zip), entries[0].path);
    Track t;
    CHECK (tagio::read (loc, t, e));
    CHECK_EQ (t.first ("title"), std::string ("Odd"));
    Library lib;
    lib.put (t);
    Library back;
    CHECK (back.fromJson (lib.toJson()));
    CHECK (back.find (loc) != nullptr);
}

//==============================================================================
TEST ("converting (0026): a file whose drive goes partway isn't converted, and nothing is left")
{
    for (auto* id : { "flac", "wav" })
    {
        const auto src = test::write (juce::String ("going/src.") + id, test::fmt (id), 44100, 44100 * 5, [] (int c, int i) { return test::sine (c, i); });
        juce::String e;
        // Read to its end, it says nothing went wrong.
        auto whole = opened (src);
        CHECK (whole != nullptr);
        if (! whole) return;
        std::vector<float> x (8192);
        int total = 0;
        for (int got; (got = whole->read (x.data(), 4096)) > 0;) total += got;
        CHECK_EQ (total, 44100 * 5);
        CHECK (! whole->failed());

        auto d = Decoder::open (std::make_unique<GoingStream> (src, src.getSize() / 2), src.getFileName(), e);
        CHECK (d != nullptr);
        if (! d) return;
        while (d->read (x.data(), 4096) > 0) {}
        CHECK (d->failed());

        Track t;
        t.location = at (src);
        t.tags["title"] = { "Going" };
        ConvertOptions o;
        o.encode = test::fmt ("flac");
        o.folder = test::scratch().getChildFile (juce::String ("going-out-") + id);
        o.pattern = "%title%";
        juce::File out;
        CHECK (! convert (std::make_unique<GoingStream> (src, src.getSize() / 2), t, o, out, e));
        CHECK (e.isNotEmpty());
        CHECK_EQ (o.folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*"), 0);
        rg::Result r;
        CHECK (! measure (std::make_unique<GoingStream> (src, src.getSize() / 2), src.getFileName(), r, e));
    }
}

TEST ("converting (0026): a disk that fills, even at the very end, is said, in every format, and nothing is left")
{
    const auto src = test::write ("full/src.wav", test::fmt ("wav"), 44100, 44100 * 2, [] (int c, int i) { return test::sine (c, i); });
    Track t;
    t.location = at (src);
    t.tags["title"] = { "Full" };
    for (auto& f : encodeFormats())
    {
        ConvertOptions o;
        o.encode = test::fmt (f.id.c_str(), 16, 128, f.id == "vorbis" ? 6 : -1);
        o.folder = test::scratch().getChildFile ("full-" + juce::String (f.id));
        o.pattern = "%title%";
        juce::File out;
        juce::String e;
        // With room: whole, tagged, and as long as it was.
        const bool ok = convert (t, o, out, e);
        if (! ok) check::fail (__FILE__, __LINE__, f.id + ": " + e.toStdString());
        Track back;
        CHECK (tagio::read (at (out), back, e));
        CHECK_EQ (back.first ("title"), std::string ("Full"));
        // Without its tags the sound is a little smaller: 600 bytes short of that is its very end.
        auto bare = test::write ("full/bare." + juce::String (f.extension), o.encode, 44100, 44100 * 2, [] (int c, int i) { return test::sine (c, i); });
        const auto size = bare.getSize();
        out.deleteFile();
        for (const auto room : { size - 600, size / 2, size + 100 })   // the last: the sound fits, its tags don't
        {
            const Room little (room);
            e = {};
            if (convert (t, o, out, e)) check::fail (__FILE__, __LINE__, f.id + " said it was made with room for " + std::to_string (room) + " of " + std::to_string (size));
            CHECK (e.isNotEmpty());
            CHECK_EQ (o.folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*"), 0);
        }
    }
}

// By hand, on a real small disk: KP_SMALL_DISK=/Volumes/Small (a few hundred KB free).
TEST ("converting (0026): a real disk with too little room, when there's one to try")
{
    const char* small = std::getenv ("KP_SMALL_DISK");
    if (small == nullptr) return;
    const juce::File disk (juce::String::fromUTF8 (small));
    Track t;
    t.tags["title"] = { "Small" };
    int refused = 0, whole = 0;
    // Lengths either side of what fits.
    const auto room = disk.getBytesFreeOnVolume();
    for (int k = -40; k <= 8; k += 4)
    {
        const int frames = (int) (room / 4) + k * 1024;
        const auto src = test::write ("small/src.wav", test::fmt ("wav"), 44100, frames, [] (int c, int i) { return test::sine (c, i); });
        t.location = at (src);
        ConvertOptions o;
        o.encode = test::fmt ("wav");
        o.folder = disk;
        o.pattern = "%title%";
        juce::File out;
        juce::String e;
        const bool made = convert (t, o, out, e);
        double length = 0;
        if (made) { Track back; tagio::read (at (out), back, e); length = back.length; }
        const double wanted = frames / 44100.0;
        std::printf ("    %d frames: %s, %.3f of %.3f s, %s\n", frames, made ? "made" : "refused", length, wanted, e.toRawUTF8());
        if (made) CHECK (std::abs (length - wanted) < 0.001 && out.getSize() >= (juce::int64) frames * 4);
        ++(made ? whole : refused);
        out.deleteFile();
        CHECK_EQ (disk.getChildFile (".Small.part.wav").exists(), false);
    }
    CHECK (refused > 0 && whole > 0);
}

//==============================================================================
TEST ("broken sound (0027): a file's samples that aren't numbers are silence, and the equaliser and meter go on")
{
    const auto bad = floatWav ("bad.wav", 48000, 48000, [] (int, int i) { return i == 5000 ? std::numeric_limits<float>::quiet_NaN() : i == 6000 ? std::numeric_limits<float>::infinity() : 0.25f * std::sin ((float) i * 0.1f); });
    Player p;
    p.eq.gainDb[5] = 6.0f;
    p.eq.enabled = true;
    p.eq.changed();
    p.prepareForTest (48000, 512);
    p.play ({ at (bad), 1, 1.0 });
    std::vector<float> l (512), r (512);
    bool finite = true;
    double after = 0;
    for (int k = 0; k < 80; ++k)
    {
        test::waitFor ([&] { return p.bufferedFrames() >= 512; }, 2000);
        p.poll();
        p.renderForTest (l.data(), r.data(), 512);
        for (float v : l) { finite = finite && std::isfinite (v); if (k > 20) after = std::max (after, (double) std::abs (v)); }
    }
    CHECK (finite);
    CHECK (after > 0.1);
    CHECK (std::isfinite (p.loudness.momentary()) && p.loudness.momentary() > -40.0);
    rg::Result g;
    juce::String e;
    CHECK (measure (at (bad), g, e));
    CHECK (std::isfinite (g.loudness) && std::isfinite (g.peak));
}

//==============================================================================
namespace
{
// A tone through the decoder at another rate: how far its level moved, and what was added, in dB.
struct Heard { double level, added; };
Heard through (int from, int to, double hz)
{
    const auto f = floatWav ("tone.wav", from, from, [=] (int, int i) { return (float) (0.5 * std::sin (2.0 * 3.14159265358979323846 * hz * i / from)); });
    auto d = opened (f);
    if (! d) return { 99, 99 };
    d->setOutput (to, 2);
    std::vector<float> x ((size_t) to * 2);
    const int n = d->read (x.data(), to);
    CHECK (std::abs (n - to) <= 1);
    double sx = 0, cx = 0, ss = 0, cc = 0, sc = 0, left = 0;
    const int a = to / 8, b = to - to / 8;
    const double w = 2.0 * 3.14159265358979323846 * hz / to;
    if (hz < to * 0.5)
        for (int i = a; i < b; ++i)
        {
            const double s = std::sin (w * i), c = std::cos (w * i), v = x[(size_t) i * 2];
            sx += v * s; cx += v * c; ss += s * s; cc += c * c; sc += s * c;
        }
    const double det = ss * cc - sc * sc, A = det > 0 ? (sx * cc - cx * sc) / det : 0, B = det > 0 ? (cx * ss - sx * sc) / det : 0;
    for (int i = a; i < b; ++i) { const double v = x[(size_t) i * 2] - A * std::sin (w * i) - B * std::cos (w * i); left += v * v; }
    return { 20.0 * std::log10 (std::sqrt (A * A + B * B) / 0.5 + 1e-12), 10.0 * std::log10 (2.0 * left / (b - a) / 0.25 + 1e-24) };
}
} // namespace

TEST ("resampling (0028): tones to 20 kHz keep their level with nothing added; what's too high for the new rate is gone")
{
    double worstLevel = 0, worstAdded = -300;
    for (auto [from, to] : { std::pair { 44100, 48000 }, { 48000, 44100 }, { 96000, 48000 }, { 44100, 96000 }, { 192000, 44100 } })
        for (double hz : { 100.0, 1000.0, 10000.0, 18000.0, 20000.0, 25000.0, 30000.0 })
        {
            if (hz >= from * 0.5) continue;
            const auto h = through (from, to, hz);
            if (hz < to * 0.5 && hz <= 20000) worstLevel = std::max (worstLevel, std::abs (h.level));
            if (hz <= 20000 || hz > to * 0.5) worstAdded = std::max (worstAdded, h.added);
        }
    std::printf ("    levels within %.4f dB, added at most %.1f dB\n", worstLevel, worstAdded);
    CHECK (worstLevel < 0.01);
    CHECK (worstAdded < -110.0);
}

//==============================================================================
TEST ("updates (0029): a newer release is said in the message line when nothing else is, until it's dismissed")
{
    Controller c (test::scratch().getChildFile ("updates-settings"), false);
    const auto answer = [] (const juce::String& v)
    {
        return "{\"tag_name\":\"v" + v + "\",\"html_url\":\"https://github.com/KallumS/Kalibre-Music-Player/releases/tag/v" + v + "\"}";
    };
    c.heardAboutUpdates (answer (KP_VERSION));
    c.heardAboutUpdates (answer ("0.0.1"));
    c.heardAboutUpdates ("<html>Sign in to this network</html>");
    CHECK (! c.newRelease.has_value());

    MessageLine line (c);
    line.setSize (800, 26);
    juce::Component* button = nullptr;
    for (auto* k : line.getChildren()) if (auto* b = dynamic_cast<juce::Button*> (k); b != nullptr && b->getButtonText().startsWith ("View Release")) button = b;
    CHECK (button != nullptr);
    if (button == nullptr) return;
    c.say ("12 tracks added.");
    c.heardAboutUpdates (answer ("99.0.0"));
    CHECK (c.newRelease.has_value() && c.newRelease->version == "99.0.0");
    CHECK (! button->isVisible());                      // something else is being said
    c.say ({});
    CHECK (button->isVisible() && line.getLocalBounds().contains (button->getBounds()) && button->getWidth() > 60);
    const auto now = juce::Time::getCurrentTime();
    line.mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), { 20.0f, 10.0f }, {}, 0, 0, 0, 0, 0, &line, &line, now, { 20.0f, 10.0f }, now, 1, false });
    CHECK (! button->isVisible() && ! c.newRelease.has_value());
}
