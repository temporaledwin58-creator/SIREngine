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

#ifndef __SIRENGINE_SIRWORLDCOLLISION_H__
#define __SIRENGINE_SIRWORLDCOLLISION_H__

#include <SIRPCH.hpp>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// [ES] Caja delimitadora alineada a los ejes (AABB) en 3D sin asignacion dinamica de memoria.
// [EN] Axis-aligned 3D bounding box (AABB) with zero dynamic heap allocation.
typedef struct sirWorldAABB_s
{
	float fMin[3];
	float fMax[3];
} sirWorldAABB_t;

// [ES] Construye un AABB a partir de un centro y sus semi-dimensiones (valores negativos se normalizan a 0).
// [EN] Builds an AABB from a center point and half-extents (negative extents are clamped to 0).
sirWorldAABB_t sirWorldMakeAABBFromCenterHalfExtents( const float fCenter[3], const float fHalfExtents[3] ) noexcept;

// [ES] Construye el AABB de un cubo centrado en fCenter con lado fScale (semi-extension = fScale * 0.5).
// [EN] Builds the AABB of a cube centered at fCenter with side length fScale (half-extent = fScale * 0.5).
sirWorldAABB_t sirWorldMakeCubeAABB( const float fCenter[3], float fScale ) noexcept;

// [ES] Devuelve true si dos AABB se solapan en los 3 ejes (devuelve false ante coordenadas NaN/Inf).
// [EN] Returns true if two AABBs overlap on all 3 axes (returns false for NaN/Inf coordinates).
bool sirWorldAABBOverlaps( const sirWorldAABB_t& a, const sirWorldAABB_t& b ) noexcept;

// [ES] Devuelve true si el punto 3D se encuentra dentro o sobre el borde del AABB.
// [EN] Returns true if the 3D point lies inside or on the boundary of the AABB.
bool sirWorldAABBContainsPoint( const sirWorldAABB_t& box, const float fPoint[3] ) noexcept;

// [ES] Devuelve true si dos esferas 3D se solapan (radios negativos o NaN devuelven false).
// [EN] Returns true if two 3D spheres overlap (negative radii or NaN return false).
bool sirWorldSphereOverlaps( const float fCenterA[3], float fRadiusA, const float fCenterB[3], float fRadiusB ) noexcept;

// [ES] Calcula el vector minimo de separacion (MTV) para empujar 'a' fuera de 'b'; devuelve false si no hay solapamiento.
// [EN] Computes the minimum translation vector (MTV) to push 'a' out of 'b'; returns false if not overlapping.
bool sirWorldAABBPenetration( const sirWorldAABB_t& a, const sirWorldAABB_t& b, float fOutMTV[3] ) noexcept;

// [ES] Interseccion rayo-AABB (metodo slab Kay-Kajiya) para seleccion 3D (ray-picking) sin asignacion en heap.
//      Devuelve true si el rayo impacta la caja en t >= 0 y escribe la distancia minima en *pOutDistance.
// [EN] Ray-AABB intersection (Kay-Kajiya slab method) for 3D ray-picking with zero heap allocation.
//      Returns true if the ray hits the box at t >= 0 and writes the closest hit distance to *pOutDistance.
bool sirWorldRayIntersectAABB( const float fOrigin[3], const float fDir[3], const sirWorldAABB_t& box,
                               float *pOutDistance ) noexcept;

#endif // __SIRENGINE_SIRWORLDCOLLISION_H__
