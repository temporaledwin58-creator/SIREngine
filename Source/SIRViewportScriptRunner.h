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

#ifndef __SIRENGINE_SIRVIEWPORTSCRIPTRUNNER_H__
#define __SIRENGINE_SIRVIEWPORTSCRIPTRUNNER_H__

#include <SIRGLWindow.h>
#include <Scripting/Language/SIRLangGraphVM.h>
#include <Scripting/Language/SIRLangSourceCompiler.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

class SIRRuntimeHost;

// [ES] Espacio de trabajo acotado para compilar y ejecutar scripts SIRLang (.sir) en el viewport 3D (motor y editor).
// [EN] Bounded workspace to compile and execute SIRLang (.sir) scripts in the 3D viewport (engine and editor).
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

// [ES] Compila, verifica y enlaza un archivo .sir con las 10 capacidades nativas del viewport.
// [EN] Compiles, verifies, and binds a .sir script with all 10 native viewport host capabilities.
bool sirViewportLoadScript( const char *pszScriptPath, sirViewportScriptState_t *pState ) noexcept;

// [ES] Callback por frame que ejecuta on_update(f32) y/o animate_*(f32)->f32 sobre los nodos de la escena.
// [EN] Per-frame callback executing on_update(f32) and/or animate_*(f32)->f32 on scene nodes.
void sirViewportScriptFrame( double dElapsedSeconds, float fDeltaSeconds, const sirGLInputState_t& input,
                             sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept;

#endif // __SIRENGINE_SIRVIEWPORTSCRIPTRUNNER_H__
