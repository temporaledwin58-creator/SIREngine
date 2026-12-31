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
#include <assert.h>
#include <math.h>
#include <stdio.h>

// [ES] Verifica Undo/Redo, truncado de rama Redo al editar y eviccion FIFO al llenar la capacidad fija (128).
// [EN] Verifies Undo/Redo, Redo branch truncation on new edit, and FIFO eviction at fixed capacity (128).
int main( void )
{
	SIREditorTransformHistory history;
	sirEditorTransformEdit_t edit = {};
	assert( !history.canUndo() && !history.canRedo() );
	assert( !history.undo( &edit ) && !history.redo( &edit ) );

	const float p0[3] = { 0.0f, 0.0f, 0.0f };
	const float p1[3] = { 1.0f, 0.0f, 0.0f };
	const float p2[3] = { 1.0f, 2.0f, 0.0f };
	const float p3[3] = { 5.0f, 0.0f, 0.0f };

	history.push( 0, p0, p1 );
	history.push( 1, p1, p2 );
	assert( history.getUndoCount() == 2 && history.getRedoCount() == 0 );

	// [ES] Undo de la segunda edicion / [EN] Undo second edit
	assert( history.undo( &edit ) );
	assert( edit.nNodeIndex == 1 && fabsf( edit.fBefore[0] - 1.0f ) < 0.001f && fabsf( edit.fAfter[1] - 2.0f ) < 0.001f );
	assert( history.getUndoCount() == 1 && history.getRedoCount() == 1 );

	// [ES] Redo restaura la segunda edicion / [EN] Redo restores second edit
	assert( history.redo( &edit ) );
	assert( edit.nNodeIndex == 1 && fabsf( edit.fAfter[1] - 2.0f ) < 0.001f );
	assert( history.getUndoCount() == 2 && history.getRedoCount() == 0 );

	// [ES] Undo + nueva edicion descarta rama Redo / [EN] Undo + new push truncates Redo branch
	assert( history.undo( &edit ) );
	history.push( 2, p0, p3 );
	assert( !history.canRedo() && history.getUndoCount() == 2 );

	// [ES] Saturacion por encima de 128 mantiene exactamente las ultimas 128 ediciones sin heap
	// [EN] Overflowing past 128 retains exactly the most recent 128 edits with zero heap allocation
	history.clear();
	for ( uint32_t i = 0; i < SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY + 10; ++i ) {
		const float a[3] = { ( float )i, 0.0f, 0.0f };
		const float b[3] = { ( float )( i + 1 ), 0.0f, 0.0f };
		history.push( i, a, b );
	}
	assert( history.getUndoCount() == SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY );
	assert( history.undo( &edit ) );
	assert( edit.nNodeIndex == SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY + 9 );

	puts( "SIREditorTransformHistory bounded Undo/Redo tests passed" );
	return 0;
}
