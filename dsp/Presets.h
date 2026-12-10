/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
/* TREEGONE's own factory programs (made for it; none of the Trigon's: those a user loads from his own .syx). */
#pragma once
#include "Params.h"

namespace tg
{
constexpr int NSIGNATURE = 10;                 /* the SIGNATURE programs designed for TREEGONE */
/* the factory: the INIT PATCH and three SIGNATURE sounds to learn from (a pad, a poly, a bass) - the rest is the
 * player's to make. LEGACY: the other seven SIGNATURE programs and the old bank, kept as their own programs for players
 * who had TREEGONE before (written once to Programs/Legacy) and for the tests. */
constexpr int NFACTORY = 4;
extern const Program *const FACTORY;
constexpr int NLEGACY = NSIGNATURE - 3 + 24;
extern const Program *const LEGACY;
} // namespace tg
