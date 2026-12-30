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

#include <Scripting/Language/SIRLangLowering.h>
#include <Scripting/Language/SIRLangSourceCompiler.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct sirLangSignatureFixture_s
{
	char szSource[8192];
	sirLangToken_t szTokens[128];
	sirLangSyntaxNode_t szNodes[128];
	sirLangParseDiagnostic_t szParseDiagnostics[16];
	sirLangSemanticSymbol_t szSymbols[128];
	sirLangResolvedReference_t szReferences[128];
	sirLangSemanticDiagnostic_t szSemanticDiagnostics[64];
	sirLangFunctionSignature_t szFunctions[32];
	sirLangSignatureParameter_t szParameters[64];
	sirLangResolvedCall_t szCalls[32];
	sirLangTypeIdentity_t szTypes[128];
	sirLangSignatureDiagnostic_t szSignatureDiagnostics[64];
	sirLangSyntaxTree_t tree;
	sirLangSemanticOutput_t semantic;
	sirLangSignatureOutput_t signatures;
	uint32_t nSourceBytes;
	uint32_t iCall;
	uint32_t iCallee;
	uint32_t iArgument;
	uint32_t iCallerReturnType;
} sirLangSignatureFixture_t;

static void sirLangInitFixture( sirLangSignatureFixture_t *pFixture ) noexcept
{
	memset( pFixture, 0, sizeof( *pFixture ) );
	pFixture->tree.pTokens = pFixture->szTokens;
	pFixture->tree.nTokenCapacity = 128;
	pFixture->tree.pNodes = pFixture->szNodes;
	pFixture->tree.nNodeCapacity = 128;
	pFixture->tree.pDiagnostics = pFixture->szParseDiagnostics;
	pFixture->tree.nDiagnosticCapacity = 16;
	pFixture->semantic.pSymbols = pFixture->szSymbols;
	pFixture->semantic.nSymbolCapacity = 128;
	pFixture->semantic.pReferences = pFixture->szReferences;
	pFixture->semantic.nReferenceCapacity = 128;
	pFixture->semantic.pDiagnostics = pFixture->szSemanticDiagnostics;
	pFixture->semantic.nDiagnosticCapacity = 64;
	pFixture->signatures.pFunctions = pFixture->szFunctions;
	pFixture->signatures.nFunctionCapacity = 32;
	pFixture->signatures.pParameters = pFixture->szParameters;
	pFixture->signatures.nParameterCapacity = 64;
	pFixture->signatures.pCalls = pFixture->szCalls;
	pFixture->signatures.nCallCapacity = 32;
	pFixture->signatures.pNodeTypes = pFixture->szTypes;
	pFixture->signatures.nNodeTypeCapacity = 128;
	pFixture->signatures.pDiagnostics = pFixture->szSignatureDiagnostics;
	pFixture->signatures.nDiagnosticCapacity = 64;
}

static uint32_t sirLangAddToken( sirLangSignatureFixture_t *pFixture, const char *pszText ) noexcept
{
	const size_t nLength = strlen( pszText );
	assert( pFixture->tree.nTokenCount < 128 );
	assert( pFixture->nSourceBytes + nLength + 2 < sizeof( pFixture->szSource ) );
	const uint32_t iToken = pFixture->tree.nTokenCount++;
	const uint32_t nOffset = pFixture->nSourceBytes;
	memcpy( pFixture->szSource + nOffset, pszText, nLength );
	pFixture->nSourceBytes += ( uint32_t )nLength;
	pFixture->szSource[pFixture->nSourceBytes++] = ' ';
	pFixture->tree.source = { ( const uint8_t * )pFixture->szSource, pFixture->nSourceBytes };
	sirLangTokenKind_t eKind = SIR_LANG_TOKEN_IDENTIFIER;
	if ( pszText[0] >= '0' && pszText[0] <= '9' ) {
		eKind = SIR_LANG_TOKEN_NUMBER;
	}
	pFixture->szTokens[iToken] = { eKind, SIR_LANG_LEX_OK, nOffset, ( uint32_t )nLength, 1, nOffset + 1 };
	return iToken;
}

static uint32_t sirLangAddNode( sirLangSignatureFixture_t *pFixture, sirLangSyntaxKind_t eKind, uint32_t iStart, uint32_t iEnd ) noexcept
{
	assert( pFixture->tree.nNodeCount < 128 );
	const uint32_t iNode = pFixture->tree.nNodeCount++;
	pFixture->szNodes[iNode] = { eKind, iStart, iEnd, UINT32_MAX, UINT32_MAX, UINT32_MAX };
	return iNode;
}

static void sirLangAppendChild( sirLangSignatureFixture_t *pFixture, uint32_t iParent, uint32_t iChild ) noexcept
{
	sirLangSyntaxNode_t& parent = pFixture->szNodes[iParent];
	if ( parent.nFirstChild == UINT32_MAX ) {
		parent.nFirstChild = iChild;
	} else {
		pFixture->szNodes[parent.nLastChild].nNextSibling = iChild;
	}
	parent.nLastChild = iChild;
}

static void sirLangBuildForwardCall( sirLangSignatureFixture_t *pFixture ) noexcept
{
	sirLangInitFixture( pFixture );
	static constexpr const char *s_pszWords[] = { "fn", "caller", "(",     "x", ":", "u16", ")",  "-",      ">", "u16",
	                                              ":",  "return", "later", "(", "x", ")",   "fn", "later",  "(", "v",
	                                              ":",  "u16",    ")",     "-", ">", "u16", ":",  "return", "v" };
	for ( uint32_t iWord = 0; iWord < sizeof( s_pszWords ) / sizeof( s_pszWords[0] ); ++iWord ) {
		sirLangAddToken( pFixture, s_pszWords[iWord] );
	}
	const uint32_t iRoot = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_MODULE, 0, 29 );
	const uint32_t iCaller = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_FUNCTION, 0, 16 );
	const uint32_t iCallerParam = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_PARAMETER, 3, 6 );
	const uint32_t iCallerParamType = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_TYPE, 5, 6 );
	pFixture->iCallerReturnType = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_TYPE, 9, 10 );
	const uint32_t iCallerBlock = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_BLOCK, 11, 16 );
	const uint32_t iReturn = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_RETURN, 11, 16 );
	pFixture->iCall = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_CALL, 12, 16 );
	pFixture->iCallee = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_NAME, 12, 13 );
	pFixture->iArgument = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_NAME, 14, 15 );
	const uint32_t iLater = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_FUNCTION, 16, 29 );
	const uint32_t iLaterParam = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_PARAMETER, 19, 22 );
	const uint32_t iLaterParamType = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_TYPE, 21, 22 );
	const uint32_t iLaterReturnType = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_TYPE, 25, 26 );
	const uint32_t iLaterBlock = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_BLOCK, 27, 29 );
	const uint32_t iLaterReturn = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_RETURN, 27, 29 );
	const uint32_t iLaterValue = sirLangAddNode( pFixture, SIR_LANG_SYNTAX_NAME, 28, 29 );
	sirLangAppendChild( pFixture, iRoot, iCaller );
	sirLangAppendChild( pFixture, iRoot, iLater );
	sirLangAppendChild( pFixture, iCaller, iCallerParam );
	sirLangAppendChild( pFixture, iCaller, pFixture->iCallerReturnType );
	sirLangAppendChild( pFixture, iCaller, iCallerBlock );
	sirLangAppendChild( pFixture, iCallerParam, iCallerParamType );
	sirLangAppendChild( pFixture, iCallerBlock, iReturn );
	sirLangAppendChild( pFixture, iReturn, pFixture->iCall );
	sirLangAppendChild( pFixture, pFixture->iCall, pFixture->iCallee );
	sirLangAppendChild( pFixture, pFixture->iCall, pFixture->iArgument );
	sirLangAppendChild( pFixture, iLater, iLaterParam );
	sirLangAppendChild( pFixture, iLater, iLaterReturnType );
	sirLangAppendChild( pFixture, iLater, iLaterBlock );
	sirLangAppendChild( pFixture, iLaterParam, iLaterParamType );
	sirLangAppendChild( pFixture, iLaterBlock, iLaterReturn );
	sirLangAppendChild( pFixture, iLaterReturn, iLaterValue );
	pFixture->tree.nRoot = iRoot;
}

static sirLangSignatureError_t sirLangRunFixture( sirLangSignatureFixture_t *pFixture ) noexcept
{
	const sirLangSemanticError_t eSemantic = SIRLangAnalyze( &pFixture->tree, &pFixture->semantic );
	if ( eSemantic != SIR_LANG_SEMANTIC_OK ) {
		fprintf( stderr, "Semantic fixture failure: %u\n", ( unsigned )eSemantic );
	}
	assert( eSemantic == SIR_LANG_SEMANTIC_OK );
	return SIRLangResolveSignatures( &pFixture->tree, &pFixture->semantic, &pFixture->signatures );
}

static void testSourceSignatureToGraphVM( void ) noexcept
{
	sirLangSignatureFixture_t fixture = {};
	sirLangBuildForwardCall( &fixture );
	assert( sirLangRunFixture( &fixture ) == SIR_LANG_SIGNATURE_OK );
	sirLangHIRNode_t szHIR[128] = {};
	sirLangHIRProgram_t hir = { szHIR, 128, 0, 0, false };
	assert( SIRLangBuildHIR( &fixture.tree, &fixture.semantic, &fixture.signatures, &hir ) == SIR_LANG_LOWER_OK );
	assert( hir.nCount == fixture.tree.nNodeCount );
	assert( szHIR[fixture.iCall].eType == SIR_LANG_VALUE_U16 );
	sirLangCIRFunction_t szFunctions[8] = {};
	sirLangCIRInstruction_t szInstructions[128] = {};
	sirLangValueKind_t szParameterTypes[32] = {};
	uint32_t szCallArguments[32] = {};
	sirLangCIRStorage_t builder = {};
	builder.pFunctions = szFunctions;
	builder.nFunctionCapacity = 8;
	builder.pInstructions = szInstructions;
	builder.nInstructionCapacity = 128;
	builder.pParameterTypes = szParameterTypes;
	builder.nParameterTypeCapacity = 32;
	builder.pCallArguments = szCallArguments;
	builder.nCallArgumentCapacity = 32;
	builder.nModuleId = 0xabcdefU;
	builder.nSchemaId = 17;
	builder.nLayoutDigest = 29;
	builder.nBindingDigest = 31;
	const sirLangLowerError_t eBuild = SIRLangBuildCIR( &fixture.tree, &fixture.signatures, &hir, &builder );
	if ( eBuild != SIR_LANG_LOWER_OK ) {
		fprintf( stderr, "CIR lower failure: %u at node %u\n", ( unsigned )eBuild, builder.iErrorNode );
	}
	assert( eBuild == SIR_LANG_LOWER_OK );
	assert( builder.program.nFunctionCount == 2 );
	assert( SIRLangVerifyCIR( &builder.program ) == SIR_LANG_VM_OK );
	const sirLangVMValue_t argument = { 42, SIR_LANG_VALUE_U16 };
	sirLangVMInvocation_t invocation = {};
	invocation.nFunctionId = builder.program.pFunctions[0].nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 128;
	invocation.nExpectedLayoutDigest = builder.nLayoutDigest;
	invocation.nExpectedBindingDigest = builder.nBindingDigest;
	const sirLangVMRunResult_t result = SIRLangRunGraphVM( &builder.program, invocation );
	assert( result.eError == SIR_LANG_VM_OK );
	assert( result.result.eType == SIR_LANG_VALUE_U16 && result.result.nBits == 42 );
}

static void testControlFlowAndFloatLowering( void ) noexcept
{
	static constexpr char szSource[] =
	    "function classify(i32 x) returns i32 {\n"
	    "  if (x < 0) { return -1; }\n"
	    "  else if (x == 0) { return 0; }\n"
	    "  else if (x < 10) { return 1; }\n"
	    "  else { return 2; }\n"
	    "}\n"
	    "function sum_while(i32 n) returns i32 {\n"
	    "  i32 i = 0;\n"
	    "  i32 s = 0;\n"
	    "  while (i < n) {\n"
	    "    i = i + 1;\n"
	    "    if (i == 3) { continue; }\n"
	    "    if (i == 6) { break; }\n"
	    "    s = s + i;\n"
	    "  }\n"
	    "  return s;\n"
	    "}\n"
	    "function sum_for(i32 limit) returns i32 {\n"
	    "  i32 s = 0;\n"
	    "  for (i in limit) {\n"
	    "    if (i == 7) { break; }\n"
	    "    if (i == 2 or i == 4 or i == 6) { continue; }\n"
	    "    s = s + i;\n"
	    "  }\n"
	    "  return s;\n"
	    "}\n"
	    "function accum_f32(i32 count, f32 step) returns f32 {\n"
	    "  f32 acc = 0.0;\n"
	    "  for (i in count) {\n"
	    "    acc = acc + step;\n"
	    "  }\n"
	    "  return acc;\n"
	    "}\n"
	    "function for_mutate_iter(i32 limit) returns i32 {\n"
	    "  i32 s = 0;\n"
	    "  for (i in limit) {\n"
	    "    s = s + i;\n"
	    "    if (i == 2) {\n"
	    "      i = 5;\n"
	    "    }\n"
	    "  }\n"
	    "  return s;\n"
	    "}\n"
	    "function mul_f32(f32 a, f32 b) returns f32 {\n"
	    "  return a * b;\n"
	    "}\n";

	sirLangToken_t szTokens[1024] = {};
	sirLangSyntaxNode_t szNodes[1024] = {};
	sirLangParseDiagnostic_t szParseDiag[32] = {};
	sirLangSemanticSymbol_t szSymbols[1024] = {};
	sirLangResolvedReference_t szRefs[1024] = {};
	sirLangSemanticDiagnostic_t szSemDiag[32] = {};
	sirLangFunctionSignature_t szSigs[16] = {};
	sirLangSignatureParameter_t szSigParams[64] = {};
	sirLangResolvedCall_t szCalls[64] = {};
	sirLangTypeIdentity_t szNodeTypes[1024] = {};
	sirLangSignatureDiagnostic_t szSigDiag[32] = {};
	sirLangHIRNode_t szHIR[1024] = {};
	sirLangCIRFunction_t szCIRFuncs[16] = {};
	sirLangCIRInstruction_t szCIRInstrs[1024] = {};
	sirLangValueKind_t szParamTypes[64] = {};
	uint32_t szCallArgs[64] = {};
	sirLangEffectFunction_t szEffects[16] = {};

	sirLangCompileWorkspace_t ws = {};
	ws.syntax.pTokens = szTokens;
	ws.syntax.nTokenCapacity = 1024;
	ws.syntax.pNodes = szNodes;
	ws.syntax.nNodeCapacity = 1024;
	ws.syntax.pDiagnostics = szParseDiag;
	ws.syntax.nDiagnosticCapacity = 32;
	ws.semantic.pSymbols = szSymbols;
	ws.semantic.nSymbolCapacity = 1024;
	ws.semantic.pReferences = szRefs;
	ws.semantic.nReferenceCapacity = 1024;
	ws.semantic.pDiagnostics = szSemDiag;
	ws.semantic.nDiagnosticCapacity = 32;
	ws.signatures.pFunctions = szSigs;
	ws.signatures.nFunctionCapacity = 16;
	ws.signatures.pParameters = szSigParams;
	ws.signatures.nParameterCapacity = 64;
	ws.signatures.pCalls = szCalls;
	ws.signatures.nCallCapacity = 64;
	ws.signatures.pNodeTypes = szNodeTypes;
	ws.signatures.nNodeTypeCapacity = 1024;
	ws.signatures.pDiagnostics = szSigDiag;
	ws.signatures.nDiagnosticCapacity = 32;
	ws.hir.pNodes = szHIR;
	ws.hir.nCapacity = 1024;
	ws.cir.pFunctions = szCIRFuncs;
	ws.cir.nFunctionCapacity = 16;
	ws.cir.pInstructions = szCIRInstrs;
	ws.cir.nInstructionCapacity = 1024;
	ws.cir.pParameterTypes = szParamTypes;
	ws.cir.nParameterTypeCapacity = 64;
	ws.cir.pCallArguments = szCallArgs;
	ws.cir.nCallArgumentCapacity = 64;
	ws.cir.nModuleId = 7;
	ws.cir.nSchemaId = 1;
	ws.cir.nLayoutDigest = 11;
	ws.cir.nBindingDigest = 13;
	ws.effects.pFunctions = szEffects;
	ws.effects.nCapacity = 16;

	const sirLangSourceView_t view = { ( const uint8_t * )szSource, ( uint32_t )( sizeof( szSource ) - 1 ) };
	assert( SIRLangCompileSource( view, &ws ) );
	assert( ws.cir.program.nFunctionCount == 6 );
	assert( SIRLangVerifyCIR( &ws.cir.program ) == SIR_LANG_VM_OK );

	auto runI32 = [&]( uint32_t iFn, int32_t nArg ) -> int32_t {
		uint64_t nBits = 0;
		const int64_t nExt = nArg;
		memcpy( &nBits, &nExt, sizeof( nExt ) );
		const sirLangVMValue_t arg = { nBits, SIR_LANG_VALUE_I32 };
		sirLangVMInvocation_t inv = {};
		inv.nFunctionId = ws.cir.program.pFunctions[iFn].nFunctionId;
		inv.pArguments = &arg;
		inv.nArgumentCount = 1;
		inv.nFuel = 4096;
		inv.nExpectedLayoutDigest = ws.cir.nLayoutDigest;
		inv.nExpectedBindingDigest = ws.cir.nBindingDigest;
		const sirLangVMRunResult_t res = SIRLangRunGraphVM( &ws.cir.program, inv );
		assert( res.eError == SIR_LANG_VM_OK );
		assert( res.result.eType == SIR_LANG_VALUE_I32 );
		return ( int32_t )res.result.nBits;
	};

	// else-if chain
	assert( runI32( 0, -5 ) == -1 );
	assert( runI32( 0, 0 ) == 0 );
	assert( runI32( 0, 4 ) == 1 );
	assert( runI32( 0, 25 ) == 2 );

	// while + continue(3) + break(6): 1 + 2 + 4 + 5 = 12
	assert( runI32( 1, 10 ) == 12 );

	// for + continue(2,4,6) + break(7): 0 + 1 + 3 + 5 = 9
	assert( runI32( 2, 10 ) == 9 );

	// for + f32 accumulation: 8 * 0.25f = 2.0f
	const float fStep = 0.25f;
	uint32_t nStepBits = 0;
	memcpy( &nStepBits, &fStep, sizeof( nStepBits ) );
	const sirLangVMValue_t szArgs[2] = { { 8U, SIR_LANG_VALUE_I32 }, { ( uint64_t )nStepBits, SIR_LANG_VALUE_F32 } };
	sirLangVMInvocation_t invF = {};
	invF.nFunctionId = ws.cir.program.pFunctions[3].nFunctionId;
	invF.pArguments = szArgs;
	invF.nArgumentCount = 2;
	invF.nFuel = 4096;
	invF.nExpectedLayoutDigest = ws.cir.nLayoutDigest;
	invF.nExpectedBindingDigest = ws.cir.nBindingDigest;
	const sirLangVMRunResult_t resF = SIRLangRunGraphVM( &ws.cir.program, invF );
	assert( resF.eError == SIR_LANG_VM_OK );
	assert( resF.result.eType == SIR_LANG_VALUE_F32 );
	float fActual = 0.0f;
	const uint32_t nActualBits = ( uint32_t )resF.result.nBits;
	memcpy( &fActual, &nActualBits, sizeof( fActual ) );
	assert( fActual > 1.999f && fActual < 2.001f );

	// for loop iterator mutation: i = 0, 1, 2 (set i=5 -> next 6), 6, 7 -> sum = 0+1+2+6+7 = 16
	assert( runI32( 4, 8 ) == 16 );

	// f32 overflow to Inf must trap with SIR_LANG_VM_ARITHMETIC_OVERFLOW
	const float fHuge = 1.0e38f;
	uint32_t nHugeBits = 0;
	memcpy( &nHugeBits, &fHuge, sizeof( nHugeBits ) );
	const sirLangVMValue_t szHugeArgs[2] = { { ( uint64_t )nHugeBits, SIR_LANG_VALUE_F32 },
	                                         { ( uint64_t )nHugeBits, SIR_LANG_VALUE_F32 } };
	sirLangVMInvocation_t invOv = {};
	invOv.nFunctionId = ws.cir.program.pFunctions[5].nFunctionId;
	invOv.pArguments = szHugeArgs;
	invOv.nArgumentCount = 2;
	invOv.nFuel = 4096;
	invOv.nExpectedLayoutDigest = ws.cir.nLayoutDigest;
	invOv.nExpectedBindingDigest = ws.cir.nBindingDigest;
	const sirLangVMRunResult_t resOv = SIRLangRunGraphVM( &ws.cir.program, invOv );
	assert( resOv.eError == SIR_LANG_VM_ARITHMETIC_OVERFLOW );
}

int main( void )
{
	testSourceSignatureToGraphVM();
	testControlFlowAndFloatLowering();
	puts( "SIR-Lang HIR -> CIR -> GraphVM pipeline tests passed" );
	return 0;
}
