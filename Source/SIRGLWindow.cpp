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

#include <SIRGLWindow.h>
#include <SIRRuntimeHost.h>
#include <SIRViewportUI.h>
#include <Editor/Scene/SIREditorPlaySnapshot.h>
#include <Editor/Scene/SIREditorTransformHistory.h>
#include <World/Collision/SIRWorldCollision.h>

#include <stdio.h>

#if defined( SIR_RUNTIME_GL_WINDOW_AVAILABLE ) && defined( SIR_INPUT_X11_AVAILABLE ) && !defined( _WIN32 )
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef GLXContext ( *pfnGlXCreateContextAttribsARB_t )( Display *, GLXFBConfig, GLXContext, Bool, const int * );

typedef GLuint ( *pfnGlCreateShader_t )( GLenum );
typedef void ( *pfnGlShaderSource_t )( GLuint, GLsizei, const GLchar *const *, const GLint * );
typedef void ( *pfnGlCompileShader_t )( GLuint );
typedef void ( *pfnGlGetShaderiv_t )( GLuint, GLenum, GLint * );
typedef void ( *pfnGlGetShaderInfoLog_t )( GLuint, GLsizei, GLsizei *, GLchar * );
typedef void ( *pfnGlDeleteShader_t )( GLuint );
typedef GLuint ( *pfnGlCreateProgram_t )( void );
typedef void ( *pfnGlAttachShader_t )( GLuint, GLuint );
typedef void ( *pfnGlBindAttribLocation_t )( GLuint, GLuint, const GLchar * );
typedef void ( *pfnGlLinkProgram_t )( GLuint );
typedef void ( *pfnGlGetProgramiv_t )( GLuint, GLenum, GLint * );
typedef void ( *pfnGlGetProgramInfoLog_t )( GLuint, GLsizei, GLsizei *, GLchar * );
typedef void ( *pfnGlUseProgram_t )( GLuint );
typedef void ( *pfnGlDeleteProgram_t )( GLuint );
typedef GLint ( *pfnGlGetUniformLocation_t )( GLuint, const GLchar * );
typedef void ( *pfnGlUniformMatrix4fv_t )( GLint, GLsizei, GLboolean, const GLfloat * );
typedef void ( *pfnGlUniform3f_t )( GLint, GLfloat, GLfloat, GLfloat );
typedef void ( *pfnGlUniform1i_t )( GLint, GLint );
typedef void ( *pfnGlGenVertexArrays_t )( GLsizei, GLuint * );
typedef void ( *pfnGlBindVertexArray_t )( GLuint );
typedef void ( *pfnGlDeleteVertexArrays_t )( GLsizei, const GLuint * );
typedef void ( *pfnGlGenBuffers_t )( GLsizei, GLuint * );
typedef void ( *pfnGlBindBuffer_t )( GLenum, GLuint );
typedef void ( *pfnGlBufferData_t )( GLenum, ptrdiff_t, const void *, GLenum );
typedef void ( *pfnGlDeleteBuffers_t )( GLsizei, const GLuint * );
typedef void ( *pfnGlEnableVertexAttribArray_t )( GLuint );
typedef void ( *pfnGlVertexAttribPointer_t )( GLuint, GLint, GLenum, GLboolean, GLsizei, const void * );
typedef void ( *pfnGlActiveTexture_t )( GLenum );

typedef struct sirGLPipelineProcs_s
{
	pfnGlCreateShader_t glCreateShader;
	pfnGlShaderSource_t glShaderSource;
	pfnGlCompileShader_t glCompileShader;
	pfnGlGetShaderiv_t glGetShaderiv;
	pfnGlGetShaderInfoLog_t glGetShaderInfoLog;
	pfnGlDeleteShader_t glDeleteShader;
	pfnGlCreateProgram_t glCreateProgram;
	pfnGlAttachShader_t glAttachShader;
	pfnGlBindAttribLocation_t glBindAttribLocation;
	pfnGlLinkProgram_t glLinkProgram;
	pfnGlGetProgramiv_t glGetProgramiv;
	pfnGlGetProgramInfoLog_t glGetProgramInfoLog;
	pfnGlUseProgram_t glUseProgram;
	pfnGlDeleteProgram_t glDeleteProgram;
	pfnGlGetUniformLocation_t glGetUniformLocation;
	pfnGlUniformMatrix4fv_t glUniformMatrix4fv;
	pfnGlUniform3f_t glUniform3f;
	pfnGlUniform1i_t glUniform1i;
	pfnGlGenVertexArrays_t glGenVertexArrays;
	pfnGlBindVertexArray_t glBindVertexArray;
	pfnGlDeleteVertexArrays_t glDeleteVertexArrays;
	pfnGlGenBuffers_t glGenBuffers;
	pfnGlBindBuffer_t glBindBuffer;
	pfnGlBufferData_t glBufferData;
	pfnGlDeleteBuffers_t glDeleteBuffers;
	pfnGlEnableVertexAttribArray_t glEnableVertexAttribArray;
	pfnGlVertexAttribPointer_t glVertexAttribPointer;
	pfnGlActiveTexture_t glActiveTexture;
} sirGLPipelineProcs_t;

static constexpr GLenum SIR_GL_TEXTURE0 = 0x84C0;
static constexpr uint32_t SIR_GL_VERTEX_FLOATS = 11u;

static constexpr GLenum SIR_GL_ARRAY_BUFFER = 0x8892;
static constexpr GLenum SIR_GL_STATIC_DRAW = 0x88E4;
static constexpr GLenum SIR_GL_DYNAMIC_DRAW = 0x88E8;
static constexpr GLenum SIR_GL_FRAGMENT_SHADER = 0x8B30;
static constexpr GLenum SIR_GL_VERTEX_SHADER = 0x8B31;
static constexpr GLenum SIR_GL_COMPILE_STATUS = 0x8B81;
static constexpr GLenum SIR_GL_LINK_STATUS = 0x8B82;

static bool s_bGlxContextError = false;

static int sirGlxContextErrorHandler( Display *pDisplay, XErrorEvent *pEvent ) noexcept
{
	( void )pDisplay;
	( void )pEvent;
	s_bGlxContextError = true;
	return 0;
}

template <typename TProc> static bool sirLoadGLProc( const char *pszName, TProc *pOut ) noexcept
{
	void ( *pFn )( void ) = glXGetProcAddressARB( ( const GLubyte * )pszName );
	*pOut = reinterpret_cast<TProc>( pFn );
	return *pOut != nullptr;
}

// [ES] Carga dinamicamente los punteros de funciones OpenGL 2.1+ (shaders + VBOs); los VAOs de OpenGL 3.0+ son opcionales.
// [EN] Dynamically loads OpenGL 2.1+ function pointers (shaders + VBOs); OpenGL 3.0+ VAOs are optional.
static bool sirLoadPipelineProcs( sirGLPipelineProcs_t *pProcs ) noexcept
{
	*pProcs = {};
	const bool bCore21 =
	    sirLoadGLProc( "glCreateShader", &pProcs->glCreateShader ) &&
	    sirLoadGLProc( "glShaderSource", &pProcs->glShaderSource ) &&
	    sirLoadGLProc( "glCompileShader", &pProcs->glCompileShader ) &&
	    sirLoadGLProc( "glGetShaderiv", &pProcs->glGetShaderiv ) &&
	    sirLoadGLProc( "glGetShaderInfoLog", &pProcs->glGetShaderInfoLog ) &&
	    sirLoadGLProc( "glDeleteShader", &pProcs->glDeleteShader ) &&
	    sirLoadGLProc( "glCreateProgram", &pProcs->glCreateProgram ) &&
	    sirLoadGLProc( "glAttachShader", &pProcs->glAttachShader ) &&
	    sirLoadGLProc( "glBindAttribLocation", &pProcs->glBindAttribLocation ) &&
	    sirLoadGLProc( "glLinkProgram", &pProcs->glLinkProgram ) &&
	    sirLoadGLProc( "glGetProgramiv", &pProcs->glGetProgramiv ) &&
	    sirLoadGLProc( "glGetProgramInfoLog", &pProcs->glGetProgramInfoLog ) &&
	    sirLoadGLProc( "glUseProgram", &pProcs->glUseProgram ) &&
	    sirLoadGLProc( "glDeleteProgram", &pProcs->glDeleteProgram ) &&
	    sirLoadGLProc( "glGetUniformLocation", &pProcs->glGetUniformLocation ) &&
	    sirLoadGLProc( "glUniformMatrix4fv", &pProcs->glUniformMatrix4fv ) &&
	    sirLoadGLProc( "glUniform3f", &pProcs->glUniform3f ) &&
	    sirLoadGLProc( "glUniform1i", &pProcs->glUniform1i ) &&
	    sirLoadGLProc( "glGenBuffers", &pProcs->glGenBuffers ) &&
	    sirLoadGLProc( "glBindBuffer", &pProcs->glBindBuffer ) &&
	    sirLoadGLProc( "glBufferData", &pProcs->glBufferData ) &&
	    sirLoadGLProc( "glDeleteBuffers", &pProcs->glDeleteBuffers ) &&
	    sirLoadGLProc( "glEnableVertexAttribArray", &pProcs->glEnableVertexAttribArray ) &&
	    sirLoadGLProc( "glVertexAttribPointer", &pProcs->glVertexAttribPointer );
	// VAOs are optional (available on OpenGL 3.0+, not required on OpenGL 2.1).
	( void )sirLoadGLProc( "glGenVertexArrays", &pProcs->glGenVertexArrays );
	( void )sirLoadGLProc( "glBindVertexArray", &pProcs->glBindVertexArray );
	( void )sirLoadGLProc( "glDeleteVertexArrays", &pProcs->glDeleteVertexArrays );
	( void )sirLoadGLProc( "glActiveTexture", &pProcs->glActiveTexture );
	return bCore21;
}

static GLuint sirCompileShader( const sirGLPipelineProcs_t& gl, GLenum eType, const char *pszSource ) noexcept
{
	const GLuint hShader = gl.glCreateShader( eType );
	if ( hShader == 0 ) {
		return 0;
	}
	gl.glShaderSource( hShader, 1, &pszSource, nullptr );
	gl.glCompileShader( hShader );
	GLint nOk = 0;
	gl.glGetShaderiv( hShader, SIR_GL_COMPILE_STATUS, &nOk );
	if ( nOk == 0 ) {
		char szLog[512] = {};
		gl.glGetShaderInfoLog( hShader, sizeof( szLog ), nullptr, szLog );
		fprintf( stderr, "SIREngine: GLSL shader compile error: %s\n", szLog );
		gl.glDeleteShader( hShader );
		return 0;
	}
	return hShader;
}

// [ES] Compila y enlaza el programa GLSL 330 core (OpenGL 3.3+) o el fallback GLSL 120 (piso programable OpenGL 2.1).
// [EN] Compiles and links the GLSL 330 core program (OpenGL 3.3+) or the GLSL 120 fallback (OpenGL 2.1 programmable floor).
static GLuint sirCreateLitProgram( const sirGLPipelineProcs_t& gl, bool bUseGLSL330 ) noexcept
{
	static const char *s_pszVert330 =
	    "#version 330 core\n"
	    "layout(location = 0) in vec3 aPos;\n"
	    "layout(location = 1) in vec3 aNormal;\n"
	    "layout(location = 2) in vec3 aColor;\n"
	    "layout(location = 3) in vec2 aUV;\n"
	    "uniform mat4 uModel;\n"
	    "uniform mat4 uViewProj;\n"
	    "uniform vec3 uTint;\n"
	    "out vec3 vNormal;\n"
	    "out vec3 vColor;\n"
	    "out vec2 vUV;\n"
	    "void main() {\n"
	    "    vNormal = mat3(uModel) * aNormal;\n"
	    "    vColor = aColor * uTint;\n"
	    "    vUV = aUV;\n"
	    "    gl_Position = uViewProj * uModel * vec4(aPos, 1.0);\n"
	    "}\n";
	static const char *s_pszFrag330 =
	    "#version 330 core\n"
	    "in vec3 vNormal;\n"
	    "in vec3 vColor;\n"
	    "in vec2 vUV;\n"
	    "uniform int uUnlit;\n"
	    "uniform int uHasTexture;\n"
	    "uniform sampler2D uTexture;\n"
	    "out vec4 FragColor;\n"
	    "void main() {\n"
	    "    if (uUnlit != 0) {\n"
	    "        FragColor = vec4(vColor, 1.0);\n"
	    "        return;\n"
	    "    }\n"
	    "    vec3 baseColor = (uHasTexture != 0) ? (vColor * texture(uTexture, vUV).rgb) : vColor;\n"
	    "    vec3 N = normalize(vNormal);\n"
	    "    vec3 L = normalize(vec3(0.55, 0.85, 0.65));\n"
	    "    float diff = max(dot(N, L), 0.0);\n"
	    "    float hemi = 0.25 + 0.20 * (N.y * 0.5 + 0.5);\n"
	    "    vec3 lit = baseColor * (hemi + 0.78 * diff);\n"
	    "    FragColor = vec4(lit, 1.0);\n"
	    "}\n";
	// [ES] Piso programable OpenGL 2.1 / GLSL 1.20 (sin VAOs ni calificadores layout).
	// [EN] OpenGL 2.1 / GLSL 1.20 programmable-shader floor (no VAOs or layout qualifiers required).
	static const char *s_pszVert120 =
	    "#version 120\n"
	    "attribute vec3 aPos;\n"
	    "attribute vec3 aNormal;\n"
	    "attribute vec3 aColor;\n"
	    "attribute vec2 aUV;\n"
	    "uniform mat4 uModel;\n"
	    "uniform mat4 uViewProj;\n"
	    "uniform vec3 uTint;\n"
	    "varying vec3 vNormal;\n"
	    "varying vec3 vColor;\n"
	    "varying vec2 vUV;\n"
	    "void main() {\n"
	    "    vNormal = mat3(uModel) * aNormal;\n"
	    "    vColor = aColor * uTint;\n"
	    "    vUV = aUV;\n"
	    "    gl_Position = uViewProj * uModel * vec4(aPos, 1.0);\n"
	    "}\n";
	static const char *s_pszFrag120 =
	    "#version 120\n"
	    "varying vec3 vNormal;\n"
	    "varying vec3 vColor;\n"
	    "varying vec2 vUV;\n"
	    "uniform int uUnlit;\n"
	    "uniform int uHasTexture;\n"
	    "uniform sampler2D uTexture;\n"
	    "void main() {\n"
	    "    if (uUnlit != 0) {\n"
	    "        gl_FragColor = vec4(vColor, 1.0);\n"
	    "        return;\n"
	    "    }\n"
	    "    vec3 baseColor = (uHasTexture != 0) ? (vColor * texture2D(uTexture, vUV).rgb) : vColor;\n"
	    "    vec3 N = normalize(vNormal);\n"
	    "    vec3 L = normalize(vec3(0.55, 0.85, 0.65));\n"
	    "    float diff = max(dot(N, L), 0.0);\n"
	    "    float hemi = 0.25 + 0.20 * (N.y * 0.5 + 0.5);\n"
	    "    vec3 lit = baseColor * (hemi + 0.78 * diff);\n"
	    "    gl_FragColor = vec4(lit, 1.0);\n"
	    "}\n";

	const GLuint hVert = sirCompileShader( gl, SIR_GL_VERTEX_SHADER, bUseGLSL330 ? s_pszVert330 : s_pszVert120 );
	if ( hVert == 0 ) {
		return 0;
	}
	const GLuint hFrag = sirCompileShader( gl, SIR_GL_FRAGMENT_SHADER, bUseGLSL330 ? s_pszFrag330 : s_pszFrag120 );
	if ( hFrag == 0 ) {
		gl.glDeleteShader( hVert );
		return 0;
	}
	const GLuint hProgram = gl.glCreateProgram();
	gl.glAttachShader( hProgram, hVert );
	gl.glAttachShader( hProgram, hFrag );
	if ( !bUseGLSL330 ) {
		gl.glBindAttribLocation( hProgram, 0, "aPos" );
		gl.glBindAttribLocation( hProgram, 1, "aNormal" );
		gl.glBindAttribLocation( hProgram, 2, "aColor" );
		gl.glBindAttribLocation( hProgram, 3, "aUV" );
	}
	gl.glLinkProgram( hProgram );
	gl.glDeleteShader( hVert );
	gl.glDeleteShader( hFrag );

	GLint nLinked = 0;
	gl.glGetProgramiv( hProgram, SIR_GL_LINK_STATUS, &nLinked );
	if ( nLinked == 0 ) {
		char szLog[512] = {};
		gl.glGetProgramInfoLog( hProgram, sizeof( szLog ), nullptr, szLog );
		fprintf( stderr, "SIREngine: GLSL program link error: %s\n", szLog );
		gl.glDeleteProgram( hProgram );
		return 0;
	}
	return hProgram;
}

static void sirMat4Identity( float out[16] ) noexcept
{
	memset( out, 0, sizeof( float ) * 16 );
	out[0] = out[5] = out[10] = out[15] = 1.0f;
}

static void sirMat4Multiply( const float a[16], const float b[16], float out[16] ) noexcept
{
	float res[16] = {};
	for ( int col = 0; col < 4; ++col ) {
		for ( int row = 0; row < 4; ++row ) {
			res[col * 4 + row] = a[0 * 4 + row] * b[col * 4 + 0] + a[1 * 4 + row] * b[col * 4 + 1] +
			                     a[2 * 4 + row] * b[col * 4 + 2] + a[3 * 4 + row] * b[col * 4 + 3];
		}
	}
	memcpy( out, res, sizeof( res ) );
}

static void sirBuildOrbitViewProj( float fYaw, float fPitch, float fDistance, float fAspect, float out[16] ) noexcept
{
	const float fFov = 1.04719755f;
	const float fNear = 0.1f;
	const float fFar = 100.0f;
	const float fScale = 1.0f / tanf( fFov * 0.5f );

	float proj[16] = {};
	proj[0] = fScale / ( fAspect > 0.01f ? fAspect : 1.0f );
	proj[5] = fScale;
	proj[10] = -( fFar + fNear ) / ( fFar - fNear );
	proj[11] = -1.0f;
	proj[14] = -( 2.0f * fFar * fNear ) / ( fFar - fNear );

	float trans[16] = {};
	sirMat4Identity( trans );
	trans[14] = -fDistance;

	const float cx = cosf( fPitch );
	const float sx = sinf( fPitch );
	float rotX[16] = { 1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1 };

	const float cy = cosf( fYaw );
	const float sy = sinf( fYaw );
	float rotY[16] = { cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1 };

	float rot[16] = {};
	float view[16] = {};
	sirMat4Multiply( rotX, rotY, rot );
	sirMat4Multiply( trans, rot, view );
	sirMat4Multiply( proj, view, out );
}

// [ES] Desproyecta un pixel de pantalla (mouseX, mouseY) a un rayo 3D en espacio mundo usando la misma camara orbital.
// [EN] Unprojects a screen pixel (mouseX, mouseY) into a world-space 3D ray matching the orbit camera.
static void sirBuildOrbitPickRay( int iMouseX, int iMouseY, uint32_t nWidth, uint32_t nHeight, float fYaw, float fPitch,
                                  float fDistance, float fOutOrigin[3], float fOutDir[3] ) noexcept
{
	const float fFov = 1.04719755f;
	const float fScale = 1.0f / tanf( fFov * 0.5f );
	const float fW = nWidth > 0 ? ( float )nWidth : 1.0f;
	const float fH = nHeight > 0 ? ( float )nHeight : 1.0f;
	const float fAspect = fW / fH;
	const float fNdcX = ( 2.0f * ( ( float )iMouseX + 0.5f ) / fW ) - 1.0f;
	const float fNdcY = 1.0f - ( 2.0f * ( ( float )iMouseY + 0.5f ) / fH );

	const float cx = cosf( fPitch );
	const float sx = sinf( fPitch );
	const float cy = cosf( fYaw );
	const float sy = sinf( fYaw );

	// [ES] Origen del rayo: inversa de (trans * rotX * rotY) aplicada a (0,0,0) = R_y^T * R_x^T * (0,0,fDistance).
	// [EN] Ray origin: inverse of (trans * rotX * rotY) applied to (0,0,0) = R_y^T * R_x^T * (0,0,fDistance).
	const float fOrigY1 = sx * fDistance;
	const float fOrigZ1 = cx * fDistance;
	fOutOrigin[0] = -sy * fOrigZ1;
	fOutOrigin[1] = fOrigY1;
	fOutOrigin[2] = cy * fOrigZ1;

	// [ES] Direccion en espacio vista -> espacio mundo mediante R_y^T * R_x^T.
	// [EN] View-space ray direction -> world space via R_y^T * R_x^T.
	const float vx = fNdcX * fAspect / fScale;
	const float vy = fNdcY / fScale;
	const float vz = -1.0f;
	const float dx1 = vx;
	const float dy1 = cx * vy + sx * vz;
	const float dz1 = -sx * vy + cx * vz;
	const float wx = cy * dx1 - sy * dz1;
	const float wy = dy1;
	const float wz = sy * dx1 + cy * dz1;
	const float fLen = sqrtf( wx * wx + wy * wy + wz * wz );
	if ( fLen > 1e-6f ) {
		fOutDir[0] = wx / fLen;
		fOutDir[1] = wy / fLen;
		fOutDir[2] = wz / fLen;
	} else {
		fOutDir[0] = 0.0f;
		fOutDir[1] = 0.0f;
		fOutDir[2] = -1.0f;
	}
}

static void sirBuildModelMatrix( const float fPos[3], float fScale, float fRotY, float fRotX, float out[16] ) noexcept
{
	const float cy = cosf( fRotY );
	const float sy = sinf( fRotY );
	float rotY[16] = { cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1 };

	const float cx = cosf( fRotX );
	const float sx = sinf( fRotX );
	float rotX[16] = { 1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1 };

	float scaleM[16] = {};
	sirMat4Identity( scaleM );
	scaleM[0] = scaleM[5] = scaleM[10] = fScale;

	float transM[16] = {};
	sirMat4Identity( transM );
	transM[12] = fPos[0];
	transM[13] = fPos[1];
	transM[14] = fPos[2];

	float rs[16] = {};
	float r[16] = {};
	sirMat4Multiply( rotY, rotX, r );
	sirMat4Multiply( r, scaleM, rs );
	sirMat4Multiply( transM, rs, out );
}

static double sirMonotonicSeconds( void ) noexcept
{
	struct timespec ts = {};
	clock_gettime( CLOCK_MONOTONIC, &ts );
	return ( double )ts.tv_sec + ( double )ts.tv_nsec * 1e-9;
}

// [ES] Crea el mejor contexto GLX disponible con escalera de fallback 4.6 -> 4.5 -> 4.3 -> 3.3 Core -> contexto legacy 2.1.
// [EN] Creates the best available GLX context using a fallback ladder: 4.6 -> 4.5 -> 4.3 -> 3.3 Core -> legacy 2.1 context.
static GLXContext sirCreateBestGLContext( Display *pDisplay, GLXFBConfig chosenConfig, bool bForceGL21 ) noexcept
{
	pfnGlXCreateContextAttribsARB_t pfnCreateAttribs =
	    ( pfnGlXCreateContextAttribsARB_t )glXGetProcAddressARB( ( const GLubyte * )"glXCreateContextAttribsARB" );
	if ( !bForceGL21 && pfnCreateAttribs != nullptr ) {
		static constexpr int s_szVersions[][2] = { { 4, 6 }, { 4, 5 }, { 4, 3 }, { 3, 3 } };
		int ( *pOldHandler )( Display *, XErrorEvent * ) = XSetErrorHandler( &sirGlxContextErrorHandler );
		for ( size_t i = 0; i < sizeof( s_szVersions ) / sizeof( s_szVersions[0] ); ++i ) {
			const int szContextAttribs[] = {
			    0x2091 /* GLX_CONTEXT_MAJOR_VERSION_ARB */, s_szVersions[i][0],
			    0x2092 /* GLX_CONTEXT_MINOR_VERSION_ARB */, s_szVersions[i][1],
			    0x9126 /* GLX_CONTEXT_PROFILE_MASK_ARB */,  0x00000001 /* GLX_CONTEXT_CORE_PROFILE_BIT_ARB */,
			    None };
			s_bGlxContextError = false;
			GLXContext hContext = pfnCreateAttribs( pDisplay, chosenConfig, nullptr, True, szContextAttribs );
			XSync( pDisplay, False );
			if ( hContext != nullptr && !s_bGlxContextError ) {
				XSetErrorHandler( pOldHandler );
				return hContext;
			}
			if ( hContext != nullptr ) {
				glXDestroyContext( pDisplay, hContext );
			}
		}
		XSetErrorHandler( pOldHandler );
	}
	return glXCreateNewContext( pDisplay, chosenConfig, GLX_RGBA_TYPE, nullptr, True );
}

static int sirRunOpenGLViewportCore( const char *pszWindowPrefix, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                                     SIRApplication *pApplication, const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	Display *pDisplay = XOpenDisplay( nullptr );
	if ( pDisplay == nullptr ) {
		fputs( "SIREngine: cannot open X11 display for OpenGL window (no DISPLAY)\n", stderr );
		return 1;
	}

	const int iScreen = DefaultScreen( pDisplay );
	static const int szVisualAttribs[] = {
	    GLX_X_RENDERABLE, True, GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT, GLX_RENDER_TYPE, GLX_RGBA_BIT, GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR,
	    GLX_RED_SIZE,     8,    GLX_GREEN_SIZE,    8,              GLX_BLUE_SIZE,   8,            GLX_ALPHA_SIZE,    8,
	    GLX_DEPTH_SIZE,   24,   GLX_DOUBLEBUFFER,  True,           None };

	int nConfigs = 0;
	GLXFBConfig *pConfigs = glXChooseFBConfig( pDisplay, iScreen, szVisualAttribs, &nConfigs );
	if ( pConfigs == nullptr || nConfigs == 0 ) {
		fputs( "SIREngine: no suitable GLX framebuffer config found\n", stderr );
		XCloseDisplay( pDisplay );
		return 1;
	}
	GLXFBConfig chosenConfig = pConfigs[0];
	XFree( pConfigs );

	XVisualInfo *pVisual = glXGetVisualFromFBConfig( pDisplay, chosenConfig );
	if ( pVisual == nullptr ) {
		fputs( "SIREngine: cannot obtain X11 visual from GLX config\n", stderr );
		XCloseDisplay( pDisplay );
		return 1;
	}

	Window hRoot = RootWindow( pDisplay, pVisual->screen );
	Colormap hColormap = XCreateColormap( pDisplay, hRoot, pVisual->visual, AllocNone );
	XSetWindowAttributes swa = {};
	swa.colormap = hColormap;
	swa.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask |
	                 PointerMotionMask;

	uint32_t nWidth = 1280;
	uint32_t nHeight = 720;
	Window hWindow = XCreateWindow( pDisplay, hRoot, 0, 0, nWidth, nHeight, 0, pVisual->depth, InputOutput, pVisual->visual,
	                                CWColormap | CWEventMask, &swa );
	XFree( pVisual );
	if ( hWindow == 0 ) {
		XFreeColormap( pDisplay, hColormap );
		XCloseDisplay( pDisplay );
		return 1;
	}

	Atom wmDelete = XInternAtom( pDisplay, "WM_DELETE_WINDOW", False );
	XSetWMProtocols( pDisplay, hWindow, &wmDelete, 1 );
	XMapWindow( pDisplay, hWindow );

	const char *pszForce21 = getenv( "SIR_GL_FORCE_21" );
	const bool bForceGL21 = pszForce21 != nullptr && pszForce21[0] == '1';
	GLXContext hContext = sirCreateBestGLContext( pDisplay, chosenConfig, bForceGL21 );
	if ( hContext == nullptr || !glXMakeCurrent( pDisplay, hWindow, hContext ) ) {
		fputs( "SIREngine: cannot activate OpenGL context\n", stderr );
		if ( hContext != nullptr ) {
			glXDestroyContext( pDisplay, hContext );
		}
		XDestroyWindow( pDisplay, hWindow );
		XFreeColormap( pDisplay, hColormap );
		XCloseDisplay( pDisplay );
		return 1;
	}

	const GLubyte *pszRenderer = glGetString( GL_RENDERER );
	const GLubyte *pszVersion = glGetString( GL_VERSION );
	const char *pszRendererStr = pszRenderer != nullptr ? ( const char * )pszRenderer : "unknown";
	const char *pszVersionStr = pszVersion != nullptr ? ( const char * )pszVersion : "unknown";
	int nGlMajor = 2;
	int nGlMinor = 1;
	( void )sscanf( pszVersionStr, "%d.%d", &nGlMajor, &nGlMinor );
	sirGLPipelineProcs_t gl = {};
	const bool bHasPipeline = sirLoadPipelineProcs( &gl );
	const bool bSupportsVAO = gl.glGenVertexArrays != nullptr && gl.glBindVertexArray != nullptr && gl.glDeleteVertexArrays != nullptr;
	const bool bUseGLSL330 = !bForceGL21 && ( nGlMajor > 3 || ( nGlMajor == 3 && nGlMinor >= 3 ) ) && bSupportsVAO;
	const bool bUseVAO = bUseGLSL330 && bSupportsVAO;
	printf( "%s OpenGL viewport active: %s (%s | %s)\n", pszWindowPrefix, pszRendererStr, pszVersionStr,
	        bUseGLSL330 ? "GLSL 330 + VAO" : "GL 2.1 / GLSL 120" );
	puts( "Controls: Click = select | Drag/WASD/Arrows = orbit | Scroll/Q,E = zoom | Tab/N/P = cycle | I/J/K/L/U/O = move | Ctrl+Z/Y = undo/redo | F6 = play/stop | Ctrl+S/F5 = save | G = grid | Space = pause | R = reset | Esc = quit" );

	auto updateTitle = [&]( uint32_t iSelected, const char *pszStatus ) {
		char szTitle[256] = {};
		const char *pszTag = pszStatus != nullptr ? pszStatus : "";
		if ( nNodeCount > 0 && iSelected < nNodeCount && pNodes[iSelected].szName[0] != '\0' ) {
			const sirGLSceneNodeVisual_t& sel = pNodes[iSelected];
			snprintf( szTitle, sizeof( szTitle ), "%s%s | [%u/%u] %s (%.1f, %.1f, %.1f) - GL %s", pszTag, pszWindowPrefix,
			          iSelected + 1, nNodeCount, sel.szName, ( double )sel.fPos[0], ( double )sel.fPos[1], ( double )sel.fPos[2],
			          pszVersionStr );
		} else {
			snprintf( szTitle, sizeof( szTitle ), "%s%s - OpenGL %s", pszTag, pszWindowPrefix, pszVersionStr );
		}
		XStoreName( pDisplay, hWindow, szTitle );
	};
	updateTitle( 0, nullptr );

	// [ES] Cubo 3D iluminado: 36 vertices x 11 floats (pos xyz, normal xyz, color rgb, uv xy).
	// [EN] Lit 3D cube: 36 vertices x 11 floats (pos xyz, normal xyz, color rgb, uv xy).
	static const float s_szCubeVertices[] = {
	    // +Z
	    -0.5f, -0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 0, 0,  0.5f, -0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 1, 0,
	     0.5f,  0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 1, 1,  0.5f,  0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 1, 1,
	    -0.5f,  0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 0, 1, -0.5f, -0.5f,  0.5f,  0,  0,  1, 1, 1, 1, 0, 0,
	    // -Z
	    -0.5f, -0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 1, 0, -0.5f,  0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 1, 1,
	     0.5f,  0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 0, 1,  0.5f,  0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 0, 1,
	     0.5f, -0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 0, 0, -0.5f, -0.5f, -0.5f,  0,  0, -1, 1, 1, 1, 1, 0,
	    // -X
	    -0.5f,  0.5f,  0.5f, -1,  0,  0, 1, 1, 1, 1, 1, -0.5f,  0.5f, -0.5f, -1,  0,  0, 1, 1, 1, 0, 1,
	    -0.5f, -0.5f, -0.5f, -1,  0,  0, 1, 1, 1, 0, 0, -0.5f, -0.5f, -0.5f, -1,  0,  0, 1, 1, 1, 0, 0,
	    -0.5f, -0.5f,  0.5f, -1,  0,  0, 1, 1, 1, 1, 0, -0.5f,  0.5f,  0.5f, -1,  0,  0, 1, 1, 1, 1, 1,
	    // +X
	     0.5f,  0.5f,  0.5f,  1,  0,  0, 1, 1, 1, 0, 1,  0.5f, -0.5f, -0.5f,  1,  0,  0, 1, 1, 1, 1, 0,
	     0.5f,  0.5f, -0.5f,  1,  0,  0, 1, 1, 1, 1, 1,  0.5f, -0.5f, -0.5f,  1,  0,  0, 1, 1, 1, 1, 0,
	     0.5f,  0.5f,  0.5f,  1,  0,  0, 1, 1, 1, 0, 1,  0.5f, -0.5f,  0.5f,  1,  0,  0, 1, 1, 1, 0, 0,
	    // +Y
	    -0.5f,  0.5f, -0.5f,  0,  1,  0, 1, 1, 1, 0, 1, -0.5f,  0.5f,  0.5f,  0,  1,  0, 1, 1, 1, 0, 0,
	     0.5f,  0.5f,  0.5f,  0,  1,  0, 1, 1, 1, 1, 0,  0.5f,  0.5f,  0.5f,  0,  1,  0, 1, 1, 1, 1, 0,
	     0.5f,  0.5f, -0.5f,  0,  1,  0, 1, 1, 1, 1, 1, -0.5f,  0.5f, -0.5f,  0,  1,  0, 1, 1, 1, 0, 1,
	    // -Y
	    -0.5f, -0.5f, -0.5f,  0, -1,  0, 1, 1, 1, 0, 0,  0.5f, -0.5f, -0.5f,  0, -1,  0, 1, 1, 1, 1, 0,
	     0.5f, -0.5f,  0.5f,  0, -1,  0, 1, 1, 1, 1, 1,  0.5f, -0.5f,  0.5f,  0, -1,  0, 1, 1, 1, 1, 1,
	    -0.5f, -0.5f,  0.5f,  0, -1,  0, 1, 1, 1, 0, 1, -0.5f, -0.5f, -0.5f,  0, -1,  0, 1, 1, 1, 0, 0 };

	// Editor ground grid (-8..8 on X and Z) with colored X (red) and Z (blue) axes
	constexpr int N_GRID_HALF = 8;
	constexpr uint32_t N_GRID_LINES = ( uint32_t )( ( N_GRID_HALF * 2 + 1 ) * 2 );
	float szGridVertices[N_GRID_LINES * 2 * SIR_GL_VERTEX_FLOATS] = {};
	uint32_t nGridFloat = 0;
	auto pushGridVert = [&]( float x, float y, float z, float r, float g, float b ) {
		szGridVertices[nGridFloat++] = x;
		szGridVertices[nGridFloat++] = y;
		szGridVertices[nGridFloat++] = z;
		szGridVertices[nGridFloat++] = 0.0f;
		szGridVertices[nGridFloat++] = 1.0f;
		szGridVertices[nGridFloat++] = 0.0f;
		szGridVertices[nGridFloat++] = r;
		szGridVertices[nGridFloat++] = g;
		szGridVertices[nGridFloat++] = b;
		szGridVertices[nGridFloat++] = 0.0f;
		szGridVertices[nGridFloat++] = 0.0f;
	};
	for ( int i = -N_GRID_HALF; i <= N_GRID_HALF; ++i ) {
		const float f = ( float )i;
		const float rX = i == 0 ? 0.85f : 0.22f;
		const float gX = i == 0 ? 0.28f : 0.28f;
		const float bX = i == 0 ? 0.28f : 0.36f;
		pushGridVert( -( float )N_GRID_HALF, 0.0f, f, rX, gX, bX );
		pushGridVert( ( float )N_GRID_HALF, 0.0f, f, rX, gX, bX );

		const float rZ = i == 0 ? 0.28f : 0.22f;
		const float gZ = i == 0 ? 0.48f : 0.28f;
		const float bZ = i == 0 ? 0.90f : 0.36f;
		pushGridVert( f, 0.0f, -( float )N_GRID_HALF, rZ, gZ, bZ );
		pushGridVert( f, 0.0f, ( float )N_GRID_HALF, rZ, gZ, bZ );
	}

	GLuint hProgram = 0;
	GLuint hCubeVAO = 0, hCubeVBO = 0;
	GLuint hGridVAO = 0, hGridVBO = 0;
	GLuint hLinkVAO = 0, hLinkVBO = 0;
	GLuint hUIVAO = 0, hUIVBO = 0;
	float *pUIVerts = ( float * )malloc( ( size_t )SIR_UI_MAX_VERTICES * SIR_UI_VERTEX_FLOATS * sizeof( float ) );
	GLuint szSlotVAO[SIR_GL_MAX_NODE_MESH_SLOTS] = {};
	GLuint szSlotVBO[SIR_GL_MAX_NODE_MESH_SLOTS] = {};
	uint32_t szSlotVertCount[SIR_GL_MAX_NODE_MESH_SLOTS] = {};
	uint32_t nUploadedSlots = 0;
	GLuint hTexture = 0;
	GLint iUniformModel = -1, iUniformViewProj = -1, iUniformTint = -1, iUniformUnlit = -1;
	GLint iUniformHasTexture = -1, iUniformTexture = -1;
	const GLsizei nStride = ( GLsizei )( SIR_GL_VERTEX_FLOATS * sizeof( float ) );
	auto bindMeshAttribs = [&]( GLuint hVAO, GLuint hVBO ) {
		if ( bUseVAO && hVAO != 0 ) {
			gl.glBindVertexArray( hVAO );
		} else {
			gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, hVBO );
			gl.glEnableVertexAttribArray( 0 );
			gl.glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )0 );
			gl.glEnableVertexAttribArray( 1 );
			gl.glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 3 * sizeof( float ) ) );
			gl.glEnableVertexAttribArray( 2 );
			gl.glVertexAttribPointer( 2, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 6 * sizeof( float ) ) );
			gl.glEnableVertexAttribArray( 3 );
			gl.glVertexAttribPointer( 3, 2, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 9 * sizeof( float ) ) );
		}
	};
	const bool bHasCustomMesh = pCallbacks != nullptr && pCallbacks->pCustomMeshVertices != nullptr &&
	                            pCallbacks->nCustomMeshVertexCount >= 3;
	const float *pNodeMeshVerts = bHasCustomMesh ? pCallbacks->pCustomMeshVertices : s_szCubeVertices;
	const uint32_t nNodeMeshVertCount = bHasCustomMesh ? pCallbacks->nCustomMeshVertexCount : 36u;
	const size_t nNodeMeshBytes = ( size_t )nNodeMeshVertCount * SIR_GL_VERTEX_FLOATS * sizeof( float );
	if ( bHasPipeline ) {
		hProgram = sirCreateLitProgram( gl, bUseGLSL330 );
		if ( hProgram == 0 && bUseGLSL330 ) {
			hProgram = sirCreateLitProgram( gl, false );
		}
		if ( hProgram != 0 ) {
			iUniformModel = gl.glGetUniformLocation( hProgram, "uModel" );
			iUniformViewProj = gl.glGetUniformLocation( hProgram, "uViewProj" );
			iUniformTint = gl.glGetUniformLocation( hProgram, "uTint" );
			iUniformUnlit = gl.glGetUniformLocation( hProgram, "uUnlit" );
			iUniformHasTexture = gl.glGetUniformLocation( hProgram, "uHasTexture" );
			iUniformTexture = gl.glGetUniformLocation( hProgram, "uTexture" );

			auto setupMeshVAO = [&]( GLuint *pVAO, GLuint *pVBO, const float *pVerts, size_t nBytes, GLenum eUsage ) {
				gl.glGenBuffers( 1, pVBO );
				if ( bUseVAO ) {
					gl.glGenVertexArrays( 1, pVAO );
					gl.glBindVertexArray( *pVAO );
				}
				gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, *pVBO );
				gl.glBufferData( SIR_GL_ARRAY_BUFFER, ( ptrdiff_t )nBytes, pVerts, eUsage );
				if ( bUseVAO ) {
					gl.glEnableVertexAttribArray( 0 );
					gl.glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )0 );
					gl.glEnableVertexAttribArray( 1 );
					gl.glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 3 * sizeof( float ) ) );
					gl.glEnableVertexAttribArray( 2 );
					gl.glVertexAttribPointer( 2, 3, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 6 * sizeof( float ) ) );
					gl.glEnableVertexAttribArray( 3 );
					gl.glVertexAttribPointer( 3, 2, GL_FLOAT, GL_FALSE, nStride, ( const void * )( 9 * sizeof( float ) ) );
					gl.glBindVertexArray( 0 );
				} else {
					gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, 0 );
				}
			};
			setupMeshVAO( &hCubeVAO, &hCubeVBO, pNodeMeshVerts, nNodeMeshBytes, SIR_GL_STATIC_DRAW );
			setupMeshVAO( &hGridVAO, &hGridVBO, szGridVertices, sizeof( szGridVertices ), SIR_GL_STATIC_DRAW );
			setupMeshVAO( &hLinkVAO, &hLinkVBO, nullptr, 68 * 2 * SIR_GL_VERTEX_FLOATS * sizeof( float ), SIR_GL_DYNAMIC_DRAW );
			setupMeshVAO( &hUIVAO, &hUIVBO, nullptr, ( size_t )SIR_UI_MAX_VERTICES * SIR_UI_VERTEX_FLOATS * sizeof( float ),
			              SIR_GL_DYNAMIC_DRAW );

			// [ES] Sube a GPU los slots de mallas .obj por nodo (acotados a SIR_GL_MAX_NODE_MESH_SLOTS).
			// [EN] Uploads per-node .obj mesh slots to the GPU (bounded by SIR_GL_MAX_NODE_MESH_SLOTS).
			if ( pCallbacks != nullptr && pCallbacks->pNodeMeshSlots != nullptr && pCallbacks->nNodeMeshSlotCount > 0 ) {
				nUploadedSlots = pCallbacks->nNodeMeshSlotCount < SIR_GL_MAX_NODE_MESH_SLOTS ? pCallbacks->nNodeMeshSlotCount
				                                                                             : SIR_GL_MAX_NODE_MESH_SLOTS;
				for ( uint32_t iSlot = 0; iSlot < nUploadedSlots; ++iSlot ) {
					const sirGLMeshSlot_t& slot = pCallbacks->pNodeMeshSlots[iSlot];
					if ( slot.pVertices != nullptr && slot.nVertexCount >= 3u ) {
						const size_t nSlotBytes = ( size_t )slot.nVertexCount * SIR_GL_VERTEX_FLOATS * sizeof( float );
						setupMeshVAO( &szSlotVAO[iSlot], &szSlotVBO[iSlot], slot.pVertices, nSlotBytes, SIR_GL_STATIC_DRAW );
						szSlotVertCount[iSlot] = slot.nVertexCount;
					}
				}
			}

			// [ES] Carga opcional de textura 2D RGBA8 en GPU (compatible con OpenGL 2.1..4.6 sin extensiones).
			// [EN] Optional GPU upload of an RGBA8 2D texture (OpenGL 2.1..4.6 compatible, no extensions required).
			if ( pCallbacks != nullptr && pCallbacks->pTextureRGBA8 != nullptr && pCallbacks->nTextureWidth > 0 &&
			     pCallbacks->nTextureHeight > 0 ) {
				glGenTextures( 1, &hTexture );
				glBindTexture( GL_TEXTURE_2D, hTexture );
				glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT );
				glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT );
				glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, ( GLsizei )pCallbacks->nTextureWidth, ( GLsizei )pCallbacks->nTextureHeight,
				              0, GL_RGBA, GL_UNSIGNED_BYTE, pCallbacks->pTextureRGBA8 );
				glBindTexture( GL_TEXTURE_2D, 0 );
			}
		}
	}

	glEnable( GL_DEPTH_TEST );

	float fCamYaw = 0.55f;
	float fCamPitch = 0.42f;
	float fCamDist = nNodeCount > 1 ? 6.5f : 4.2f;
	bool bPaused = pApplication == nullptr;
	bool bShowGrid = true;
	bool bShowMovePanel = false;
	bool bDragging = false;
	bool bMovedWhileDragging = false;
	int iPressMouseX = 0;
	int iPressMouseY = 0;
	int iLastMouseX = 0;
	int iLastMouseY = 0;
	int32_t iHoverMouseX = -1;
	int32_t iHoverMouseY = -1;
	uint32_t iSelected = 0;
	float fSpin = 0.0f;
	float fSavedSpin = 0.0f;
	float fSaveFlashTimer = 0.0f;
	bool bSaveFlashOk = true;
	bool bKeyLeft = false;
	bool bKeyRight = false;
	bool bKeyUp = false;
	bool bKeyDown = false;
	bool bKeyJump = false;
	const bool bHasScriptFrame = pCallbacks != nullptr && pCallbacks->pfnOnFrame != nullptr;
	const bool bAllowPlayToggle = pCallbacks != nullptr && pCallbacks->bAllowPlayToggle;
	SIREditorTransformHistory transformHistory;
	SIREditorPlaySnapshot playSnapshot;
	auto isScriptInputActive = [&]( void ) noexcept -> bool {
		return bHasScriptFrame && ( !bAllowPlayToggle || playSnapshot.isPlaying() );
	};
	auto buildUIState = [&]( int32_t iMouseX, int32_t iMouseY ) noexcept -> sirViewportUIState_t {
		sirViewportUIState_t s = {};
		s.nWidth = nWidth;
		s.nHeight = nHeight;
		s.iMouseX = iMouseX;
		s.iMouseY = iMouseY;
		s.bAllowPlayToggle = bAllowPlayToggle;
		s.bIsPlaying = playSnapshot.isPlaying();
		s.bCanSave = pCallbacks != nullptr && pCallbacks->pfnOnSave != nullptr;
		s.bCanUndo = transformHistory.canUndo();
		s.bCanRedo = transformHistory.canRedo();
		s.bShowGrid = bShowGrid;
		s.bShowMovePanel = bShowMovePanel;
		s.bHasNodes = nNodeCount > 0u;
		return s;
	};
	auto triggerPlayStop = [&]( void ) {
		if ( !bAllowPlayToggle ) {
			return;
		}
		float szScratchPos[SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES][3] = {};
		const uint32_t nCap =
		    nNodeCount < SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES ? nNodeCount : SIR_EDITOR_PLAY_SNAPSHOT_MAX_NODES;
		if ( !playSnapshot.isPlaying() ) {
			for ( uint32_t iNode = 0u; iNode < nCap; ++iNode ) {
				memcpy( szScratchPos[iNode], pNodes[iNode].fPos, sizeof( szScratchPos[iNode] ) );
			}
			( void )playSnapshot.beginPlay( szScratchPos, nCap );
			fSavedSpin = fSpin;
			bPaused = false;
			updateTitle( iSelected, "[PLAYING] " );
			printf( "SIREditor: Play mode started (F6) - captured %u node(s)\n", nCap );
			fflush( stdout );
		} else {
			( void )playSnapshot.stopAndRestore( szScratchPos, nCap );
			for ( uint32_t iNode = 0u; iNode < nCap; ++iNode ) {
				memcpy( pNodes[iNode].fPos, szScratchPos[iNode], sizeof( szScratchPos[iNode] ) );
			}
			fSpin = fSavedSpin;
			bKeyLeft = bKeyRight = bKeyUp = bKeyDown = bKeyJump = false;
			bPaused = true;
			updateTitle( iSelected, "[STOPPED] " );
			printf( "SIREditor: Play mode stopped (F6) - restored %u node(s)\n", nCap );
			fflush( stdout );
		}
	};
	auto triggerSave = [&]( void ) {
		if ( pCallbacks == nullptr || pCallbacks->pfnOnSave == nullptr ) {
			return;
		}
		if ( playSnapshot.isPlaying() ) {
			updateTitle( iSelected, "[STOP PLAY TO SAVE] " );
		} else {
			const bool bSaved = pCallbacks->pfnOnSave( pNodes, nNodeCount, pCallbacks->pUser );
			fSaveFlashTimer = 0.35f;
			bSaveFlashOk = bSaved;
			updateTitle( iSelected, bSaved ? "[SAVED] " : "[SAVE FAILED] " );
		}
	};
	auto triggerUndo = [&]( void ) {
		if ( playSnapshot.isPlaying() ) {
			return;
		}
		sirEditorTransformEdit_t edit = {};
		if ( transformHistory.undo( &edit ) && edit.nNodeIndex < nNodeCount ) {
			memcpy( pNodes[edit.nNodeIndex].fPos, edit.fBefore, sizeof( edit.fBefore ) );
			iSelected = edit.nNodeIndex;
			updateTitle( iSelected, "[UNDO] " );
		}
	};
	auto triggerRedo = [&]( void ) {
		if ( playSnapshot.isPlaying() ) {
			return;
		}
		sirEditorTransformEdit_t edit = {};
		if ( transformHistory.redo( &edit ) && edit.nNodeIndex < nNodeCount ) {
			memcpy( pNodes[edit.nNodeIndex].fPos, edit.fAfter, sizeof( edit.fAfter ) );
			iSelected = edit.nNodeIndex;
			updateTitle( iSelected, "[REDO] " );
		}
	};
	auto moveSelectedNode = [&]( float fDx, float fDy, float fDz ) {
		if ( playSnapshot.isPlaying() || nNodeCount == 0u || iSelected >= nNodeCount ) {
			return;
		}
		float fBefore[3] = { pNodes[iSelected].fPos[0], pNodes[iSelected].fPos[1], pNodes[iSelected].fPos[2] };
		pNodes[iSelected].fPos[0] += fDx;
		pNodes[iSelected].fPos[1] += fDy;
		pNodes[iSelected].fPos[2] += fDz;
		transformHistory.push( iSelected, fBefore, pNodes[iSelected].fPos );
		updateTitle( iSelected, nullptr );
	};

	bool bRunning = true;
	const double dStart = sirMonotonicSeconds();
	double dPrev = dStart;
	while ( bRunning ) {
		while ( XPending( pDisplay ) > 0 ) {
			XEvent event = {};
			XNextEvent( pDisplay, &event );
			if ( event.type == ClientMessage && ( Atom )event.xclient.data.l[0] == wmDelete ) {
				bRunning = false;
			} else if ( event.type == ConfigureNotify ) {
				if ( event.xconfigure.width > 0 && event.xconfigure.height > 0 ) {
					nWidth = ( uint32_t )event.xconfigure.width;
					nHeight = ( uint32_t )event.xconfigure.height;
				}
			} else if ( event.type == ButtonPress ) {
				iHoverMouseX = event.xbutton.x;
				iHoverMouseY = event.xbutton.y;
				if ( event.xbutton.button == Button1 ) {
					// [ES] Comprueba primero si el clic cae sobre la barra de menu 2D o el panel de movimiento.
					// [EN] Checks first if the click falls on the 2D menu bar or expandable move panel.
					const sirViewportUIState_t uiState = buildUIState( event.xbutton.x, event.xbutton.y );
					if ( sirViewportUIIsPointOverMenu( uiState, event.xbutton.x, event.xbutton.y ) ) {
						sirViewportUIButton_t szButtons[SIR_UI_MAX_BUTTONS] = {};
						const uint32_t nBtnCount = sirViewportUIBuildLayout( uiState, szButtons, SIR_UI_MAX_BUTTONS );
						const sirViewportUIAction_t eAct =
						    sirViewportUIHitTest( szButtons, nBtnCount, event.xbutton.x, event.xbutton.y );
						switch ( eAct ) {
						case SIR_UI_ACTION_PLAY_STOP: triggerPlayStop(); break;
						case SIR_UI_ACTION_SAVE: triggerSave(); break;
						case SIR_UI_ACTION_UNDO: triggerUndo(); break;
						case SIR_UI_ACTION_REDO: triggerRedo(); break;
						case SIR_UI_ACTION_PREV_NODE:
							if ( nNodeCount > 0u ) {
								iSelected = ( iSelected + nNodeCount - 1u ) % nNodeCount;
								updateTitle( iSelected, nullptr );
							}
							break;
						case SIR_UI_ACTION_NEXT_NODE:
							if ( nNodeCount > 0u ) {
								iSelected = ( iSelected + 1u ) % nNodeCount;
								updateTitle( iSelected, nullptr );
							}
							break;
						case SIR_UI_ACTION_TOGGLE_GRID: bShowGrid = !bShowGrid; break;
						case SIR_UI_ACTION_TOGGLE_MOVE_PANEL: bShowMovePanel = !bShowMovePanel; break;
						case SIR_UI_ACTION_RESET_CAMERA:
							fCamYaw = 0.55f;
							fCamPitch = 0.42f;
							fCamDist = nNodeCount > 1u ? 6.5f : 4.2f;
							break;
						case SIR_UI_ACTION_QUIT: bRunning = false; break;
						case SIR_UI_ACTION_MOVE_NEG_X: moveSelectedNode( -0.25f, 0.0f, 0.0f ); break;
						case SIR_UI_ACTION_MOVE_POS_X: moveSelectedNode( 0.25f, 0.0f, 0.0f ); break;
						case SIR_UI_ACTION_MOVE_NEG_Y: moveSelectedNode( 0.0f, -0.25f, 0.0f ); break;
						case SIR_UI_ACTION_MOVE_POS_Y: moveSelectedNode( 0.0f, 0.25f, 0.0f ); break;
						case SIR_UI_ACTION_MOVE_NEG_Z: moveSelectedNode( 0.0f, 0.0f, -0.25f ); break;
						case SIR_UI_ACTION_MOVE_POS_Z: moveSelectedNode( 0.0f, 0.0f, 0.25f ); break;
						case SIR_UI_ACTION_ZOOM_IN: fCamDist = fCamDist > 1.8f ? fCamDist - 0.55f : 1.8f; break;
						case SIR_UI_ACTION_ZOOM_OUT: fCamDist = fCamDist < 24.0f ? fCamDist + 0.55f : 24.0f; break;
						default: break;
						}
						continue;
					}
				}
				if ( event.xbutton.button == Button1 || event.xbutton.button == Button3 ) {
					bDragging = true;
					bMovedWhileDragging = false;
					iPressMouseX = event.xbutton.x;
					iPressMouseY = event.xbutton.y;
					iLastMouseX = event.xbutton.x;
					iLastMouseY = event.xbutton.y;
				} else if ( event.xbutton.button == Button4 ) {
					fCamDist = fCamDist > 1.8f ? fCamDist - 0.55f : 1.8f;
				} else if ( event.xbutton.button == Button5 ) {
					fCamDist = fCamDist < 24.0f ? fCamDist + 0.55f : 24.0f;
				}
			} else if ( event.type == ButtonRelease ) {
				if ( event.xbutton.button == Button1 && bDragging && !bMovedWhileDragging && nNodeCount > 0 ) {
					// [ES] Clic izquierdo sin arrastre: ray-picking 3D contra el AABB de cada nodo para seleccionar el mas cercano.
					// [EN] Left-click without drag: 3D ray-picking against each node's AABB to select the closest hit.
					float fRayOrigin[3] = {};
					float fRayDir[3] = {};
					sirBuildOrbitPickRay( event.xbutton.x, event.xbutton.y, nWidth, nHeight, fCamYaw, fCamPitch, fCamDist, fRayOrigin,
					                      fRayDir );
					uint32_t iBestNode = UINT32_MAX;
					float fBestDist = 1e30f;
					for ( uint32_t iNode = 0; iNode < nNodeCount; ++iNode ) {
						const sirWorldAABB_t box = sirWorldMakeCubeAABB( pNodes[iNode].fPos, pNodes[iNode].fScale * 1.15f );
						float fDist = 0.0f;
						if ( sirWorldRayIntersectAABB( fRayOrigin, fRayDir, box, &fDist ) && fDist < fBestDist ) {
							fBestDist = fDist;
							iBestNode = iNode;
						}
					}
					if ( iBestNode != UINT32_MAX ) {
						iSelected = iBestNode;
						updateTitle( iSelected, nullptr );
					}
				}
				if ( event.xbutton.button == Button1 || event.xbutton.button == Button3 ) {
					bDragging = false;
				}
			} else if ( event.type == MotionNotify ) {
				iHoverMouseX = event.xmotion.x;
				iHoverMouseY = event.xmotion.y;
				if ( bDragging ) {
					const int nDx = event.xmotion.x - iLastMouseX;
					const int nDy = event.xmotion.y - iLastMouseY;
					if ( abs( event.xmotion.x - iPressMouseX ) + abs( event.xmotion.y - iPressMouseY ) > 4 ) {
						bMovedWhileDragging = true;
					}
					iLastMouseX = event.xmotion.x;
					iLastMouseY = event.xmotion.y;
					fCamYaw += ( float )nDx * 0.008f;
					fCamPitch += ( float )nDy * 0.008f;
					if ( fCamPitch > 1.40f ) {
						fCamPitch = 1.40f;
					} else if ( fCamPitch < -1.40f ) {
						fCamPitch = -1.40f;
					}
				}
			} else if ( event.type == KeyRelease ) {
				const KeySym key = XLookupKeysym( &event.xkey, 0 );
				if ( key == XK_Left || key == XK_a || key == XK_A ) {
					bKeyLeft = false;
				} else if ( key == XK_Right || key == XK_d || key == XK_D ) {
					bKeyRight = false;
				} else if ( key == XK_Up || key == XK_w || key == XK_W ) {
					bKeyUp = false;
				} else if ( key == XK_Down || key == XK_s || key == XK_S ) {
					bKeyDown = false;
				} else if ( key == XK_space ) {
					bKeyJump = false;
				}
			} else if ( event.type == KeyPress ) {
				const KeySym key = XLookupKeysym( &event.xkey, 0 );
				const bool bCtrl = ( event.xkey.state & ControlMask ) != 0;
				const bool bShift = ( event.xkey.state & ShiftMask ) != 0;
				if ( key == XK_Left || key == XK_a || key == XK_A ) {
					bKeyLeft = true;
				} else if ( key == XK_Right || key == XK_d || key == XK_D ) {
					bKeyRight = true;
				} else if ( key == XK_Up || key == XK_w || key == XK_W ) {
					bKeyUp = true;
				} else if ( key == XK_Down || key == XK_s || key == XK_S ) {
					bKeyDown = true;
				} else if ( key == XK_space ) {
					bKeyJump = true;
				}
				if ( key == XK_Escape ) {
					bRunning = false;
				} else if ( key == XK_F6 && bAllowPlayToggle ) {
					triggerPlayStop();
				} else if ( ( ( bCtrl && ( key == XK_s || key == XK_S ) ) || key == XK_F5 ) && pCallbacks != nullptr &&
				            pCallbacks->pfnOnSave != nullptr ) {
					triggerSave();
				} else if ( !playSnapshot.isPlaying() && bCtrl &&
				            ( key == XK_y || key == XK_Y || ( bShift && ( key == XK_z || key == XK_Z ) ) ) ) {
					triggerRedo();
				} else if ( !playSnapshot.isPlaying() && bCtrl && ( key == XK_z || key == XK_Z ) ) {
					triggerUndo();
				} else if ( !isScriptInputActive() && ( key == XK_a || key == XK_A || key == XK_Left ) ) {
					fCamYaw -= 0.14f;
				} else if ( !isScriptInputActive() && ( key == XK_d || key == XK_D || key == XK_Right ) ) {
					fCamYaw += 0.14f;
				} else if ( !isScriptInputActive() && ( key == XK_w || key == XK_W || key == XK_Up ) ) {
					fCamPitch = fCamPitch < 1.35f ? fCamPitch + 0.10f : 1.35f;
				} else if ( !isScriptInputActive() && ( key == XK_s || key == XK_S || key == XK_Down ) ) {
					fCamPitch = fCamPitch > -1.35f ? fCamPitch - 0.10f : -1.35f;
				} else if ( key == XK_q || key == XK_Q ) {
					fCamDist = fCamDist > 1.8f ? fCamDist - 0.45f : 1.8f;
				} else if ( key == XK_e || key == XK_E ) {
					fCamDist = fCamDist < 24.0f ? fCamDist + 0.45f : 24.0f;
				} else if ( !isScriptInputActive() && key == XK_space ) {
					bPaused = !bPaused;
				} else if ( key == XK_g || key == XK_G ) {
					bShowGrid = !bShowGrid;
				} else if ( ( key == XK_Tab || key == XK_n || key == XK_N ) && nNodeCount > 0 ) {
					iSelected = ( iSelected + 1 ) % nNodeCount;
					updateTitle( iSelected, nullptr );
				} else if ( ( key == XK_p || key == XK_P ) && nNodeCount > 0 ) {
					iSelected = ( iSelected + nNodeCount - 1 ) % nNodeCount;
					updateTitle( iSelected, nullptr );
				} else if ( !playSnapshot.isPlaying() && nNodeCount > 0 && iSelected < nNodeCount &&
				            ( key == XK_i || key == XK_I || key == XK_k || key == XK_K || key == XK_j || key == XK_J ||
				              key == XK_l || key == XK_L || key == XK_u || key == XK_U || key == XK_o || key == XK_O ) ) {
					const float fStep = 0.25f;
					float fBefore[3] = { pNodes[iSelected].fPos[0], pNodes[iSelected].fPos[1], pNodes[iSelected].fPos[2] };
					if ( key == XK_j || key == XK_J ) {
						pNodes[iSelected].fPos[0] -= fStep;
					} else if ( key == XK_l || key == XK_L ) {
						pNodes[iSelected].fPos[0] += fStep;
					} else if ( key == XK_i || key == XK_I ) {
						pNodes[iSelected].fPos[2] -= fStep;
					} else if ( key == XK_k || key == XK_K ) {
						pNodes[iSelected].fPos[2] += fStep;
					} else if ( key == XK_u || key == XK_U ) {
						pNodes[iSelected].fPos[1] += fStep;
					} else if ( key == XK_o || key == XK_O ) {
						pNodes[iSelected].fPos[1] -= fStep;
					}
					transformHistory.push( iSelected, fBefore, pNodes[iSelected].fPos );
					updateTitle( iSelected, nullptr );
				} else if ( key == XK_r || key == XK_R ) {
					fCamYaw = 0.55f;
					fCamPitch = 0.42f;
					fCamDist = nNodeCount > 1 ? 6.5f : 4.2f;
				}
			}
		}

		const double dNow = sirMonotonicSeconds();
		double dRawDelta = dNow - dPrev;
		dPrev = dNow;
		if ( dRawDelta < 0.0 ) {
			dRawDelta = 0.0;
		} else if ( dRawDelta > 0.1 ) {
			dRawDelta = 0.1;
		}
		const float fDelta = ( float )dRawDelta;
		if ( !bPaused ) {
			fSpin += fDelta * 0.75f;
			if ( isScriptInputActive() ) {
				const sirGLInputState_t inputState = { ( bKeyRight ? 1.0f : 0.0f ) - ( bKeyLeft ? 1.0f : 0.0f ),
				                                       ( bKeyDown ? 1.0f : 0.0f ) - ( bKeyUp ? 1.0f : 0.0f ), bKeyJump };
				pCallbacks->pfnOnFrame( dNow - dStart, fDelta, inputState, pNodes, nNodeCount, pCallbacks->pUser );
			}
		}
		if ( fSaveFlashTimer > 0.0f ) {
			fSaveFlashTimer = fSaveFlashTimer > fDelta ? fSaveFlashTimer - fDelta : 0.0f;
		}
		if ( pApplication != nullptr && !pApplication->tick( fDelta ) ) {
			break;
		}

		glViewport( 0, 0, ( GLsizei )nWidth, ( GLsizei )nHeight );
		const float fFlash = fSaveFlashTimer > 0.0f ? ( fSaveFlashTimer / 0.35f ) * 0.25f : 0.0f;
		glClearColor( 0.07f + ( bSaveFlashOk ? 0.0f : fFlash ), 0.10f + ( bSaveFlashOk ? fFlash : 0.0f ), 0.15f, 1.0f );
		glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );

		if ( hProgram != 0 && hCubeVBO != 0 ) {
			float szViewProj[16] = {};
			const float fAspect = nHeight != 0 ? ( float )nWidth / ( float )nHeight : 1.0f;
			sirBuildOrbitViewProj( fCamYaw, fCamPitch, fCamDist, fAspect, szViewProj );

			gl.glUseProgram( hProgram );
			gl.glUniformMatrix4fv( iUniformViewProj, 1, GL_FALSE, szViewProj );

			float szIdentity[16] = {};
			sirMat4Identity( szIdentity );
			gl.glUniformMatrix4fv( iUniformModel, 1, GL_FALSE, szIdentity );
			gl.glUniform3f( iUniformTint, 1.0f, 1.0f, 1.0f );
			gl.glUniform1i( iUniformUnlit, 1 );
			gl.glUniform1i( iUniformHasTexture, 0 );

			// 1. Draw 3D ground grid (unlit)
			if ( bShowGrid ) {
				bindMeshAttribs( hGridVAO, hGridVBO );
				glDrawArrays( GL_LINES, 0, ( GLsizei )( N_GRID_LINES * 2 ) );
			}

			// 2. Draw parent-child hierarchy connection lines + RGB XYZ gizmo on selected node
			float szLinks[68 * 2 * SIR_GL_VERTEX_FLOATS] = {};
			uint32_t nLinkVerts = 0;
			auto pushLine = [&]( float ax, float ay, float az, float bx, float by, float bz, float r, float g, float b ) {
				if ( nLinkVerts + 2 > 136 ) {
					return;
				}
				float *pDst = szLinks + ( size_t )nLinkVerts * SIR_GL_VERTEX_FLOATS;
				pDst[0] = ax; pDst[1] = ay; pDst[2] = az; pDst[3] = 0; pDst[4] = 1; pDst[5] = 0; pDst[6] = r; pDst[7] = g; pDst[8] = b; pDst[9] = 0; pDst[10] = 0;
				pDst[11] = bx; pDst[12] = by; pDst[13] = bz; pDst[14] = 0; pDst[15] = 1; pDst[16] = 0; pDst[17] = r; pDst[18] = g; pDst[19] = b; pDst[20] = 0; pDst[21] = 0;
				nLinkVerts += 2;
			};
			for ( uint32_t iNode = 0; iNode < nNodeCount; ++iNode ) {
				const uint32_t iParent = pNodes[iNode].nParentIndex;
				if ( iParent < nNodeCount && iParent != iNode ) {
					const bool bActiveLink = iNode == iSelected || iParent == iSelected;
					const float *pA = pNodes[iParent].fPos;
					const float *pB = pNodes[iNode].fPos;
					pushLine( pA[0], pA[1], pA[2], pB[0], pB[1], pB[2], bActiveLink ? 1.0f : 0.45f, bActiveLink ? 0.92f : 0.62f,
					          bActiveLink ? 0.35f : 0.78f );
				}
			}
			if ( nNodeCount > 0 && iSelected < nNodeCount ) {
				const float *pS = pNodes[iSelected].fPos;
				const float fAxis = pNodes[iSelected].fScale * 1.15f;
				pushLine( pS[0], pS[1], pS[2], pS[0] + fAxis, pS[1], pS[2], 1.0f, 0.25f, 0.25f ); // +X red
				pushLine( pS[0], pS[1], pS[2], pS[0], pS[1] + fAxis, pS[2], 0.25f, 1.0f, 0.35f ); // +Y green
				pushLine( pS[0], pS[1], pS[2], pS[0], pS[1], pS[2] + fAxis, 0.30f, 0.55f, 1.0f ); // +Z blue
			}
			if ( nLinkVerts > 0 && hLinkVBO != 0 ) {
				gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, hLinkVBO );
				gl.glBufferData( SIR_GL_ARRAY_BUFFER, ( ptrdiff_t )( ( size_t )nLinkVerts * SIR_GL_VERTEX_FLOATS * sizeof( float ) ),
				                 szLinks, SIR_GL_DYNAMIC_DRAW );
				bindMeshAttribs( hLinkVAO, hLinkVBO );
				glDrawArrays( GL_LINES, 0, ( GLsizei )nLinkVerts );
			}

			// 3. Draw lit 3D scene nodes (selected node highlighted, with optional per-node mesh and 2D texture)
			gl.glUniform1i( iUniformUnlit, 0 );
			if ( hTexture != 0 ) {
				if ( gl.glActiveTexture != nullptr ) {
					gl.glActiveTexture( SIR_GL_TEXTURE0 );
				}
				glBindTexture( GL_TEXTURE_2D, hTexture );
				gl.glUniform1i( iUniformTexture, 0 );
				gl.glUniform1i( iUniformHasTexture, 1 );
			} else {
				gl.glUniform1i( iUniformHasTexture, 0 );
			}
			uint32_t iBoundMeshIndex = UINT32_MAX;
			for ( uint32_t iNode = 0; iNode < nNodeCount; ++iNode ) {
				const sirGLSceneNodeVisual_t& node = pNodes[iNode];
				const bool bIsSelected = nNodeCount > 1 && iNode == iSelected;
				const float fScale = bIsSelected ? node.fScale * 1.18f : node.fScale;
				float szModel[16] = {};
				sirBuildModelMatrix( node.fPos, fScale, fSpin + ( float )iNode * 0.35f, fSpin * 0.4f, szModel );
				gl.glUniformMatrix4fv( iUniformModel, 1, GL_FALSE, szModel );
				if ( bIsSelected ) {
					gl.glUniform3f( iUniformTint, 1.0f, 0.94f, 0.45f );
				} else {
					gl.glUniform3f( iUniformTint, node.fColor[0], node.fColor[1], node.fColor[2] );
				}
				const bool bUseSlot =
				    node.nMeshIndex > 0u && node.nMeshIndex <= nUploadedSlots && szSlotVBO[node.nMeshIndex - 1u] != 0;
				const uint32_t iActiveMesh = bUseSlot ? node.nMeshIndex : 0u;
				if ( iActiveMesh != iBoundMeshIndex ) {
					if ( bUseSlot ) {
						bindMeshAttribs( szSlotVAO[node.nMeshIndex - 1u], szSlotVBO[node.nMeshIndex - 1u] );
					} else {
						bindMeshAttribs( hCubeVAO, hCubeVBO );
					}
					iBoundMeshIndex = iActiveMesh;
				}
				glDrawArrays( GL_TRIANGLES, 0,
				              ( GLsizei )( bUseSlot ? szSlotVertCount[node.nMeshIndex - 1u] : nNodeMeshVertCount ) );
			}
			if ( hTexture != 0 ) {
				glBindTexture( GL_TEXTURE_2D, 0 );
			}

			// [ES] 4. Dibuja el menu 2D clicable (barra superior + panel de movimiento) sin depth-test sobre OpenGL 2.1..4.6.
			// [EN] 4. Draws the clickable 2D menu overlay (top toolbar + move panel) with depth-test disabled on OpenGL 2.1..4.6.
			if ( pUIVerts != nullptr && hUIVBO != 0 ) {
				const sirViewportUIState_t uiState = buildUIState( iHoverMouseX, iHoverMouseY );
				sirViewportUIButton_t szButtons[SIR_UI_MAX_BUTTONS] = {};
				const uint32_t nBtnCount = sirViewportUIBuildLayout( uiState, szButtons, SIR_UI_MAX_BUTTONS );
				const uint32_t nUIVerts =
				    sirViewportUIBuildGeometry( uiState, szButtons, nBtnCount, pUIVerts, SIR_UI_MAX_VERTICES );
				if ( nUIVerts > 0u ) {
					glDisable( GL_DEPTH_TEST );
					gl.glUniformMatrix4fv( iUniformViewProj, 1, GL_FALSE, szIdentity );
					gl.glUniformMatrix4fv( iUniformModel, 1, GL_FALSE, szIdentity );
					gl.glUniform3f( iUniformTint, 1.0f, 1.0f, 1.0f );
					gl.glUniform1i( iUniformUnlit, 1 );
					gl.glUniform1i( iUniformHasTexture, 0 );
					gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, hUIVBO );
					gl.glBufferData( SIR_GL_ARRAY_BUFFER,
					                 ( ptrdiff_t )( ( size_t )nUIVerts * SIR_UI_VERTEX_FLOATS * sizeof( float ) ), pUIVerts,
					                 SIR_GL_DYNAMIC_DRAW );
					bindMeshAttribs( hUIVAO, hUIVBO );
					glDrawArrays( GL_TRIANGLES, 0, ( GLsizei )nUIVerts );
					glEnable( GL_DEPTH_TEST );
				}
			}
			if ( bUseVAO ) {
				gl.glBindVertexArray( 0 );
			} else {
				gl.glBindBuffer( SIR_GL_ARRAY_BUFFER, 0 );
			}
			gl.glUseProgram( 0 );
		}
		glXSwapBuffers( pDisplay, hWindow );
	}

	free( pUIVerts );
	if ( hTexture != 0 ) {
		glDeleteTextures( 1, &hTexture );
	}
	if ( bHasPipeline ) {
		if ( hUIVBO != 0 ) {
			gl.glDeleteBuffers( 1, &hUIVBO );
		}
		if ( hUIVAO != 0 ) {
			gl.glDeleteVertexArrays( 1, &hUIVAO );
		}
		for ( uint32_t iSlot = 0; iSlot < nUploadedSlots; ++iSlot ) {
			if ( szSlotVBO[iSlot] != 0 ) {
				gl.glDeleteBuffers( 1, &szSlotVBO[iSlot] );
			}
			if ( szSlotVAO[iSlot] != 0 ) {
				gl.glDeleteVertexArrays( 1, &szSlotVAO[iSlot] );
			}
		}
		if ( hLinkVBO != 0 ) {
			gl.glDeleteBuffers( 1, &hLinkVBO );
		}
		if ( hLinkVAO != 0 ) {
			gl.glDeleteVertexArrays( 1, &hLinkVAO );
		}
		if ( hGridVBO != 0 ) {
			gl.glDeleteBuffers( 1, &hGridVBO );
		}
		if ( hGridVAO != 0 ) {
			gl.glDeleteVertexArrays( 1, &hGridVAO );
		}
		if ( hCubeVBO != 0 ) {
			gl.glDeleteBuffers( 1, &hCubeVBO );
		}
		if ( hCubeVAO != 0 ) {
			gl.glDeleteVertexArrays( 1, &hCubeVAO );
		}
		if ( hProgram != 0 ) {
			gl.glDeleteProgram( hProgram );
		}
	}

	glXMakeCurrent( pDisplay, None, nullptr );
	glXDestroyContext( pDisplay, hContext );
	XDestroyWindow( pDisplay, hWindow );
	XFreeColormap( pDisplay, hColormap );
	XCloseDisplay( pDisplay );
	return 0;
}

int sirRunOpenGLWindow( SIRApplication& application, SIRRuntimeHost& runtime, const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	sirGLSceneNodeVisual_t defaultNode = { { 0.0f, 0.75f, 0.0f }, 1.15f, { 0.24f, 0.78f, 0.94f }, UINT32_MAX, "RootCube" };
	return sirRunOpenGLSceneWindow( application, runtime, "SIREngine " SIR_VERSION, &defaultNode, 1, pCallbacks );
}

int sirRunOpenGLSceneWindow( SIRApplication& application, SIRRuntimeHost& runtime, const char *pszTitle,
                             sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                             const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	if ( !runtime.registerInto( application ) || !application.initialize() ) {
		fputs( "SIREngine: cannot initialize integrated runtime\n", stderr );
		return 1;
	}
	const int nResult =
	    sirRunOpenGLViewportCore( pszTitle != nullptr ? pszTitle : "SIREngine " SIR_VERSION, pNodes, nNodeCount, &application, pCallbacks );
	application.shutdown();
	return nResult;
}

int sirRunOpenGLSceneViewport( const char *pszTitle, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                               const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	return sirRunOpenGLViewportCore( pszTitle != nullptr ? pszTitle : "SIREditor", pNodes, nNodeCount, nullptr, pCallbacks );
}
#else
int sirRunOpenGLWindow( SIRApplication& application, SIRRuntimeHost& runtime, const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	( void )application;
	( void )runtime;
	( void )pCallbacks;
	fputs( "SIREngine: OpenGL window backend unavailable on this build\n", stderr );
	return 1;
}

int sirRunOpenGLSceneWindow( SIRApplication& application, SIRRuntimeHost& runtime, const char *pszTitle,
                             sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                             const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	( void )application;
	( void )runtime;
	( void )pszTitle;
	( void )pNodes;
	( void )nNodeCount;
	( void )pCallbacks;
	fputs( "SIREngine: OpenGL window backend unavailable on this build\n", stderr );
	return 1;
}

int sirRunOpenGLSceneViewport( const char *pszTitle, sirGLSceneNodeVisual_t *pNodes, uint32_t nNodeCount,
                               const sirGLViewportCallbacks_t *pCallbacks ) noexcept
{
	( void )pszTitle;
	( void )pNodes;
	( void )nNodeCount;
	( void )pCallbacks;
	fputs( "SIREditor: OpenGL viewport unavailable on this build\n", stderr );
	return 1;
}
#endif
