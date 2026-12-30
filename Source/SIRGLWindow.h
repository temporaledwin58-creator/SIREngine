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

#ifndef __SIRENGINE_SIRGLWINDOW_H__
#define __SIRENGINE_SIRGLWINDOW_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

class SIRApplication;
class SIRRuntimeHost;

typedef struct sirGLSceneNodeVisual_s
{
	float fPos[3];
	float fScale;
	float fColor[3];
	uint32_t nParentIndex; // UINT32_MAX for root / no parent
	char szName[64];
} sirGLSceneNodeVisual_t;

typedef bool ( *sirGLSaveCallback_t )( const sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept;
typedef void ( *sirGLFrameCallback_t )( double dElapsedSeconds, float fDeltaSeconds, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                                        void *pUser ) noexcept;

typedef struct sirGLViewportCallbacks_s
{
	sirGLSaveCallback_t pfnOnSave;
	sirGLFrameCallback_t pfnOnFrame;
	void *pUser;
} sirGLViewportCallbacks_t;

int sirRunOpenGLWindow( SIRApplication& application, SIRRuntimeHost& runtime,
                        const sirGLViewportCallbacks_t *pCallbacks = nullptr ) noexcept;
int sirRunOpenGLSceneViewport( const char *pszTitle, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                               const sirGLViewportCallbacks_t *pCallbacks = nullptr ) noexcept;

#endif // __SIRENGINE_SIRGLWINDOW_H__
