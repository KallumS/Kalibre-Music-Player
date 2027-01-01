#include "Plays.h"
#include "SafeJson.h"
#include "TitleFormat.h"

#include <algorithm>

namespace kp
{
using json = nlohmann::json;

double secondsToCount (double length) { return length > 0 ? std::min (length / 2, 240.0) : 60.0; }

void Plays::add (const Track& t, std::int64_t when)
{
    auto& c = counts[t.location];
    ++c.count;
    if (c.first == 0) c.first = when;
    c.last = std::max (c.last, when);
    heard.push_back ({ t.location, tf::format ("%title%", t), tf::format ("[%artist%]", t), when });
    if (heard.size() > longest) heard.erase (heard.begin(), heard.end() - (std::ptrdiff_t) longest);
}

Plays::Count Plays::of (const std::string& l) const
{
    const auto it = counts.find (l);
    return it == counts.end() ? Count {} : it->second;
}

void Plays::stamp (Track& t) const
{
    const auto c = of (t.location);
    t.plays = c.count;
    t.firstPlayed = c.first;
    t.lastPlayed = c.last;
}

void Plays::move (const std::string& from, const std::string& to)
{
    if (from == to) return;
    counts.erase (to);
    if (auto it = counts.find (from); it != counts.end())
    {
        const auto c = it->second;
        counts.erase (it);
        counts[to] = c;
    }
    for (auto& h : heard) if (h.location == from) h.location = to;
}

void Plays::merge (const std::string& from, const std::string& to)
{
    if (from == to) return;
    if (auto it = counts.find (from); it != counts.end())
    {
        const auto c = it->second;
        counts.erase (it);
        auto& k = counts[to];
        k.first = k.count == 0 ? c.first : c.count == 0 ? k.first : std::min (k.first, c.first);
        k.last = std::max (k.last, c.last);
        k.count += c.count;
    }
    for (auto& h : heard) if (h.location == from) h.location = to;
}

void Plays::reset (const std::string& l) { counts.erase (l); }

void Plays::removeFromHistory (const std::vector<Heard>& those)
{
    std::erase_if (heard, [&] (const Heard& h) { return std::find (those.begin(), those.end(), h) != those.end(); });
}

std::string Plays::toJson() const
{
    json j;
    j["version"] = 1;
    auto c = json::object();
    for (auto& [l, n] : counts) c[l] = { n.count, n.first, n.last };
    j["counts"] = std::move (c);
    auto h = json::array();
    for (auto& x : heard) h.push_back ({ { "l", x.location }, { "t", x.title }, { "a", x.artist }, { "w", x.when } });
    j["history"] = std::move (h);
    return j.dump (-1, ' ', false, json::error_handler_t::replace);   // saved whatever a name holds (0025)
}

bool Plays::fromJson (const std::string& s, int* damaged)
{
    const auto j = json::parse (s, nullptr, false);
    if (j.is_discarded() || ! j.is_object() || (! j.contains ("counts") && ! j.contains ("history"))) return false;
    int bad = 0;
    counts.clear();
    heard.clear();
    if (auto it = j.find ("counts"); it != j.end() && it->is_object())
    {
        for (auto& [l, v] : it->items())
        {
            const bool good = v.is_array() && v.size() == 3 && std::all_of (v.begin(), v.end(), [] (const json& n) { return n.is_number_integer(); });
            if (good && v[0].get<int>() > 0) counts[l] = { v[0].get<int>(), v[1].get<std::int64_t>(), v[2].get<std::int64_t>() };
            else ++bad;
        }
    }
    else ++bad;
    if (auto it = j.find ("history"); it != j.end() && it->is_array())
    {
        for (auto& x : *it)
        {
            Heard h { safeValue<std::string> (x, "l", "", &bad), safeValue<std::string> (x, "t", "", &bad), safeValue<std::string> (x, "a", "", &bad),
                      safeValue (x, "w", (std::int64_t) 0, &bad) };
            if (! h.location.empty()) heard.push_back (std::move (h));
        }
    }
    else ++bad;
    if (damaged) *damaged = bad;
    return true;
}

} // namespace kp
