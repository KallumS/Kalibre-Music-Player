#include "Updates.h"

#include <nlohmann/json.hpp>

#include <array>

namespace kp::updates
{

namespace
{
using Version = std::array<int, 3>;

std::optional<Version> parse (const std::string& s)
{
    Version v { 0, 0, 0 };
    size_t part = 0;
    int digits = 0;
    for (char c : s)
    {
        if (c == '.')
        {
            if (digits == 0 || ++part > 2) return std::nullopt;
            digits = 0;
        }
        else if (c >= '0' && c <= '9' && ++digits <= 6) v[part] = v[part] * 10 + (c - '0');
        else return std::nullopt;
    }
    if (part != 2 || digits == 0) return std::nullopt;
    return v;
}
} // namespace

bool newer (const std::string& a, const std::string& b)
{
    const auto x = parse (a), y = parse (b);
    return x && y && *x > *y;
}

std::optional<Release> read (const std::string& text)
{
    const auto j = nlohmann::json::parse (text, nullptr, false);
    if (! j.is_object()) return std::nullopt;
    const auto words = [&j] (const char* key) { auto it = j.find (key); return it != j.end() && it->is_string() ? it->get<std::string>() : std::string(); };
    const auto on = [&j] (const char* key) { auto it = j.find (key); return it != j.end() && it->is_boolean() && it->get<bool>(); };
    if (on ("draft") || on ("prerelease")) return std::nullopt;
    const auto tag = words ("tag_name"), page = words ("html_url");
    if (tag.empty() || tag[0] != 'v' || ! parse (tag.substr (1))) return std::nullopt;
    if (page.rfind ("https://github.com/KallumS/Kalibre-Music-Player/", 0) != 0) return std::nullopt;
    return Release { tag.substr (1), page };
}

} // namespace kp::updates
