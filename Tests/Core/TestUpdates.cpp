#include "Check.h"
#include "Layout.h"
#include "Library.h"
#include "Playlists.h"
#include "Updates.h"

using namespace kp;

TEST ("updates (0029): versions are compared by number, and only whole ones")
{
    CHECK (updates::newer ("0.4.1", "0.4.0"));
    CHECK (updates::newer ("0.10.0", "0.9.9"));
    CHECK (updates::newer ("1.0.0", "0.99.99"));
    CHECK (! updates::newer ("0.4.0", "0.4.0"));
    CHECK (! updates::newer ("0.3.9", "0.4.0"));
    for (auto* odd : { "", "1", "1.0", "1.0.0.0", "1..0", "v1.0.0", "1.0.x", "9999999.0.0", "1.0.0-beta" }) CHECK (! updates::newer (odd, "0.0.1"));
}

TEST ("updates (0029): GitHub's answer is read, and anything else says nothing")
{
    const std::string page = "https://github.com/KallumS/Kalibre-Music-Player/releases/tag/v0.5.0";
    const auto r = updates::read (R"({"tag_name":"v0.5.0","html_url":")" + page + R"(","draft":false,"prerelease":false})");
    CHECK (r.has_value());
    if (r) { CHECK_EQ (r->version, std::string ("0.5.0")); CHECK_EQ (r->page, page); }
    CHECK (! updates::read ("").has_value());
    CHECK (! updates::read (R"({"message":"Not Found"})").has_value());
    CHECK (! updates::read (R"([1,2])").has_value());
    CHECK (! updates::read (R"({"tag_name":5,"html_url":7})").has_value());
    CHECK (! updates::read (R"({"tag_name":"v0.5.0","html_url":"https://example.com/"})").has_value());
    CHECK (! updates::read (R"({"tag_name":"v0.5.0","html_url":")" + page + R"(","prerelease":true})").has_value());
}

TEST ("saving (0025): text that isn't UTF-8 doesn't stop the library, playlists or layout being kept")
{
    Library lib;
    Track t;
    t.location = "/Music/a.flac";
    t.tags["title"] = { "Caf\xe9" };
    lib.put (t);
    Library back;
    CHECK (back.fromJson (lib.toJson()));
    CHECK (back.find ("/Music/a.flac") != nullptr);
    CHECK (! trackToJson (t).empty());

    Playlists p;
    p.create ("Caf\xe9");
    Playlists again;
    CHECK (again.fromJson (p.toJson()));
    CHECK_EQ (again.lists.size(), p.lists.size());
}

TEST ("library (0024): thousands of tracks are taken out at once, not one by one")
{
    Library lib;
    std::vector<std::string> gone;
    for (int k = 0; k < 50000; ++k)
    {
        Track t;
        t.location = "/Music/" + std::to_string (k) + ".flac";
        if (k % 10) gone.push_back (t.location);
        lib.put (std::move (t));
    }
    gone.push_back ("/Music/never there.flac");
    CHECK_EQ (lib.remove (gone), 45000);
    CHECK_EQ (lib.size(), (size_t) 5000);
    CHECK (lib.find ("/Music/20.flac") != nullptr);
    CHECK (lib.find ("/Music/21.flac") == nullptr);
}

TEST ("library (0024): tracks in a folder that's away are kept but not found")
{
    Library lib;
    for (auto* l : { "/Drive/a.flac", "/Drive 2/b.flac", "archive:/Drive/c.zip|d.flac" }) { Track t; t.location = l; lib.put (t); }
    lib.away = { "/Drive" };
    CHECK_EQ (lib.shown(), (size_t) 1);
    const auto found = lib.search (Query ("ALL"));
    CHECK_EQ (found.size(), (size_t) 1);
    if (! found.empty()) CHECK_EQ (lib.tracks()[found[0]].location, std::string ("/Drive 2/b.flac"));
    Library back;
    CHECK (back.fromJson (lib.toJson()));
    CHECK_EQ (back.size(), (size_t) 3);
    CHECK_EQ (back.shown(), (size_t) 1);
}
