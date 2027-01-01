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

#ifndef __SIRENGINE_SIRSCENEMESHBANK_H__
#define __SIRENGINE_SIRSCENEMESHBANK_H__

#include <Mesh/SIRObjMeshLoader.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Maximo de mallas .obj unicas deduplicadas por escena (disciplina UMA 512 MB).
// [EN] Maximum deduplicated unique .obj meshes per scene (512 MB UMA discipline).
static constexpr uint32_t SIR_SCENE_MESH_BANK_MAX_SLOTS = 16u;

// [ES] Referencia de malla extraida de un bloque [node ...] (# sir_viewport_mesh = <ruta.obj>).
// [EN] Mesh reference extracted from a [node ...] block (# sir_viewport_mesh = <path.obj>).
typedef struct sirSceneNodeMeshRef_s
{
	char szPath[256];
} sirSceneNodeMeshRef_t;

// [ES] Extrae las directivas '# sir_viewport_mesh = <ruta>' por cada nodo de un archivo .tscn.
// [EN] Extracts '# sir_viewport_mesh = <path>' directives for each node in a .tscn scene source.
uint32_t sirSceneParseNodeMeshRefs( const char *pszSource, size_t nSourceBytes, sirSceneNodeMeshRef_t *pOutRefs,
                                    uint32_t nMaxNodes ) noexcept;

// [ES] Resuelve una ruta de malla relativa respecto al directorio del archivo .tscn (o conserva rutas absolutas).
// [EN] Resolves a relative mesh path against the .tscn scene directory (or preserves absolute paths).
bool sirSceneResolveMeshPath( const char *pszScenePath, const char *pszMeshRef, char *pszOutPath, size_t nOutCapacity ) noexcept;

// [ES] Banco acotado y deduplicado de mallas .obj por escena para SIREngine y SIREditor (libera todo en destructor).
// [EN] Bounded, deduplicating per-scene .obj mesh bank for SIREngine and SIREditor (auto-released on destruction).
class SIRSceneMeshBank
{
public:
	SIRSceneMeshBank( void ) noexcept;
	~SIRSceneMeshBank( void ) noexcept;

	SIRSceneMeshBank( const SIRSceneMeshBank& ) = delete;
	SIRSceneMeshBank& operator=( const SIRSceneMeshBank& ) = delete;

	// [ES] Parsea '# sir_viewport_mesh' del .tscn, carga cada .obj unico una sola vez y asigna indices 1..N (0 = sin malla).
	// [EN] Parses '# sir_viewport_mesh' from .tscn, loads each unique .obj once, and writes 1..N slot indices (0 = default).
	uint32_t loadFromScene( const char *pszScenePath, const char *pszSource, size_t nSourceBytes, uint32_t *pOutNodeMeshIndices,
	                        uint32_t nNodeCount ) noexcept;

	void release( void ) noexcept;

	uint32_t getSlotCount( void ) const noexcept { return m_nSlotCount; }
	const float *getSlotVertices( uint32_t iSlot ) const noexcept;
	uint32_t getSlotVertexCount( uint32_t iSlot ) const noexcept;
	const char *getSlotPath( uint32_t iSlot ) const noexcept;

private:
	typedef struct sirBankSlot_s
	{
		char szResolvedPath[512];
		sirObjVertex_t *pVertices;
		uint32_t nVertexCount;
	} sirBankSlot_t;

	sirBankSlot_t m_szSlots[SIR_SCENE_MESH_BANK_MAX_SLOTS];
	uint32_t m_nSlotCount;
};

#endif // __SIRENGINE_SIRSCENEMESHBANK_H__
