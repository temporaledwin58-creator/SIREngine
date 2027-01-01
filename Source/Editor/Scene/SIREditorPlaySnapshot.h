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

#ifndef __SIRENGINE_SIREDITORPLAYSNAPSHOT_H__
#define __SIRENGINE_SIREDITORPLAYSNAPSHOT_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Capacidad fija de nodos capturados al iniciar modo Play (F6) sin asignaciones en heap (disciplina UMA).
// [EN] Fixed node capacity captured when entering Play mode (F6) with zero heap allocations (UMA discipline).
static constexpr uint32_t SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES = 64u;

// [ES] Guarda y restaura las posiciones 3D previas a Play (F6) en SIREditor para que Stop deje la escena intacta.
// [EN] Captures and restores pre-Play (F6) 3D node positions in SIREditor so Stop leaves the authored scene intact.
class SIREditorPlaySnapshot
{
public:
	SIREditorPlaySnapshot( void ) noexcept;

	// [ES] Captura las posiciones iniciales de nNodeCount nodos y activa el estado Play.
	// [EN] Captures initial positions for nNodeCount nodes and activates Play state.
	bool beginPlay( const float ( *pPositions )[3], uint32_t nNodeCount ) noexcept;

	// [ES] Restaura las posiciones capturadas y desactiva el estado Play.
	// [EN] Restores captured positions and deactivates Play state.
	bool stopAndRestore( float ( *pPositions )[3], uint32_t nNodeCount ) noexcept;

	void reset( void ) noexcept;

	bool isPlaying( void ) const noexcept { return m_bPlaying; }
	uint32_t getCapturedCount( void ) const noexcept { return m_nCapturedCount; }

private:
	float m_szSavedPos[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES][3];
	uint32_t m_nCapturedCount;
	bool m_bPlaying;
};

#endif // __SIRENGINE_SIREDITORPLAYSNAPSHOT_H__
