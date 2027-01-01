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
#include <assert.h>
#include <math.h>
#include <stdio.h>

// [ES] Prueba captura y restauracion de posiciones en modo Play/Stop (F6) sin heap y con limites acotados.
// [EN] Tests zero-heap Play/Stop (F6) node position capture/restore and capacity clamping.
int main( void )
{
	SIREditorPlaySnapshot snap;
	assert( !snap.isPlaying() && snap.getCapturedCount() == 0u );

	float szNodes[3][3] = {
	    { 1.0f, 2.0f, 3.0f },
	    { -4.5f, 0.7f, 2.25f },
	    { 9.0f, 1.5f, -3.0f },
	};

	// [ES] 1. Stop antes de Play debe fallar sin alterar posiciones.
	// [EN] 1. Stop before Play must fail without altering positions.
	assert( !snap.stopAndRestore( szNodes, 3u ) );

	// [ES] 2. BeginPlay captura estado y bloquea doble BeginPlay; mutar nodos y hacer Stop restaura exactamente.
	// [EN] 2. BeginPlay captures state and rejects double BeginPlay; mutating nodes then Stop restores them exactly.
	assert( snap.beginPlay( szNodes, 3u ) );
	assert( snap.isPlaying() && snap.getCapturedCount() == 3u );
	assert( !snap.beginPlay( szNodes, 3u ) );

	szNodes[0][0] = 99.0f;
	szNodes[1][2] = -77.0f;
	szNodes[2][1] = 42.0f;

	assert( snap.stopAndRestore( szNodes, 3u ) );
	assert( !snap.isPlaying() && snap.getCapturedCount() == 0u );
	assert( fabsf( szNodes[0][0] - 1.0f ) < 1e-6f && fabsf( szNodes[0][1] - 2.0f ) < 1e-6f && fabsf( szNodes[0][2] - 3.0f ) < 1e-6f );
	assert( fabsf( szNodes[1][0] + 4.5f ) < 1e-6f && fabsf( szNodes[1][1] - 0.7f ) < 1e-6f && fabsf( szNodes[1][2] - 2.25f ) < 1e-6f );
	assert( fabsf( szNodes[2][0] - 9.0f ) < 1e-6f && fabsf( szNodes[2][1] - 1.5f ) < 1e-6f && fabsf( szNodes[2][2] + 3.0f ) < 1e-6f );

	// [ES] 3. Capacidad superior al limite fijo (64) se acota de forma segura sin desbordamiento.
	// [EN] 3. Node counts exceeding the fixed cap (64) clamp safely without overflow.
	float szLarge[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES + 8u][3] = {};
	szLarge[0][0] = 5.0f;
	szLarge[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES - 1u][2] = -8.0f;
	assert( snap.beginPlay( szLarge, SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES + 8u ) );
	assert( snap.getCapturedCount() == SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES );
	szLarge[0][0] = 0.0f;
	szLarge[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES - 1u][2] = 0.0f;
	assert( snap.stopAndRestore( szLarge, SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES + 8u ) );
	assert( fabsf( szLarge[0][0] - 5.0f ) < 1e-6f );
	assert( fabsf( szLarge[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES - 1u][2] + 8.0f ) < 1e-6f );

	puts( "SIREditorPlaySnapshot Play/Stop tests passed" );
	return 0;
}
