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

// [ES] Representacion visual 3D de un nodo de escena (posicion, escala, color, padre, nombre y slot de malla opcional).
// [EN] 3D visual representation of a scene node (position, scale, color, parent, name, and optional mesh slot).
typedef struct sirGLSceneNodeVisual_s
{
	float fPos[3];
	float fScale;
	float fColor[3];
	uint32_t nParentIndex; // [ES] UINT32_MAX para nodo raiz sin padre / [EN] UINT32_MAX for root / no parent
	char szName[64];
	uint32_t nMeshIndex; // [ES] 0 = malla base/cubo; 1..N = slot en pNodeMeshSlots / [EN] 0 = default/cube; 1..N = pNodeMeshSlots entry
} sirGLSceneNodeVisual_t;

// [ES] Maximo de mallas .obj unicas simultaneas por escena en el viewport (disciplina UMA 512 MB).
// [EN] Maximum unique .obj meshes per scene in the viewport (512 MB UMA discipline).
static constexpr uint32_t SIR_GL_MAX_NODE_MESH_SLOTS = 16u;

// [ES] Slot de malla triangulada de 11 floats/vertice (pos, normal, color, uv) para renderizado por nodo.
// [EN] Triangulated mesh slot at 11 floats/vertex (pos, normal, color, uv) for per-node rendering.
typedef struct sirGLMeshSlot_s
{
	const float *pVertices;
	uint32_t nVertexCount;
} sirGLMeshSlot_t;

// [ES] Instantanea de entrada de teclado en tiempo real pasada a scripts SIRLang cada frame.
// [EN] Real-time keyboard input snapshot passed to SIRLang scripts on each frame.
typedef struct sirGLInputState_s
{
	float fAxisX;
	float fAxisZ;
	bool bJump;
} sirGLInputState_t;

// [ES] Callbacks opcionales del viewport: guardado atomico (Ctrl+S / F5) y actualizacion por frame (scripts).
// [EN] Optional viewport callbacks: atomic scene save (Ctrl+S / F5) and per-frame update (scripts).
typedef bool ( *sirGLSaveCallback_t )( const sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept;
typedef void ( *sirGLFrameCallback_t )( double dElapsedSeconds, float fDeltaSeconds, const sirGLInputState_t& input,
                                        sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount, void *pUser ) noexcept;

typedef struct sirGLViewportCallbacks_s
{
	sirGLSaveCallback_t pfnOnSave;
	sirGLFrameCallback_t pfnOnFrame;
	void *pUser;
	// [ES] Malla 3D opcional (.obj) empaquetada a 11 floats/vertice (pos, normal, color, uv); si es nula usa el cubo por defecto.
	// [EN] Optional 3D mesh (.obj) packed at 11 floats/vertex (pos, normal, color, uv); falls back to the default cube when null.
	const float *pCustomMeshVertices;
	uint32_t nCustomMeshVertexCount;
	// [ES] Textura 2D RGBA8 opcional (origen inferior-izquierdo) muestreada en shaders OpenGL 2.1..4.6.
	// [EN] Optional RGBA8 2D texture (bottom-left origin) sampled by OpenGL 2.1..4.6 shaders.
	const uint8_t *pTextureRGBA8;
	uint32_t nTextureWidth;
	uint32_t nTextureHeight;
	// [ES] Tabla opcional de mallas .obj por nodo (referenciadas por sirGLSceneNodeVisual_t::nMeshIndex 1..N).
	// [EN] Optional per-node .obj mesh table (referenced by sirGLSceneNodeVisual_t::nMeshIndex 1..N).
	const sirGLMeshSlot_t *pNodeMeshSlots;
	uint32_t nNodeMeshSlotCount;
	// [ES] Habilita modo Play/Stop con tecla F6 (captura posiciones al entrar y las restaura al detener en SIREditor).
	// [EN] Enables F6 Play/Stop toggle (captures node positions on Play and restores them on Stop in SIREditor).
	bool bAllowPlayToggle;
} sirGLViewportCallbacks_t;

// [ES] Abre el viewport OpenGL (2.1..4.6) con un cubo por defecto y el runtime integrado.
// [EN] Opens the OpenGL viewport (2.1..4.6) with a default cube and the integrated runtime.
int sirRunOpenGLWindow( SIRApplication& application, SIRRuntimeHost& runtime,
                        const sirGLViewportCallbacks_t *pCallbacks = nullptr ) noexcept;

// [ES] Abre el viewport OpenGL en modo motor con una lista de nodos cargados desde .tscn y runtime activo.
// [EN] Opens the OpenGL viewport in engine mode with nodes loaded from a .tscn scene and active runtime.
int sirRunOpenGLSceneWindow( SIRApplication& application, SIRRuntimeHost& runtime, const char *pszTitle,
                             sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                             const sirGLViewportCallbacks_t *pCallbacks = nullptr ) noexcept;

// [ES] Abre el viewport OpenGL en modo editor (SIREditor --view-scene) con gizmo RGB y guardado atomico.
// [EN] Opens the OpenGL viewport in editor mode (SIREditor --view-scene) with RGB gizmo and atomic save.
int sirRunOpenGLSceneViewport( const char *pszTitle, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                               const sirGLViewportCallbacks_t *pCallbacks = nullptr ) noexcept;

#endif // __SIRENGINE_SIRGLWINDOW_H__
