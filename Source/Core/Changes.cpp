#include "Changes.h"
#include "SafeJson.h"

#include <algorithm>
#include <set>

namespace kp
{
using json = nlohmann::json;

namespace
{
std::vector<std::string> valuesIn (const Tags& t, const std::string& field)
{
    const auto it = t.find (field);
    return it == t.end() ? std::vector<std::string> {} : it->second;
}

std::set<std::string> fieldsOf (const Tags& a, const Tags& b)
{
    std::set<std::string> out;
    for (auto* t : { &a, &b }) for (auto& [k, v] : *t) out.insert (k);
    return out;
}

json toJ (const Tags& t)
{
    auto j = json::object();
    for (auto& [k, v] : t) j[k] = v;
    return j;
}

Tags tagsFrom (const json& j, const char* key, int& bad)
{
    Tags t;
    const auto it = j.find (key);
    if (it == j.end() || ! it->is_object()) { ++bad; return t; }
    for (auto& [k, v] : it->items())
        if (v.is_array()) { for (auto& x : v) if (x.is_string()) t[k].push_back (x.get<std::string>()); else ++bad; }
        else ++bad;
    return t;
}
} // namespace

TagChange tagChange (const std::string& location, const Tags& before, const Tags& after)
{
    TagChange c;
    c.location = location;
    for (auto& f : fieldsOf (before, after))
    {
        auto b = valuesIn (before, f), a = valuesIn (after, f);
        if (a == b) continue;
        if (! b.empty()) c.before[f] = std::move (b);
        if (! a.empty()) c.after[f] = std::move (a);
    }
    return c;
}

std::vector<std::string> applyChange (TagChange& c, Tags& now, bool back)
{
    std::vector<std::string> since;
    for (auto& f : fieldsOf (c.before, c.after))
    {
        const auto want = valuesIn (back ? c.before : c.after, f), left = valuesIn (back ? c.after : c.before, f);
        const auto is = valuesIn (now, f);
        if (is == want) continue;
        if (is != left)
        {
            since.push_back (f);
            c.before.erase (f);
            c.after.erase (f);
        }
        else if (want.empty()) now.erase (f);
        else now[f] = want;
    }
    return since;
}

void Changes::add (ChangeStep s, bool join)
{
    if (s.size() == 0) return;
    redo.clear();
    if (join && ! undo.empty() && undo.back().title == s.title && undo.back().moves.empty() && s.moves.empty())
    {
        auto& last = undo.back();
        last.when = s.when;
        for (auto& c : s.tags)
        {
            // Written to again: from what it was at first to what it is now.
            const auto it = std::find_if (last.tags.begin(), last.tags.end(), [&c] (const TagChange& x) { return x.location == c.location; });
            if (it == last.tags.end()) { last.tags.push_back (std::move (c)); continue; }
            for (auto& f : fieldsOf (c.before, c.after))
            {
                const bool had = it->before.count (f) || it->after.count (f);
                if (! had && c.before.count (f)) it->before[f] = c.before[f];
                if (c.after.count (f)) it->after[f] = c.after[f]; else it->after.erase (f);
            }
            *it = tagChange (it->location, it->before, it->after);
        }
    }
    else undo.push_back (std::move (s));
    size_t files = 0;
    for (auto& x : undo) files += x.size();
    while (undo.size() > 1 && (undo.size() > longest || files > most)) { files -= undo.front().size(); undo.erase (undo.begin()); }
}

void Changes::follow (const std::string& from, const std::string& to)
{
    for (auto* list : { &undo, &redo })
        for (auto& s : *list)
            for (auto& c : s.tags) if (c.location == from) c.location = to;
}

std::string Changes::toJson() const
{
    json j;
    j["version"] = 1;
    for (auto [key, list] : { std::pair { "undo", &undo }, std::pair { "redo", &redo } })
    {
        auto steps = json::array();
        for (auto& s : *list)
        {
            json x { { "t", s.title }, { "w", s.when } };
            auto tags = json::array(), moves = json::array();
            for (auto& c : s.tags) tags.push_back ({ { "l", c.location }, { "b", toJ (c.before) }, { "a", toJ (c.after) } });
            for (auto& m : s.moves) moves.push_back ({ { "f", m.from }, { "t", m.to } });
            x["tags"] = std::move (tags);
            x["moves"] = std::move (moves);
            steps.push_back (std::move (x));
        }
        j[key] = std::move (steps);
    }
    return j.dump (-1, ' ', false, json::error_handler_t::replace);
}

bool Changes::fromJson (const std::string& text, int* damaged)
{
    const auto j = json::parse (text, nullptr, false);
    if (j.is_discarded() || ! j.is_object() || ! j.contains ("undo")) return false;
    int bad = 0;
    for (auto [key, list] : { std::pair { "undo", &undo }, std::pair { "redo", &redo } })
    {
        list->clear();
        const auto it = j.find (key);
        if (it == j.end() || ! it->is_array()) { ++bad; continue; }
        for (auto& x : *it)
        {
            if (! x.is_object()) { ++bad; continue; }
            ChangeStep s;
            const int before = bad;
            s.title = safeValue<std::string> (x, "t", "", &bad);
            s.when = safeValue (x, "w", (std::int64_t) 0, &bad);
            if (auto t = x.find ("tags"); t != x.end() && t->is_array())
                for (auto& c : *t)
                {
                    const auto l = safeValue<std::string> (c, "l", "", &bad);
                    if (l.empty()) { ++bad; continue; }
                    auto b = tagsFrom (c, "b", bad), a = tagsFrom (c, "a", bad);
                    s.tags.push_back ({ l, std::move (b), std::move (a) });
                }
            if (auto m = x.find ("moves"); m != x.end() && m->is_array())
                for (auto& c : *m)
                {
                    FileMove f { safeValue<std::string> (c, "f", "", &bad), safeValue<std::string> (c, "t", "", &bad) };
                    if (! f.from.empty() && ! f.to.empty()) s.moves.push_back (std::move (f)); else ++bad;
                }
            // Files are changed by what's in here: a step that isn't whole isn't used.
            if (bad == before && s.size() > 0) list->push_back (std::move (s));
        }
    }
    if (damaged) *damaged = bad;
    return true;
}

} // namespace kp
