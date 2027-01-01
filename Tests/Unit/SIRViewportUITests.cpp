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

#include <SIRViewportUI.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

// [ES] Prueba layout, hit-testing, panel de movimiento, bloqueo de clics y geometria NDC del menu 2D del viewport.
// [EN] Tests layout, hit-testing, move panel, click blocking, and 2D NDC geometry for the viewport menu.
int main( void )
{
	sirViewportUIState_t state = {};
	state.nWidth = 1280u;
	state.nHeight = 720u;
	state.iMouseX = 20;
	state.iMouseY = 16;
	state.bAllowPlayToggle = true;
	state.bIsPlaying = false;
	state.bCanSave = true;
	state.bCanUndo = true;
	state.bCanRedo = false;
	state.bShowGrid = true;
	state.bShowMovePanel = true;
	state.bHasNodes = true;

	sirViewportUIButton_t szButtons[SIR_UI_MAX_BUTTONS] = {};
	const uint32_t nCount = sirViewportUIBuildLayout( state, szButtons, SIR_UI_MAX_BUTTONS );
	assert( nCount == 18u ); // 10 top bar buttons + 8 move/zoom panel buttons
	assert( szButtons[0].eAction == SIR_UI_ACTION_PLAY_STOP && szButtons[0].bHovered );
	assert( sirViewportUIHitTest( szButtons, nCount, 20, 16 ) == SIR_UI_ACTION_PLAY_STOP );
	assert( sirViewportUIIsPointOverMenu( state, 20, 16 ) );
	assert( sirViewportUIIsPointOverMenu( state, 30, 60 ) ); // inside move panel
	assert( !sirViewportUIIsPointOverMenu( state, 500, 400 ) ); // open 3D viewport area

	// [ES] Boton deshabilitado (REDO cuando bCanRedo == false) no debe disparar accion.
	// [EN] Disabled button (REDO when bCanRedo == false) must not trigger an action.
	assert( szButtons[3].eAction == SIR_UI_ACTION_REDO && szButtons[3].bDisabled );
	assert( sirViewportUIHitTest( szButtons, nCount, szButtons[3].iX + 5, szButtons[3].iY + 5 ) == SIR_UI_ACTION_NONE );

	// [ES] Al entrar en Play, SAVE se deshabilita y el panel de movimiento se oculta.
	// [EN] When entering Play mode, SAVE becomes disabled and the move panel hides.
	state.bIsPlaying = true;
	const uint32_t nPlayCount = sirViewportUIBuildLayout( state, szButtons, SIR_UI_MAX_BUTTONS );
	assert( nPlayCount == 10u );
	assert( szButtons[1].eAction == SIR_UI_ACTION_SAVE && szButtons[1].bDisabled );
	assert( !sirViewportUIIsPointOverMenu( state, 30, 60 ) );

	// [ES] Emision de geometria 2D en NDC debe ser multiplo de 3 y acotada a SIR_UI_MAX_VERTICES.
	// [EN] 2D NDC geometry emission must be a multiple of 3 and bounded within SIR_UI_MAX_VERTICES.
	state.bIsPlaying = false;
	const uint32_t nFullCount = sirViewportUIBuildLayout( state, szButtons, SIR_UI_MAX_BUTTONS );
	float *pVerts = ( float * )malloc( ( size_t )SIR_UI_MAX_VERTICES * SIR_UI_VERTEX_FLOATS * sizeof( float ) );
	assert( pVerts != nullptr );
	const uint32_t nVerts = sirViewportUIBuildGeometry( state, szButtons, nFullCount, pVerts, SIR_UI_MAX_VERTICES );
	assert( nVerts > 0u && ( nVerts % 3u ) == 0u && nVerts <= SIR_UI_MAX_VERTICES );
	free( pVerts );

	puts( "SIRViewportUI 2D clickable menu tests passed" );
	return 0;
}
