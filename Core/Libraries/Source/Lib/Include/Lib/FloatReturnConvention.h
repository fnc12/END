/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

// GeneralsX @bugfix fnc12 07/12/2026 FLOAT_RETURN_IN_SSE: the calling convention of game logic functions that return a
// Real, so a 32-bit MSVC build computes with what they return in SSE registers, never on the x87 stack.
//
// The 32-bit x86 convention returns a float in the x87 register ST0, and MSVC (even with /arch:SSE2 /fp:precise) goes on
// computing with it there: GetGameLogicRandomValueReal(0.8f, 1.2f) / wanderLengthFactor * (PI / 40) became fdiv and fmul on
// the x87 stack, rounded to a float only at the store. How precisely the x87 unit computes depends on its control word:
// setFPMode() sets 24 bits, so a real x86 CPU rounds each step as the SSE (and arm64, x86_64) code does. The x86 emulator of
// Windows on Arm ignores the precision control and computes x87 steps in double, so a chain of two steps can round
// differently: the Training01 mission desynced there (a civilian's Locomotor::m_offsetIncrement one bit off, its wander
// angle at frame 37). __vectorcall returns a float in XMM0, and MSVC then keeps computing in SSE, like the other compilers.
// Other platforms and 64-bit builds return floats in SSE or NEON registers anyway: the macro is empty there.
#if defined(_MSC_VER) && defined(_M_IX86)
#define FLOAT_RETURN_IN_SSE __vectorcall
#else
#define FLOAT_RETURN_IN_SSE
#endif
