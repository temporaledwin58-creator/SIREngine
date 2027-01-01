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

#ifndef __SIRENGINE_SIRVIEWPORTUI_H__
#define __SIRENGINE_SIRVIEWPORTUI_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Capacidades fijas del menu 2D del viewport (disciplina estricta UMA 512 MB, cero crecimiento dinamico).
// [EN] Fixed capacities for the 2D viewport menu (strict 512 MB UMA discipline, zero unbounded heap growth).
static constexpr uint32_t SIR_UI_MAX_BUTTONS = 32u;
static constexpr uint32_t SIR_UI_VERTEX_FLOATS = 11u;
static constexpr uint32_t SIR_UI_MAX_VERTICES = 24576u;

// [ES] Acciones disparadas por los botones clicables de la barra superior y panel de movimiento.
// [EN] Actions triggered by clickable buttons on the top toolbar and move panel.
typedef enum sirViewportUIAction_e : uint8_t
{
	SIR_UI_ACTION_NONE = 0,
	SIR_UI_ACTION_PLAY_STOP,
	SIR_UI_ACTION_SAVE,
	SIR_UI_ACTION_UNDO,
	SIR_UI_ACTION_REDO,
	SIR_UI_ACTION_PREV_NODE,
	SIR_UI_ACTION_NEXT_NODE,
	SIR_UI_ACTION_TOGGLE_GRID,
	SIR_UI_ACTION_TOGGLE_MOVE_PANEL,
	SIR_UI_ACTION_RESET_CAMERA,
	SIR_UI_ACTION_QUIT,
	SIR_UI_ACTION_MOVE_NEG_X,
	SIR_UI_ACTION_MOVE_POS_X,
	SIR_UI_ACTION_MOVE_NEG_Y,
	SIR_UI_ACTION_MOVE_POS_Y,
	SIR_UI_ACTION_MOVE_NEG_Z,
	SIR_UI_ACTION_MOVE_POS_Z,
	SIR_UI_ACTION_ZOOM_IN,
	SIR_UI_ACTION_ZOOM_OUT
} sirViewportUIAction_t;

// [ES] Boton rectangular 2D en pixeles de ventana (origen superior-izquierdo) con etiqueta y estado visual.
// [EN] 2D rectangular button in window pixels (top-left origin) with label and visual state.
typedef struct sirViewportUIButton_s
{
	sirViewportUIAction_t eAction;
	int32_t iX;
	int32_t iY;
	int32_t iW;
	int32_t iH;
	char szLabel[20];
	bool bActive;
	bool bDisabled;
	bool bHovered;
} sirViewportUIButton_t;

// [ES] Estado de entrada del viewport usado para construir el layout y la geometria del menu 2D.
// [EN] Viewport state snapshot used to build the 2D menu layout and geometry.
typedef struct sirViewportUIState_s
{
	uint32_t nWidth;
	uint32_t nHeight;
	int32_t iMouseX;
	int32_t iMouseY;
	bool bAllowPlayToggle;
	bool bIsPlaying;
	bool bCanSave;
	bool bCanUndo;
	bool bCanRedo;
	bool bShowGrid;
	bool bShowMovePanel;
	bool bHasNodes;
} sirViewportUIState_t;

// [ES] Construye la lista acotada de botones del menu superior y del panel de movimiento (si esta desplegado).
// [EN] Builds the bounded list of top-bar buttons and move-panel buttons (when expanded).
uint32_t sirViewportUIBuildLayout( const sirViewportUIState_t& state, sirViewportUIButton_t *pOutButtons,
                                   uint32_t nMaxButtons ) noexcept;

// [ES] Evalua si un clic en (iMouseX, iMouseY) cae dentro de algun boton habilitado del menu.
// [EN] Tests whether a click at (iMouseX, iMouseY) hits any enabled menu button.
sirViewportUIAction_t sirViewportUIHitTest( const sirViewportUIButton_t *pButtons, uint32_t nButtonCount, int32_t iMouseX,
                                            int32_t iMouseY ) noexcept;

// [ES] Indica si el punto (iMouseX, iMouseY) cae sobre el fondo de la barra o del panel de movimiento (para bloquear ray-picking).
// [EN] Returns true if (iMouseX, iMouseY) lies over the menu bar or move panel background (to block 3D ray-picking behind UI).
bool sirViewportUIIsPointOverMenu( const sirViewportUIState_t& state, int32_t iMouseX, int32_t iMouseY ) noexcept;

// [ES] Genera triangulos 2D en NDC (11 floats/vertice) para la barra, botones y texto bitmap 5x7 sin texturas externas.
// [EN] Emits 2D NDC triangles (11 floats/vertex) for the bar, buttons, and 5x7 bitmap text with zero external textures.
uint32_t sirViewportUIBuildGeometry( const sirViewportUIState_t& state, const sirViewportUIButton_t *pButtons, uint32_t nButtonCount,
                                     float *pOutVertices, uint32_t nMaxVertices ) noexcept;

#endif // __SIRENGINE_SIRVIEWPORTUI_H__
