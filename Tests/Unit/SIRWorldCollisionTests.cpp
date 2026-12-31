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
#include <assert.h>
#include <math.h>
#include <stdio.h>

// [ES] Prueba solapamiento AABB, contencion de puntos, esferas, MTV de separacion y seguridad ante NaN/Inf.
// [EN] Tests AABB overlap, point containment, sphere overlap, separation MTV, and NaN/Inf safety.
int main( void )
{
	const float cA[3] = { 0.0f, 0.75f, 0.0f };
	const float cB[3] = { 0.8f, 0.75f, 0.0f };
	const float cFar[3] = { 5.0f, 0.75f, 0.0f };
	const sirWorldAABB_t boxA = sirWorldMakeCubeAABB( cA, 1.0f );
	const sirWorldAABB_t boxB = sirWorldMakeCubeAABB( cB, 1.0f );
	const sirWorldAABB_t boxFar = sirWorldMakeCubeAABB( cFar, 1.0f );

	// [ES] Solapamiento positivo y negativo / [EN] Positive and negative AABB overlap
	assert( sirWorldAABBOverlaps( boxA, boxB ) );
	assert( !sirWorldAABBOverlaps( boxA, boxFar ) );

	// [ES] Contencion de puntos / [EN] Point containment
	const float ptInside[3] = { 0.25f, 0.75f, -0.25f };
	const float ptOutside[3] = { 2.0f, 0.75f, 0.0f };
	assert( sirWorldAABBContainsPoint( boxA, ptInside ) );
	assert( !sirWorldAABBContainsPoint( boxA, ptOutside ) );

	// [ES] Vector minimo de separacion (MTV): boxA [-0.5..0.5], boxB [0.3..1.3] -> empujar A por -0.2 en X
	// [EN] Minimum translation vector (MTV): boxA [-0.5..0.5], boxB [0.3..1.3] -> push A by -0.2 along X
	float mtv[3] = {};
	assert( sirWorldAABBPenetration( boxA, boxB, mtv ) );
	assert( fabsf( mtv[0] - ( -0.2f ) ) < 0.001f );
	assert( fabsf( mtv[1] ) < 0.001f && fabsf( mtv[2] ) < 0.001f );
	assert( !sirWorldAABBPenetration( boxA, boxFar, mtv ) );

	// [ES] Solapamiento de esferas / [EN] Sphere overlap
	assert( sirWorldSphereOverlaps( cA, 0.5f, cB, 0.5f ) );
	assert( !sirWorldSphereOverlaps( cA, 0.5f, cFar, 0.5f ) );
	assert( !sirWorldSphereOverlaps( cA, -1.0f, cB, 0.5f ) );

	// [ES] Seguridad ante NaN e Inf / [EN] NaN and Inf safety
	const float fNan = nanf( "" );
	const sirWorldAABB_t boxBad = { { fNan, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f } };
	assert( !sirWorldAABBOverlaps( boxA, boxBad ) );
	assert( !sirWorldAABBContainsPoint( boxBad, ptInside ) );

	// [ES] Interseccion rayo-AABB (ray-picking 3D) / [EN] Ray-AABB intersection (3D ray-picking)
	const float rayOrig[3] = { 0.0f, 0.75f, 4.0f };
	const float rayDirHit[3] = { 0.0f, 0.0f, -1.0f };
	const float rayDirMiss[3] = { 0.0f, 1.0f, 0.0f };
	const float rayDirBehind[3] = { 0.0f, 0.0f, 1.0f };
	float fHitDist = 0.0f;
	assert( sirWorldRayIntersectAABB( rayOrig, rayDirHit, boxA, &fHitDist ) );
	assert( fabsf( fHitDist - 3.5f ) < 0.001f );
	assert( !sirWorldRayIntersectAABB( rayOrig, rayDirMiss, boxA, &fHitDist ) );
	assert( !sirWorldRayIntersectAABB( rayOrig, rayDirBehind, boxA, &fHitDist ) );
	assert( sirWorldRayIntersectAABB( cA, rayDirHit, boxA, &fHitDist ) && fHitDist == 0.0f );
	assert( !sirWorldRayIntersectAABB( rayOrig, rayDirHit, boxBad, &fHitDist ) );

	puts( "SIRWorldCollision AABB, sphere, and ray-picking tests passed" );
	return 0;
}
