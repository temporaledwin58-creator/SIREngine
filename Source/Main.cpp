#include <SIRGLWindow.h>
#include <SIRRuntimeHost.h>
#include <Core/SIRApplication.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Input/SIRInputWindow.h>
#include <Core/Platform/Input/SIRInputService.h>
#include <Editor/Host/SIREditorSceneWorkspace.h>
#include <Mesh/SIRObjMeshLoader.h>
#include <Mesh/SIRSceneMeshBank.h>
#include <Mesh/SIRTextureLoader.h>
#include <Scripting/Language/SIRLangSourceCompiler.h>
#include <Scripting/Language/SIRLangGraphVM.h>
#include <World/Collision/SIRWorldCollision.h>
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

typedef struct sirViewportScriptState_s
{
	uint8_t szSource[65536];
	sirLangToken_t szTokens[4096];
	sirLangSyntaxNode_t szNodes[4096];
	sirLangParseDiagnostic_t szParseDiag[64];
	sirLangSemanticSymbol_t szSymbols[4096];
	sirLangResolvedReference_t szRefs[4096];
	sirLangSemanticDiagnostic_t szSemDiag[64];
	sirLangFunctionSignature_t szSigs[128];
	sirLangSignatureParameter_t szSigParams[512];
	sirLangResolvedCall_t szCalls[1024];
	sirLangTypeIdentity_t szNodeTypes[4096];
	sirLangSignatureDiagnostic_t szSigDiag[64];
	sirLangHIRNode_t szHIR[4096];
	sirLangCIRFunction_t szCIRFuncs[128];
	sirLangCIRInstruction_t szCIRInstrs[8192];
	sirLangValueKind_t szParamTypes[512];
	uint32_t szCallArgs[1024];
	sirLangEffectFunction_t szEffects[128];
	sirLangCIRCapability_t szCapabilities[16];
	sirLangCompileWorkspace_t workspace;
	uint64_t nFnAnimX;
	uint64_t nFnAnimY;
	uint64_t nFnAnimZ;
	uint64_t nFnAnimScale;
	uint64_t nFnOnUpdate;
	sirLangValueKind_t eOnUpdateReturn;
	SIRRuntimeHost *pRuntime;
} sirViewportScriptState_t;

typedef struct sirViewportNativeFrameCtx_s
{
	sirGLInputState_t input;
	sirGLSceneNodeVisual_t *pNodes;
	uint32_t nNodeCount;
	SIRRuntimeHost *pRuntime;
} sirViewportNativeFrameCtx_t;

static constexpr uint64_t SIR_NATIVE_FN_INPUT_AXIS_X = 1001;
static constexpr uint64_t SIR_NATIVE_FN_INPUT_AXIS_Z = 1002;
static constexpr uint64_t SIR_NATIVE_FN_INPUT_JUMP = 1003;
static constexpr uint64_t SIR_NATIVE_FN_NODE_GET_X = 1004;
static constexpr uint64_t SIR_NATIVE_FN_NODE_GET_Y = 1005;
static constexpr uint64_t SIR_NATIVE_FN_NODE_GET_Z = 1006;
static constexpr uint64_t SIR_NATIVE_FN_NODE_SET_POS = 1007;
static constexpr uint64_t SIR_NATIVE_FN_NODE_COUNT = 1008;
static constexpr uint64_t SIR_NATIVE_FN_WORLD_OVERLAP = 1009;
static constexpr uint64_t SIR_NATIVE_FN_AUDIO_PLAY_SFX = 1010;

static uint64_t sirPackF32Bits( float fVal ) noexcept
{
	uint32_t nBits = 0;
	memcpy( &nBits, &fVal, sizeof( nBits ) );
	return ( uint64_t )nBits;
}

static float sirUnpackF32Bits( uint64_t nBits ) noexcept
{
	const uint32_t nLow = ( uint32_t )nBits;
	float fVal = 0.0f;
	memcpy( &fVal, &nLow, sizeof( fVal ) );
	return fVal;
}

// [ES] Despacha llamadas nativas (SIR_LANG_OP_CALL_NATIVE) desde SIRLangGraphVM hacia teclado y nodos 3D en vivo.
// [EN] Dispatches native host calls (SIR_LANG_OP_CALL_NATIVE) from SIRLangGraphVM to live keyboard state and 3D scene nodes.
static sirLangVMError_t sirViewportInvokeNative( const sirLangVMCall_t& call, sirLangVMValue_t *pOut, void *pUser ) noexcept
{
	sirViewportNativeFrameCtx_t *pCtx = ( sirViewportNativeFrameCtx_t * )pUser;
	if ( pCtx == nullptr || pOut == nullptr ) {
		return SIR_LANG_VM_INVALID_CAPABILITY;
	}
	switch ( call.nFunctionId ) {
	case SIR_NATIVE_FN_INPUT_AXIS_X:
		*pOut = { sirPackF32Bits( pCtx->input.fAxisX ), SIR_LANG_VALUE_F32 };
		return SIR_LANG_VM_OK;
	case SIR_NATIVE_FN_INPUT_AXIS_Z:
		*pOut = { sirPackF32Bits( pCtx->input.fAxisZ ), SIR_LANG_VALUE_F32 };
		return SIR_LANG_VM_OK;
	case SIR_NATIVE_FN_INPUT_JUMP:
		*pOut = { pCtx->input.bJump ? 1U : 0U, SIR_LANG_VALUE_BOOL };
		return SIR_LANG_VM_OK;
	case SIR_NATIVE_FN_NODE_COUNT:
		*pOut = { ( uint64_t )pCtx->nNodeCount, SIR_LANG_VALUE_I32 };
		return SIR_LANG_VM_OK;
	case SIR_NATIVE_FN_NODE_GET_X:
	case SIR_NATIVE_FN_NODE_GET_Y:
	case SIR_NATIVE_FN_NODE_GET_Z: {
		if ( call.nArgumentCount != 1 ) {
			return SIR_LANG_VM_INVALID_CALL;
		}
		const int32_t iNode = ( int32_t )call.pArguments[0].nBits;
		float fVal = 0.0f;
		if ( iNode >= 0 && ( uint32_t )iNode < pCtx->nNodeCount ) {
			const uint32_t iAxis = call.nFunctionId == SIR_NATIVE_FN_NODE_GET_X ? 0U
			                       : call.nFunctionId == SIR_NATIVE_FN_NODE_GET_Y ? 1U
			                                                                      : 2U;
			fVal = pCtx->pNodes[iNode].fPos[iAxis];
		}
		*pOut = { sirPackF32Bits( fVal ), SIR_LANG_VALUE_F32 };
		return SIR_LANG_VM_OK;
	}
	case SIR_NATIVE_FN_NODE_SET_POS: {
		if ( call.nArgumentCount != 4 ) {
			return SIR_LANG_VM_INVALID_CALL;
		}
		const int32_t iNode = ( int32_t )call.pArguments[0].nBits;
		bool bUpdated = false;
		if ( iNode >= 0 && ( uint32_t )iNode < pCtx->nNodeCount ) {
			pCtx->pNodes[iNode].fPos[0] = sirUnpackF32Bits( call.pArguments[1].nBits );
			pCtx->pNodes[iNode].fPos[1] = sirUnpackF32Bits( call.pArguments[2].nBits );
			pCtx->pNodes[iNode].fPos[2] = sirUnpackF32Bits( call.pArguments[3].nBits );
			bUpdated = true;
		}
		*pOut = { bUpdated ? 1U : 0U, SIR_LANG_VALUE_BOOL };
		return SIR_LANG_VM_OK;
	}
	// [ES] Consulta colision AABB 3D entre dos nodos por indice sin asignar memoria en heap.
	// [EN] Queries 3D AABB overlap between two scene nodes by index with zero heap allocation.
	case SIR_NATIVE_FN_WORLD_OVERLAP: {
		if ( call.nArgumentCount != 2 ) {
			return SIR_LANG_VM_INVALID_CALL;
		}
		const int32_t iA = ( int32_t )call.pArguments[0].nBits;
		const int32_t iB = ( int32_t )call.pArguments[1].nBits;
		bool bOverlaps = false;
		if ( iA >= 0 && iB >= 0 && ( uint32_t )iA < pCtx->nNodeCount && ( uint32_t )iB < pCtx->nNodeCount && iA != iB ) {
			const sirWorldAABB_t boxA = sirWorldMakeCubeAABB( pCtx->pNodes[iA].fPos, pCtx->pNodes[iA].fScale );
			const sirWorldAABB_t boxB = sirWorldMakeCubeAABB( pCtx->pNodes[iB].fPos, pCtx->pNodes[iB].fScale );
			bOverlaps = sirWorldAABBOverlaps( boxA, boxB );
		}
		*pOut = { bOverlaps ? 1U : 0U, SIR_LANG_VALUE_BOOL };
		return SIR_LANG_VM_OK;
	}
	// [ES] Dispara un efecto de sonido por ID a traves de SIRAudioSystem -> SIROpenALBackend.
	// [EN] Triggers a sound effect by event ID through SIRAudioSystem -> SIROpenALBackend.
	case SIR_NATIVE_FN_AUDIO_PLAY_SFX: {
		if ( call.nArgumentCount != 1 ) {
			return SIR_LANG_VM_INVALID_CALL;
		}
		const int32_t nSfxId = ( int32_t )call.pArguments[0].nBits;
		bool bPlayed = false;
		if ( nSfxId > 0 && pCtx->pRuntime != nullptr ) {
			sirAudioPlayingHandle_t hPlaying = {};
			const sirAudioEmitterHandle_t hNone = { 0, 0, 0 };
			const sirAudioResult_t ePlay = pCtx->pRuntime->getAudio().getAudio().playEvent( ( uint64_t )nSfxId, hNone, hPlaying );
			bPlayed = ePlay == SIR_AUDIO_OK || ePlay == SIR_AUDIO_PENDING;
		}
		*pOut = { bPlayed ? 1U : 0U, SIR_LANG_VALUE_BOOL };
		return SIR_LANG_VM_OK;
	}
	default:
		return SIR_LANG_VM_INVALID_CAPABILITY;
	}
}

static bool sirViewportTokenMatches( const sirLangSyntaxTree_t& tree, uint32_t iToken, const char *pszExpected ) noexcept
{
	if ( iToken >= tree.nTokenCount || pszExpected == nullptr ) {
		return false;
	}
	const sirLangToken_t& tok = tree.pTokens[iToken];
	const size_t nLen = strlen( pszExpected );
	return tok.nLength == nLen && memcmp( tree.source.pBytes + tok.nOffset, pszExpected, nLen ) == 0;
}

static bool sirViewportEvalF32( const sirLangCIRProgram_t& program, uint64_t nFunctionId, float fArg,
                                sirViewportNativeFrameCtx_t *pNativeCtx, float *pOut ) noexcept
{
	if ( nFunctionId == 0 || pOut == nullptr ) {
		return false;
	}
	const sirLangVMValue_t arg = { sirPackF32Bits( fArg ), SIR_LANG_VALUE_F32 };
	sirLangVMInvocation_t inv = {};
	inv.nFunctionId = nFunctionId;
	inv.pArguments = &arg;
	inv.nArgumentCount = 1;
	inv.nFuel = 65536;
	inv.pInvokeNative = &sirViewportInvokeNative;
	inv.pUser = pNativeCtx;
	inv.nExpectedLayoutDigest = program.nLayoutDigest;
	inv.nExpectedBindingDigest = program.nBindingDigest;
	const sirLangVMRunResult_t out = SIRLangRunGraphVM( &program, inv );
	if ( out.eError != SIR_LANG_VM_OK || out.result.eType != SIR_LANG_VALUE_F32 ) {
		return false;
	}
	*pOut = sirUnpackF32Bits( out.result.nBits );
	return true;
}

static void sirViewportScriptFrame( double dElapsedSeconds, float fDeltaSeconds, const sirGLInputState_t& input,
                                    sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept
{
	const sirViewportScriptState_t *pState = ( const sirViewportScriptState_t * )pUser;
	if ( pState == nullptr || pNodes == nullptr || nNodeCount == 0 ) {
		return;
	}
	sirViewportNativeFrameCtx_t nativeCtx = { input, pNodes, nNodeCount, pState->pRuntime };
	const sirLangCIRProgram_t& prog = pState->workspace.cir.program;
	if ( pState->nFnOnUpdate != 0 ) {
		const sirLangVMValue_t arg = { sirPackF32Bits( fDeltaSeconds ), SIR_LANG_VALUE_F32 };
		sirLangVMInvocation_t inv = {};
		inv.nFunctionId = pState->nFnOnUpdate;
		inv.pArguments = &arg;
		inv.nArgumentCount = 1;
		inv.nFuel = 65536;
		inv.pInvokeNative = &sirViewportInvokeNative;
		inv.pUser = &nativeCtx;
		inv.nExpectedLayoutDigest = prog.nLayoutDigest;
		inv.nExpectedBindingDigest = prog.nBindingDigest;
		( void )SIRLangRunGraphVM( &prog, inv );
	}
	const float fTime = ( float )dElapsedSeconds;
	float fVal = 0.0f;
	if ( sirViewportEvalF32( prog, pState->nFnAnimX, fTime, &nativeCtx, &fVal ) ) {
		pNodes[0].fPos[0] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimY, fTime, &nativeCtx, &fVal ) ) {
		pNodes[0].fPos[1] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimZ, fTime, &nativeCtx, &fVal ) ) {
		pNodes[0].fPos[2] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimScale, fTime, &nativeCtx, &fVal ) && fVal > 0.05f && fVal < 10.0f ) {
		pNodes[0].fScale = fVal;
	}
}

// [ES] Compila, verifica y enlaza un archivo .sir en memoria (on_update y animate_x/y/z/scale) con las 8 capacidades nativas.
// [EN] Compiles, verifies, and binds a .sir script in memory (on_update and animate_x/y/z/scale) with all 8 native host capabilities.
static bool sirViewportLoadScript( const char *pszScriptPath, sirViewportScriptState_t *pState ) noexcept
{
	FILE *pFile = fopen( pszScriptPath, "rb" );
	if ( pFile == nullptr ) {
		fprintf( stderr, "SIREngine: cannot open script %s\n", pszScriptPath );
		return false;
	}
	const size_t nRead = fread( pState->szSource, 1, sizeof( pState->szSource ), pFile );
	const int nExtra = fgetc( pFile );
	const bool bReadOk = !ferror( pFile ) && nExtra == EOF && nRead > 0;
	( void )fclose( pFile );
	if ( !bReadOk ) {
		fprintf( stderr, "SIREngine: failed reading script %s\n", pszScriptPath );
		return false;
	}

	static constexpr sirLangExternalSymbol_t s_szExternalSymbols[] = {
	    { "input_axis_x", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "input_axis_z", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "input_jump", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "node_get_x", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "node_get_y", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "node_get_z", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "node_set_pos", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "node_count", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "world_check_overlap", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION },
	    { "audio_play_sfx", SIR_LANG_SYMBOL_FUNCTION, SIR_LANG_VALUE_FUNCTION } };
	static constexpr sirLangValueKind_t s_szNodeGetParams[] = { SIR_LANG_VALUE_I32 };
	static constexpr const char *s_szNodeGetNames[] = { "idx" };
	static constexpr sirLangValueKind_t s_szNodeSetParams[] = { SIR_LANG_VALUE_I32, SIR_LANG_VALUE_F32, SIR_LANG_VALUE_F32,
	                                                            SIR_LANG_VALUE_F32 };
	static constexpr const char *s_szNodeSetNames[] = { "idx", "x", "y", "z" };
	static constexpr sirLangValueKind_t s_szOverlapParams[] = { SIR_LANG_VALUE_I32, SIR_LANG_VALUE_I32 };
	static constexpr const char *s_szOverlapNames[] = { "a", "b" };
	static constexpr sirLangValueKind_t s_szSfxParams[] = { SIR_LANG_VALUE_I32 };
	static constexpr const char *s_szSfxNames[] = { "id" };
	static constexpr sirLangExternalSignature_t s_szExternalSigs[] = {
	    { "input_axis_x", nullptr, nullptr, 0, SIR_LANG_VALUE_F32, SIR_NATIVE_FN_INPUT_AXIS_X, 2001 },
	    { "input_axis_z", nullptr, nullptr, 0, SIR_LANG_VALUE_F32, SIR_NATIVE_FN_INPUT_AXIS_Z, 2002 },
	    { "input_jump", nullptr, nullptr, 0, SIR_LANG_VALUE_BOOL, SIR_NATIVE_FN_INPUT_JUMP, 2003 },
	    { "node_get_x", s_szNodeGetParams, s_szNodeGetNames, 1, SIR_LANG_VALUE_F32, SIR_NATIVE_FN_NODE_GET_X, 2004 },
	    { "node_get_y", s_szNodeGetParams, s_szNodeGetNames, 1, SIR_LANG_VALUE_F32, SIR_NATIVE_FN_NODE_GET_Y, 2005 },
	    { "node_get_z", s_szNodeGetParams, s_szNodeGetNames, 1, SIR_LANG_VALUE_F32, SIR_NATIVE_FN_NODE_GET_Z, 2006 },
	    { "node_set_pos", s_szNodeSetParams, s_szNodeSetNames, 4, SIR_LANG_VALUE_BOOL, SIR_NATIVE_FN_NODE_SET_POS, 2007 },
	    { "node_count", nullptr, nullptr, 0, SIR_LANG_VALUE_I32, SIR_NATIVE_FN_NODE_COUNT, 2008 },
	    { "world_check_overlap", s_szOverlapParams, s_szOverlapNames, 2, SIR_LANG_VALUE_BOOL, SIR_NATIVE_FN_WORLD_OVERLAP, 2009 },
	    { "audio_play_sfx", s_szSfxParams, s_szSfxNames, 1, SIR_LANG_VALUE_BOOL, SIR_NATIVE_FN_AUDIO_PLAY_SFX, 2010 } };

	// [ES] Pre-carga los tipos de parametros de las capacidades nativas al inicio de szParamTypes.
	// [EN] Pre-populates parameter types for native capabilities at the start of szParamTypes.
	pState->szParamTypes[0] = SIR_LANG_VALUE_I32;
	pState->szParamTypes[1] = SIR_LANG_VALUE_I32;
	pState->szParamTypes[2] = SIR_LANG_VALUE_F32;
	pState->szParamTypes[3] = SIR_LANG_VALUE_F32;
	pState->szParamTypes[4] = SIR_LANG_VALUE_F32;
	pState->szParamTypes[5] = SIR_LANG_VALUE_I32;
	pState->szParamTypes[6] = SIR_LANG_VALUE_I32;
	pState->szCapabilities[0] = { SIR_NATIVE_FN_INPUT_AXIS_X, 2001, 1, 0, 0, 0, 0, SIR_LANG_VALUE_F32 };
	pState->szCapabilities[1] = { SIR_NATIVE_FN_INPUT_AXIS_Z, 2002, 1, 0, 0, 0, 0, SIR_LANG_VALUE_F32 };
	pState->szCapabilities[2] = { SIR_NATIVE_FN_INPUT_JUMP, 2003, 1, 0, 0, 0, 0, SIR_LANG_VALUE_BOOL };
	pState->szCapabilities[3] = { SIR_NATIVE_FN_NODE_GET_X, 2004, 1, 0, 0, 0, 1, SIR_LANG_VALUE_F32 };
	pState->szCapabilities[4] = { SIR_NATIVE_FN_NODE_GET_Y, 2005, 1, 0, 0, 0, 1, SIR_LANG_VALUE_F32 };
	pState->szCapabilities[5] = { SIR_NATIVE_FN_NODE_GET_Z, 2006, 1, 0, 0, 0, 1, SIR_LANG_VALUE_F32 };
	pState->szCapabilities[6] = { SIR_NATIVE_FN_NODE_SET_POS, 2007, 1, 0, SIR_LANG_EFFECT_STATE_WRITE, 1, 4, SIR_LANG_VALUE_BOOL };
	pState->szCapabilities[7] = { SIR_NATIVE_FN_NODE_COUNT, 2008, 1, 0, 0, 0, 0, SIR_LANG_VALUE_I32 };
	pState->szCapabilities[8] = { SIR_NATIVE_FN_WORLD_OVERLAP, 2009, 1, 0, 0, 5, 2, SIR_LANG_VALUE_BOOL };
	pState->szCapabilities[9] = { SIR_NATIVE_FN_AUDIO_PLAY_SFX, 2010, 1, 0, SIR_LANG_EFFECT_EMIT, 0, 1, SIR_LANG_VALUE_BOOL };

	sirLangCompileWorkspace_t& ws = pState->workspace;
	ws.syntax.pTokens = pState->szTokens;
	ws.syntax.nTokenCapacity = 4096;
	ws.syntax.pNodes = pState->szNodes;
	ws.syntax.nNodeCapacity = 4096;
	ws.syntax.pDiagnostics = pState->szParseDiag;
	ws.syntax.nDiagnosticCapacity = 64;
	ws.semantic.pSymbols = pState->szSymbols;
	ws.semantic.nSymbolCapacity = 4096;
	ws.semantic.pReferences = pState->szRefs;
	ws.semantic.nReferenceCapacity = 4096;
	ws.semantic.pDiagnostics = pState->szSemDiag;
	ws.semantic.nDiagnosticCapacity = 64;
	ws.semantic.pExternals = s_szExternalSymbols;
	ws.semantic.nExternalCount = ( uint32_t )( sizeof( s_szExternalSymbols ) / sizeof( s_szExternalSymbols[0] ) );
	ws.signatures.pFunctions = pState->szSigs;
	ws.signatures.nFunctionCapacity = 128;
	ws.signatures.pParameters = pState->szSigParams;
	ws.signatures.nParameterCapacity = 512;
	ws.signatures.pCalls = pState->szCalls;
	ws.signatures.nCallCapacity = 1024;
	ws.signatures.pNodeTypes = pState->szNodeTypes;
	ws.signatures.nNodeTypeCapacity = 4096;
	ws.signatures.pDiagnostics = pState->szSigDiag;
	ws.signatures.nDiagnosticCapacity = 64;
	ws.signatures.pExternals = s_szExternalSigs;
	ws.signatures.nExternalCount = ( uint32_t )( sizeof( s_szExternalSigs ) / sizeof( s_szExternalSigs[0] ) );
	ws.hir.pNodes = pState->szHIR;
	ws.hir.nCapacity = 4096;
	ws.cir.pFunctions = pState->szCIRFuncs;
	ws.cir.nFunctionCapacity = 128;
	ws.cir.pInstructions = pState->szCIRInstrs;
	ws.cir.nInstructionCapacity = 8192;
	ws.cir.pParameterTypes = pState->szParamTypes;
	ws.cir.nParameterTypeCapacity = 512;
	ws.cir.pCallArguments = pState->szCallArgs;
	ws.cir.nCallArgumentCapacity = 1024;
	ws.cir.pCapabilities = pState->szCapabilities;
	ws.cir.nCapabilityCount = 10;
	ws.cir.nModuleId = 1;
	ws.cir.nLayoutDigest = 1;
	ws.cir.nBindingDigest = 1;
	ws.effects.pFunctions = pState->szEffects;
	ws.effects.nCapacity = 128;

	const sirLangSourceView_t source = { pState->szSource, ( uint32_t )nRead };
	if ( !SIRLangCompileSource( source, &ws ) ) {
		fprintf( stderr, "SIREngine: script compile failed at phase %u (code %u)\n", ( unsigned )ws.report.ePhase,
		         ( unsigned )ws.report.nStageResult );
		return false;
	}
	if ( SIRLangVerifyCIR( &ws.cir.program ) != SIR_LANG_VM_OK ) {
		fputs( "SIREngine: compiled script failed CIR verification\n", stderr );
		return false;
	}

	uint64_t nFallbackF32 = 0;
	for ( uint32_t i = 0; i < ws.cir.program.nFunctionCount; ++i ) {
		const sirLangCIRFunction_t& fn = ws.cir.program.pFunctions[i];
		if ( fn.nParameterCount != 1 || ws.cir.program.pParameterTypes[fn.iFirstParameterType] != SIR_LANG_VALUE_F32 ) {
			continue;
		}
		if ( i < ws.signatures.nFunctionCount ) {
			const sirLangFunctionSignature_t& sig = ws.signatures.pFunctions[i];
			if ( sirViewportTokenMatches( ws.syntax, sig.iNameToken, "on_update" ) ) {
				pState->nFnOnUpdate = fn.nFunctionId;
				pState->eOnUpdateReturn = fn.eReturnType;
				continue;
			}
		}
		if ( fn.eReturnType != SIR_LANG_VALUE_F32 ) {
			continue;
		}
		if ( nFallbackF32 == 0 ) {
			nFallbackF32 = fn.nFunctionId;
		}
		if ( i < ws.signatures.nFunctionCount ) {
			const sirLangFunctionSignature_t& sig = ws.signatures.pFunctions[i];
			if ( sirViewportTokenMatches( ws.syntax, sig.iNameToken, "animate_x" ) ) {
				pState->nFnAnimX = fn.nFunctionId;
			} else if ( sirViewportTokenMatches( ws.syntax, sig.iNameToken, "animate_y" ) ) {
				pState->nFnAnimY = fn.nFunctionId;
			} else if ( sirViewportTokenMatches( ws.syntax, sig.iNameToken, "animate_z" ) ) {
				pState->nFnAnimZ = fn.nFunctionId;
			} else if ( sirViewportTokenMatches( ws.syntax, sig.iNameToken, "animate_scale" ) ) {
				pState->nFnAnimScale = fn.nFunctionId;
			}
		}
	}
	if ( pState->nFnOnUpdate == 0 && pState->nFnAnimX == 0 && pState->nFnAnimY == 0 && pState->nFnAnimZ == 0 &&
	     pState->nFnAnimScale == 0 ) {
		pState->nFnAnimY = nFallbackF32;
	}
	if ( pState->nFnOnUpdate == 0 && pState->nFnAnimX == 0 && pState->nFnAnimY == 0 && pState->nFnAnimZ == 0 &&
	     pState->nFnAnimScale == 0 ) {
		fputs( "SIREngine: script has no on_update(f32) or animate_*(f32)->f32 functions\n", stderr );
		return false;
	}
	printf( "SIREngine: bound SIRLang script %s (on_update=%llu x=%llu y=%llu z=%llu scale=%llu)\n", pszScriptPath,
	        ( unsigned long long )pState->nFnOnUpdate, ( unsigned long long )pState->nFnAnimX, ( unsigned long long )pState->nFnAnimY,
	        ( unsigned long long )pState->nFnAnimZ, ( unsigned long long )pState->nFnAnimScale );
	return true;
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

// [ES] Carga una escena .tscn con SIREditorSceneWorkspace (presupuesto base 512 MiB UMA) y la ejecuta en el viewport 3D con script, malla y textura opcionales.
// [EN] Loads a .tscn scene via SIREditorSceneWorkspace (512 MiB UMA base budget) and runs it in the 3D viewport with optional script, mesh, and texture.
static int sirRunSceneFile( const char *pszScenePath, const char *pszScriptPath, const char *pszMeshPath,
                            const char *pszTexPath ) noexcept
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
			puts( "Usage: SIREngine [--version|--help|--input-window|--gl-window [--script <file.sir>] [--mesh <file.obj>] [--texture <file.bmp|tga>]|--scene <file.tscn> [--script <file.sir>] [--mesh <file.obj>] [--texture <file.bmp|tga>]|--runtime-info]" );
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
			for ( int i = 3; i < nArgs; ++i ) {
				if ( strcmp( pszArgs[i], "--script" ) == 0 && i + 1 < nArgs ) {
					pszScriptPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--mesh" ) == 0 && i + 1 < nArgs ) {
					pszMeshPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--texture" ) == 0 && i + 1 < nArgs ) {
					pszTexPath = pszArgs[++i];
				} else {
					fputs( "Unknown option\n", stderr );
					return 2;
				}
			}
			return sirRunSceneFile( pszScenePath, pszScriptPath, pszMeshPath, pszTexPath );
		}

		if ( strcmp( pszArgs[1], "--gl-window" ) == 0 ) {
			const char *pszScriptPath = nullptr;
			const char *pszMeshPath = nullptr;
			const char *pszTexPath = nullptr;
			for ( int i = 2; i < nArgs; ++i ) {
				if ( strcmp( pszArgs[i], "--script" ) == 0 && i + 1 < nArgs ) {
					pszScriptPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--mesh" ) == 0 && i + 1 < nArgs ) {
					pszMeshPath = pszArgs[++i];
				} else if ( strcmp( pszArgs[i], "--texture" ) == 0 && i + 1 < nArgs ) {
					pszTexPath = pszArgs[++i];
				} else {
					fputs( "Unknown option\n", stderr );
					return 2;
				}
			}
			SIRApplication application;
			SIRRuntimeHost runtime;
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
