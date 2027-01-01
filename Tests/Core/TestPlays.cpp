// What's been listened to: counts, history, and what columns and queries make of them (0040).
#include "Check.h"
#include "Library.h"
#include "Plays.h"
#include "TitleFormat.h"

using namespace kp;

namespace
{
Track song (const std::string& location, const std::string& title, const std::string& artist = "Air")
{
    Track t;
    t.location = location;
    t.tags["title"] = { title };
    if (! artist.empty()) t.tags["artist"] = { artist };
    return t;
}
constexpr std::int64_t day = 86400000, start = 1700000000000;
} // namespace

TEST ("plays (0040): counted with the first and last time, in order; a renamed file keeps them")
{
    Plays p;
    p.add (song ("/a.flac", "One"), start);
    p.add (song ("/b.flac", "Two", ""), start + day);
    p.add (song ("/a.flac", "One"), start + 2 * day);
    CHECK_EQ (p.of ("/a.flac").count, 2);
    CHECK_EQ (p.of ("/a.flac").first, start);
    CHECK_EQ (p.of ("/a.flac").last, start + 2 * day);
    CHECK_EQ (p.of ("/none.flac").count, 0);
    CHECK_EQ (p.history().size(), (size_t) 3);
    CHECK_EQ (p.history()[1].title, std::string ("Two"));
    CHECK_EQ (p.history()[1].artist, std::string());

    p.move ("/a.flac", "/b.flac");   // in place of another song: its own plays, not the other's
    CHECK_EQ (p.of ("/b.flac").count, 2);
    CHECK_EQ (p.of ("/a.flac").count, 0);
    CHECK_EQ (p.history()[0].location, std::string ("/b.flac"));

    p.removeFromHistory ({ p.history()[0] });
    CHECK_EQ (p.history().size(), (size_t) 2);
    p.clearHistory();
    CHECK_EQ (p.of ("/b.flac").count, 2);
    p.reset ("/b.flac");
    CHECK_EQ (p.of ("/b.flac").count, 0);
}

TEST ("plays (0040): the history has an end, the counts don't; kept and read back; what's damaged is passed over")
{
    Plays p;
    for (int k = 0; k < (int) Plays::longest + 10; ++k) p.add (song ("/a.flac", std::to_string (k)), start + k);
    CHECK_EQ (p.history().size(), Plays::longest);
    CHECK_EQ (p.history().front().title, std::string ("10"));
    CHECK_EQ (p.of ("/a.flac").count, (int) Plays::longest + 10);

    Plays again;
    int bad = -1;
    CHECK (again.fromJson (p.toJson(), &bad));
    CHECK_EQ (bad, 0);
    CHECK (again.history() == p.history());
    CHECK_EQ (again.of ("/a.flac").count, p.of ("/a.flac").count);

    CHECK (again.fromJson (R"({"counts":{"/a":[3,1,2],"/b":"x","/c":[1,2]},"history":[{"l":"/a","t":"A","a":"B","w":5},7]})", &bad));
    CHECK (bad > 0);
    CHECK_EQ (again.of ("/a").count, 3);
    CHECK_EQ (again.history().size(), (size_t) 1);
    for (const char* no : { "", "[1]", "{}", "{\"tracks\":[]}" }) CHECK (! again.fromJson (no));
    Plays odd;
    odd.add (song ("/caf\xe9.flac", "caf\xe9"), start);   // not UTF-8
    CHECK (! odd.toJson().empty());
}

TEST ("plays (0040): half a song counts, four minutes of a long one, a minute of one of unknown length")
{
    CHECK_EQ (secondsToCount (200), 100.0);
    CHECK_EQ (secondsToCount (3600), 240.0);
    CHECK_EQ (secondsToCount (0), 60.0);
}

TEST ("plays (0040): in patterns and queries")
{
    Plays p;
    Library lib;
    const std::int64_t now = start + 30 * day;
    p.add (song ("/often", "Often"), now - 20 * day);
    p.add (song ("/often", "Often"), now - 10 * day);
    p.add (song ("/lately", "Lately"), now - day);
    for (auto t : { song ("/often", "Often"), song ("/lately", "Lately"), song ("/never", "Never") }) { p.stamp (t); lib.put (t); }
    auto found = [&] (const char* q)
    {
        std::string out;
        for (auto i : lib.search (Query (q, now))) out += lib.tracks()[i].first ("title") + " ";
        return out;
    };
    CHECK_EQ (found ("play_count GREATER 0 SORT DESCENDING BY %play_count%"), std::string ("Often Lately "));
    CHECK_EQ (found ("play_count EQUAL 0"), std::string ("Never "));
    CHECK_EQ (found ("last_played MISSING"), std::string ("Never "));
    CHECK_EQ (found ("last_played PRESENT SORT DESCENDING BY %last_played%"), std::string ("Lately Often "));
    CHECK_EQ (found ("last_played DURING LAST 1 WEEK"), std::string ("Lately "));
    CHECK_EQ (found ("first_played DURING LAST 15 DAYS"), std::string ("Lately "));
    CHECK_EQ (found ("last_played AFTER 2023-01-01 AND play_count LESS 2"), std::string ("Lately "));
    CHECK_EQ (tf::format ("%play_count%[ %last_played%]", *lib.find ("/never")), std::string ("0"));
    const auto when = tf::format ("%last_played%", *lib.find ("/lately"));
    CHECK_EQ (when.size(), std::string ("2023-12-13 22:13").size());
    CHECK (when.rfind ("2023-12-1", 0) == 0);
}
