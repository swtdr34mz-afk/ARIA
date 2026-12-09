/* ARIA's parameters as tests/hwlink_test.cpp asks for them */
#pragma once
#include "../dsp/aria.h"
inline int nparams() { return ARIA_NPARAM; }
inline bool isChoice(int p) { return aria_param_info(p)->kind == PK_CHOICE; }
inline bool isSwitch(int p) { return aria_param_info(p)->kind == PK_SWITCH; }
inline int choices(int p) { return isSwitch(p) ? 2 : aria_param_info(p)->count; }
