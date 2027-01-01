// Songs in the library more than once (0044).
#include "Check.h"
#include "Duplicates.h"
#include "Plays.h"

using namespace kp;

namespace
{
Track song (const char* where, const char* artist, const char* title, double length, int bits = 16, int rate = 44100, int kbps = 900)
{
    Track t;
    t.location = where;
    t.set ("artist", artist);
    t.set ("title", title);
    t.length = length;
    t.bitsPerSample = bits;
    t.sampleRate = rate;
    t.bitrate = kbps;
    t.channels = 2;
    return t;
}
std::vector<const Track*> all (const std::vector<Track>& v) { std::vector<const Track*> out; for (auto& t : v) out.push_back (&t); return out; }
std::string names (const std::vector<duplicates::Group>& groups)
{
    std::string out;
    for (auto& g : groups) { for (auto* t : g) out += t->location; out += ";"; }
    return out;
}
} // namespace

TEST ("duplicates (0044): names are compared without capitals, accents, punctuation or a leading The")
{
    using duplicates::plain;
    CHECK_EQ (plain ("The Beatles"), plain ("BEATLES"));
    CHECK_EQ (plain ("Beyonc\xc3\xa9"), plain ("Beyonce\xcc\x81"));
    CHECK_EQ (plain ("Beyonc\xc3\xa9"), plain ("beyonce"));
    CHECK_EQ (plain ("Don\xe2\x80\x99t Stop"), plain ("Dont  stop!"));
    CHECK_EQ (plain ("Simon & Garfunkel"), plain ("Simon and Garfunkel"));
    CHECK (plain ("?") != plain ("!"));
    CHECK (plain ("Song (Live)") != plain ("Song"));
    CHECK (! plain ("\xe6\xa1\x9c").empty());                    // (written in other letters)
    CHECK (plain ("\xe6\xa1\x9c") != plain ("\xe6\xa1\x9d"));
}

TEST ("duplicates (0044): the same song is one title, artist and length, the best copy first")
{
    const std::vector<Track> t { song ("a", "Miles Davis", "So What", 545.0, 0, 44100, 320), song ("b", "miles davis", "So what", 545.9, 24, 96000), song ("c", "Miles Davis", "So What", 546.1),
                                 song ("d", "Miles Davis", "So What", 561.0), song ("e", "Miles Davis", "So What (Live)", 545.0), song ("f", "Bill Evans", "So What", 545.0),
                                 song ("g", "", "", 545.0), song ("h", "", "", 545.0), song ("i", "ABBA", "SOS", 200.0), song ("j", "Abba", "S.O.S.", 201.0), song ("k", "Abba", "SOS", 0) };
    // "S.O.S." is spelt out, and isn't SOS to it: better missed than wrong.
    CHECK_EQ (names (duplicates::bySong (all (t))), std::string ("bca;"));
    // Each is no more than two seconds from the next, but the first and last are four apart.
    const std::vector<Track> u { song ("a", "X", "Y", 100.0), song ("b", "X", "Y", 102.0), song ("c", "X", "Y", 104.0), song ("d", "X", "Y", 105.0) };
    CHECK_EQ (names (duplicates::bySong (all (u))), std::string ("ab;cd;"));
}

TEST ("duplicates (0044): only those of one length and rate are worth hearing, and prints that match are the same sound")
{
    const std::vector<Track> t { song ("a", "", "", 100.00), song ("b", "X", "Y", 100.05), song ("c", "", "", 100.02, 16, 48000), song ("d", "", "", 130.0), song ("e", "", "", 100.5) };
    std::string worth;
    for (auto* x : duplicates::worthHearing (all (t))) worth += x->location;
    CHECK_EQ (worth, std::string ("ab"));
    CHECK_EQ (names (duplicates::bySound (all (t), { { "a", "1" }, { "b", "1" }, { "c", "2" }, { "d", "" }, { "e", "" } })), std::string ("ba;"));
}

TEST ("duplicates (0044): the plays of a copy that goes are added to the one that's kept")
{
    Plays p;
    Track a = song ("/a", "X", "Y", 100), b = song ("/b", "X", "Y", 100);
    p.add (a, 1000);
    p.add (b, 500);
    p.add (b, 3000);
    p.merge ("/b", "/a");
    CHECK_EQ (p.of ("/a").count, 3);
    CHECK_EQ (p.of ("/a").first, (std::int64_t) 500);
    CHECK_EQ (p.of ("/a").last, (std::int64_t) 3000);
    CHECK_EQ (p.of ("/b").count, 0);
    for (auto& h : p.history()) CHECK_EQ (h.location, std::string ("/a"));
    p.merge ("/a", "/a");
    CHECK_EQ (p.of ("/a").count, 3);
}
