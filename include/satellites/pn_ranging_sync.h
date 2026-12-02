/* -*- c++ -*- */
/*
 * Copyright 2026 Daniel Estevez <daniel@destevez.net>.
 *
 * This file is part of gr-satellites
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef INCLUDED_SATELLITES_PN_RANGING_SYNC_H
#define INCLUDED_SATELLITES_PN_RANGING_SYNC_H

#include <gnuradio/block.h>
#include <satellites/api.h>

namespace gr {
namespace satellites {

/*!
 * \brief Performs CCSDS PN ranging clock synchronization and correlation
 * \ingroup satellites
 *
 * \details
 * This block processes a CCSDS PN ranging signal by tracking the ranging
 * clock and performing correlations against the component codes.
 */
class SATELLITES_API pn_ranging_sync : virtual public gr::block
{
public:
    typedef std::shared_ptr<pn_ranging_sync> sptr;

    /*!
     * \brief Build the PN ranging sync block.
     *
     * \param samples_per_chip Number of samples per chip
     * \param chips_per_integration Number of chips per integration
     * \param loop_bandwidth Loop bandwidth
     * \param max_deviation Maximum deviation (in parts per one) from samples_per_chip
     */
    static sptr make(double samples_per_chip,
                     int chips_per_integration,
                     double loop_bandwidth,
                     double max_deviation);
};

} // namespace satellites
} // namespace gr

#endif /* INCLUDED_SATELLITES_PN_RANGING_SYNC_H */
