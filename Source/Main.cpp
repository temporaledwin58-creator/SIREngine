#include <SIRGLWindow.h>
#include <SIRRuntimeHost.h>
#include <Core/SIRApplication.h>
#include <Core/Platform/Input/SIRInputWindow.h>
#include <Core/Platform/Input/SIRInputService.h>
#include <Scripting/Language/SIRLangSourceCompiler.h>
#include <Scripting/Language/SIRLangGraphVM.h>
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
	sirLangCompileWorkspace_t workspace;
	uint64_t nFnAnimX;
	uint64_t nFnAnimY;
	uint64_t nFnAnimZ;
	uint64_t nFnAnimScale;
} sirViewportScriptState_t;

static bool sirViewportTokenMatches( const sirLangSyntaxTree_t& tree, uint32_t iToken, const char *pszExpected ) noexcept
{
	if ( iToken >= tree.nTokenCount || pszExpected == nullptr ) {
		return false;
	}
	const sirLangToken_t& tok = tree.pTokens[iToken];
	const size_t nLen = strlen( pszExpected );
	return tok.nLength == nLen && memcmp( tree.source.pBytes + tok.nOffset, pszExpected, nLen ) == 0;
}

static bool sirViewportEvalF32( const sirLangCIRProgram_t& program, uint64_t nFunctionId, float fTime, float *pOut ) noexcept
{
	if ( nFunctionId == 0 || pOut == nullptr ) {
		return false;
	}
	uint32_t nBits = 0;
	memcpy( &nBits, &fTime, sizeof( nBits ) );
	const sirLangVMValue_t arg = { ( uint64_t )nBits, SIR_LANG_VALUE_F32 };
	sirLangVMInvocation_t inv = {};
	inv.nFunctionId = nFunctionId;
	inv.pArguments = &arg;
	inv.nArgumentCount = 1;
	inv.nFuel = 65536;
	inv.nExpectedLayoutDigest = program.nLayoutDigest;
	inv.nExpectedBindingDigest = program.nBindingDigest;
	const sirLangVMRunResult_t out = SIRLangRunGraphVM( &program, inv );
	if ( out.eError != SIR_LANG_VM_OK || out.result.eType != SIR_LANG_VALUE_F32 ) {
		return false;
	}
	const uint32_t nResBits = ( uint32_t )out.result.nBits;
	memcpy( pOut, &nResBits, sizeof( *pOut ) );
	return true;
}

static void sirViewportScriptFrame( double dElapsedSeconds, float fDeltaSeconds, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                                    void *pUser ) noexcept
{
	( void )fDeltaSeconds;
	const sirViewportScriptState_t *pState = ( const sirViewportScriptState_t * )pUser;
	if ( pState == nullptr || pNodes == nullptr || nNodeCount == 0 ) {
		return;
	}
	const float fTime = ( float )dElapsedSeconds;
	const sirLangCIRProgram_t& prog = pState->workspace.cir.program;
	float fVal = 0.0f;
	if ( sirViewportEvalF32( prog, pState->nFnAnimX, fTime, &fVal ) ) {
		pNodes[0].fPos[0] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimY, fTime, &fVal ) ) {
		pNodes[0].fPos[1] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimZ, fTime, &fVal ) ) {
		pNodes[0].fPos[2] = fVal;
	}
	if ( sirViewportEvalF32( prog, pState->nFnAnimScale, fTime, &fVal ) && fVal > 0.05f && fVal < 10.0f ) {
		pNodes[0].fScale = fVal;
	}
}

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
		if ( fn.nParameterCount != 1 || fn.eReturnType != SIR_LANG_VALUE_F32 ||
		     ws.cir.program.pParameterTypes[fn.iFirstParameterType] != SIR_LANG_VALUE_F32 ) {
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
	if ( pState->nFnAnimX == 0 && pState->nFnAnimY == 0 && pState->nFnAnimZ == 0 && pState->nFnAnimScale == 0 ) {
		pState->nFnAnimY = nFallbackF32;
	}
	if ( pState->nFnAnimX == 0 && pState->nFnAnimY == 0 && pState->nFnAnimZ == 0 && pState->nFnAnimScale == 0 ) {
		fputs( "SIREngine: script has no (f32) -> f32 animation functions\n", stderr );
		return false;
	}
	printf( "SIREngine: bound SIRLang script %s (x=%llu y=%llu z=%llu scale=%llu)\n", pszScriptPath,
	        ( unsigned long long )pState->nFnAnimX, ( unsigned long long )pState->nFnAnimY, ( unsigned long long )pState->nFnAnimZ,
	        ( unsigned long long )pState->nFnAnimScale );
	return true;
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
			puts( "Usage: SIREngine [--version|--help|--input-window|--gl-window [--script <file.sir>]|--runtime-info]" );
			return 0;
		}

		if ( strcmp( pszArgs[1], "--input-window" ) == 0 ) {
			return sirRunNativeInputWindow();
		}

		if ( strcmp( pszArgs[1], "--gl-window" ) == 0 ) {
			const char *pszScriptPath = nullptr;
			if ( nArgs == 4 && strcmp( pszArgs[2], "--script" ) == 0 ) {
				pszScriptPath = pszArgs[3];
			} else if ( nArgs != 2 ) {
				fputs( "Unknown option\n", stderr );
				return 2;
			}
			SIRApplication application;
			SIRRuntimeHost runtime;
			if ( pszScriptPath != nullptr ) {
				sirViewportScriptState_t *pScript = ( sirViewportScriptState_t * )calloc( 1, sizeof( sirViewportScriptState_t ) );
				if ( pScript == nullptr ) {
					fputs( "SIREngine: out of memory for script host\n", stderr );
					return 1;
				}
				if ( !sirViewportLoadScript( pszScriptPath, pScript ) ) {
					free( pScript );
					return 2;
				}
				const sirGLViewportCallbacks_t callbacks = { nullptr, sirViewportScriptFrame, pScript };
				const int nResult = sirRunOpenGLWindow( application, runtime, &callbacks );
				free( pScript );
				return nResult;
			}
			return sirRunOpenGLWindow( application, runtime );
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
