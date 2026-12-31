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

#ifndef __SIRENGINE_SIREDITORTRANSFORMHISTORY_H__
#define __SIRENGINE_SIREDITORTRANSFORMHISTORY_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Capacidad fija del historial de transformaciones (~3.5 KiB en stack, 0 bytes en heap).
// [EN] Fixed transform history capacity (~3.5 KiB on stack, 0 heap bytes).
constexpr uint32_t SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY = 128;

// [ES] Registro inmutable de una edicion de posicion 3D sobre un nodo del viewport.
// [EN] Immutable record of a single 3D position edit on a viewport node.
typedef struct sirEditorTransformEdit_s
{
	uint32_t nNodeIndex;
	float fBefore[3];
	float fAfter[3];
} sirEditorTransformEdit_t;

// [ES] Historial acotado Undo/Redo de transformaciones 3D para SIREditor (sin asignaciones dinamicas).
//      Cuando se llena la capacidad fija, descarta la entrada mas antigua conservando siempre las ultimas 128 ediciones.
// [EN] Bounded Undo/Redo 3D transform history for SIREditor (zero dynamic allocations).
//      When capacity is reached, drops the oldest entry while keeping the most recent 128 edits.
class SIREditorTransformHistory
{
public:
	SIREditorTransformHistory( void ) noexcept = default;

	// [ES] Limpia todo el historial de Undo/Redo / [EN] Clears the entire Undo/Redo history.
	void clear( void ) noexcept;

	// [ES] Registra una nueva edicion y descarta cualquier rama Redo pendiente.
	// [EN] Pushes a new edit and discards any pending Redo branch.
	void push( uint32_t nNodeIndex, const float fBefore[3], const float fAfter[3] ) noexcept;

	// [ES] Deshace la ultima edicion (Ctrl+Z) y devuelve el registro aplicado en *pOutEdit.
	// [EN] Undoes the latest edit (Ctrl+Z) and returns the reverted record in *pOutEdit.
	bool undo( sirEditorTransformEdit_t *pOutEdit ) noexcept;

	// [ES] Rehace la siguiente edicion (Ctrl+Y) y devuelve el registro aplicado en *pOutEdit.
	// [EN] Redoes the next edit (Ctrl+Y) and returns the reapplied record in *pOutEdit.
	bool redo( sirEditorTransformEdit_t *pOutEdit ) noexcept;

	uint32_t getUndoCount( void ) const noexcept { return m_nCursor; }
	uint32_t getRedoCount( void ) const noexcept { return m_nCount - m_nCursor; }
	bool canUndo( void ) const noexcept { return m_nCursor > 0; }
	bool canRedo( void ) const noexcept { return m_nCursor < m_nCount; }

private:
	sirEditorTransformEdit_t m_szEdits[SIR_EDITOR_TRANSFORM_HISTORY_CAPACITY] = {};
	uint32_t m_nCount = 0;
	uint32_t m_nCursor = 0;
};

#endif // __SIRENGINE_SIREDITORTRANSFORMHISTORY_H__
