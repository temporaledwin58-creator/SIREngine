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

#include <Editor/Host/SIREditorSceneWorkspace.h>
#include <Editor/Scene/SIREditorFileSave.h>
#include <Mesh/SIRSceneMeshBank.h>
#include <SIRGLWindow.h>
#include <SIRViewportScriptRunner.h>

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void sirEditorPrintHelp( void ) noexcept
{
	puts( "Usage: SIREditor --inspect-scene <path.tscn>" );
	puts( "       SIREditor --view-scene <path.tscn> [--script <path.sir>]" );
	puts( "       SIREditor --version" );
	puts( "       SIREditor --help" );
	puts( "Inspect or preview the native SIREngine scene intake without altering the source file." );
}

static void sirEditorPrintSceneNodes( const SIREditorSceneWorkspace& workspace ) noexcept
{
	const sirEditorTextSceneIndex_t& index = workspace.getSceneIndex();
	const char *pszSource = workspace.getSource();
	puts( "Hierarchy:" );
	for ( uint32_t iNode = 0; iNode < index.nNodeCount; ++iNode ) {
		const sirEditorTextSceneNode_t& entry = index.storage.pNodes[iNode];
		const char *pszPath = index.storage.pszPaths + entry.nPathOffset;
		uint32_t nDepth = 0;
		if ( entry.node.nParentId != 0 ) {
			nDepth = 1;
			for ( uint32_t iChar = 0; iChar < entry.nPathLength; ++iChar ) {
				if ( pszPath[iChar] == '/' ) {
					++nDepth;
				}
			}
		}
		const uint32_t nIndent = nDepth < 32 ? nDepth : 32;
		printf( "%*s%.*s (line %u, id %llu)\n", ( int )( nIndent * 2 ), "", ( int )entry.nNameLength, pszSource + entry.nNameOffset,
		        entry.nSourceLine, ( unsigned long long )entry.node.nId );
	}
}

static void sirEditorPrintResources( const SIREditorSceneWorkspace& workspace ) noexcept
{
	const sirEditorTextResourceIndex_t& index = workspace.getResourceIndex();
	const char *pszSource = workspace.getSource();
	puts( "Resources:" );
	for ( uint32_t iResource = 0; iResource < index.nCount; ++iResource ) {
		const sirEditorTextResource_t& resource = index.pResources[iResource];
		const char *pszKind = resource.eKind == SIR_EDITOR_RESOURCE_EXTERNAL ? "external" : "embedded";
		printf( "  [%s] %.*s : %.*s", pszKind, ( int )resource.nIdLength, pszSource + resource.nIdOffset, ( int )resource.nTypeLength,
		        pszSource + resource.nTypeOffset );
		if ( resource.nPathLength != 0 ) {
			printf( " -> %.*s", ( int )resource.nPathLength, pszSource + resource.nPathOffset );
		}
		printf( " (line %u)\n", resource.nSourceLine );
	}
}

typedef struct sirEditorViewportSaveContext_s
{
	const char *pszPath;
	const char *pszSource;
	size_t nSourceBytes;
	sirViewportScriptState_t *pScript;
} sirEditorViewportSaveContext_t;

// [ES] Reenvia el tick de script SIRLang durante el modo Play (F6) en SIREditor --view-scene.
// [EN] Forwards the SIRLang script tick during Play mode (F6) inside SIREditor --view-scene.
static void sirEditorScriptFrame( double dElapsedSeconds, float fDeltaSeconds, const sirGLInputState_t& input,
                                  sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept
{
	const sirEditorViewportSaveContext_t *pCtx = ( const sirEditorViewportSaveContext_t * )pUser;
	if ( pCtx != nullptr && pCtx->pScript != nullptr ) {
		sirViewportScriptFrame( dElapsedSeconds, fDeltaSeconds, input, pNodes, nNodeCount, pCtx->pScript );
	}
}

// [ES] Restaura las posiciones 3D guardadas (# sir_viewport_pos = Vector3(...)) al abrir una escena .tscn en SIREditor.
// [EN] Restores saved 3D positions (# sir_viewport_pos = Vector3(...)) when opening a .tscn scene in SIREditor.
static void sirEditorParseSavedViewportPositions( const char *pszSource, size_t nSourceBytes, sirGLSceneNodeVisual_t *pVisuals,
                                                  uint32_t nVisualCount ) noexcept
{
	if ( pszSource == nullptr || pVisuals == nullptr || nVisualCount == 0 ) {
		return;
	}
	int32_t iCurrentNode = -1;
	size_t iPos = 0;
	while ( iPos < nSourceBytes ) {
		size_t iLineEnd = iPos;
		while ( iLineEnd < nSourceBytes && pszSource[iLineEnd] != '\n' ) {
			++iLineEnd;
		}
		const size_t nLineLen = iLineEnd - iPos;
		const char *pszLine = pszSource + iPos;
		if ( nLineLen >= 6 && memcmp( pszLine, "[node ", 6 ) == 0 ) {
			++iCurrentNode;
		} else if ( nLineLen > 0 && pszLine[0] == '[' ) {
			iCurrentNode = -1;
		} else if ( iCurrentNode >= 0 && ( uint32_t )iCurrentNode < nVisualCount ) {
			static constexpr char SZ_PREFIX[] = "# sir_viewport_pos = Vector3(";
			constexpr size_t N_PREFIX = sizeof( SZ_PREFIX ) - 1;
			if ( nLineLen > N_PREFIX && memcmp( pszLine, SZ_PREFIX, N_PREFIX ) == 0 ) {
				char szBuf[128] = {};
				const size_t nCopy = nLineLen < sizeof( szBuf ) - 1 ? nLineLen : sizeof( szBuf ) - 1;
				memcpy( szBuf, pszLine, nCopy );
				float fx = 0.0f, fy = 0.0f, fz = 0.0f;
				if ( sscanf( szBuf + N_PREFIX, "%f, %f, %f)", &fx, &fy, &fz ) == 3 ) {
					pVisuals[iCurrentNode].fPos[0] = fx;
					pVisuals[iCurrentNode].fPos[1] = fy;
					pVisuals[iCurrentNode].fPos[2] = fz;
				}
			}
		}
		iPos = iLineEnd < nSourceBytes ? iLineEnd + 1 : nSourceBytes;
	}
}

// [ES] Serializa las posiciones 3D editadas preservando CRLF/LF y las guarda atomicamente (.sir_tmp + fsync + rename).
// [EN] Serializes edited 3D node positions preserving CRLF/LF line endings and writes them atomically (.sir_tmp + fsync + rename).
static bool sirEditorSaveViewportScene( const sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept
{
	const sirEditorViewportSaveContext_t *pCtx = ( const sirEditorViewportSaveContext_t * )pUser;
	if ( pCtx == nullptr || pCtx->pszPath == nullptr || pCtx->pszSource == nullptr || pNodes == nullptr ) {
		return false;
	}
	const size_t nCapacity = pCtx->nSourceBytes + ( size_t )nNodeCount * 96 + 256;
	char *pOut = ( char * )malloc( nCapacity );
	if ( pOut == nullptr ) {
		return false;
	}
	size_t nUsed = 0;
	auto appendBytes = [&]( const char *pSrc, size_t nLen ) -> bool {
		if ( nUsed + nLen > nCapacity ) {
			return false;
		}
		memcpy( pOut + nUsed, pSrc, nLen );
		nUsed += nLen;
		return true;
	};

	static constexpr char SZ_PREFIX[] = "# sir_viewport_pos = Vector3(";
	constexpr size_t N_PREFIX = sizeof( SZ_PREFIX ) - 1;
	bool bCRLF = false;
	for ( size_t i = 0; i + 1 < pCtx->nSourceBytes; ++i ) {
		if ( pCtx->pszSource[i] == '\r' && pCtx->pszSource[i + 1] == '\n' ) {
			bCRLF = true;
			break;
		}
	}
	const char *pszEol = bCRLF ? "\r\n" : "\n";
	const size_t nEolLen = bCRLF ? 2 : 1;
	int32_t iCurrentNode = -1;
	size_t iPos = 0;
	bool bOk = true;
	while ( iPos < pCtx->nSourceBytes && bOk ) {
		size_t iLineEnd = iPos;
		while ( iLineEnd < pCtx->nSourceBytes && pCtx->pszSource[iLineEnd] != '\n' ) {
			++iLineEnd;
		}
		const size_t nRawLen = iLineEnd - iPos;
		const size_t nWithNl = iLineEnd < pCtx->nSourceBytes ? nRawLen + 1 : nRawLen;
		const char *pszLine = pCtx->pszSource + iPos;

		if ( iCurrentNode >= 0 && nRawLen > N_PREFIX && memcmp( pszLine, SZ_PREFIX, N_PREFIX ) == 0 ) {
			// Skip old viewport position metadata; the updated line was emitted right after [node ...].
			iPos = iLineEnd < pCtx->nSourceBytes ? iLineEnd + 1 : pCtx->nSourceBytes;
			continue;
		}

		bOk = appendBytes( pszLine, nWithNl );
		if ( bOk && nRawLen >= 6 && memcmp( pszLine, "[node ", 6 ) == 0 ) {
			++iCurrentNode;
			if ( ( uint32_t )iCurrentNode < nNodeCount ) {
				if ( iLineEnd == pCtx->nSourceBytes ) {
					bOk = appendBytes( pszEol, nEolLen );
				}
				char szPosLine[96] = {};
				const int nLen = snprintf( szPosLine, sizeof( szPosLine ), "# sir_viewport_pos = Vector3(%.3f, %.3f, %.3f)%s",
				                           ( double )pNodes[iCurrentNode].fPos[0], ( double )pNodes[iCurrentNode].fPos[1],
				                           ( double )pNodes[iCurrentNode].fPos[2], pszEol );
				if ( bOk && nLen > 0 ) {
					bOk = appendBytes( szPosLine, ( size_t )nLen );
				}
			}
		} else if ( nRawLen > 0 && pszLine[0] == '[' ) {
			iCurrentNode = -1;
		}
		iPos = iLineEnd < pCtx->nSourceBytes ? iLineEnd + 1 : pCtx->nSourceBytes;
	}

	if ( !bOk ) {
		free( pOut );
		fputs( "SIREditor: failed to serialize viewport transforms\n", stderr );
		return false;
	}

	char szTempPath[512] = {};
	const int nTmpLen = snprintf( szTempPath, sizeof( szTempPath ), "%s.sir_tmp", pCtx->pszPath );
	if ( nTmpLen < 0 || ( size_t )nTmpLen >= sizeof( szTempPath ) ) {
		free( pOut );
		fputs( "SIREditor: scene path too long for atomic temporary staging\n", stderr );
		fflush( stderr );
		return false;
	}
	sirEditorFileWriteRequest_t request = {};
	request.pszDestination = pCtx->pszPath;
	request.pszTemporary = szTempPath;
	request.pBytes = pOut;
	request.nBytes = nUsed;
	const sirEditorFileSaveResult_t eSave = sirEditorWriteFileAtomically( request );
	free( pOut );
	if ( eSave == SIR_EDITOR_FILE_SAVE_OK ) {
		printf( "SIREditor: atomically saved %u node transforms to %s\n", nNodeCount, pCtx->pszPath );
		fflush( stdout );
		return true;
	}
	fprintf( stderr, "SIREditor: atomic save failed for %s (code %u)\n", pCtx->pszPath, ( unsigned )eSave );
	fflush( stderr );
	return false;
}

static int sirEditorInspectScene( const char *pszPath, bool bOpenViewport, const char *pszScriptPath ) noexcept
{
	constexpr uint64_t N_MIB = UINT64_C( 1024 ) * 1024;
	SIRMemoryManager memory;
	const sirMemoryConfig_t config = { 512 * N_MIB, 256 * N_MIB, 4 * N_MIB, 2 };
	if ( !memory.init( config ) ) {
		fputs( "SIREditor: cannot initialize editor memory domain\n", stderr );
		return 3;
	}
	SIRMemorySegment *pSegment = memory.createSegment( "EditorScene", 384 * N_MIB, 240 * N_MIB, SIR_MEMORY_DOMAIN_EDITOR );
	if ( pSegment == nullptr ) {
		fputs( "SIREditor: cannot reserve editor workspace segment\n", stderr );
		return 3;
	}

	SIREditorSceneWorkspace workspace;
	if ( !workspace.initialize( pSegment ) ) {
		fputs( "SIREditor: cannot initialize scene workspace\n", stderr );
		return 3;
	}
	const sirEditorWorkspaceResult_t eResult = workspace.openTextFile( pszPath );
	if ( eResult != SIR_EDITOR_WORKSPACE_OK ) {
		fprintf( stderr, "SIREditor: cannot inspect scene (code %u, line %u)\n", ( unsigned )eResult, workspace.getErrorLine() );
		return 2;
	}

	printf( "SIREditor scene: %s\n", pszPath );
	printf( "Nodes: %u\n", workspace.getSceneIndex().nNodeCount );
	printf( "Resources: %u\n", workspace.getResourceIndex().nCount );
	printf( "Document revision: %llu\n", ( unsigned long long )workspace.getDocument().getRevision() );
	printf( "Visible hierarchy rows: %u\n", workspace.getHierarchy().getVisibleCount() );
	sirEditorPrintSceneNodes( workspace );
	sirEditorPrintResources( workspace );

	if ( !bOpenViewport ) {
		return 0;
	}

	static constexpr float s_szPalette[][3] = {
	    { 0.24f, 0.78f, 0.94f }, // root: cyan
	    { 0.28f, 0.86f, 0.56f }, // depth 1: emerald
	    { 0.96f, 0.74f, 0.24f }, // depth 2: amber
	    { 0.72f, 0.52f, 0.96f }, // depth 3: violet
	    { 0.94f, 0.42f, 0.42f }  // deeper: coral
	};
	const sirEditorTextSceneIndex_t& index = workspace.getSceneIndex();
	const char *pszSource = workspace.getSource();
	const uint32_t nVisualCount = index.nNodeCount < 64 ? index.nNodeCount : 64;
	sirGLSceneNodeVisual_t szVisuals[64] = {};
	for ( uint32_t iNode = 0; iNode < nVisualCount; ++iNode ) {
		const sirEditorTextSceneNode_t& entry = index.storage.pNodes[iNode];
		const char *pszNodePath = index.storage.pszPaths + entry.nPathOffset;
		uint32_t nDepth = 0;
		uint32_t nParentIdx = UINT32_MAX;
		if ( entry.node.nParentId != 0 ) {
			nDepth = 1;
			for ( uint32_t iChar = 0; iChar < entry.nPathLength; ++iChar ) {
				if ( pszNodePath[iChar] == '/' ) {
					++nDepth;
				}
			}
			for ( uint32_t iCandidate = 0; iCandidate < nVisualCount; ++iCandidate ) {
				if ( index.storage.pNodes[iCandidate].node.nId == entry.node.nParentId ) {
					nParentIdx = iCandidate;
					break;
				}
			}
		}
		const float fOffsetX = ( ( float )iNode - ( float )( nVisualCount - 1 ) * 0.5f ) * 1.45f;
		const float fHeight = 0.65f + ( float )nDepth * 0.85f;
		const float fOffsetZ = ( float )( iNode % 3 ) * 0.75f - 0.75f;
		const uint32_t iColor = nDepth < 5 ? nDepth : 4;
		szVisuals[iNode] = {};
		szVisuals[iNode].fPos[0] = fOffsetX;
		szVisuals[iNode].fPos[1] = fHeight;
		szVisuals[iNode].fPos[2] = fOffsetZ;
		szVisuals[iNode].fScale = nDepth == 0 ? 1.10f : 0.75f;
		szVisuals[iNode].fColor[0] = s_szPalette[iColor][0];
		szVisuals[iNode].fColor[1] = s_szPalette[iColor][1];
		szVisuals[iNode].fColor[2] = s_szPalette[iColor][2];
		szVisuals[iNode].nParentIndex = nParentIdx;
		const uint32_t nCopy = entry.nNameLength < sizeof( szVisuals[iNode].szName ) - 1 ? entry.nNameLength
		                                                                                 : ( uint32_t )( sizeof( szVisuals[iNode].szName ) - 1 );
		memcpy( szVisuals[iNode].szName, pszSource + entry.nNameOffset, nCopy );
		szVisuals[iNode].szName[nCopy] = '\0';
	}
	sirEditorParseSavedViewportPositions( pszSource, workspace.getSourceBytes(), szVisuals, nVisualCount );
	// [ES] Carga mallas .obj por nodo (# sir_viewport_mesh = ...) deduplicadas para el viewport del editor.
	// [EN] Loads deduplicated per-node .obj meshes (# sir_viewport_mesh = ...) for the editor viewport.
	SIRSceneMeshBank meshBank;
	uint32_t szNodeMeshIndices[64] = {};
	const uint32_t nNodeMeshSlots =
	    meshBank.loadFromScene( pszPath, pszSource, workspace.getSourceBytes(), szNodeMeshIndices, nVisualCount );
	sirGLMeshSlot_t szMeshSlots[SIR_GL_MAX_NODE_MESH_SLOTS] = {};
	for ( uint32_t iNode = 0; iNode < nVisualCount; ++iNode ) {
		szVisuals[iNode].nMeshIndex = szNodeMeshIndices[iNode];
	}
	for ( uint32_t iSlot = 0; iSlot < nNodeMeshSlots && iSlot < SIR_GL_MAX_NODE_MESH_SLOTS; ++iSlot ) {
		szMeshSlots[iSlot].pVertices = meshBank.getSlotVertices( iSlot );
		szMeshSlots[iSlot].nVertexCount = meshBank.getSlotVertexCount( iSlot );
	}
	if ( nNodeMeshSlots > 0u ) {
		printf( "SIREditor: loaded %u unique per-node OBJ mesh(es) from %s\n", nNodeMeshSlots, pszPath );
	}
	sirViewportScriptState_t *pScript = nullptr;
	if ( pszScriptPath != nullptr ) {
		pScript = ( sirViewportScriptState_t * )calloc( 1, sizeof( sirViewportScriptState_t ) );
		if ( pScript == nullptr ) {
			fputs( "SIREditor: out of memory for Play-mode script host\n", stderr );
			return 1;
		}
		if ( !sirViewportLoadScript( pszScriptPath, pScript ) ) {
			free( pScript );
			return 2;
		}
	}
	sirEditorViewportSaveContext_t saveCtx = { pszPath, pszSource, workspace.getSourceBytes(), pScript };
	sirGLViewportCallbacks_t callbacks = {};
	callbacks.pfnOnSave = sirEditorSaveViewportScene;
	callbacks.pfnOnFrame = pScript != nullptr ? sirEditorScriptFrame : nullptr;
	callbacks.pUser = &saveCtx;
	callbacks.pNodeMeshSlots = nNodeMeshSlots > 0u ? szMeshSlots : nullptr;
	callbacks.nNodeMeshSlotCount = nNodeMeshSlots;
	callbacks.bAllowPlayToggle = true;
	char szTitle[160] = {};
	snprintf( szTitle, sizeof( szTitle ), "SIREditor %s (%u nodes)", SIR_VERSION, index.nNodeCount );
	const int nResult = sirRunOpenGLSceneViewport( szTitle, szVisuals, nVisualCount, &callbacks );
	free( pScript );
	return nResult;
}

int main( int nArgs, char **pszArgs )
{
	if ( nArgs == 2 && strcmp( pszArgs[1], "--help" ) == 0 ) {
		sirEditorPrintHelp();
		return 0;
	}
	if ( nArgs == 2 && strcmp( pszArgs[1], "--version" ) == 0 ) {
		puts( "SIREditor native scene host " SIR_VERSION );
		return 0;
	}
	if ( nArgs == 3 && strcmp( pszArgs[1], "--inspect-scene" ) == 0 ) {
		return sirEditorInspectScene( pszArgs[2], false, nullptr );
	}
	if ( nArgs >= 3 && strcmp( pszArgs[1], "--view-scene" ) == 0 ) {
		const char *pszScriptPath = nullptr;
		for ( int i = 3; i < nArgs; ++i ) {
			if ( strcmp( pszArgs[i], "--script" ) == 0 && i + 1 < nArgs ) {
				pszScriptPath = pszArgs[++i];
			} else {
				sirEditorPrintHelp();
				return 2;
			}
		}
		return sirEditorInspectScene( pszArgs[2], true, pszScriptPath );
	}
	sirEditorPrintHelp();
	return 2;
}
