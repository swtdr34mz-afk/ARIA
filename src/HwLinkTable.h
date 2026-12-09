/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
#pragma once
/* HW LINK's table for a Moog Muse: which CC turns each of ARIA's parameters. From the Muse manual's Appendix A
 * (MIDI CC); the Muse takes 7-bit CCs, switches as 0 / 64+. They turn the timbre the Muse is editing, so HW LINK
 * sends timbre A's sound (have TIMBRE A selected on the Muse). Where ARIA has more than the Muse (the LFOs' SINE and
 * RAMP, the LFO destinations, the envelope curves, the low split) it sends the nearest or nothing. */
#include "HwLinkCore.h"
#include "../dsp/aria.h"

namespace hw
{
inline const char *const DEVICE = "Muse";

inline std::vector<Entry> table()
{
    std::vector<Entry> t;
    auto cc = [&](int c, int p) { t.push_back({CC7, c, 0, p, {}}); };
    auto pick = [&](int c, int p, std::vector<int> l) { t.push_back({CC7, c, 0, p, std::move(l)}); };
    auto sw = [&](int c, int p) { pick(c, p, {0, 127}); };
    const int A = 0;                                                     /* timbre A */
    auto tp = [&](int p) { return TP(A, p); };
    const std::vector<int> three = {21, 64, 106};                        /* a three-way choice, each in its third */
    const std::vector<int> four = {16, 48, 80, 112};

    /* MODULATION OSCILLATOR */
    cc(25, tp(TP_MO_FREQ));
    sw(26, tp(TP_MO_AUDIO));
    sw(27, tp(TP_MO_KBTRK));
    pick(28, tp(TP_MO_WAVE), {12, 37, 62, 87, 113});                    /* SINE SAW RAMP SQUARE NOISE */
    sw(29, tp(TP_MO_KBRESET));
    sw(30, tp(TP_MO_UNI));
    cc(31, tp(TP_MO_PITCH));
    pick(33, tp(TP_MO_PITCH_DEST), {127, 0, 127});                       /* to OSC 1: OSC 1, OSC 2, BOTH */
    pick(34, tp(TP_MO_PITCH_DEST), {0, 127, 127});                       /* to OSC 2 */
    cc(35, tp(TP_MO_PWM));
    cc(39, tp(TP_MO_FILTER));
    pick(40, tp(TP_MO_FILTER_DEST), {127, 0, 127});                      /* to FILTER 1: F1, F2, BOTH */
    pick(41, tp(TP_MO_FILTER_DEST), {0, 127, 127});                      /* to FILTER 2 */
    cc(42, tp(TP_MO_VCA));
    cc(43, tp(TP_MO_PAN));
    /* OSCILLATORS, FM */
    pick(44, tp(TP_O1_OCT), four);
    cc(45, tp(TP_O1_FREQ));
    cc(46, tp(TP_O1_TRISAW));
    cc(47, tp(TP_O1_PW));
    cc(48, tp(TP_O1_MIX));
    pick(49, tp(TP_O2_OCT), four);
    cc(50, tp(TP_O2_FREQ));
    cc(51, tp(TP_O2_TRISAW));
    cc(52, tp(TP_O2_PW));
    cc(53, tp(TP_O2_MIX));
    sw(54, tp(TP_O2_SYNC));
    sw(55, tp(TP_FM_21));
    sw(56, tp(TP_FM_12));
    cc(57, tp(TP_FM_AMT));
    /* MIXER */
    cc(58, tp(TP_MX_O1));
    cc(59, tp(TP_MX_O2));
    cc(60, tp(TP_MX_RING));
    cc(61, tp(TP_MX_MOD));
    cc(62, tp(TP_MX_NOISE));
    cc(65, tp(TP_MX_OVERLOAD));
    /* FILTERS */
    sw(66, tp(TP_F1_HP));                                                /* ARIA: high-pass on or off */
    cc(67, tp(TP_F1_CUT));
    cc(68, tp(TP_F1_RES));
    cc(69, tp(TP_F1_ENV));
    pick(70, tp(TP_F1_KB), three);                                       /* OFF HALF FULL */
    cc(72, tp(TP_F2_CUT));
    cc(73, tp(TP_F2_RES));
    cc(75, tp(TP_F2_ENV));
    pick(76, tp(TP_F2_KB), three);
    sw(77, tp(TP_F_LINK));
    pick(78, tp(TP_F_ORDER), three);                                     /* SERIAL STEREO PARALLEL */
    /* ENVELOPES */
    cc(79, tp(TP_FE_A));
    cc(80, tp(TP_FE_D));
    cc(81, tp(TP_FE_S));
    cc(82, tp(TP_FE_R));
    sw(83, tp(TP_FE_LOOP));
    sw(85, tp(TP_FE_VEL));
    cc(86, tp(TP_AE_A));
    cc(87, tp(TP_AE_D));
    cc(88, tp(TP_AE_S));
    cc(89, tp(TP_AE_R));
    sw(90, tp(TP_AE_LOOP));
    sw(91, tp(TP_AE_VEL));
    /* VCA */
    cc(7, tp(TP_VCA_LEVEL));
    cc(10, tp(TP_VCA_PAN));
    cc(9, tp(TP_VCA_SPREAD));
    /* LFOs: the Muse's TRI SAW SQUARE RANDOM; ARIA's SINE goes as TRI, RAMP as SAW */
    const std::vector<int> lw = {12, 12, 37, 37, 62, 87};               /* SINE TRI SAW RAMP SQUARE S+H */
    cc(12, tp(TP_L1_RATE));
    cc(13, tp(TP_L1_AMT));
    pick(14, tp(TP_L1_WAVE), lw);
    cc(15, tp(TP_L2_RATE));
    cc(16, tp(TP_L2_AMT));
    pick(17, tp(TP_L2_WAVE), lw);
    cc(18, tp(TP_PL_RATE));
    cc(19, tp(TP_PL_SHAPE));
    cc(20, tp(TP_PL_AMT));
    /* VOICE */
    cc(5, tp(TP_GLIDE));
    cc(92, tp(TP_DETUNE));
    sw(108, tp(TP_UNISON));
    sw(109, tp(TP_MONO));
    /* the whole instrument: low cut, delay, arpeggiator, hold */
    cc(8, GP_OUT_LOWCUT);
    cc(93, GP_DL_TIME_L);
    cc(94, GP_DL_TIME_R);
    sw(95, GP_DL_LINK);
    cc(103, GP_DL_FB);
    cc(104, GP_DL_CHAR);
    cc(105, GP_DL_MIX);
    sw(106, GP_DL_A);
    sw(107, GP_DL_B);
    sw(112, GP_ARP_ON);
    pick(115, GP_ARP_OCT, four);
    sw(71, GP_HOLD);
    return t;
}
} // namespace hw
