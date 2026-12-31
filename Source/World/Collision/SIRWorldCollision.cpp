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

#include <World/Collision/SIRWorldCollision.h>
#include <math.h>

// [ES] Verifica que un vector 3D contenga solo valores finitos (sin NaN ni Inf).
// [EN] Checks that a 3D vector contains only finite values (no NaN or Inf).
static bool sirWorldVec3Finite( const float v[3] ) noexcept
{
	return isfinite( v[0] ) && isfinite( v[1] ) && isfinite( v[2] );
}

// [ES] Verifica que los limites min/max del AABB sean finitos y validos (min <= max).
// [EN] Checks that AABB min/max bounds are finite and valid (min <= max).
static bool sirWorldAABBValid( const sirWorldAABB_t& box ) noexcept
{
	return sirWorldVec3Finite( box.fMin ) && sirWorldVec3Finite( box.fMax ) && box.fMin[0] <= box.fMax[0] &&
	       box.fMin[1] <= box.fMax[1] && box.fMin[2] <= box.fMax[2];
}

sirWorldAABB_t sirWorldMakeAABBFromCenterHalfExtents( const float fCenter[3], const float fHalfExtents[3] ) noexcept
{
	sirWorldAABB_t box = {};
	if ( fCenter == nullptr || fHalfExtents == nullptr || !sirWorldVec3Finite( fCenter ) || !sirWorldVec3Finite( fHalfExtents ) ) {
		return box;
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		const float fHalf = fHalfExtents[i] > 0.0f ? fHalfExtents[i] : 0.0f;
		box.fMin[i] = fCenter[i] - fHalf;
		box.fMax[i] = fCenter[i] + fHalf;
	}
	return box;
}

sirWorldAABB_t sirWorldMakeCubeAABB( const float fCenter[3], float fScale ) noexcept
{
	const float fHalf = ( isfinite( fScale ) && fScale > 0.0f ) ? fScale * 0.5f : 0.0f;
	const float szHalf[3] = { fHalf, fHalf, fHalf };
	return sirWorldMakeAABBFromCenterHalfExtents( fCenter, szHalf );
}

bool sirWorldAABBOverlaps( const sirWorldAABB_t& a, const sirWorldAABB_t& b ) noexcept
{
	if ( !sirWorldAABBValid( a ) || !sirWorldAABBValid( b ) ) {
		return false;
	}
	return a.fMin[0] <= b.fMax[0] && a.fMax[0] >= b.fMin[0] && a.fMin[1] <= b.fMax[1] && a.fMax[1] >= b.fMin[1] &&
	       a.fMin[2] <= b.fMax[2] && a.fMax[2] >= b.fMin[2];
}

bool sirWorldAABBContainsPoint( const sirWorldAABB_t& box, const float fPoint[3] ) noexcept
{
	if ( fPoint == nullptr || !sirWorldAABBValid( box ) || !sirWorldVec3Finite( fPoint ) ) {
		return false;
	}
	return fPoint[0] >= box.fMin[0] && fPoint[0] <= box.fMax[0] && fPoint[1] >= box.fMin[1] && fPoint[1] <= box.fMax[1] &&
	       fPoint[2] >= box.fMin[2] && fPoint[2] <= box.fMax[2];
}

bool sirWorldSphereOverlaps( const float fCenterA[3], float fRadiusA, const float fCenterB[3], float fRadiusB ) noexcept
{
	if ( fCenterA == nullptr || fCenterB == nullptr || !sirWorldVec3Finite( fCenterA ) || !sirWorldVec3Finite( fCenterB ) ||
	     !isfinite( fRadiusA ) || !isfinite( fRadiusB ) || fRadiusA < 0.0f || fRadiusB < 0.0f ) {
		return false;
	}
	const float fDx = fCenterA[0] - fCenterB[0];
	const float fDy = fCenterA[1] - fCenterB[1];
	const float fDz = fCenterA[2] - fCenterB[2];
	const float fSum = fRadiusA + fRadiusB;
	return ( fDx * fDx + fDy * fDy + fDz * fDz ) <= ( fSum * fSum );
}

bool sirWorldAABBPenetration( const sirWorldAABB_t& a, const sirWorldAABB_t& b, float fOutMTV[3] ) noexcept
{
	if ( fOutMTV == nullptr || !sirWorldAABBOverlaps( a, b ) ) {
		return false;
	}
	fOutMTV[0] = 0.0f;
	fOutMTV[1] = 0.0f;
	fOutMTV[2] = 0.0f;

	// [ES] Encuentra el eje de menor penetracion para separar 'a' de 'b' con desplazamiento minimo.
	// [EN] Finds the axis of minimum penetration to separate 'a' from 'b' with minimal displacement.
	uint32_t iBestAxis = 0;
	float fBestSigned = 0.0f;
	float fBestAbs = 1e30f;
	for ( uint32_t i = 0; i < 3; ++i ) {
		const float fPushNeg = b.fMin[i] - a.fMax[i]; // <= 0
		const float fPushPos = b.fMax[i] - a.fMin[i]; // >= 0
		const float fSigned = ( -fPushNeg < fPushPos ) ? fPushNeg : fPushPos;
		const float fAbs = fabsf( fSigned );
		if ( fAbs < fBestAbs ) {
			fBestAbs = fAbs;
			fBestSigned = fSigned;
			iBestAxis = i;
		}
	}
	fOutMTV[iBestAxis] = fBestSigned;
	return true;
}

bool sirWorldRayIntersectAABB( const float fOrigin[3], const float fDir[3], const sirWorldAABB_t& box,
                               float *pOutDistance ) noexcept
{
	if ( fOrigin == nullptr || fDir == nullptr || !sirWorldVec3Finite( fOrigin ) || !sirWorldVec3Finite( fDir ) ||
	     !sirWorldAABBValid( box ) ) {
		return false;
	}
	float fTMin = 0.0f;
	float fTMax = 1e30f;
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( fabsf( fDir[i] ) < 1e-7f ) {
			// [ES] Rayo paralelo al plano del eje: solo impacta si el origen cae dentro del rango [min, max].
			// [EN] Ray parallel to axis slab: only hits if origin lies within [min, max].
			if ( fOrigin[i] < box.fMin[i] || fOrigin[i] > box.fMax[i] ) {
				return false;
			}
		} else {
			const float fInvD = 1.0f / fDir[i];
			float fT1 = ( box.fMin[i] - fOrigin[i] ) * fInvD;
			float fT2 = ( box.fMax[i] - fOrigin[i] ) * fInvD;
			if ( fT1 > fT2 ) {
				const float fTmp = fT1;
				fT1 = fT2;
				fT2 = fTmp;
			}
			if ( fT1 > fTMin ) {
				fTMin = fT1;
			}
			if ( fT2 < fTMax ) {
				fTMax = fT2;
			}
			if ( fTMin > fTMax ) {
				return false;
			}
		}
	}
	if ( pOutDistance != nullptr ) {
		*pOutDistance = fTMin;
	}
	return true;
}
