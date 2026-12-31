/*
    SafeJson - a value from a file that may be damaged (decision 0037).
    json's own value() throws when what's there is of another kind (a number
    where a name should be); this gives the fallback, and counts it.

    No JUCE in here.
*/

#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <type_traits>

namespace kp
{

template <typename T>
T safeValue (const nlohmann::json& j, const char* key, T fallback, int* damaged = nullptr)
{
    if (! j.is_object()) { if (damaged) ++*damaged; return fallback; }
    const auto it = j.find (key);
    if (it == j.end()) return fallback;
    if constexpr (std::is_same_v<T, std::string>) { if (it->is_string()) return it->template get<std::string>(); }
    else if constexpr (std::is_integral_v<T>) { if (it->is_number_integer()) return it->template get<T>(); }
    else if (it->is_number()) return it->template get<T>();
    if (damaged) ++*damaged;
    return fallback;
}

} // namespace kp
