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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: XferLoad.h ///////////////////////////////////////////////////////////////////////////////
// Author: Colin Day, February 2002
// Desc:   Xfer hard disk read implementation
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// SYSTEM INCLUDES ////////////////////////////////////////////////////////////////////////////////
#include <vector>

// USER INCLUDES //////////////////////////////////////////////////////////////////////////////////
#include "Common/Xfer.h"

// FOWARD REFERNCES ///////////////////////////////////////////////////////////////////////////////
class Snapshot;

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
class XferLoad : public Xfer
{

public:

	XferLoad();
	~XferLoad() override;

	void open( AsciiString identifier ) override;				///< open file for writing
	void close() override;													///< close file
	Int beginBlock() override;														///< read the block size and remember where the block ends
	void endBlock() override;											///< go to the end of the block, past what its reader left unread
	void skip( Int dataSize ) override;									///< skip forward dataSize bytes in file

	void xferSnapshot( Snapshot *snapshot ) override;		///< entry point for xfering a snapshot

	// xfer methods
	void xferAsciiString( AsciiString *asciiStringData ) override;  ///< xfer ascii string (need our own)
	void xferUnicodeString( UnicodeString *unicodeStringData ) override;	///< xfer unicode string (need our own);

protected:

	void xferImplementation( void *data, Int dataSize ) override;		///< the xfer implementation

	FILE * m_fileFP;																					///< pointer to file

private:

	/// The file positions where the blocks begun with beginBlock end, the innermost last. A reader may read only the
	/// start of its block (a headless game reads only the logic part of the terrain visual's block): endBlock goes on
	/// from the block's end, so the next block is read from its start.
	std::vector<long> blockEnds;

};
