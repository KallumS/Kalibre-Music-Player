// Which of an output's rates suits a song (0042).
#include "Check.h"
#include "Rates.h"

using namespace kp;

TEST ("rates (0042): a song's own rate if it's offered, or else the one that suits it best")
{
    const std::vector<int> all { 96000, 44100, 48000, 88200, 192000, 176400 }, few { 44100, 48000, 96000 };
    for (int r : all) CHECK_EQ (bestRate (r, all), r);
    CHECK_EQ (bestRate (22050, few), 44100);
    CHECK_EQ (bestRate (32000, few), 96000);    // three times it
    CHECK_EQ (bestRate (88200, few), 96000);    // never down while there's one above
    CHECK_EQ (bestRate (192000, few), 96000);
    CHECK_EQ (bestRate (352800, all), 176400);
    CHECK_EQ (bestRate (44100, { 48000 }), 48000);
    CHECK_EQ (bestRate (96000, { 44100 }), 44100);
    CHECK_EQ (bestRate (44100, {}), 0);
    CHECK_EQ (bestRate (0, few), 0);
}
