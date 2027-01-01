#include <SIRGLWindow.h>
#include <SIRRuntimeHost.h>
#include <SIRViewportScriptRunner.h>
#include <Core/SIRApplication.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Input/SIRInputWindow.h>
#include <Core/Platform/Input/SIRInputService.h>
#include <Editor/Host/SIREditorSceneWorkspace.h>
#include <Mesh/SIRObjMeshLoader.h>
#include <Mesh/SIRSceneMeshBank.h>
#include <Mesh/SIRTextureLoader.h>
#if defined( _WIN32 )
#include <Core/Platform/Input/Windows/SIRWindowsRawBackend.h>
#include <Core/Platform/Input/Windows/SIRWindowsXInputBackend.h>
#if defined( SIR_INPUT_GAMEINPUT_AVAILABLE )
#include <Core/Platform/Input/Windows/SIRWindowsGameInputBackend.h>
#endif
#elif defined( SIR_INPUT_X11_AVAILABLE )
#include <Core/Platform/Input/Linux/SIRLinuxX11Backend.h>
#include <Core/Platform/Input/Linux/SIRLinuxEvdevBackend.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

#if defined( _WIN32 ) || defined( SIR_INPUT_X11_AVAILABLE )
typedef struct sirInputNativePumpContext_s
{
	SIRInputWindow *pWindow;
#if defined( SIR_INPUT_X11_AVAILABLE ) && !defined( _WIN32 )
	SIRLinuxEvdevBackend *pEvdev;
	bool bDiscoveryAttempted;

#endif
} sirInputNativePumpContext_t;

static bool sirPumpInputWindow( SIRInputService& input, void *pContext )
{
	sirInputNativePumpContext_t *pPump = ( sirInputNativePumpContext_t * )pContext;
#if defined( SIR_INPUT_X11_AVAILABLE ) && !defined( _WIN32 )
	if ( !pPump->bDiscoveryAttempted ) {
		pPump->bDiscoveryAttempted = true;
		( void )pPump->pEvdev->discover( input );
	}
#endif
	return pPump->pWindow->pump( input );
}
#endif

static int sirRunNativeInputWindow( void )
{
#if defined( _WIN32 ) || defined( SIR_INPUT_X11_AVAILABLE )
	SIRInputService input;
	SIRInputWindow window;
#if defined( _WIN32 )
	SIRWindowsRawBackend desktop;
	SIRWindowsXInputBackend legacyController;
#if defined( SIR_INPUT_GAMEINPUT_AVAILABLE )
	SIRWindowsGameInputBackend modernController;
#endif
#else
	SIRLinuxX11Backend desktop;
	SIRLinuxEvdevBackend nativeControllers;
	( void )setlocale( LC_CTYPE, "" );
	const char *pszCookedProfiles = getenv( "SIR_INPUT_CONTROLLER_PROFILE_DB" );
	if ( pszCookedProfiles != nullptr && pszCookedProfiles[0] != 0 && !nativeControllers.loadCookedProfilesFile( pszCookedProfiles ) ) {
		fputs( "Unable to load cooked controller profiles\n", stderr );
		return 1;
	}
#endif
	if ( !window.open( input, desktop ) ) {
		fputs( "Unable to start native input window\n", stderr );
		return 1;
	}

#if defined( _WIN32 )
	// Only one Windows controller API is active at a time. This prevents the
	// same physical XInput-compatible pad from producing duplicate events.
#if defined( SIR_INPUT_GAMEINPUT_AVAILABLE )
	const bool bModern = modernController.initialize();
	if ( bModern && !input.attach( modernController ) ) {
		modernController.stop( input );
		window.close();
		input.shutdown();
		return 1;
	}
	if ( !bModern && legacyController.initialize() ) {
		( void )input.attach( legacyController );
	}
#else
	if ( legacyController.initialize() ) {
		( void )input.attach( legacyController );
	}
#endif
#else
	if ( !input.attach( nativeControllers ) ) {
		window.close();
		input.shutdown();
		return 1;
	}
#endif

	sirInputNativePumpContext_t context = {};
	context.pWindow = &window;
#if defined( SIR_INPUT_X11_AVAILABLE ) && !defined( _WIN32 )
	context.pEvdev = &nativeControllers;
#endif

	window.setTextEnabled( true );
	SIRApplication application;
	SIRRuntimeHost runtime;
	if ( !runtime.registerInto( application ) || !application.attachInput( input, sirPumpInputWindow, &context ) ||
	     !application.initialize() ) {
		window.close();
		input.shutdown();
		return 1;
	}

	while ( window.isOpen() ) {
		if ( !application.tick() ) {
			break;
		}
	}
	application.shutdown();
	window.close();
	return 0;
#else
	fputs( "Native input window backend unavailable on this build\n", stderr );
	return 1;
#endif
}

// [ES] Almacenamiento acotado de malla .obj cargada desde disco (presupuesto maximo ~3 MiB para respetar UMA 512 MB).
// [EN] Bounded storage for a disk-loaded .obj mesh (~3 MiB cap to respect the 512 MB UMA runtime budget).
typedef struct sirLoadedObjMesh_s
{
	sirObjVertex_t *pVertices;
	uint32_t nVertexCount;
} sirLoadedObjMesh_t;

// [ES] Lee y parsea un archivo .obj en memoria acotada usando sirMeshLoadObjMemory().
// [EN] Reads and parses a Wavefront .obj file into bounded memory using sirMeshLoadObjMemory().
static bool sirLoadObjFileBounded( const char *pszObjPath, sirLoadedObjMesh_t *pOut ) noexcept
{
	if ( pszObjPath == nullptr || pOut == nullptr ) {
		return false;
	}
	*pOut = {};
	FILE *pFile = fopen( pszObjPath, "rb" );
	if ( pFile == nullptr ) {
		fprintf( stderr, "SIREngine: cannot open mesh %s\n", pszObjPath );
		return false;
	}
	constexpr size_t MAX_OBJ_TEXT_BYTES = 1024u * 1024u; // 1 MiB source text cap
	char *pText = ( char * )malloc( MAX_OBJ_TEXT_BYTES );
	if ( pText == nullptr ) {
		( void )fclose( pFile );
		return false;
	}
	const size_t nRead = fread( pText, 1, MAX_OBJ_TEXT_BYTES, pFile );
	const int nExtra = fgetc( pFile );
	const bool bReadOk = !ferror( pFile ) && nExtra == EOF && nRead > 0;
	( void )fclose( pFile );
	if ( !bReadOk ) {
		free( pText );
		fprintf( stderr, "SIREngine: failed reading mesh %s (empty or >1 MiB)\n", pszObjPath );
		return false;
	}

	constexpr uint32_t MAX_POS = 16384u;
	constexpr uint32_t MAX_NORM = 16384u;
	constexpr uint32_t MAX_UVS = 16384u;
	constexpr uint32_t MAX_VERTS = 49152u; // ~2.1 MiB packed vertices (11 floats/vertex)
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
		fprintf( stderr, "SIREngine: invalid OBJ mesh %s (code %u)\n", pszObjPath, ( unsigned )eRes );
		return false;
	}
	pOut->pVertices = pVerts;
	pOut->nVertexCount = info.nVertexCount;
	printf( "SIREngine: loaded OBJ mesh %s (%u triangles, %u vertices, %u UVs)\n", pszObjPath, info.nTriangleCount, info.nVertexCount,
	        info.nSourceUVs );
	return true;
}

// [ES] Almacenamiento acotado de textura 2D RGBA8 cargada desde disco (presupuesto maximo 16 MiB dentro de UMA 512 MB).
// [EN] Bounded storage for a disk-loaded RGBA8 2D texture (16 MiB cap within the 512 MB UMA runtime budget).
typedef struct sirLoadedTexture_s
{
	uint8_t *pRGBA8;
	uint32_t nWidth;
	uint32_t nHeight;
} sirLoadedTexture_t;

// [ES] Lee y decodifica una textura .bmp o .tga en memoria acotada usando sirTextureLoadMemory().
// [EN] Reads and decodes a .bmp or .tga texture into bounded memory using sirTextureLoadMemory().
static bool sirLoadTextureFileBounded( const char *pszTexPath, sirLoadedTexture_t *pOut ) noexcept
{
	if ( pszTexPath == nullptr || pOut == nullptr ) {
		return false;
	}
	*pOut = {};
	FILE *pFile = fopen( pszTexPath, "rb" );
	if ( pFile == nullptr ) {
		fprintf( stderr, "SIREngine: cannot open texture %s\n", pszTexPath );
		return false;
	}
	constexpr size_t MAX_TEX_FILE_BYTES = 16u * 1024u * 1024u;
	constexpr size_t MAX_TEX_RGBA_BYTES = 2048u * 2048u * 4u; // 16 MiB RGBA8 cap
	uint8_t *pRaw = ( uint8_t * )malloc( MAX_TEX_FILE_BYTES );
	if ( pRaw == nullptr ) {
		( void )fclose( pFile );
		return false;
	}
	const size_t nRead = fread( pRaw, 1, MAX_TEX_FILE_BYTES, pFile );
	const int nExtra = fgetc( pFile );
	const bool bReadOk = !ferror( pFile ) && nExtra == EOF && nRead > 0;
	( void )fclose( pFile );
	if ( !bReadOk ) {
		free( pRaw );
		fprintf( stderr, "SIREngine: failed reading texture %s (empty or >16 MiB)\n", pszTexPath );
		return false;
	}
	uint8_t *pRGBA8 = ( uint8_t * )malloc( MAX_TEX_RGBA_BYTES );
	if ( pRGBA8 == nullptr ) {
		free( pRaw );
		return false;
	}
	sirTextureInfo_t info = {};
	const sirTextureLoadResult_t eRes = sirTextureLoadMemory( pRaw, nRead, pRGBA8, MAX_TEX_RGBA_BYTES, &info );
	free( pRaw );
	if ( eRes != SIR_TEX_OK ) {
		free( pRGBA8 );
		fprintf( stderr, "SIREngine: invalid BMP/TGA texture %s (code %u)\n", pszTexPath, ( unsigned )eRes );
		return false;
	}
	pOut->pRGBA8 = pRGBA8;
	pOut->nWidth = info.nWidth;
	pOut->nHeight = info.nHeight;
	printf( "SIREngine: loaded %s texture %s (%ux%u, %u bpp)\n", info.eFormat == SIR_TEX_FORMAT_BMP ? "BMP" : "TGA", pszTexPath,
	        info.nWidth, info.nHeight, ( unsigned )info.nSourceBitsPerPixel );
	return true;
}

// [ES] Carga una escena .tscn con SIREditorSceneWorkspace (presupuesto base 512 MiB UMA) y la ejecuta en el viewport 3D con script, malla, textura y audio SFX opcionales.
// [EN] Loads a .tscn scene via SIREditorSceneWorkspace (512 MiB UMA base budget) and runs it in the 3D viewport with optional script, mesh, texture, and SFX audio.
static int sirRunSceneFile( const char *pszScenePath, const char *pszScriptPath, const char *pszMeshPath,
                            const char *pszTexPath, const char *pszSfxPath ) noexcept
{
	constexpr uint64_t N_MIB = UINT64_C( 1024 ) * 1024;
	SIRMemoryManager memory;
	const sirMemoryConfig_t config = { 512 * N_MIB, 256 * N_MIB, 4 * N_MIB, 2 };
	if ( !memory.init( config ) ) {
		fputs( "SIREngine: cannot initialize scene memory domain\n", stderr );
		return 3;
	}
	SIRMemorySegment *pSegment = memory.createSegment( "RuntimeScene", 384 * N_MIB, 240 * N_MIB, SIR_MEMORY_DOMAIN_EDITOR );
	if ( pSegment == nullptr ) {
		fputs( "SIREngine: cannot reserve scene segment\n", stderr );
		return 3;
	}
	SIREditorSceneWorkspace workspace;
	if ( !workspace.initialize( pSegment ) || workspace.openTextFile( pszScenePath ) != SIR_EDITOR_WORKSPACE_OK ) {
		fprintf( stderr, "SIREngine: cannot load scene %s (line %u)\n", pszScenePath, workspace.getErrorLine() );
		return 2;
	}

	static constexpr float s_szPalette[][3] = {
	    { 0.24f, 0.78f, 0.94f }, { 0.28f, 0.86f, 0.56f }, { 0.96f, 0.74f, 0.24f }, { 0.72f, 0.52f, 0.96f }, { 0.94f, 0.42f, 0.42f } };
	const sirEditorTextSceneIndex_t& index = workspace.getSceneIndex();
	const char *pszSource = workspace.getSource();
	const size_t nSourceBytes = workspace.getSourceBytes();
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
		const uint32_t iColor = nDepth < 5 ? nDepth : 4;
		szVisuals[iNode] = {};
		szVisuals[iNode].fPos[0] = ( ( float )iNode - ( float )( nVisualCount - 1 ) * 0.5f ) * 1.45f;
		szVisuals[iNode].fPos[1] = 0.65f + ( float )nDepth * 0.85f;
		szVisuals[iNode].fPos[2] = ( float )( iNode % 3 ) * 0.75f - 0.75f;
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
	// Restore saved # sir_viewport_pos = Vector3(x, y, z) positions if present.
	int32_t iCurNode = -1;
	size_t iPos = 0;
	static constexpr char SZ_PREFIX[] = "# sir_viewport_pos = Vector3(";
	constexpr size_t N_PREFIX = sizeof( SZ_PREFIX ) - 1;
	while ( iPos < nSourceBytes ) {
		size_t iEnd = iPos;
		while ( iEnd < nSourceBytes && pszSource[iEnd] != '\n' ) {
			++iEnd;
		}
		const size_t nLen = iEnd - iPos;
		const char *pszLine = pszSource + iPos;
		if ( nLen >= 6 && memcmp( pszLine, "[node ", 6 ) == 0 ) {
			++iCurNode;
		} else if ( nLen > 0 && pszLine[0] == '[' ) {
			iCurNode = -1;
		} else if ( iCurNode >= 0 && ( uint32_t )iCurNode < nVisualCount && nLen > N_PREFIX &&
		            memcmp( pszLine, SZ_PREFIX, N_PREFIX ) == 0 ) {
			char szBuf[128] = {};
			const size_t nCopy = nLen < sizeof( szBuf ) - 1 ? nLen : sizeof( szBuf ) - 1;
			memcpy( szBuf, pszLine, nCopy );
			float fx = 0.0f, fy = 0.0f, fz = 0.0f;
			if ( sscanf( szBuf + N_PREFIX, "%f, %f, %f)", &fx, &fy, &fz ) == 3 ) {
				szVisuals[iCurNode].fPos[0] = fx;
				szVisuals[iCurNode].fPos[1] = fy;
				szVisuals[iCurNode].fPos[2] = fz;
			}
		}
		iPos = iEnd < nSourceBytes ? iEnd + 1 : nSourceBytes;
	}

	// [ES] Carga opcional de mallas .obj por nodo declaradas con '# sir_viewport_mesh = <ruta.obj>' en el .tscn.
	// [EN] Optional per-node .obj meshes declared via '# sir_viewport_mesh = <path.obj>' inside the .tscn.
	SIRSceneMeshBank meshBank;
	uint32_t szNodeMeshIndices[64] = {};
	const uint32_t nNodeMeshSlots =
	    meshBank.loadFromScene( pszScenePath, pszSource, nSourceBytes, szNodeMeshIndices, nVisualCount );
	sirGLMeshSlot_t szMeshSlots[SIR_GL_MAX_NODE_MESH_SLOTS] = {};
	for ( uint32_t iNode = 0; iNode < nVisualCount; ++iNode ) {
		szVisuals[iNode].nMeshIndex = szNodeMeshIndices[iNode];
	}
	for ( uint32_t iSlot = 0; iSlot < nNodeMeshSlots && iSlot < SIR_GL_MAX_NODE_MESH_SLOTS; ++iSlot ) {
		szMeshSlots[iSlot].pVertices = meshBank.getSlotVertices( iSlot );
		szMeshSlots[iSlot].nVertexCount = meshBank.getSlotVertexCount( iSlot );
	}
	if ( nNodeMeshSlots > 0u ) {
		printf( "SIREngine: loaded %u unique per-node OBJ mesh(es) from %s\n", nNodeMeshSlots, pszScenePath );
	}

	SIRApplication application;
	SIRRuntimeHost runtime;
	if ( pszSfxPath != nullptr ) {
		runtime.getAudio().setCustomSfxPath( pszSfxPath );
	}
	char szTitle[160] = {};
	snprintf( szTitle, sizeof( szTitle ), "SIREngine %s (%u nodes)", SIR_VERSION, nVisualCount );
	sirLoadedObjMesh_t mesh = {};
	if ( pszMeshPath != nullptr && !sirLoadObjFileBounded( pszMeshPath, &mesh ) ) {
		return 2;
	}
	sirLoadedTexture_t texture = {};
	if ( pszTexPath != nullptr && !sirLoadTextureFileBounded( pszTexPath, &texture ) ) {
		free( mesh.pVertices );
		return 2;
	}
	sirViewportScriptState_t *pScript = nullptr;
	if ( pszScriptPath != nullptr ) {
		pScript = ( sirViewportScriptState_t * )calloc( 1, sizeof( sirViewportScriptState_t ) );
		if ( pScript == nullptr ) {
			free( texture.pRGBA8 );
			free( mesh.pVertices );
			fputs( "SIREngine: out of memory for script host\n", stderr );
			return 1;
		}
		if ( !sirViewportLoadScript( pszScriptPath, pScript ) ) {
			free( pScript );
			free( texture.pRGBA8 );
			free( mesh.pVertices );
			return 2;
		}
		pScript->pRuntime = &runtime;
	}
	sirGLViewportCallbacks_t callbacks = {};
	callbacks.pfnOnFrame = pScript != nullptr ? sirViewportScriptFrame : nullptr;
	callbacks.pUser = pScript;
	callbacks.pCustomMeshVertices = mesh.pVertices != nullptr ? &mesh.pVertices[0].fPos[0] : nullptr;
	callbacks.nCustomMeshVertexCount = mesh.nVertexCount;
	callbacks.pTextureRGBA8 = texture.pRGBA8;
	callbacks.nTextureWidth = texture.nWidth;
	callbacks.nTextureHeight = texture.nHeight;
	callbacks.pNodeMeshSlots = nNodeMeshSlots > 0u ? szMeshSlots : nullptr;
	callbacks.nNodeMeshSlotCount = nNodeMeshSlots;
	const bool bHasCallbacks = callbacks.pfnOnFrame != nullptr || callbacks.pCustomMeshVertices != nullptr ||
	                           callbacks.pTextureRGBA8 != nullptr || callbacks.nNodeMeshSlotCount > 0u;
	const int nResult =
	    sirRunOpenGLSceneWindow( application, runtime, szTitle, szVisuals, nVisualCount, bHasCallbacks ? &callbacks : nullptr );
	free( pScript );
	free( texture.pRGBA8 );
	free( mesh.pVertices );
	return nResult;
}

int main( int nArgs, char **pszArgs )
{
	bool bPrintRuntimeInfo = false;
	if ( nArgs > 1 ) {
		if ( strcmp( pszArgs[1], "--version" ) == 0 ) {
			puts( "SIREngine native foundation " SIR_VERSION );
			return 0;
		}

		if ( strcmp( pszArgs[1], "--help" ) == 0 ) {
			puts( "Usage: SIREngine [--version|--help|--input-window|--gl-window [--script <file.sir>] [--mesh <file.obj>] [--texture <file.bmp|tga>] [--sfx <file.wav>]|--scene <file.tscn> [--script <file.sir>] [--mesh <file.obj>] [--texture <file.bmp|tga>] [--sfx <file.wav>]|--runtime-info]" );
			return 0;
		}

		if ( strcmp( pszArgs[1], "--input-window" ) == 0 ) {
			return sirRunNativeInputWindow();
		}

		if ( strcmp( pszArgs[1], "--scene" ) == 0 ) {
			if ( nArgs < 3 ) {
				fputs( "Unknown option\n", stderr );
				return 2;
			}
			const char *pszScenePath = pszArgs[2];
			const char *pszScriptPath = nullptr;
			const char *pszMeshPath = nullptr;
			const char *pszTexPath = nullptr;
			const char *pszSfxPath = nullptr;
			for ( int i = 3; i < nArgs; ++i ) {
				if ( strcmp( pszArgs[i], "--script" ) == 0 && i + 1 < nArgs ) {
					pszScriptPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--mesh" ) == 0 && i + 1 < nArgs ) {
					pszMeshPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--texture" ) == 0 && i + 1 < nArgs ) {
					pszTexPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--sfx" ) == 0 && i + 1 < nArgs ) {
					pszSfxPath = pszArgs[++i];
				} else {
					fputs( "Unknown option\n", stderr );
					return 2;
				}
			}
			return sirRunSceneFile( pszScenePath, pszScriptPath, pszMeshPath, pszTexPath, pszSfxPath );
		}

		if ( strcmp( pszArgs[1], "--gl-window" ) == 0 ) {
			const char *pszScriptPath = nullptr;
			const char *pszMeshPath = nullptr;
			const char *pszTexPath = nullptr;
			const char *pszSfxPath = nullptr;
			for ( int i = 2; i < nArgs; ++i ) {
				if ( strcmp( pszArgs[i], "--script" ) == 0 && i + 1 < nArgs ) {
					pszScriptPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--mesh" ) == 0 && i + 1 < nArgs ) {
					pszMeshPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--texture" ) == 0 && i + 1 < nArgs ) {
					pszTexPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--sfx" ) == 0 && i + 1 < nArgs ) {
					pszSfxPath = pszArgs[++i];
				} else {
					fputs( "Unknown option\n", stderr );
					return 2;
				}
			}
			SIRApplication application;
			SIRRuntimeHost runtime;
			if ( pszSfxPath != nullptr ) {
				runtime.getAudio().setCustomSfxPath( pszSfxPath );
			}
			sirLoadedObjMesh_t mesh = {};
			if ( pszMeshPath != nullptr && !sirLoadObjFileBounded( pszMeshPath, &mesh ) ) {
				return 2;
			}
			sirLoadedTexture_t texture = {};
			if ( pszTexPath != nullptr && !sirLoadTextureFileBounded( pszTexPath, &texture ) ) {
				free( mesh.pVertices );
				return 2;
			}
			sirViewportScriptState_t *pScript = nullptr;
			if ( pszScriptPath != nullptr ) {
				pScript = ( sirViewportScriptState_t * )calloc( 1, sizeof( sirViewportScriptState_t ) );
				if ( pScript == nullptr ) {
					free( texture.pRGBA8 );
					free( mesh.pVertices );
					fputs( "SIREngine: out of memory for script host\n", stderr );
					return 1;
				}
				if ( !sirViewportLoadScript( pszScriptPath, pScript ) ) {
					free( pScript );
					free( texture.pRGBA8 );
					free( mesh.pVertices );
					return 2;
				}
				pScript->pRuntime = &runtime;
			}
			sirGLViewportCallbacks_t callbacks = {};
			callbacks.pfnOnFrame = pScript != nullptr ? sirViewportScriptFrame : nullptr;
			callbacks.pUser = pScript;
			callbacks.pCustomMeshVertices = mesh.pVertices != nullptr ? &mesh.pVertices[0].fPos[0] : nullptr;
			callbacks.nCustomMeshVertexCount = mesh.nVertexCount;
			callbacks.pTextureRGBA8 = texture.pRGBA8;
			callbacks.nTextureWidth = texture.nWidth;
			callbacks.nTextureHeight = texture.nHeight;
			const bool bHasCallbacks =
			    callbacks.pfnOnFrame != nullptr || callbacks.pCustomMeshVertices != nullptr || callbacks.pTextureRGBA8 != nullptr;
			const int nResult = sirRunOpenGLWindow( application, runtime, bHasCallbacks ? &callbacks : nullptr );
			free( pScript );
			free( texture.pRGBA8 );
			free( mesh.pVertices );
			return nResult;
		}

		if ( strcmp( pszArgs[1], "--runtime-info" ) == 0 ) {
			bPrintRuntimeInfo = true;
		} else {
			fputs( "Unknown option\n", stderr );
			return 2;
		}
	}

	SIRApplication application;
	SIRRuntimeHost runtime;
	if ( !runtime.registerInto( application ) || !application.initialize() ) {
		return 1;
	}

	const bool bTicked = application.tick( 1.0f / 60.0f );
	if ( bPrintRuntimeInfo ) {
		runtime.printSummary( application );
	}
	application.shutdown();
	return bTicked ? 0 : 1;
}
