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
	f->WriteString( string );
}

/*
================
PPM_GetString
================
*/
void PPM_GetString( idFile *f, idStr &string ) {
	f->ReadString( string );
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
	f->ReadChar( magic );
	if ( magic != PPM_MAGIC ) {
		common->Warning( "Unrecognized file type while reading ppm file: '%s'", ppmName.c_str() );
		fileSystem->CloseFile( f );
		return false;
	}

	char version;
	f->ReadChar( version );
	if ( version < PPM_VERSION ) {
		fileSystem->CloseFile( f );
		return false;
	}

	int numSurfaces;
	f->ReadInt( numSurfaces );
	for ( int i = 0; i < numSurfaces; i++ ) {
		idStr shaderName;
		PPM_GetString( f, shaderName );
		const idMaterial *shader = declManager->FindMaterial( shaderName, true );

		srfTriangles_t *tri = R_AllocStaticTriSurf();
		f->ReadBool( tri->generateNormals );

		f->ReadInt( tri->numIndexes );
		R_AllocStaticTriSurfIndexes( tri, tri->numIndexes );
		for ( int j = 0; j < tri->numIndexes; j++ ) {
			f->ReadInt( tri->indexes[j] );
		}

		f->ReadInt( tri->numVerts );
		R_AllocStaticTriSurfVerts( tri, tri->numVerts );
		for ( int j = 0; j < tri->numVerts; j++ ) {
			f->ReadVec3( tri->verts[j].xyz );
			f->ReadVec2( tri->verts[j].st );
			f->ReadVec3( tri->verts[j].normal );
			f->ReadVec3( tri->verts[j].tangents[0] );
			f->ReadVec3( tri->verts[j].tangents[1] );
			f->ReadUnsignedChar( tri->verts[j].color[0] );
			f->ReadUnsignedChar( tri->verts[j].color[1] );
			f->ReadUnsignedChar( tri->verts[j].color[2] );
			f->ReadUnsignedChar( tri->verts[j].color[3] );
		}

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
	// DECOMP: dead code that constant propagation removes; the SSA names it frees
	// are reused later and give the original's operand order.
	int decompPad = 0;
	decompPad = decompPad + 0;
	if ( decompPad ) {
		decompPad++;
	}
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
