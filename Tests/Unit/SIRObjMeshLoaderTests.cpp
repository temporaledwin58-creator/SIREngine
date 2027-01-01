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

#include <Mesh/SIRObjMeshLoader.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// [ES] Prueba carga de .obj con triangulos, quads, indices negativos, normales automaticas y limites de capacidad.
// [EN] Tests .obj loading with triangles, quads, negative indices, auto flat normals, and capacity limits.
int main( void )
{
	// [ES] 1. Quad sin normales (debe triangularse en 2 triangulos = 6 vertices con normal +Y)
	// [EN] 1. Quad without normals (must fan-triangulate into 2 triangles = 6 vertices with +Y normal)
	static constexpr char szQuadObj[] =
	    "# quad test\n"
	    "v 0.0 0.0 0.0\r\n"
	    "v 0.0 0.0 1.0\r\n"
	    "v 1.0 0.0 1.0\r\n"
	    "v 1.0 0.0 0.0\r\n"
	    "f 1 2 3 4\r\n";

	float szPos[16 * 3] = {};
	float szNorm[16 * 3] = {};
	sirObjVertex_t szVerts[16] = {};
	const sirObjLoadBuffers_t bufs = { szPos, 16, szNorm, 16, szVerts, 16 };
	sirObjMeshInfo_t info = {};
	assert( sirMeshLoadObjMemory( szQuadObj, sizeof( szQuadObj ) - 1, bufs, &info ) == SIR_OBJ_OK );
	assert( info.nSourcePositions == 4 && info.nTriangleCount == 2 && info.nVertexCount == 6 );
	assert( fabsf( szVerts[0].fNormal[1] - 1.0f ) < 0.001f );

	// [ES] 2. Triangulo con indices negativos, normales explicitas y UVs 'vt' (v/vt/vn y v//vn)
	// [EN] 2. Triangle with negative indices, explicit normals, and 'vt' UVs (v/vt/vn and v//vn)
	static constexpr char szNegObj[] =
	    "v 0 0 0\n"
	    "v 1 0 0\n"
	    "v 0 1 0\n"
	    "vt 0.25 0.75\n"
	    "vt 1.0 0.5\n"
	    "vn 0 0 1\n"
	    "f -3/1/-1 -2/-1/-1 -1//-1\n";
	float szUV[16 * 2] = {};
	const sirObjLoadBuffers_t uvBufs = { szPos, 16, szNorm, 16, szVerts, 16, szUV, 16 };
	assert( sirMeshLoadObjMemory( szNegObj, sizeof( szNegObj ) - 1, uvBufs, &info ) == SIR_OBJ_OK );
	assert( info.nTriangleCount == 1 && info.nVertexCount == 3 && info.nSourceNormals == 1 && info.nSourceUVs == 2 );
	assert( fabsf( szVerts[0].fNormal[2] - 1.0f ) < 0.001f );
	assert( fabsf( szVerts[0].fUV[0] - 0.25f ) < 0.001f && fabsf( szVerts[0].fUV[1] - 0.75f ) < 0.001f );
	assert( fabsf( szVerts[1].fUV[0] - 1.0f ) < 0.001f && fabsf( szVerts[1].fUV[1] - 0.5f ) < 0.001f );
	assert( fabsf( szVerts[2].fUV[0] ) < 0.001f && fabsf( szVerts[2].fUV[1] ) < 0.001f );

	// [ES] 3. Casos negativos (indice fuera de rango de posicion o UV, capacidad insuficiente, malla vacia)
	// [EN] 3. Negative cases (out-of-range position or UV index, capacity overflow, empty mesh)
	static constexpr char szBadUvIdx[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nf 1/2 2/1 3/1\n";
	assert( sirMeshLoadObjMemory( szBadUvIdx, sizeof( szBadUvIdx ) - 1, uvBufs, &info ) == SIR_OBJ_OUT_OF_RANGE_INDEX );
	static constexpr char szBadIdx[] = "v 0 0 0\nf 1 2 3\n";
	assert( sirMeshLoadObjMemory( szBadIdx, sizeof( szBadIdx ) - 1, bufs, &info ) == SIR_OBJ_OUT_OF_RANGE_INDEX );

	static constexpr char szEmpty[] = "# only comments\n";
	assert( sirMeshLoadObjMemory( szEmpty, sizeof( szEmpty ) - 1, bufs, &info ) == SIR_OBJ_EMPTY_MESH );

	const sirObjLoadBuffers_t tinyBufs = { szPos, 16, szNorm, 16, szVerts, 3 };
	assert( sirMeshLoadObjMemory( szQuadObj, sizeof( szQuadObj ) - 1, tinyBufs, &info ) == SIR_OBJ_CAPACITY );

	puts( "SIRObjMeshLoader bounded Wavefront OBJ tests passed" );
	return 0;
}
