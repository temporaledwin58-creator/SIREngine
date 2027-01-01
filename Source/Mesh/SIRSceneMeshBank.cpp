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

#include <Mesh/SIRSceneMeshBank.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t sirSceneParseNodeMeshRefs( const char *pszSource, size_t nSourceBytes, sirSceneNodeMeshRef_t *pOutRefs,
                                    uint32_t nMaxNodes ) noexcept
{
	if ( pszSource == nullptr || pOutRefs == nullptr || nMaxNodes == 0u ) {
		return 0u;
	}
	memset( pOutRefs, 0, sizeof( sirSceneNodeMeshRef_t ) * ( size_t )nMaxNodes );

	static constexpr char SZ_PREFIX[] = "# sir_viewport_mesh =";
	constexpr size_t N_PREFIX = sizeof( SZ_PREFIX ) - 1u;

	int32_t iCurrentNode = -1;
	uint32_t nMatched = 0u;
	size_t iPos = 0u;
	while ( iPos < nSourceBytes ) {
		size_t iEnd = iPos;
		while ( iEnd < nSourceBytes && pszSource[iEnd] != '\n' ) {
			++iEnd;
		}
		size_t nLen = iEnd - iPos;
		if ( nLen > 0u && pszSource[iPos + nLen - 1u] == '\r' ) {
			--nLen;
		}
		const char *pszLine = pszSource + iPos;
		if ( nLen >= 6u && memcmp( pszLine, "[node ", 6u ) == 0 ) {
			++iCurrentNode;
		} else if ( nLen > 0u && pszLine[0] == '[' ) {
			iCurrentNode = -1;
		} else if ( iCurrentNode >= 0 && ( uint32_t )iCurrentNode < nMaxNodes && nLen > N_PREFIX &&
		            memcmp( pszLine, SZ_PREFIX, N_PREFIX ) == 0 ) {
			size_t iStart = N_PREFIX;
			size_t iStop = nLen;
			while ( iStart < iStop && ( pszLine[iStart] == ' ' || pszLine[iStart] == '\t' ) ) {
				++iStart;
			}
			while ( iStop > iStart && ( pszLine[iStop - 1u] == ' ' || pszLine[iStop - 1u] == '\t' ) ) {
				--iStop;
			}
			// [ES] Permite rutas entre comillas dobles opcionales ("modelo.obj").
			// [EN] Allows optional surrounding double quotes ("model.obj").
			if ( iStop - iStart >= 2u && pszLine[iStart] == '"' && pszLine[iStop - 1u] == '"' ) {
				++iStart;
				--iStop;
			}
			const size_t nPathLen = iStop - iStart;
			if ( nPathLen > 0u && nPathLen < sizeof( pOutRefs[iCurrentNode].szPath ) ) {
				if ( pOutRefs[iCurrentNode].szPath[0] == '\0' ) {
					++nMatched;
				}
				memcpy( pOutRefs[iCurrentNode].szPath, pszLine + iStart, nPathLen );
				pOutRefs[iCurrentNode].szPath[nPathLen] = '\0';
			}
		}
		iPos = iEnd < nSourceBytes ? iEnd + 1u : nSourceBytes;
	}
	return nMatched;
}

bool sirSceneResolveMeshPath( const char *pszScenePath, const char *pszMeshRef, char *pszOutPath, size_t nOutCapacity ) noexcept
{
	if ( pszMeshRef == nullptr || pszMeshRef[0] == '\0' || pszOutPath == nullptr || nOutCapacity < 2u ) {
		return false;
	}
	// [ES] Ruta absoluta POSIX o Windows (C:\...) se conserva directamente.
	// [EN] Absolute POSIX or Windows (C:\...) paths are preserved directly.
	const bool bAbsolute = pszMeshRef[0] == '/' || pszMeshRef[0] == '\\' ||
	                       ( pszMeshRef[0] != '\0' && pszMeshRef[1] == ':' && ( pszMeshRef[2] == '/' || pszMeshRef[2] == '\\' ) );
	if ( bAbsolute || pszScenePath == nullptr || pszScenePath[0] == '\0' ) {
		const size_t nLen = strlen( pszMeshRef );
		if ( nLen >= nOutCapacity ) {
			return false;
		}
		memcpy( pszOutPath, pszMeshRef, nLen + 1u );
		return true;
	}

	const char *pLastSlash = strrchr( pszScenePath, '/' );
	const char *pLastBack = strrchr( pszScenePath, '\\' );
	const char *pSep = pLastSlash;
	if ( pLastBack != nullptr && ( pSep == nullptr || pLastBack > pSep ) ) {
		pSep = pLastBack;
	}
	if ( pSep == nullptr ) {
		const size_t nLen = strlen( pszMeshRef );
		if ( nLen >= nOutCapacity ) {
			return false;
		}
		memcpy( pszOutPath, pszMeshRef, nLen + 1u );
		return true;
	}
	const size_t nDirLen = ( size_t )( pSep - pszScenePath ) + 1u;
	const size_t nRefLen = strlen( pszMeshRef );
	if ( nDirLen + nRefLen >= nOutCapacity ) {
		return false;
	}
	memcpy( pszOutPath, pszScenePath, nDirLen );
	memcpy( pszOutPath + nDirLen, pszMeshRef, nRefLen + 1u );
	return true;
}

SIRSceneMeshBank::SIRSceneMeshBank( void ) noexcept : m_szSlots{}, m_nSlotCount( 0u )
{
}

SIRSceneMeshBank::~SIRSceneMeshBank( void ) noexcept
{
	release();
}

void SIRSceneMeshBank::release( void ) noexcept
{
	for ( uint32_t iSlot = 0u; iSlot < m_nSlotCount; ++iSlot ) {
		free( m_szSlots[iSlot].pVertices );
		m_szSlots[iSlot] = {};
	}
	m_nSlotCount = 0u;
}

// [ES] Carga un archivo .obj acotado (tope 1 MiB texto / 49152 vertices) para un slot del banco.
// [EN] Loads a bounded .obj file (1 MiB text / 49152 vertex cap) for one bank slot.
static bool sirBankLoadObjFile( const char *pszObjPath, sirObjVertex_t **ppOutVerts, uint32_t *pOutCount ) noexcept
{
	FILE *pFile = fopen( pszObjPath, "rb" );
	if ( pFile == nullptr ) {
		fprintf( stderr, "SIRSceneMeshBank: cannot open node mesh %s\n", pszObjPath );
		return false;
	}
	constexpr size_t MAX_OBJ_TEXT_BYTES = 1024u * 1024u;
	char *pText = ( char * )malloc( MAX_OBJ_TEXT_BYTES );
	if ( pText == nullptr ) {
		( void )fclose( pFile );
		return false;
	}
	const size_t nRead = fread( pText, 1u, MAX_OBJ_TEXT_BYTES, pFile );
	const int nExtra = fgetc( pFile );
	const bool bReadOk = !ferror( pFile ) && nExtra == EOF && nRead > 0u;
	( void )fclose( pFile );
	if ( !bReadOk ) {
		free( pText );
		fprintf( stderr, "SIRSceneMeshBank: failed reading node mesh %s (empty or >1 MiB)\n", pszObjPath );
		return false;
	}

	constexpr uint32_t MAX_POS = 16384u;
	constexpr uint32_t MAX_NORM = 16384u;
	constexpr uint32_t MAX_UVS = 16384u;
	constexpr uint32_t MAX_VERTS = 49152u;
	float *pScratchPos = ( float * )malloc( ( size_t )MAX_POS * 3u * sizeof( float ) );
	float *pScratchNorm = ( float * )malloc( ( size_t )MAX_NORM * 3u * sizeof( float ) );
	float *pScratchUV = ( float * )malloc( ( size_t )MAX_UVS * 2u * sizeof( float ) );
	sirObjVertex_t *pVerts = ( sirObjVertex_t * )malloc( ( size_t )MAX_VERTS * sizeof( sirObjVertex_t ) );
	if ( pScratchPos == nullptr || pScratchNorm == nullptr || pScratchUV == nullptr || pVerts == nullptr ) {
		free( pScratchPos );
		free( pScratchNorm );
		free( pScratchUV );
		free( pVerts );
		free( pText );
		return false;
	}

	const sirObjLoadBuffers_t bufs = { pScratchPos, MAX_POS, pScratchNorm, MAX_NORM, pVerts, MAX_VERTS, pScratchUV, MAX_UVS };
	sirObjMeshInfo_t info = {};
	const sirObjLoadResult_t eRes = sirMeshLoadObjMemory( pText, nRead, bufs, &info );
	free( pScratchPos );
	free( pScratchNorm );
	free( pScratchUV );
	free( pText );
	if ( eRes != SIR_OBJ_OK ) {
		free( pVerts );
		fprintf( stderr, "SIRSceneMeshBank: invalid OBJ node mesh %s (code %u)\n", pszObjPath, ( unsigned )eRes );
		return false;
	}
	// [ES] Compacta el buffer de vertices al tamano real para no desperdiciar RAM UMA.
	// [EN] Shrinks the vertex buffer to the exact used count to avoid wasting UMA RAM.
	sirObjVertex_t *pTrimmed = ( sirObjVertex_t * )realloc( pVerts, ( size_t )info.nVertexCount * sizeof( sirObjVertex_t ) );
	*ppOutVerts = pTrimmed != nullptr ? pTrimmed : pVerts;
	*pOutCount = info.nVertexCount;
	return true;
}

uint32_t SIRSceneMeshBank::loadFromScene( const char *pszScenePath, const char *pszSource, size_t nSourceBytes,
                                          uint32_t *pOutNodeMeshIndices, uint32_t nNodeCount ) noexcept
{
	release();
	if ( pOutNodeMeshIndices == nullptr || nNodeCount == 0u ) {
		return 0u;
	}
	memset( pOutNodeMeshIndices, 0, sizeof( uint32_t ) * ( size_t )nNodeCount );
	if ( pszSource == nullptr || nSourceBytes == 0u ) {
		return 0u;
	}

	const uint32_t nCap = nNodeCount < 64u ? nNodeCount : 64u;
	sirSceneNodeMeshRef_t szRefs[64] = {};
	if ( sirSceneParseNodeMeshRefs( pszSource, nSourceBytes, szRefs, nCap ) == 0u ) {
		return 0u;
	}

	for ( uint32_t iNode = 0u; iNode < nCap; ++iNode ) {
		if ( szRefs[iNode].szPath[0] == '\0' ) {
			continue;
		}
		char szResolved[512] = {};
		if ( !sirSceneResolveMeshPath( pszScenePath, szRefs[iNode].szPath, szResolved, sizeof( szResolved ) ) ) {
			continue;
		}
		// [ES] Reutiliza el slot existente si otro nodo ya cargo la misma malla .obj.
		// [EN] Reuses the existing slot if another node already loaded the same .obj mesh.
		uint32_t iExisting = UINT32_MAX;
		for ( uint32_t iSlot = 0u; iSlot < m_nSlotCount; ++iSlot ) {
			if ( strcmp( m_szSlots[iSlot].szResolvedPath, szResolved ) == 0 ) {
				iExisting = iSlot;
				break;
			}
		}
		if ( iExisting != UINT32_MAX ) {
			pOutNodeMeshIndices[iNode] = iExisting + 1u;
			continue;
		}
		if ( m_nSlotCount >= SIR_SCENE_MESH_BANK_MAX_SLOTS ) {
			continue;
		}
		sirObjVertex_t *pVerts = nullptr;
		uint32_t nVertCount = 0u;
		if ( sirBankLoadObjFile( szResolved, &pVerts, &nVertCount ) ) {
			sirBankSlot_t& dst = m_szSlots[m_nSlotCount];
			memcpy( dst.szResolvedPath, szResolved, sizeof( dst.szResolvedPath ) );
			dst.pVertices = pVerts;
			dst.nVertexCount = nVertCount;
			++m_nSlotCount;
			pOutNodeMeshIndices[iNode] = m_nSlotCount;
		}
	}
	return m_nSlotCount;
}

const float *SIRSceneMeshBank::getSlotVertices( uint32_t iSlot ) const noexcept
{
	if ( iSlot >= m_nSlotCount || m_szSlots[iSlot].pVertices == nullptr ) {
		return nullptr;
	}
	return &m_szSlots[iSlot].pVertices[0].fPos[0];
}

uint32_t SIRSceneMeshBank::getSlotVertexCount( uint32_t iSlot ) const noexcept
{
	if ( iSlot >= m_nSlotCount ) {
		return 0u;
	}
	return m_szSlots[iSlot].nVertexCount;
}

const char *SIRSceneMeshBank::getSlotPath( uint32_t iSlot ) const noexcept
{
	if ( iSlot >= m_nSlotCount ) {
		return nullptr;
	}
	return m_szSlots[iSlot].szResolvedPath;
}
