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

#ifndef __SIRENGINE_SIROBJMESHLOADER_H__
#define __SIRENGINE_SIROBJMESHLOADER_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Codigos de resultado del cargador Wavefront .obj acotado en memoria (sin crecimiento ilimitado en heap).
// [EN] Result codes for the memory-bounded Wavefront .obj loader (zero unbounded heap growth).
typedef enum sirObjLoadResult_e : uint8_t
{
	SIR_OBJ_OK = 0,
	SIR_OBJ_INVALID_ARGUMENT = 1,
	SIR_OBJ_EMPTY_MESH = 2,
	SIR_OBJ_INVALID_SYNTAX = 3,
	SIR_OBJ_OUT_OF_RANGE_INDEX = 4,
	SIR_OBJ_CAPACITY = 5
} sirObjLoadResult_t;

// [ES] Vertice empaquetado de 11 floats (pos xyz, normal xyz, color rgb, uv xy), listo para VBO OpenGL 2.1 y 3.3+.
// [EN] Packed 11-float vertex (pos xyz, normal xyz, color rgb, uv xy), ready for OpenGL 2.1 and 3.3+ VBOs.
typedef struct sirObjVertex_s
{
	float fPos[3];
	float fNormal[3];
	float fColor[3];
	float fUV[2];
} sirObjVertex_t;

static_assert( sizeof( sirObjVertex_t ) == 11 * sizeof( float ), "sirObjVertex_t must stay tightly packed (11 floats)" );

// [ES] Buffers temporales propiedad del llamador para respetar la disciplina estricta de memoria UMA (512 MB).
// [EN] Caller-owned scratch buffers to enforce strict UMA memory discipline (512 MB runtime budget).
typedef struct sirObjLoadBuffers_s
{
	float *pScratchPositions; // [ES] 3 floats por posicion / [EN] 3 floats per position
	uint32_t nMaxPositions;
	float *pScratchNormals; // [ES] 3 floats por normal / [EN] 3 floats per normal
	uint32_t nMaxNormals;
	sirObjVertex_t *pOutVertices; // [ES] Salida triangulada / [EN] Triangulated vertex output
	uint32_t nMaxVertices;
	float *pScratchUVs; // [ES] 2 floats por UV 'vt' (opcional, nulo si no se usa) / [EN] 2 floats per 'vt' UV (optional, nullable)
	uint32_t nMaxUVs;
} sirObjLoadBuffers_t;

// [ES] Estadisticas de la malla cargada (vertices triangulados, triangulos y atributos fuente).
// [EN] Loaded mesh statistics (triangulated vertex count, triangle count, and source attribute counts).
typedef struct sirObjMeshInfo_s
{
	uint32_t nVertexCount;
	uint32_t nTriangleCount;
	uint32_t nSourcePositions;
	uint32_t nSourceNormals;
	uint32_t nSourceUVs;
} sirObjMeshInfo_t;

// [ES] Parsea texto Wavefront .obj (v, vt, vn, f con triangulos/quads e indices negativos) dentro de buffers acotados.
//      Si una cara no indica normales (vn), calcula automaticamente la normal plana del triangulo.
// [EN] Parses Wavefront .obj text (v, vt, vn, f with triangles/quads and negative indices) into caller-bounded buffers.
//      Automatically computes flat triangle normals when faces omit 'vn' indices.
sirObjLoadResult_t sirMeshLoadObjMemory( const char *pszText, size_t nBytes, const sirObjLoadBuffers_t& buffers,
                                         sirObjMeshInfo_t *pOutInfo ) noexcept;

#endif // __SIRENGINE_SIROBJMESHLOADER_H__
