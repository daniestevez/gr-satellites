/* -*- c++ -*- */
/*
 * Copyright 2026 Daniel Estevez <daniel@destevez.net>.
 *
 * This file is part of gr-satellites
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef INCLUDED_SATELLITES_PN_RANGING_SYNC_IMPL_H
#define INCLUDED_SATELLITES_PN_RANGING_SYNC_IMPL_H

#include <satellites/pn_ranging_sync.h>
#include <array>

namespace gr {
namespace satellites {

class pn_ranging_sync_impl : public pn_ranging_sync
{
private:
    const double d_t;
    double d_k1;
    double d_k2;
    const int d_chips_per_integration;
    double d_rate_inst;
    double d_rate_avg;
    const double d_max_rate;
    const double d_min_rate;
    double d_phase = 0.0;
    uint64_t d_total_chips = 0;
    float d_current_chip = 0.0;
    int d_chips_integrated = 0;
    float d_in_phase = 0.0;
    float d_quadrature = 0.0;
    std::array<float, 7> d_c2 = {};
    std::array<float, 11> d_c3 = {};
    std::array<float, 15> d_c4 = {};
    std::array<float, 19> d_c5 = {};
    std::array<float, 23> d_c6 = {};

    static constexpr std::array<float, 7> k_c2 = { 1.0f,  1.0f, 1.0f, -1.0f,
                                                   -1.0f, 1.0f, -1.0f };
    static constexpr std::array<float, 11> k_c3 = { 1.0f,  1.0f,  1.0f, -1.0f,
                                                    -1.0f, -1.0f, 1.0f, -1.0f,
                                                    1.0f,  1.0f,  -1.0f };
    static constexpr std::array<float, 15> k_c4 = { 1.0f,  1.0f,  1.0f,  1.0f,  -1.0f,
                                                    -1.0f, -1.0f, 1.0f,  -1.0f, -1.0f,
                                                    1.0f,  1.0f,  -1.0f, 1.0f,  -1.0f };
    static constexpr std::array<float, 19> k_c5 = { 1.0f,  1.0f,  1.0f,  1.0f,  -1.0f,
                                                    1.0f,  -1.0f, 1.0f,  -1.0f, -1.0f,
                                                    -1.0f, -1.0f, 1.0f,  1.0f,  -1.0f,
                                                    1.0f,  1.0f,  -1.0f, -1.0f };
    static constexpr std::array<float, 23> k_c6 = {
        1.0f, 1.0f, 1.0f,  1.0f,  1.0f, -1.0f, 1.0f, -1.0f, 1.0f,  1.0f,  -1.0f, -1.0f,
        1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f
    };

public:
    pn_ranging_sync_impl(double samples_per_chip,
                         int chips_per_integration,
                         double loop_bandwidth,
                         double max_deviation);
    ~pn_ranging_sync_impl() override;

    int general_work(int noutput_items,
                     gr_vector_int& ninput_items,
                     gr_vector_const_void_star& input_items,
                     gr_vector_void_star& output_items) override;
};

} // namespace satellites
} // namespace gr

#endif /* INCLUDED_SATELLITES_PN_RANGING_SYNC_IMPL_H */
