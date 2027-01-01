#include "Library.h"
#include "SafeJson.h"
#include "TitleFormat.h"

#include <algorithm>
#include <map>
#include <unordered_set>

namespace kp
{
using json = nlohmann::json;

namespace
{
// Whether a track is somewhere in a folder (its file, or the archive it's in).
bool under (const std::string& loc, std::string_view folder)
{
    while (! folder.empty() && (folder.back() == '/' || folder.back() == '\\')) folder.remove_suffix (1);
    const auto c = location::container (loc);
    return c.size() > folder.size() && c.compare (0, folder.size(), folder) == 0 && (c[folder.size()] == '/' || c[folder.size()] == '\\');
}

// As text. What isn't UTF-8 (an old file's name or tag) is kept as the replacement
// character: the library is saved whatever it holds (0025).
std::string text (const json& j) { return j.dump (-1, ' ', false, json::error_handler_t::replace); }
} // namespace

const Track* Library::find (const std::string& l) const
{
    auto it = byLocation.find (l);
    return it == byLocation.end() ? nullptr : &all[it->second];
}

void Library::put (Track t)
{
    ++rev;
    auto it = byLocation.find (t.location);
    if (it != byLocation.end())
    {
        auto& old = all[it->second];
        if (t.added == 0) t.added = old.added;
        old = std::move (t);
        return;
    }
    byLocation[t.location] = all.size();
    all.push_back (std::move (t));
}

bool Library::remove (const std::string& l)
{
    auto it = byLocation.find (l);
    if (it == byLocation.end()) return false;
    all.erase (all.begin() + (std::ptrdiff_t) it->second);
    reindex();
    ++rev;
    return true;
}

int Library::remove (const std::vector<std::string>& gone)
{
    const std::unordered_set<std::string> those (gone.begin(), gone.end());
    const auto before = all.size();
    all.erase (std::remove_if (all.begin(), all.end(), [&] (const Track& t) { return those.count (t.location) > 0; }), all.end());
    const int removed = (int) (before - all.size());
    if (removed > 0) { reindex(); ++rev; }
    return removed;
}

bool Library::isAway (const std::string& l) const
{
    return std::any_of (away.begin(), away.end(), [&l] (const std::string& f) { return under (l, f); });
}

bool Library::isWatched (const std::string& l) const
{
    return std::any_of (folders.begin(), folders.end(), [&l] (const std::string& f) { return under (l, f); });
}

size_t Library::shown() const
{
    if (away.empty()) return all.size();
    return (size_t) std::count_if (all.begin(), all.end(), [this] (const Track& t) { return ! isAway (t.location); });
}

int Library::removeUnder (const std::string& folder)
{
    const auto before = all.size();
    all.erase (std::remove_if (all.begin(), all.end(), [&] (const Track& t) { return under (t.location, folder); }), all.end());
    const int removed = (int) (before - all.size());
    if (removed > 0) { reindex(); ++rev; }
    return removed;
}

bool Library::move (const std::string& from, const std::string& to)
{
    auto it = byLocation.find (from);
    if (it == byLocation.end() || from == to) return false;
    const auto index = it->second;
    if (auto other = byLocation.find (to); other != byLocation.end())
    {
        all.erase (all.begin() + (std::ptrdiff_t) other->second);
        reindex();
        return move (from, to);
    }
    all[index].location = to;
    byLocation.erase (it);
    byLocation[to] = index;
    ++rev;
    return true;
}

void Library::reindex()
{
    byLocation.clear();
    for (size_t k = 0; k < all.size(); ++k) byLocation[all[k].location] = k;
}

const std::string& Library::defaultSortPattern()
{
    static const std::string p = "%album artist%|%date%|%album%|%discnumber%|%tracknumber%|%title%";
    return p;
}

void Library::setPlays (const Track& t)
{
    const auto it = byLocation.find (t.location);
    if (it == byLocation.end()) return;
    auto& mine = all[it->second];
    mine.plays = t.plays;
    mine.firstPlayed = t.firstPlayed;
    mine.lastPlayed = t.lastPlayed;
}

std::vector<size_t> Library::search (const Query& q, const std::string& defaultSort) const
{
    std::vector<size_t> out;
    for (size_t k = 0; k < all.size(); ++k)
        if ((away.empty() || ! isAway (all[k].location)) && q.matches (all[k])) out.push_back (k);
    const auto& pattern = q.sortPattern().empty() ? defaultSort : q.sortPattern();
    if (! pattern.empty()) sortByPattern (out, all, pattern, q.sortDescending());
    return out;
}

//==============================================================================
namespace
{
json toJ (const Track& t)
{
    json j;
    j["l"] = t.location;
    json tags = json::object();
    for (auto& [k, v] : t.tags) tags[k] = v;
    j["t"] = tags;
    j["len"] = t.length;
    j["sr"] = t.sampleRate;
    j["ch"] = t.channels;
    if (t.bitsPerSample) j["bps"] = t.bitsPerSample;
    if (t.bitrate) j["br"] = t.bitrate;
    j["c"] = t.codec;
    j["size"] = t.fileSize;
    j["mod"] = t.modified;
    j["add"] = t.added;
    return j;
}

bool fromJ (const json& j, Track& t, int* bad = nullptr)
{
    if (! j.is_object() || ! j.contains ("l")) return false;
    t.location = safeValue<std::string> (j, "l", "", bad);
    t.tags.clear();
    if (auto it = j.find ("t"); it != j.end() && it->is_object())
        for (auto& [k, v] : it->items())
            if (v.is_array())
                for (auto& x : v) if (x.is_string()) t.tags[k].push_back (x.get<std::string>());
    t.length = safeValue (j, "len", 0.0, bad);
    t.sampleRate = safeValue (j, "sr", 0, bad);
    t.channels = safeValue (j, "ch", 0, bad);
    t.bitsPerSample = safeValue (j, "bps", 0, bad);
    t.bitrate = safeValue (j, "br", 0, bad);
    t.codec = safeValue<std::string> (j, "c", "", bad);
    t.fileSize = safeValue (j, "size", (std::int64_t) 0, bad);
    t.modified = safeValue (j, "mod", (std::int64_t) 0, bad);
    t.added = safeValue (j, "add", (std::int64_t) 0, bad);
    return ! t.location.empty();
}
} // namespace

std::string trackToJson (const Track& t) { return text (toJ (t)); }

bool trackFromJson (const std::string& s, Track& t)
{
    auto j = json::parse (s, nullptr, false);
    return ! j.is_discarded() && fromJ (j, t);
}

std::string Library::toJson() const
{
    json j;
    j["version"] = 1;
    j["folders"] = folders;
    if (! away.empty()) j["away"] = away;
    json list = json::array();
    for (auto& t : all) list.push_back (toJ (t));
    j["tracks"] = std::move (list);
    return text (j);
}

bool Library::fromJson (const std::string& s, int* damaged)
{
    const auto j = json::parse (s, nullptr, false);
    if (j.is_discarded() || ! j.is_object() || (! j.contains ("tracks") && ! j.contains ("folders"))) return false;
    int bad = 0;
    for (auto [key, list] : { std::pair { "folders", &folders }, std::pair { "away", &away } })
    {
        list->clear();
        if (auto it = j.find (key); it != j.end() && it->is_array())
            for (auto& f : *it) { if (f.is_string()) list->push_back (f.get<std::string>()); else ++bad; }
        else if (it != j.end() && ! it->is_null()) ++bad;
    }
    all.clear();
    if (auto it = j.find ("tracks"); it != j.end() && it->is_array())
        for (auto& x : *it)
        {
            Track t;
            if (fromJ (x, t, &bad)) all.push_back (std::move (t));
            else ++bad;
        }
    else if (it != j.end() && ! it->is_null()) ++bad;
    reindex();
    ++rev;
    if (damaged) *damaged = bad;
    return true;
}

//==============================================================================
std::vector<std::string> fieldValues (const Track& t, const std::string& field)
{
    if (field.find ('%') != std::string::npos || field.find ('$') != std::string::npos)
    {
        auto [v, truth] = tf::compiled (field)->evalWithTruth (tf::TrackFields (t));
        if (! truth || v.empty()) return {};
        return { v };
    }
    const auto f = lower (field);
    // Fields made from others (album artist falls back to artist, year from the date) through title formatting.
    if (f == "album artist" || f == "year" || f == "artist" || f == "tracknumber" || f == "discnumber" || f == "codec"
        || f == "directoryname" || f == "samplerate" || f == "bitspersample" || f == "channels"
        || f == "play_count" || f == "first_played" || f == "last_played")
    {
        if (f == "artist" && t.has ("artist")) return t.tags.at ("artist");
        std::string v;
        if (tf::TrackFields (t).field (f, v)) return { v };
        return {};
    }
    auto it = t.tags.find (f);
    if (it == t.tags.end()) return {};
    return it->second;
}

std::vector<Facet> facets (const std::vector<const Track*>& tracks, const std::string& field)
{
    std::map<std::string, std::pair<std::string, int>> counts;   // lower-case key -> first spelling, count
    int none = 0;
    for (auto* t : tracks)
    {
        auto values = fieldValues (*t, field);
        if (values.empty()) { ++none; continue; }
        std::sort (values.begin(), values.end());
        values.erase (std::unique (values.begin(), values.end()), values.end());
        for (auto& v : values)
        {
            auto& c = counts[lower (v)];
            if (c.first.empty()) c.first = v;
            ++c.second;
        }
    }
    std::vector<Facet> out;
    for (auto& [k, c] : counts) out.push_back ({ c.first, c.second });
    std::sort (out.begin(), out.end(), [] (const Facet& a, const Facet& b) { return naturalCompare (a.value, b.value) < 0; });
    if (none > 0) out.insert (out.begin(), Facet { noValue(), none });
    return out;
}

bool hasFacetValue (const Track& t, const std::string& field, const std::string& value)
{
    auto values = fieldValues (t, field);
    if (value == noValue()) return values.empty();
    for (auto& v : values) if (equalsIgnoringCase (v, value)) return true;
    return false;
}

} // namespace kp
