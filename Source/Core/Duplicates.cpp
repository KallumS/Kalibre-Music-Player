#include "Duplicates.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace kp::duplicates
{

namespace
{
// U+00C0 to U+00FF without their accents ("\xC3" and then 0x80 to 0xBF in UTF-8).
constexpr const char* unaccented[64] {
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "th", "ss",
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "th", "y" };

void sortGroups (std::vector<Group>& groups)
{
    for (auto& g : groups) std::stable_sort (g.begin(), g.end(), [] (const Track* a, const Track* b) { return better (*a, *b); });
    auto key = [] (const Group& g) { return std::tuple (plain (g[0]->first ("artist")), plain (g[0]->first ("title")), g[0]->location); };
    std::sort (groups.begin(), groups.end(), [&] (const Group& a, const Group& b) { return key (a) < key (b); });
}
} // namespace

std::string plain (const std::string& name)
{
    std::string out;
    bool space = false;
    auto add = [&] (const char* s) { if (space && ! out.empty()) out += ' '; space = false; out += s; };
    for (size_t i = 0; i < name.size(); ++i)
    {
        const auto c = (unsigned char) name[i];
        const auto next = i + 1 < name.size() ? (unsigned char) name[i + 1] : 0;
        if (c < 0x80)
        {
            const char one[2] { (char) std::tolower (c), 0 };
            if (std::isalnum (c)) add (one);
            else if (c == '&') { space = true; add ("and"); space = true; }
            else if (c != '\'') space = true;    // "Don't", "Dont"
            continue;
        }
        if (c == 0xC3 && next >= 0x80 && next <= 0xBF) { add (unaccented[next - 0x80]); ++i; continue; }
        // An accent written as a letter of its own (U+0300 to U+036F), as the Mac's file names have them.
        if ((c == 0xCC && next >= 0x80) || (c == 0xCD && next >= 0x80 && next <= 0xAF)) { ++i; continue; }
        // Curled quotes, dashes and the like (U+2010 to U+203F).
        if (c == 0xE2 && next == 0x80 && i + 2 < name.size())
        {
            const auto last = (unsigned char) name[i + 2];
            if (last != 0x98 && last != 0x99) space = true;
            i += 2;
            continue;
        }
        const char one[2] { (char) c, 0 };
        add (one);
    }
    if (out.rfind ("the ", 0) == 0) out.erase (0, 4);
    // A name that's nothing but punctuation ("?", "!!!") is itself.
    return out.empty() ? lower (trim (name)) : out;
}

bool better (const Track& a, const Track& b)
{
    auto worth = [] (const Track& t)
    {
        size_t words = 0;
        for (auto& [k, v] : t.tags) if (! v.empty()) ++words;
        return std::tuple (t.bitsPerSample > 0, t.bitsPerSample, t.sampleRate, t.bitrate, words);
    };
    const auto x = worth (a), y = worth (b);
    if (x != y) return x > y;
    if (a.added != b.added) return a.added < b.added;
    return a.location < b.location;
}

std::vector<Group> bySong (const std::vector<const Track*>& tracks)
{
    std::map<std::pair<std::string, std::string>, Group> named;
    for (auto* t : tracks)
    {
        const auto title = plain (t->first ("title"));
        if (title.empty() || t->length <= 0) continue;
        named[{ plain (t->joined ("artist")), title }].push_back (t);
    }
    std::vector<Group> out;
    for (auto& [name, all] : named)
    {
        if (all.size() < 2) continue;
        // One name can be several recordings: a length more than two seconds from the shortest's is another.
        std::sort (all.begin(), all.end(), [] (const Track* a, const Track* b) { return a->length < b->length; });
        Group g;
        for (auto* t : all)
        {
            if (! g.empty() && t->length - g.front()->length > 2.0) { if (g.size() > 1) out.push_back (g); g.clear(); }
            g.push_back (t);
        }
        if (g.size() > 1) out.push_back (g);
    }
    sortGroups (out);
    return out;
}

std::vector<const Track*> worthHearing (const std::vector<const Track*>& tracks)
{
    Group all;
    for (auto* t : tracks) if (t->length > 0) all.push_back (t);
    auto key = [] (const Track* t) { return std::tuple (t->sampleRate, t->channels, t->length); };
    std::sort (all.begin(), all.end(), [&] (const Track* a, const Track* b) { return key (a) < key (b); });
    auto closeTo = [] (const Track* a, const Track* b) { return a->sampleRate == b->sampleRate && a->channels == b->channels && std::abs (a->length - b->length) < 0.1; };
    Group out;
    for (size_t k = 0; k < all.size(); ++k)
        if ((k > 0 && closeTo (all[k - 1], all[k])) || (k + 1 < all.size() && closeTo (all[k], all[k + 1]))) out.push_back (all[k]);
    return out;
}

std::vector<Group> bySound (const std::vector<const Track*>& tracks, const std::unordered_map<std::string, std::string>& prints)
{
    std::map<std::string, Group> alike;
    for (auto* t : tracks)
        if (auto it = prints.find (t->location); it != prints.end() && ! it->second.empty()) alike[it->second].push_back (t);
    std::vector<Group> out;
    for (auto& [print, g] : alike) if (g.size() > 1) out.push_back (g);
    sortGroups (out);
    return out;
}

} // namespace kp::duplicates
