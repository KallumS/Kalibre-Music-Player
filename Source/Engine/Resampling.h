/*
    Resampling - one setting for every change of sample rate, playing or
    converting (decision 0028): libswresample with a long Kaiser filter.
    Measured on tones: levels to 20 kHz within 0.001 dB, and what it adds
    more than 120 dB down (the shorter filter before it lost 0.5 dB at
    20 kHz and added false tones 25 dB down).
*/

#pragma once

extern "C"
{
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

namespace kp
{

// Between swr_alloc_set_opts2 and swr_init.
inline void bestResampling (SwrContext* swr)
{
    av_opt_set_int (swr, "filter_type", SWR_FILTER_TYPE_KAISER, 0);
    av_opt_set_double (swr, "kaiser_beta", 12.265, 0);
    av_opt_set_int (swr, "filter_size", 192, 0);
    av_opt_set_int (swr, "phase_shift", 10, 0);
    av_opt_set_int (swr, "linear_interp", 1, 0);
    av_opt_set_double (swr, "cutoff", 0.9594, 0);
}

} // namespace kp
