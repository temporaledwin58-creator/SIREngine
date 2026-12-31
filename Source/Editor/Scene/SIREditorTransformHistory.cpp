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

#include <Editor/Scene/SIREditorTransformHistory.h>
#include <string.h>

void SIREditorTransformHistory::clear( void ) noexcept
{
	m_nCount = 0;
	m_nCursor = 0;
}

void SIREditorTransformHistory::push( uint32_t nNodeIndex, const float fBefore[3], const float fAfter[3] ) noexcept
{
	if ( fBefore == nullptr || fAfter == nullptr ) {
		return;
	}
	// [ES] Al registrar una nueva edicion tras un Undo, se trunca la rama Redo obsoleta.
	// [EN] Pushing a new edit after an Undo truncates the stale Redo branch.
	m_nCount = m_nCursor;
	if ( m_nCount >= SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY ) {
		// [ES] Desplaza para descartar la entrada mas antigua sin asignar heap.
		// [EN] Shifts left to evict the oldest entry with zero heap allocation.
		memmove( &m_szEdits[0], &m_szEdits[1],
		         ( size_t )( SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY - 1 ) * sizeof( sirEditorTransformEdit_t ) );
		m_nCount = SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY - 1;
		m_nCursor = m_nCount;
	}
	sirEditorTransformEdit_t& dst = m_szEdits[m_nCursor];
	dst.nNodeIndex = nNodeIndex;
	memcpy( dst.fBefore, fBefore, sizeof( dst.fBefore ) );
	memcpy( dst.fAfter, fAfter, sizeof( dst.fAfter ) );
	++m_nCursor;
	m_nCount = m_nCursor;
}

bool SIREditorTransformHistory::undo( sirEditorTransformEdit_t *pOutEdit ) noexcept
{
	if ( m_nCursor == 0 || pOutEdit == nullptr ) {
		return false;
	}
	--m_nCursor;
	*pOutEdit = m_szEdits[m_nCursor];
	return true;
}

bool SIREditorTransformHistory::redo( sirEditorTransformEdit_t *pOutEdit ) noexcept
{
	if ( m_nCursor >= m_nCount || pOutEdit == nullptr ) {
		return false;
	}
	*pOutEdit = m_szEdits[m_nCursor];
	++m_nCursor;
	return true;
}
