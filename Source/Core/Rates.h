/*
    Rates - which of the rates an output offers suits a song best
    (decision 0042). No JUCE in here.
*/

#pragma once

#include <algorithm>
#include <vector>

namespace kp
{

// The song's own, if it's offered. If not: the least that's a multiple of it (44.1 to 88.2), then the
// next above, which loses nothing (88.2 to 96); with none above, the most it's a multiple of, CD's
// rate at least (352.8 to 176.4), then the highest.
// 0 if none's offered.
inline int bestRate (int song, std::vector<int> offered)
{
    std::sort (offered.begin(), offered.end());
    if (offered.empty() || song <= 0) return 0;
    for (int r : offered) if (r == song) return r;
    for (int r : offered) if (r > song && r % song == 0) return r;
    for (int r : offered) if (r > song) return r;
    for (auto r = offered.rbegin(); r != offered.rend(); ++r) if (*r < song && *r >= 44100 && song % *r == 0) return *r;
    return offered.back();
}

} // namespace kp
