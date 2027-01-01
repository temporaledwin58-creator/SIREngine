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
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// [ES] Resuelve un indice OBJ (positivo 1-based o negativo relativo al final) a indice 0-based seguro.
// [EN] Resolves an OBJ index (1-based positive or end-relative negative) to a safe 0-based index.
static bool sirObjResolveIndex( int32_t iRaw, uint32_t nCount, uint32_t *pOut ) noexcept
{
	if ( iRaw == 0 || nCount == 0 ) {
		return false;
	}
	int64_t nResolved = iRaw > 0 ? ( int64_t )iRaw - 1 : ( int64_t )nCount + ( int64_t )iRaw;
	if ( nResolved < 0 || nResolved >= ( int64_t )nCount ) {
		return false;
	}
	*pOut = ( uint32_t )nResolved;
	return true;
}

// [ES] Parsea un token de vertice de cara OBJ ("v", "v/vt", "v//vn" o "v/vt/vn").
// [EN] Parses a single OBJ face vertex token ("v", "v/vt", "v//vn", or "v/vt/vn").
static bool sirObjParseFaceCorner( const char *pszToken, int32_t *pPosIdx, int32_t *pUvIdx, int32_t *pNormIdx ) noexcept
{
	if ( pszToken == nullptr || *pszToken == '\0' ) {
		return false;
	}
	char *pEnd = nullptr;
	const long nPos = strtol( pszToken, &pEnd, 10 );
	if ( pEnd == pszToken || nPos == 0 ) {
		return false;
	}
	*pPosIdx = ( int32_t )nPos;
	*pUvIdx = 0;
	*pNormIdx = 0;
	if ( *pEnd == '/' ) {
		++pEnd;
		// [ES] Lee el indice opcional de coordenada de textura (vt) / [EN] Parse optional texture coordinate index (vt)
		if ( *pEnd != '\0' && *pEnd != '/' ) {
			char *pUvEnd = nullptr;
			const long nUv = strtol( pEnd, &pUvEnd, 10 );
			if ( pUvEnd != pEnd && nUv != 0 ) {
				*pUvIdx = ( int32_t )nUv;
			}
			pEnd = pUvEnd;
		}
		if ( *pEnd == '/' ) {
			++pEnd;
			if ( *pEnd != '\0' ) {
				char *pNormEnd = nullptr;
				const long nNorm = strtol( pEnd, &pNormEnd, 10 );
				if ( pNormEnd != pEnd && nNorm != 0 ) {
					*pNormIdx = ( int32_t )nNorm;
				}
			}
		}
	}
	return true;
}

// [ES] Calcula normal plana normalizada de un triangulo (p0, p1, p2) cuando el .obj no trae normales 'vn'.
// [EN] Computes a unit flat normal for triangle (p0, p1, p2) when the .obj omits 'vn' normals.
static void sirObjComputeFlatNormal( const float p0[3], const float p1[3], const float p2[3], float outN[3] ) noexcept
{
	const float e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
	const float e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
	const float nx = e1[1] * e2[2] - e1[2] * e2[1];
	const float ny = e1[2] * e2[0] - e1[0] * e2[2];
	const float nz = e1[0] * e2[1] - e1[1] * e2[0];
	const float fLen = sqrtf( nx * nx + ny * ny + nz * nz );
	if ( fLen > 1e-6f ) {
		outN[0] = nx / fLen;
		outN[1] = ny / fLen;
		outN[2] = nz / fLen;
	} else {
		outN[0] = 0.0f;
		outN[1] = 1.0f;
		outN[2] = 0.0f;
	}
}

sirObjLoadResult_t sirMeshLoadObjMemory( const char *pszText, size_t nBytes, const sirObjLoadBuffers_t& buffers,
                                         sirObjMeshInfo_t *pOutInfo ) noexcept
{
	if ( pszText == nullptr || pOutInfo == nullptr || buffers.pScratchPositions == nullptr || buffers.nMaxPositions == 0 ||
	     buffers.pOutVertices == nullptr || buffers.nMaxVertices < 3 ) {
		return SIR_OBJ_INVALID_ARGUMENT;
	}
	*pOutInfo = {};

	uint32_t nPositions = 0;
	uint32_t nNormals = 0;
	uint32_t nUVs = 0;
	uint32_t nVertices = 0;

	size_t iPos = 0;
	while ( iPos < nBytes ) {
		size_t iEnd = iPos;
		while ( iEnd < nBytes && pszText[iEnd] != '\n' ) {
			++iEnd;
		}
		size_t nLen = iEnd - iPos;
		if ( nLen > 0 && pszText[iPos + nLen - 1] == '\r' ) {
			--nLen;
		}
		// [ES] Copia acotada de la linea en stack (max 511 bytes) / [EN] Bounded stack copy of the line (max 511 bytes)
		char szLine[512] = {};
		const size_t nCopy = nLen < sizeof( szLine ) - 1 ? nLen : sizeof( szLine ) - 1;
		memcpy( szLine, pszText + iPos, nCopy );
		szLine[nCopy] = '\0';
		iPos = iEnd < nBytes ? iEnd + 1 : nBytes;

		const char *p = szLine;
		while ( *p == ' ' || *p == '\t' ) {
			++p;
		}
		if ( *p == '\0' || *p == '#' ) {
			continue;
		}

		if ( p[0] == 'v' && ( p[1] == ' ' || p[1] == '\t' ) ) {
			float x = 0.0f, y = 0.0f, z = 0.0f;
			if ( sscanf( p + 2, "%f %f %f", &x, &y, &z ) != 3 || !isfinite( x ) || !isfinite( y ) || !isfinite( z ) ) {
				return SIR_OBJ_INVALID_SYNTAX;
			}
			if ( nPositions >= buffers.nMaxPositions ) {
				return SIR_OBJ_CAPACITY;
			}
			buffers.pScratchPositions[nPositions * 3 + 0] = x;
			buffers.pScratchPositions[nPositions * 3 + 1] = y;
			buffers.pScratchPositions[nPositions * 3 + 2] = z;
			++nPositions;
		} else if ( p[0] == 'v' && p[1] == 't' && ( p[2] == ' ' || p[2] == '\t' ) ) {
			float u = 0.0f, v = 0.0f;
			if ( sscanf( p + 3, "%f %f", &u, &v ) != 2 || !isfinite( u ) || !isfinite( v ) ) {
				return SIR_OBJ_INVALID_SYNTAX;
			}
			if ( buffers.pScratchUVs != nullptr && nUVs < buffers.nMaxUVs ) {
				buffers.pScratchUVs[nUVs * 2 + 0] = u;
				buffers.pScratchUVs[nUVs * 2 + 1] = v;
				++nUVs;
			}
		} else if ( p[0] == 'v' && p[1] == 'n' && ( p[2] == ' ' || p[2] == '\t' ) ) {
			float nx = 0.0f, ny = 0.0f, nz = 0.0f;
			if ( sscanf( p + 3, "%f %f %f", &nx, &ny, &nz ) != 3 || !isfinite( nx ) || !isfinite( ny ) || !isfinite( nz ) ) {
				return SIR_OBJ_INVALID_SYNTAX;
			}
			if ( buffers.pScratchNormals != nullptr && nNormals < buffers.nMaxNormals ) {
				buffers.pScratchNormals[nNormals * 3 + 0] = nx;
				buffers.pScratchNormals[nNormals * 3 + 1] = ny;
				buffers.pScratchNormals[nNormals * 3 + 2] = nz;
				++nNormals;
			}
		} else if ( p[0] == 'f' && ( p[1] == ' ' || p[1] == '\t' ) ) {
			// [ES] Parsea hasta 16 vertices por poligono y triangula en abanico (fan triangulation).
			// [EN] Parses up to 16 corners per polygon face and emits fan-triangulated triangles.
			int32_t szCornerPos[16] = {};
			int32_t szCornerUV[16] = {};
			int32_t szCornerNorm[16] = {};
			uint32_t nCorners = 0;
			const char *q = p + 2;
			while ( *q != '\0' && nCorners < 16 ) {
				while ( *q == ' ' || *q == '\t' ) {
					++q;
				}
				if ( *q == '\0' ) {
					break;
				}
				char szTok[64] = {};
				uint32_t nTok = 0;
				while ( *q != '\0' && *q != ' ' && *q != '\t' && nTok < sizeof( szTok ) - 1 ) {
					szTok[nTok++] = *q++;
				}
				szTok[nTok] = '\0';
				if ( !sirObjParseFaceCorner( szTok, &szCornerPos[nCorners], &szCornerUV[nCorners], &szCornerNorm[nCorners] ) ) {
					return SIR_OBJ_INVALID_SYNTAX;
				}
				++nCorners;
			}
			if ( nCorners < 3 ) {
				return SIR_OBJ_INVALID_SYNTAX;
			}

			for ( uint32_t t = 1; t + 1 < nCorners; ++t ) {
				if ( nVertices + 3 > buffers.nMaxVertices ) {
					return SIR_OBJ_CAPACITY;
				}
				const uint32_t szIdx[3] = { 0, t, t + 1 };
				uint32_t szResolvedPos[3] = {};
				uint32_t szResolvedUV[3] = { UINT32_MAX, UINT32_MAX, UINT32_MAX };
				uint32_t szResolvedNorm[3] = { UINT32_MAX, UINT32_MAX, UINT32_MAX };
				for ( uint32_t k = 0; k < 3; ++k ) {
					if ( !sirObjResolveIndex( szCornerPos[szIdx[k]], nPositions, &szResolvedPos[k] ) ) {
						return SIR_OBJ_OUT_OF_RANGE_INDEX;
					}
					if ( szCornerUV[szIdx[k]] != 0 && buffers.pScratchUVs != nullptr ) {
						if ( !sirObjResolveIndex( szCornerUV[szIdx[k]], nUVs, &szResolvedUV[k] ) ) {
							return SIR_OBJ_OUT_OF_RANGE_INDEX;
						}
					}
					if ( szCornerNorm[szIdx[k]] != 0 && buffers.pScratchNormals != nullptr ) {
						if ( !sirObjResolveIndex( szCornerNorm[szIdx[k]], nNormals, &szResolvedNorm[k] ) ) {
							return SIR_OBJ_OUT_OF_RANGE_INDEX;
						}
					}
				}
				float szFlatN[3] = { 0.0f, 1.0f, 0.0f };
				if ( szResolvedNorm[0] == UINT32_MAX || szResolvedNorm[1] == UINT32_MAX || szResolvedNorm[2] == UINT32_MAX ) {
					sirObjComputeFlatNormal( buffers.pScratchPositions + szResolvedPos[0] * 3,
					                         buffers.pScratchPositions + szResolvedPos[1] * 3,
					                         buffers.pScratchPositions + szResolvedPos[2] * 3, szFlatN );
				}
				for ( uint32_t k = 0; k < 3; ++k ) {
					sirObjVertex_t& dst = buffers.pOutVertices[nVertices++];
					const float *pPos = buffers.pScratchPositions + szResolvedPos[k] * 3;
					const float *pNorm = szResolvedNorm[k] != UINT32_MAX ? ( buffers.pScratchNormals + szResolvedNorm[k] * 3 ) : szFlatN;
					dst.fPos[0] = pPos[0];
					dst.fPos[1] = pPos[1];
					dst.fPos[2] = pPos[2];
					dst.fNormal[0] = pNorm[0];
					dst.fNormal[1] = pNorm[1];
					dst.fNormal[2] = pNorm[2];
					dst.fColor[0] = 1.0f;
					dst.fColor[1] = 1.0f;
					dst.fColor[2] = 1.0f;
					if ( szResolvedUV[k] != UINT32_MAX ) {
						dst.fUV[0] = buffers.pScratchUVs[szResolvedUV[k] * 2 + 0];
						dst.fUV[1] = buffers.pScratchUVs[szResolvedUV[k] * 2 + 1];
					} else {
						dst.fUV[0] = 0.0f;
						dst.fUV[1] = 0.0f;
					}
				}
			}
		}
	}

	if ( nVertices == 0 ) {
		return SIR_OBJ_EMPTY_MESH;
	}
	pOutInfo->nVertexCount = nVertices;
	pOutInfo->nTriangleCount = nVertices / 3;
	pOutInfo->nSourcePositions = nPositions;
	pOutInfo->nSourceNormals = nNormals;
	pOutInfo->nSourceUVs = nUVs;
	return SIR_OBJ_OK;
}
