// lwo_tris.cpp
//
// HUMANHEAD: turns triangle surfaces into a Lightwave 6 object. The level editor's "Export to LWO" uses it.

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "lwo_export.h"

void Tris_ToLWO( const char *outFile, idList<srfTriangles_t *> *tris, idList<const idMaterial *> *mats, bool center ) {
	int i, j, k;

	idFile *f = fileSystem->OpenExplicitFileWrite( outFile );
	if ( !f ) {
		return;
	}
	common->Printf( "Exporting selection to '%s'\n", outFile );

	// the middle of the selection becomes the origin
	idVec3 origin;
	origin.Zero();
	if ( center ) {
		idBounds bounds;
		bounds.Clear();
		for ( i = 0; i < tris->Num(); i++ ) {
			for ( j = 0; j < (*tris)[i]->numVerts; j++ ) {
				bounds.AddPoint( (*tris)[i]->verts[j].xyz );
			}
		}
		origin = bounds.GetCenter();
	}

	lwex_object *object = (lwex_object *)Mem_ClearedAlloc( sizeof( lwex_object ) );
	if ( !object ) {
		return;
	}

	idList<idStr *> names;
	for ( i = 0; i < mats->Num(); i++ ) {
		bool found = false;
		for ( j = 0; j < names.Num(); j++ ) {
			if ( idStr::Icmp( names[j]->c_str(), (*mats)[i]->GetName() ) == 0 ) {
				found = true;
			}
		}
		if ( !found ) {
			names.Append( new idStr( (*mats)[i]->GetName() ) );
		}
	}

	object->numNames = names.Num();
	object->names = (char (*)[LWEX_NAME_LENGTH])Mem_ClearedAlloc( names.Num() * LWEX_NAME_LENGTH );
	if ( !object->names ) {
		return;
	}
	for ( i = 0; i < names.Num(); i++ ) {
		if ( strlen( names[i]->c_str() ) < LWEX_NAME_LENGTH ) {
			strcpy( object->names[i], names[i]->c_str() );
		}
	}
	names.DeleteContents( true );
	common->Printf( "located %d unique materials\n", object->numNames );

	object->numLayers = 1;
	object->layers = (lwex_layer **)Mem_ClearedAlloc( object->numLayers * sizeof( lwex_layer * ) );
	if ( !object->layers ) {
		return;
	}

	int numVerts = 0;
	int numFaces = 0;
	for ( i = 0; i < tris->Num(); i++ ) {
		srfTriangles_t *tri = (*tris)[i];
		numVerts += tri->numIndexes;
		numFaces += tri->numIndexes / 3;
	}

	object->layers[object->currentLayer] = AllocLayer( 0, numVerts, numFaces, NULL, object );
	lwex_layer *layer = object->layers[object->currentLayer];
	if ( !layer ) {
		return;
	}

	for ( int i = 0; i < tris->Num(); i++ ) {
		srfTriangles_t *tri = (*tris)[i];
		int material = 0;
		if ( i < mats->Num() ) {
			material = object->FindMaterial( (*mats)[i]->GetName() );
		}
		for ( j = 0; j < tri->numIndexes / 3; j++ ) {
			lwex_face *face = &layer->faces[layer->numFaces];
			for ( k = 0; k < 3; k++ ) {
				const idDrawVert &v = tri->verts[tri->indexes[j * 3 + k]];
				// y is up
				float x = v.xyz.x - origin.x;
				float z = v.xyz.y - origin.y;
				float y = v.xyz.z - origin.z;
				idVec3 xyz( x, y, z );
				idVec2 st = v.st;
				st.y = 1.0f - st.y;
				int index = layer->FindVert( xyz, st );
				if ( index < 0 ) {
					index = layer->AddVert( xyz, st );
				}
				face->v[k] = index;
			}
			face->material = material;
			layer->numFaces++;
		}
	}
	common->Printf( "Exporting %d vertexes / %d faces", layer->numVerts, layer->numFaces );

	WriteObject( f, object );
	fileSystem->CloseFile( f );
	FreeObject( object );
}
