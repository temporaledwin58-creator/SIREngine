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

#include <Mesh/SIRSceneMeshBank.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

// [ES] Prueba parseo de '# sir_viewport_mesh = ...', resolucion de rutas relativas/absolutas y deduplicacion de slots .obj.
// [EN] Tests '# sir_viewport_mesh = ...' parsing, relative/absolute path resolution, and .obj slot deduplication.
int main( void )
{
	// [ES] 1. Parseo puro en memoria (con comillas, CRLF, nodo sin malla y secciones intermedias).
	// [EN] 1. Pure in-memory parsing (with quotes, CRLF, node without mesh, and non-node sections).
	static constexpr char szScene[] =
	    "[gd_scene format=3]\r\n"
	    "[node name=\"Player\" type=\"Node3D\"]\r\n"
	    "# sir_viewport_pos = Vector3(0.0, 0.7, 0.0)\r\n"
	    "# sir_viewport_mesh = \"player.obj\"\r\n"
	    "[node name=\"CrystalA\" type=\"Node3D\" parent=\".\"]\n"
	    "# sir_viewport_mesh = crystal.obj\n"
	    "[node name=\"PlainCube\" type=\"Node3D\" parent=\".\"]\n"
	    "# sir_viewport_pos = Vector3(2.0, 0.7, 0.0)\n"
	    "[node name=\"CrystalB\" type=\"Node3D\" parent=\".\"]\n"
	    "# sir_viewport_mesh = crystal.obj\n";

	sirSceneNodeMeshRef_t szRefs[8] = {};
	const uint32_t nMatched = sirSceneParseNodeMeshRefs( szScene, sizeof( szScene ) - 1u, szRefs, 8u );
	assert( nMatched == 3u );
	assert( strcmp( szRefs[0].szPath, "player.obj" ) == 0 );
	assert( strcmp( szRefs[1].szPath, "crystal.obj" ) == 0 );
	assert( szRefs[2].szPath[0] == '\0' );
	assert( strcmp( szRefs[3].szPath, "crystal.obj" ) == 0 );

	// [ES] 2. Resolucion de rutas relativas respecto al directorio del .tscn y preservacion de rutas absolutas.
	// [EN] 2. Relative path resolution against the .tscn directory and absolute path preservation.
	char szResolved[256] = {};
	assert( sirSceneResolveMeshPath( "/tmp/demo/level.tscn", "crystal.obj", szResolved, sizeof( szResolved ) ) );
	assert( strcmp( szResolved, "/tmp/demo/crystal.obj" ) == 0 );
	assert( sirSceneResolveMeshPath( "/tmp/demo/level.tscn", "/opt/models/rpg.obj", szResolved, sizeof( szResolved ) ) );
	assert( strcmp( szResolved, "/opt/models/rpg.obj" ) == 0 );

	// [ES] 3. Carga real en SIRSceneMeshBank con 2 .obj temporales: 3 nodos referenciando 2 archivos -> 2 slots deduplicados.
	// [EN] 3. Real load in SIRSceneMeshBank with 2 temporary .obj files: 3 nodes referencing 2 files -> 2 deduplicated slots.
	static constexpr char szTriObj[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
	const char *pszObjA = "/tmp/sir_meshbank_player.obj";
	const char *pszObjB = "/tmp/sir_meshbank_crystal.obj";
	FILE *pA = fopen( pszObjA, "wb" );
	FILE *pB = fopen( pszObjB, "wb" );
	assert( pA != nullptr && pB != nullptr );
	assert( fwrite( szTriObj, 1u, sizeof( szTriObj ) - 1u, pA ) == sizeof( szTriObj ) - 1u );
	assert( fwrite( szTriObj, 1u, sizeof( szTriObj ) - 1u, pB ) == sizeof( szTriObj ) - 1u );
	( void )fclose( pA );
	( void )fclose( pB );

	static constexpr char szDiskScene[] =
	    "[gd_scene format=3]\n"
	    "[node name=\"Player\" type=\"Node3D\"]\n"
	    "# sir_viewport_mesh = sir_meshbank_player.obj\n"
	    "[node name=\"CrystalA\" type=\"Node3D\" parent=\".\"]\n"
	    "# sir_viewport_mesh = sir_meshbank_crystal.obj\n"
	    "[node name=\"PlainCube\" type=\"Node3D\" parent=\".\"]\n"
	    "[node name=\"CrystalB\" type=\"Node3D\" parent=\".\"]\n"
	    "# sir_viewport_mesh = /tmp/sir_meshbank_crystal.obj\n";

	SIRSceneMeshBank bank;
	uint32_t szIndices[4] = {};
	const uint32_t nSlots = bank.loadFromScene( "/tmp/level.tscn", szDiskScene, sizeof( szDiskScene ) - 1u, szIndices, 4u );
	assert( nSlots == 2u );
	assert( bank.getSlotCount() == 2u );
	assert( szIndices[0] == 1u );
	assert( szIndices[1] == 2u );
	assert( szIndices[2] == 0u ); // [ES] Sin directiva -> malla por defecto / [EN] No directive -> default mesh
	assert( szIndices[3] == 2u ); // [ES] Deduplicado con CrystalA / [EN] Deduplicated with CrystalA
	assert( bank.getSlotVertices( 0u ) != nullptr && bank.getSlotVertexCount( 0u ) == 3u );
	assert( bank.getSlotVertices( 1u ) != nullptr && bank.getSlotVertexCount( 1u ) == 3u );
	assert( bank.getSlotVertices( 2u ) == nullptr && bank.getSlotVertexCount( 2u ) == 0u );

	( void )remove( pszObjA );
	( void )remove( pszObjB );

	puts( "SIRSceneMeshBank per-node OBJ mesh tests passed" );
	return 0;
}
