/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Editor/Scene/SIREditorPlaySnapshot.h>
#include <string.h>

SIREditorPlaySnapshot::SIREditorPlaySnapshot( void ) noexcept : m_szSavedPos{}, m_nCapturedCount( 0u ), m_bPlaying( false )
{
}

void SIREditorPlaySnapshot::reset( void ) noexcept
{
	m_nCapturedCount = 0u;
	m_bPlaying = false;
}

bool SIREditorPlaySnapshot::beginPlay( const float ( *pPositions )[3], uint32_t nNodeCount ) noexcept
{
	if ( m_bPlaying ) {
		return false;
	}
	const uint32_t nCopy = nNodeCount < SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES ? nNodeCount : SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES;
	if ( nCopy > 0u && pPositions != nullptr ) {
		memcpy( m_szSavedPos, pPositions, sizeof( float ) * 3u * ( size_t )nCopy );
	}
	m_nCapturedCount = pPositions != nullptr ? nCopy : 0u;
	m_bPlaying = true;
	return true;
}

bool SIREditorPlaySnapshot::stopAndRestore( float ( *pPositions )[3], uint32_t nNodeCount ) noexcept
{
	if ( !m_bPlaying ) {
		return false;
	}
	const uint32_t nRestore = nNodeCount < m_nCapturedCount ? nNodeCount : m_nCapturedCount;
	if ( nRestore > 0u && pPositions != nullptr ) {
		memcpy( pPositions, m_szSavedPos, sizeof( float ) * 3u * ( size_t )nRestore );
	}
	m_nCapturedCount = 0u;
	m_bPlaying = false;
	return true;
}
