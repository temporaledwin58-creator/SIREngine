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
#include <string.h>

static constexpr int32_t SIR_UI_BAR_HEIGHT = 36;
static constexpr int32_t SIR_UI_PANEL_X = 8;
static constexpr int32_t SIR_UI_PANEL_Y = 44;
static constexpr int32_t SIR_UI_PANEL_W = 148;
static constexpr int32_t SIR_UI_PANEL_H = 142;

// [ES] Fuente bitmap 5x7 minimalista embebida (mayusculas A-Z, digitos 0-9 y simbolos + - /), 7 filas de 5 bits.
// [EN] Embedded minimal 5x7 bitmap font (uppercase A-Z, digits 0-9, and + - / symbols), 7 rows of 5 bits.
static void sirUIGetGlyph5x7( char c, uint8_t szRows[7] ) noexcept
{
	if ( c >= 'a' && c <= 'z' ) {
		c = ( char )( c - 'a' + 'A' );
	}
	static constexpr uint8_t s_Blank[7] = { 0, 0, 0, 0, 0, 0, 0 };
	static constexpr uint8_t s_A[7] = { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 };
	static constexpr uint8_t s_B[7] = { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E };
	static constexpr uint8_t s_C[7] = { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E };
	static constexpr uint8_t s_D[7] = { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C };
	static constexpr uint8_t s_E[7] = { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F };
	static constexpr uint8_t s_F[7] = { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 };
	static constexpr uint8_t s_G[7] = { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F };
	static constexpr uint8_t s_H[7] = { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 };
	static constexpr uint8_t s_I[7] = { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E };
	static constexpr uint8_t s_J[7] = { 0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C };
	static constexpr uint8_t s_K[7] = { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 };
	static constexpr uint8_t s_L[7] = { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F };
	static constexpr uint8_t s_M[7] = { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 };
	static constexpr uint8_t s_N[7] = { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 };
	static constexpr uint8_t s_O[7] = { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E };
	static constexpr uint8_t s_P[7] = { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 };
	static constexpr uint8_t s_Q[7] = { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D };
	static constexpr uint8_t s_R[7] = { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 };
	static constexpr uint8_t s_S[7] = { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E };
	static constexpr uint8_t s_T[7] = { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 };
	static constexpr uint8_t s_U[7] = { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E };
	static constexpr uint8_t s_V[7] = { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 };
	static constexpr uint8_t s_W[7] = { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 };
	static constexpr uint8_t s_X[7] = { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 };
	static constexpr uint8_t s_Y[7] = { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 };
	static constexpr uint8_t s_Z[7] = { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F };
	static constexpr uint8_t s_Plus[7] = { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 };
	static constexpr uint8_t s_Minus[7] = { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 };
	static constexpr uint8_t s_Slash[7] = { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 };
	static constexpr uint8_t s_0[7] = { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E };
	static constexpr uint8_t s_1[7] = { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E };
	static constexpr uint8_t s_2[7] = { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F };
	static constexpr uint8_t s_3[7] = { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E };
	static constexpr uint8_t s_4[7] = { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 };
	static constexpr uint8_t s_5[7] = { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E };
	static constexpr uint8_t s_6[7] = { 0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E };
	static constexpr uint8_t s_7[7] = { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 };
	static constexpr uint8_t s_8[7] = { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E };
	static constexpr uint8_t s_9[7] = { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C };

	const uint8_t *pSrc = s_Blank;
	switch ( c ) {
	case 'A': pSrc = s_A; break;
	case 'B': pSrc = s_B; break;
	case 'C': pSrc = s_C; break;
	case 'D': pSrc = s_D; break;
	case 'E': pSrc = s_E; break;
	case 'F': pSrc = s_F; break;
	case 'G': pSrc = s_G; break;
	case 'H': pSrc = s_H; break;
	case 'I': pSrc = s_I; break;
	case 'J': pSrc = s_J; break;
	case 'K': pSrc = s_K; break;
	case 'L': pSrc = s_L; break;
	case 'M': pSrc = s_M; break;
	case 'N': pSrc = s_N; break;
	case 'O': pSrc = s_O; break;
	case 'P': pSrc = s_P; break;
	case 'Q': pSrc = s_Q; break;
	case 'R': pSrc = s_R; break;
	case 'S': pSrc = s_S; break;
	case 'T': pSrc = s_T; break;
	case 'U': pSrc = s_U; break;
	case 'V': pSrc = s_V; break;
	case 'W': pSrc = s_W; break;
	case 'X': pSrc = s_X; break;
	case 'Y': pSrc = s_Y; break;
	case 'Z': pSrc = s_Z; break;
	case '+': pSrc = s_Plus; break;
	case '-': pSrc = s_Minus; break;
	case '/': pSrc = s_Slash; break;
	case '0': pSrc = s_0; break;
	case '1': pSrc = s_1; break;
	case '2': pSrc = s_2; break;
	case '3': pSrc = s_3; break;
	case '4': pSrc = s_4; break;
	case '5': pSrc = s_5; break;
	case '6': pSrc = s_6; break;
	case '7': pSrc = s_7; break;
	case '8': pSrc = s_8; break;
	case '9': pSrc = s_9; break;
	default: break;
	}
	memcpy( szRows, pSrc, 7u );
}

static bool sirUIPointInRect( int32_t px, int32_t py, int32_t rx, int32_t ry, int32_t rw, int32_t rh ) noexcept
{
	return px >= rx && px < rx + rw && py >= ry && py < ry + rh;
}

uint32_t sirViewportUIBuildLayout( const sirViewportUIState_t& state, sirViewportUIButton_t *pOutButtons,
                                   uint32_t nMaxButtons ) noexcept
{
	if ( pOutButtons == nullptr || nMaxButtons == 0u ) {
		return 0u;
	}
	uint32_t nCount = 0u;
	int32_t iCurX = 8;
	auto addTopButton = [&]( sirViewportUIAction_t eAction, const char *pszLabel, int32_t iWidth, bool bActive, bool bDisabled ) {
		if ( nCount >= nMaxButtons ) {
			return;
		}
		sirViewportUIButton_t& btn = pOutButtons[nCount++];
		btn = {};
		btn.eAction = eAction;
		btn.iX = iCurX;
		btn.iY = 6;
		btn.iW = iWidth;
		btn.iH = 24;
		const size_t nLen = strlen( pszLabel );
		const size_t nCopy = nLen < sizeof( btn.szLabel ) - 1u ? nLen : sizeof( btn.szLabel ) - 1u;
		memcpy( btn.szLabel, pszLabel, nCopy );
		btn.szLabel[nCopy] = '\0';
		btn.bActive = bActive;
		btn.bDisabled = bDisabled;
		btn.bHovered = !bDisabled && sirUIPointInRect( state.iMouseX, state.iMouseY, btn.iX, btn.iY, btn.iW, btn.iH );
		iCurX += iWidth + 6;
	};

	if ( state.bAllowPlayToggle ) {
		addTopButton( SIR_UI_ACTION_PLAY_STOP, state.bIsPlaying ? "STOP" : "PLAY", 62, state.bIsPlaying, false );
	}
	if ( state.bCanSave ) {
		addTopButton( SIR_UI_ACTION_SAVE, "SAVE", 58, false, state.bIsPlaying );
	}
	if ( state.bAllowPlayToggle ) {
		addTopButton( SIR_UI_ACTION_UNDO, "UNDO", 58, false, state.bIsPlaying || !state.bCanUndo );
		addTopButton( SIR_UI_ACTION_REDO, "REDO", 58, false, state.bIsPlaying || !state.bCanRedo );
	}
	if ( state.bHasNodes ) {
		addTopButton( SIR_UI_ACTION_PREV_NODE, "PREV", 56, false, false );
		addTopButton( SIR_UI_ACTION_NEXT_NODE, "NEXT", 56, false, false );
		addTopButton( SIR_UI_ACTION_TOGGLE_MOVE_PANEL, "MOVE", 60, state.bShowMovePanel, state.bIsPlaying );
	}
	addTopButton( SIR_UI_ACTION_TOGGLE_GRID, "GRID", 56, state.bShowGrid, false );
	addTopButton( SIR_UI_ACTION_RESET_CAMERA, "RESET", 64, false, false );
	addTopButton( SIR_UI_ACTION_QUIT, "QUIT", 54, false, false );

	// [ES] Panel desplegable de movimiento y zoom (-X/+X, -Y/+Y, -Z/+Z, Z-/Z+) para no memorizar atajos de teclado.
	// [EN] Expandable move & zoom panel (-X/+X, -Y/+Y, -Z/+Z, Z-/Z+) so users never have to memorize hotkeys.
	if ( state.bShowMovePanel && state.bHasNodes && !state.bIsPlaying ) {
		auto addPanelBtn = [&]( sirViewportUIAction_t eAction, const char *pszLabel, int32_t iCol, int32_t iRow ) {
			if ( nCount >= nMaxButtons ) {
				return;
			}
			sirViewportUIButton_t& btn = pOutButtons[nCount++];
			btn = {};
			btn.eAction = eAction;
			btn.iX = SIR_UI_PANEL_X + 8 + iCol * 68;
			btn.iY = SIR_UI_PANEL_Y + 8 + iRow * 32;
			btn.iW = 62;
			btn.iH = 26;
			const size_t nLen = strlen( pszLabel );
			const size_t nCopy = nLen < sizeof( btn.szLabel ) - 1u ? nLen : sizeof( btn.szLabel ) - 1u;
			memcpy( btn.szLabel, pszLabel, nCopy );
			btn.szLabel[nCopy] = '\0';
			btn.bHovered = sirUIPointInRect( state.iMouseX, state.iMouseY, btn.iX, btn.iY, btn.iW, btn.iH );
		};
		addPanelBtn( SIR_UI_ACTION_MOVE_NEG_X, "-X", 0, 0 );
		addPanelBtn( SIR_UI_ACTION_MOVE_POS_X, "+X", 1, 0 );
		addPanelBtn( SIR_UI_ACTION_MOVE_NEG_Y, "-Y", 0, 1 );
		addPanelBtn( SIR_UI_ACTION_MOVE_POS_Y, "+Y", 1, 1 );
		addPanelBtn( SIR_UI_ACTION_MOVE_NEG_Z, "-Z", 0, 2 );
		addPanelBtn( SIR_UI_ACTION_MOVE_POS_Z, "+Z", 1, 2 );
		addPanelBtn( SIR_UI_ACTION_ZOOM_IN, "Z+", 0, 3 );
		addPanelBtn( SIR_UI_ACTION_ZOOM_OUT, "Z-", 1, 3 );
	}
	return nCount;
}

sirViewportUIAction_t sirViewportUIHitTest( const sirViewportUIButton_t *pButtons, uint32_t nButtonCount, int32_t iMouseX,
                                            int32_t iMouseY ) noexcept
{
	if ( pButtons == nullptr ) {
		return SIR_UI_ACTION_NONE;
	}
	for ( uint32_t i = 0u; i < nButtonCount; ++i ) {
		const sirViewportUIButton_t& btn = pButtons[i];
		if ( !btn.bDisabled && sirUIPointInRect( iMouseX, iMouseY, btn.iX, btn.iY, btn.iW, btn.iH ) ) {
			return btn.eAction;
		}
	}
	return SIR_UI_ACTION_NONE;
}

bool sirViewportUIIsPointOverMenu( const sirViewportUIState_t& state, int32_t iMouseX, int32_t iMouseY ) noexcept
{
	if ( iMouseY >= 0 && iMouseY < SIR_UI_BAR_HEIGHT && iMouseX >= 0 && ( uint32_t )iMouseX < state.nWidth ) {
		return true;
	}
	if ( state.bShowMovePanel && state.bHasNodes && !state.bIsPlaying &&
	     sirUIPointInRect( iMouseX, iMouseY, SIR_UI_PANEL_X, SIR_UI_PANEL_Y, SIR_UI_PANEL_W, SIR_UI_PANEL_H ) ) {
		return true;
	}
	return false;
}

uint32_t sirViewportUIBuildGeometry( const sirViewportUIState_t& state, const sirViewportUIButton_t *pButtons, uint32_t nButtonCount,
                                     float *pOutVertices, uint32_t nMaxVertices ) noexcept
{
	if ( pOutVertices == nullptr || nMaxVertices < 6u || state.nWidth == 0u || state.nHeight == 0u ) {
		return 0u;
	}
	const float fW = ( float )state.nWidth;
	const float fH = ( float )state.nHeight;
	uint32_t nVerts = 0u;

	auto pushVert = [&]( float fNdcX, float fNdcY, float r, float g, float b ) {
		float *p = pOutVertices + ( size_t )nVerts * SIR_UI_VERTEX_FLOATS;
		p[0] = fNdcX; p[1] = fNdcY; p[2] = 0.0f;
		p[3] = 0.0f;  p[4] = 0.0f;  p[5] = 1.0f;
		p[6] = r;     p[7] = g;     p[8] = b;
		p[9] = 0.0f;  p[10] = 0.0f;
		++nVerts;
	};
	auto pushRectPx = [&]( float x, float y, float w, float h, float r, float g, float b ) {
		if ( nVerts + 6u > nMaxVertices ) {
			return;
		}
		const float x0 = ( 2.0f * x / fW ) - 1.0f;
		const float x1 = ( 2.0f * ( x + w ) / fW ) - 1.0f;
		const float y0 = 1.0f - ( 2.0f * y / fH );
		const float y1 = 1.0f - ( 2.0f * ( y + h ) / fH );
		pushVert( x0, y0, r, g, b );
		pushVert( x0, y1, r, g, b );
		pushVert( x1, y1, r, g, b );
		pushVert( x0, y0, r, g, b );
		pushVert( x1, y1, r, g, b );
		pushVert( x1, y0, r, g, b );
	};
	auto pushTextPx = [&]( float startX, float startY, const char *pszText, float fPix, float r, float g, float b ) {
		float curX = startX;
		for ( const char *p = pszText; *p != '\0'; ++p ) {
			uint8_t szRows[7] = {};
			sirUIGetGlyph5x7( *p, szRows );
			for ( int row = 0; row < 7; ++row ) {
				for ( int col = 0; col < 5; ++col ) {
					if ( ( szRows[row] & ( 1u << ( 4 - col ) ) ) != 0u ) {
						pushRectPx( curX + ( float )col * fPix, startY + ( float )row * fPix, fPix, fPix, r, g, b );
					}
				}
			}
			curX += 6.0f * fPix;
		}
	};

	// [ES] 1. Fondo de la barra superior y linea separadora inferior.
	// [EN] 1. Top toolbar background and bottom accent divider.
	pushRectPx( 0.0f, 0.0f, fW, ( float )SIR_UI_BAR_HEIGHT, 0.10f, 0.13f, 0.19f );
	pushRectPx( 0.0f, ( float )( SIR_UI_BAR_HEIGHT - 1 ), fW, 1.0f, 0.25f, 0.34f, 0.46f );

	// [ES] 2. Fondo del panel desplegable de movimiento/zoom cuando esta abierto.
	// [EN] 2. Background of the expandable move/zoom panel when open.
	if ( state.bShowMovePanel && state.bHasNodes && !state.bIsPlaying ) {
		pushRectPx( ( float )SIR_UI_PANEL_X, ( float )SIR_UI_PANEL_Y, ( float )SIR_UI_PANEL_W, ( float )SIR_UI_PANEL_H, 0.10f,
		            0.13f, 0.19f );
		pushRectPx( ( float )SIR_UI_PANEL_X, ( float )SIR_UI_PANEL_Y, ( float )SIR_UI_PANEL_W, 1.0f, 0.28f, 0.38f, 0.52f );
	}

	// [ES] 3. Botones clicables con resaltado de estado activo, hover y texto centrado.
	// [EN] 3. Clickable buttons with active/hover highlighting and centered bitmap labels.
	for ( uint32_t i = 0u; i < nButtonCount; ++i ) {
		const sirViewportUIButton_t& btn = pButtons[i];
		float br = 0.18f, bg = 0.24f, bb = 0.34f;
		if ( btn.bDisabled ) {
			br = 0.13f; bg = 0.15f; bb = 0.20f;
		} else if ( btn.eAction == SIR_UI_ACTION_PLAY_STOP && btn.bActive ) {
			br = 0.72f; bg = 0.24f; bb = 0.22f; // STOP red
		} else if ( btn.eAction == SIR_UI_ACTION_PLAY_STOP ) {
			br = 0.18f; bg = 0.54f; bb = 0.34f; // PLAY green
		} else if ( btn.eAction == SIR_UI_ACTION_QUIT ) {
			br = 0.48f; bg = 0.18f; bb = 0.20f;
		} else if ( btn.bActive ) {
			br = 0.24f; bg = 0.52f; bb = 0.72f;
		}
		if ( btn.bHovered && !btn.bDisabled ) {
			br = br + 0.14f < 1.0f ? br + 0.14f : 1.0f;
			bg = bg + 0.14f < 1.0f ? bg + 0.14f : 1.0f;
			bb = bb + 0.14f < 1.0f ? bb + 0.14f : 1.0f;
		}
		pushRectPx( ( float )btn.iX, ( float )btn.iY, ( float )btn.iW, ( float )btn.iH, br, bg, bb );

		const float fPix = 1.6f;
		const size_t nChars = strlen( btn.szLabel );
		const float fTextW = nChars > 0u ? ( ( float )nChars * 6.0f - 1.0f ) * fPix : 0.0f;
		const float fTextH = 7.0f * fPix;
		const float fTextX = ( float )btn.iX + ( ( float )btn.iW - fTextW ) * 0.5f;
		const float fTextY = ( float )btn.iY + ( ( float )btn.iH - fTextH ) * 0.5f;
		const float tr = btn.bDisabled ? 0.45f : 0.95f;
		const float tg = btn.bDisabled ? 0.48f : 0.97f;
		const float tb = btn.bDisabled ? 0.54f : 1.00f;
		pushTextPx( fTextX, fTextY, btn.szLabel, fPix, tr, tg, tb );
	}
	return nVerts;
}
