/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// Trig.h
// fast trig functions
// Author: Sondra Iverson, March 1998
// Converted to Generals by Matthew D. Campbell, February 2002

#pragma once

#include "Lib/FloatReturnConvention.h"

// GeneralsX @bugfix fnc12 07/12/2026 FLOAT_RETURN_IN_SSE: a 32-bit MSVC build computes with the results in SSE, not on
// the x87 stack (Lib/FloatReturnConvention.h). GeneralsX @refactor fnc12 07/12/2026 Every parameter named.
Real FLOAT_RETURN_IN_SSE Sin(Real x);
Real FLOAT_RETURN_IN_SSE Cos(Real x);
Real FLOAT_RETURN_IN_SSE Tan(Real x);
Real FLOAT_RETURN_IN_SSE ACos(Real x);
Real FLOAT_RETURN_IN_SSE ASin(Real x);
Real FLOAT_RETURN_IN_SSE Sqrt(Real x);
double FLOAT_RETURN_IN_SSE Sqrt(double x);
