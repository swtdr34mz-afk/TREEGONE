/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
/* TREEGONE's own factory programs (made for it; none of the Trigon's: those a user loads from his own .syx). */
#pragma once
#include "Params.h"

namespace tg
{
constexpr int NSIGNATURE = 10;                 /* the SIGNATURE programs, first in the list */
constexpr int NFACTORY = NSIGNATURE + 24;
extern const Program *const FACTORY;
} // namespace tg
