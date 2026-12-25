/*
===========================================================================

HUMANHEAD: precomputed ("ppm") static model cache.

Not part of the Doom 3 GPL release. Written from the Mac binary of Prey 1.2;
the file name and local names are UNVERIFIED.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "tr_local.h"
#include "Model_local.h"

static const char PPM_MAGIC = '9';
static const char PPM_VERSION = 1;

/*
================
PPM_GetPrecomputedFilename

"models/foo.lwo" becomes "ppm/models/foo_lwo.ppm"
================
*/
void PPM_GetPrecomputedFilename( const char *fileName, idStr &ppmName ) {
	ppmName = va( "ppm/%s", fileName );
	idStr ext;
	ppmName.ExtractFileExtension( ext );
	ppmName.StripFileExtension();
	ppmName += "_";
	ppmName += ext;
	ppmName.SetFileExtension( "ppm" );
}

/*
================
PPM_WriteString
================
*/
void PPM_WriteString( idFile *f, const char *string ) {
	int length = strlen( string );
	f->Write( &length, sizeof( length ) );
	f->Write( string, length );
}

/*
================
PPM_GetString
================
*/
void PPM_GetString( idFile *f, idStr &string ) {
	int length;
	f->Read( &length, sizeof( length ) );
	char *buffer = (char *)_alloca( length + 1 );
	f->Read( buffer, length );
	buffer[length] = '\0';
	string = buffer;
}

/*
================
idRenderModelStatic::LoadPPM
================
*/
bool idRenderModelStatic::LoadPPM( const char *fileName ) {
	idStr ppmName;
	PPM_GetPrecomputedFilename( fileName, ppmName );

	ID_TIME_T ppmTime;
	fileSystem->ReadFile( ppmName, NULL, &ppmTime );
	if ( ppmTime == FILE_NOT_FOUND_TIMESTAMP ) {
		return false;
	}
	fileSystem->ReadFile( fileName, NULL, &timeStamp );
	if ( timeStamp != FILE_NOT_FOUND_TIMESTAMP && timeStamp > ppmTime ) {
		return false;
	}

	idFile *f = fileSystem->OpenFileRead( ppmName, true, NULL );
	if ( !f ) {
		return false;
	}

	InitEmpty( fileName );

	char magic;
	f->Read( &magic, 1 );
	if ( magic != PPM_MAGIC ) {
		common->Warning( "Unrecognized file type while reading ppm file: '%s'", ppmName.c_str() );
		fileSystem->CloseFile( f );
		return false;
	}

	char version;
	f->Read( &version, 1 );
	if ( version < PPM_VERSION ) {
		fileSystem->CloseFile( f );
		return false;
	}

	int numSurfaces;
	f->Read( &numSurfaces, sizeof( numSurfaces ) );
	for ( int i = 0; i < numSurfaces; i++ ) {
		idStr shaderName;
		PPM_GetString( f, shaderName );
		const idMaterial *shader = declManager->FindMaterial( shaderName, true );

		srfTriangles_t *tri = R_AllocStaticTriSurf();
		f->Read( &tri->generateNormals, sizeof( tri->generateNormals ) );

		f->Read( &tri->numIndexes, sizeof( tri->numIndexes ) );
		R_AllocStaticTriSurfIndexes( tri, tri->numIndexes );
		f->Read( tri->indexes, tri->numIndexes * sizeof( tri->indexes[0] ) );

		f->Read( &tri->numVerts, sizeof( tri->numVerts ) );
		R_AllocStaticTriSurfVerts( tri, tri->numVerts );
		f->Read( tri->verts, tri->numVerts * sizeof( tri->verts[0] ) );

		modelSurface_t surf;
		surf.shader = shader;
		surf.geometry = tri;
		AddSurface( surf );
	}

	fileSystem->CloseFile( f );
	timeStamp = ppmTime;
	return true;
}

/*
================
idRenderModelStatic::DeletePPM
================
*/
void idRenderModelStatic::DeletePPM( const char *fileName ) {
	idStr ppmName;
	PPM_GetPrecomputedFilename( fileName, ppmName );
	fileSystem->RemoveFile( ppmName );
}

/*
================
idRenderModelStatic::WritePPM
================
*/
bool idRenderModelStatic::WritePPM( const char *fileName ) {
	idStr ppmName;
	PPM_GetPrecomputedFilename( fileName, ppmName );

	idFile *f = fileSystem->OpenFileWrite( ppmName, "fs_savepath" );
	if ( !f ) {
		common->Warning( "unable to write to destination ppm file: '%s'", fileName );
		return false;
	}

	char magic = PPM_MAGIC;
	char version = PPM_VERSION;
	f->Write( &magic, 1 );
	f->Write( &version, 1 );

	int numSurfaces = surfaces.Num();
	f->Write( &numSurfaces, sizeof( numSurfaces ) );
	for ( int i = 0; i < surfaces.Num(); i++ ) {
		const modelSurface_t *surf = &surfaces[i];
		PPM_WriteString( f, surf->shader->GetName() );

		srfTriangles_t *tri = surf->geometry;
		f->Write( &tri->generateNormals, sizeof( tri->generateNormals ) );
		f->Write( &tri->numIndexes, sizeof( tri->numIndexes ) );
		f->Write( tri->indexes, tri->numIndexes * sizeof( tri->indexes[0] ) );
		f->Write( &tri->numVerts, sizeof( tri->numVerts ) );
		f->Write( tri->verts, tri->numVerts * sizeof( tri->verts[0] ) );
	}

	fileSystem->CloseFile( f );
	common->Printf( "Wrote precomputed model %s\n", ppmName.c_str() );
	return true;
}
