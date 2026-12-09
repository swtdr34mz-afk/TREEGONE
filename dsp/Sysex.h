/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TREEGONE) */
/* Reading Trigon-6 programs from a MIDI System Exclusive file (.syx): the factory banks Sequential hands out, or a
 * dump of your own. Each message is a program dump (F0 01 <id> 02 <bank> <program> ... F7) or an edit buffer
 * (F0 01 <id> 03 ... F7); the program, 1024 bytes, is packed as DSI packs it (eight MIDI bytes for seven: the first
 * holds the seven top bits). Its bytes: the panel's parameters (0..115), the name (116..135), the poly sequence (six
 * tracks of 64 notes and 64 velocities from 137), the chord memory (108..113).
 *
 * Nothing of a Trigon's programs is in TREEGONE itself: the user's own file is read on the user's own computer. */
#pragma once
#include "Params.h"
#include <cstddef>
#include <vector>

namespace tg
{
struct SyxProgram {
    int bank = 0, number = 0;                 /* the Trigon's place (bank 0..9, program 0..99); -1: an edit buffer */
    Program prog;
};
/* every program in the data (the messages that are not Trigon programs are skipped) */
std::vector<SyxProgram> readSyx(const unsigned char *data, size_t size);
/* one unpacked Trigon program (1024 bytes) as a TREEGONE program */
void fromTrigon(const unsigned char *b, Program &p);

/* the hardware link (swtd-hw/): a Trigon program's 1024 unpacked bytes and TREEGONE's program, both ways. The way out
 * starts from the bytes that came from the Trigon (base) and sets only the bytes whose value TREEGONE reads
 * differently, each to the value (within the Trigon's range) that reads back nearest: what TREEGONE does not know of
 * the sound, and every byte whose change it would not hear, stays as it was. */
bool trigonFromRaw(const std::vector<unsigned char> &raw, Program &out);
std::vector<unsigned char> trigonToRaw(const Program &want, const std::vector<unsigned char> &base);
} // namespace tg
