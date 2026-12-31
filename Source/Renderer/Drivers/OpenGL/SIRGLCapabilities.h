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

#ifndef __SIRENGINE_SIRGLCAPABILITIES_H__
#define __SIRENGINE_SIRGLCAPABILITIES_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/Drivers/OpenGL/SIRGLContext.h>

// [ES] Valida el contrato estricto OpenGL 4.6 Core Profile.
// [EN] Validates the strict OpenGL 4.6 Core Profile contract.
sirGraphicsResult_t sirGLValidateCore46( const sirGLProbe_t *pProbe ) noexcept;

// [ES] Valida el piso minimo programable OpenGL 2.1+ (GLSL 120..460) y construye sus capacidades ABI.
// [EN] Validates the minimum programmable OpenGL 2.1+ floor (GLSL 120..460) and builds its ABI capabilities.
sirGraphicsResult_t sirGLValidateProgrammable21( const sirGLProbe_t *pProbe ) noexcept;
uint32_t sirGLShaderProfileForVersion( uint32_t nMajor, uint32_t nMinor ) noexcept;
sirGraphicsResult_t sirGLBuildAdapter( const sirGLProbe_t *pProbe, sirGraphicsABIAdapter_t *pAdapter ) noexcept;
sirGraphicsResult_t sirGLBuildCapabilities( const sirGLProbe_t *pProbe, uint32_t nGeneration,
                                            sirGraphicsABICapabilities_t *pCapabilities ) noexcept;
sirGraphicsResult_t sirGLBuildProgrammableCapabilities( const sirGLProbe_t *pProbe, uint32_t nGeneration,
                                                        sirGraphicsABICapabilities_t *pCapabilities ) noexcept;

#endif // __SIRENGINE_SIRGLCAPABILITIES_H__
