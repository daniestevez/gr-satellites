/* -*- c++ -*- */
/*
 * Copyright 2026 Daniel Estevez <daniel@destevez.net>
 *
 * This file is part of gr-satellites
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "pn_ranging_sync_impl.h"
#include <gnuradio/io_signature.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gr {
namespace satellites {

pn_ranging_sync::sptr pn_ranging_sync::make(double samples_per_chip,
                                            int chips_per_integration,
                                            double loop_bandwidth,
                                            double max_deviation)
{
    return gnuradio::make_block_sptr<pn_ranging_sync_impl>(
        samples_per_chip, chips_per_integration, loop_bandwidth, max_deviation);
}

static int ios[] = {
    sizeof(float), sizeof(float), sizeof(float) * 75, sizeof(uint32_t), sizeof(float)
};
static std::vector<int> iosig(ios, ios + sizeof(ios) / sizeof(int));

pn_ranging_sync_impl::pn_ranging_sync_impl(double samples_per_chip,
                                           int chips_per_integration,
                                           double loop_bandwidth,
                                           double max_deviation)
    : gr::block("pn_ranging_sync",
                gr::io_signature::make(1, 1, sizeof(float)),
                gr::io_signature::makev(5, 5, iosig)),
      d_t(samples_per_chip * chips_per_integration),
      d_chips_per_integration(chips_per_integration),
      d_rate_inst(1.0 / samples_per_chip),
      d_rate_avg(1.0 / samples_per_chip),
      d_max_rate(1.0 / (samples_per_chip * (1.0 - max_deviation))),
      d_min_rate(1.0 / (samples_per_chip * (1.0 + max_deviation)))
{
    // See https://destevez.net/2024/06/computing-pll-coefficients/
    const double blt2 = loop_bandwidth * loop_bandwidth;
    const double blt3 = blt2 * loop_bandwidth;
    const double blt4 = blt2 * blt2;
    const double delta =
        std::cbrt(36.0 * blt2 +
                  std::sqrt(3.0) * std::sqrt(432.0 * blt4 + 848.0 * blt3 + 624.0 * blt2 +
                                             204.0 * loop_bandwidth + 25.0) +
                  36.0 * loop_bandwidth + 9.0);
    const double z =
        ((12.0 * loop_bandwidth + 6.0) /
             (3.0 * std::cbrt(6.0) * (2.0 * loop_bandwidth + 1.0) * delta) +
         (std::cbrt(2.0) * delta) / (std::cbrt(9.0) * (2.0 * loop_bandwidth + 1.0)) -
         1.0);
    d_k1 = (1.0 - z * z) / d_t;
    d_k2 = (1.0 - z) * (1.0 - z) / d_t;
}

pn_ranging_sync_impl::~pn_ranging_sync_impl() {}

int pn_ranging_sync_impl::general_work(int noutput_items,
                                       gr_vector_int& ninput_items,
                                       gr_vector_const_void_star& input_items,
                                       gr_vector_void_star& output_items)
{
    const auto in = static_cast<const float*>(input_items[0]);
    const auto out_in_phase = static_cast<float*>(output_items[0]);
    const auto out_quadrature = static_cast<float*>(output_items[1]);
    const auto out_corr = static_cast<float*>(output_items[2]);
    const auto out_total_samples = static_cast<uint32_t*>(output_items[3]);
    const auto out_phase = static_cast<float*>(output_items[4]);
    int in_idx = 0;
    int out_idx = 0;

    while (in_idx < ninput_items[0] && out_idx < noutput_items) {
        const float x = in[in_idx];
        d_current_chip += x;
        int quadrature_negative = (d_total_chips % 2) ^ (d_phase >= 0.5);
        if (quadrature_negative) {
            d_quadrature -= x;
        } else {
            d_quadrature += x;
        }

        d_phase += d_rate_inst;
        if (d_phase >= 1.0) {
            if (d_total_chips % 2) {
                d_in_phase -= d_current_chip;
            } else {
                d_in_phase += d_current_chip;
            }

            // Integrate chips according to their residual modulo the component
            // code lengths. This allows us to compute the correlation with the
            // component codes per dump more efficiently.
            d_c2[d_total_chips % d_c2.size()] += d_current_chip;
            d_c3[d_total_chips % d_c3.size()] += d_current_chip;
            d_c4[d_total_chips % d_c4.size()] += d_current_chip;
            d_c5[d_total_chips % d_c5.size()] += d_current_chip;
            d_c6[d_total_chips % d_c6.size()] += d_current_chip;

            d_current_chip = 0.0f;
            d_phase -= 1.0;
            ++d_chips_integrated;
            ++d_total_chips;

            if (d_chips_integrated == d_chips_per_integration) {
                // In no noise, the formulas for the I and Q integrations at
                // time error t are:
                //
                // I = A * (1 - 2 * |t|), for -1 <= t <= 1
                //
                // If |t| <= 0.5, Q = 2 * A * t
                // If 0.5 < |t| < 1, Q = 2 * A * sign(t) * (1 - |t|)
                //
                // In both cases, |I| + |Q| = A, meaning that the correlation
                // lies on a "diamond" of amplitude A. The error t can be
                // inverted explicitly from the values of I and Q with the
                // following formula:
                //
                // If I >= 0, t = 0.5 * Q / (|I| + |Q|).
                // If I < 0, t = sign(Q) * (1 - 0.5 * |Q| / (|I| + |Q|))
                const float denominator = std::fabs(d_in_phase) + std::fabs(d_quadrature);
                float error;
                if (denominator == 0.0f) {
                    error = 0.0f;
                } else {
                    error = 0.5f * d_quadrature / denominator;
                }
                if (d_in_phase < 0.0f) {
                    error = std::copysign(1.0f - std::fabs(error), d_quadrature);
                }

                d_rate_avg += d_k2 * error;
                d_rate_avg = std::clamp(d_rate_avg, d_min_rate, d_max_rate);
                d_phase -= 0.5 * d_rate_inst * d_t; // correction for phase-rate update
                d_rate_inst = d_rate_avg + d_k1 * error;
                d_phase += 0.5 * d_rate_inst * d_t; // correction for phase-rate update
                if (d_phase >= 1.0 || d_phase < -1.0) {
                    throw std::runtime_error("phase-rate correction was too large");
                }

                out_in_phase[out_idx] = d_in_phase;
                out_quadrature[out_idx] = d_quadrature;

                for (int j = 0; j < 7; ++j) {
                    out_corr[75 * out_idx + j] = 0.0f;
                    for (int k = 0; k < 7; ++k) {
                        out_corr[75 * out_idx + j] += d_c2[k] * k_c2[(k + j) % 7];
                    }
                }
                for (int j = 0; j < 11; ++j) {
                    out_corr[75 * out_idx + 7 + j] = 0.0f;
                    for (int k = 0; k < 11; ++k) {
                        out_corr[75 * out_idx + 7 + j] += d_c3[k] * k_c3[(k + j) % 11];
                    }
                }
                for (int j = 0; j < 15; ++j) {
                    out_corr[75 * out_idx + 7 + 11 + j] = 0.0f;
                    for (int k = 0; k < 15; ++k) {
                        out_corr[75 * out_idx + 7 + 11 + j] +=
                            d_c4[k] * k_c4[(k + j) % 15];
                    }
                }
                for (int j = 0; j < 19; ++j) {
                    out_corr[75 * out_idx + 7 + 11 + 15 + j] = 0.0f;
                    for (int k = 0; k < 19; ++k) {
                        out_corr[75 * out_idx + 7 + 11 + 15 + j] +=
                            d_c5[k] * k_c5[(k + j) % 19];
                    }
                }
                for (int j = 0; j < 23; ++j) {
                    out_corr[75 * out_idx + 7 + 11 + 15 + 19 + j] = 0.0f;
                    for (int k = 0; k < 23; ++k) {
                        out_corr[75 * out_idx + 7 + 11 + 15 + 19 + j] +=
                            d_c6[k] * k_c6[(k + j) % 23];
                    }
                }

                out_total_samples[out_idx] =
                    static_cast<uint32_t>(nitems_read(0) + in_idx + 1);
                out_phase[out_idx] = d_phase;
                ++out_idx;

                d_chips_integrated = 0;
                d_in_phase = 0.0f;
                d_quadrature = 0.0f;
                d_c2.fill(0.0f);
                d_c3.fill(0.0f);
                d_c4.fill(0.0f);
                d_c5.fill(0.0f);
                d_c6.fill(0.0f);
            }
        }

        ++in_idx;
    }

    consume(0, in_idx);
    return out_idx;
}

} /* namespace satellites */
} /* namespace gr */
