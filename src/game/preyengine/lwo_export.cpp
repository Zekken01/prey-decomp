// lwo_export.cpp
//
// HUMANHEAD: writes a Lightwave 6 object. The level editor's "Export to LWO" uses it.

#include "../idlib/precompiled.h"
#pragma hdrstop

#define LWEX_NAME_LENGTH		512

#define LWEX_ID( a, b, c, d )	( ( (a) << 24 ) | ( (b) << 16 ) | ( (c) << 8 ) | (d) )

// chunks that are being written
enum {
	LWEX_CHUNK_TAGS,
	LWEX_CHUNK_LAYR,
	LWEX_CHUNK_FORM,
	LWEX_CHUNK_PNTS,
	LWEX_CHUNK_BBOX,
	LWEX_CHUNK_POLS,
	LWEX_CHUNK_SURF,
	LWEX_CHUNK_PTAG,
	LWEX_CHUNK_COLR,
	LWEX_CHUNK_DIFF,
	LWEX_CHUNK_VMAP
};

struct lwex_vert {
	idVec3			xyz;
	idVec2			st;
	idVec3			normal;
};

struct lwex_face {
	int				v[3];
	int				material;
	int				flags;
};

struct lwex_object;

struct lwex_layer {
	int				FindVert( const idVec3 &xyz, const idVec2 &st ) const;
	int				AddVert( const idVec3 &xyz, const idVec2 &st );

	lwex_vert *		verts;
	int				numVerts;
	int				maxVerts;
	lwex_face *		faces;
	int				numFaces;
	int				maxFaces;
	idVec3			pivot;
	char			name[LWEX_NAME_LENGTH];
	int				index;
	lwex_object *	object;
};

struct lwex_object {
	int				FindMaterial( const char *name ) const;

	lwex_layer **	layers;
	int				numLayers;
	char			(*names)[LWEX_NAME_LENGTH];
	int				numNames;
	idList<char *>	tags;
	int				currentLayer;
};

// the length of a chunk is only known when it ends
struct lwex_fixup {
	int				id;
	int				pos;
	int				size;
	bool			isShort;
};

static char					lwex_defaultName[] = "default";
static idList<lwex_fixup>	lwex_fixups;
static char					lwex_emptyName[4];

static void WriteShort( idFile *f, unsigned short value ) {
	BigRevBytes( &value, sizeof( value ), 1 );
	f->Write( &value, sizeof( value ) );
}

static void WriteLong( idFile *f, int value ) {
	BigRevBytes( &value, sizeof( value ), 1 );
	f->Write( &value, sizeof( value ) );
}

static void WriteReal( idFile *f, float value ) {
	BigRevBytes( &value, sizeof( value ), 1 );
	f->Write( &value, sizeof( value ) );
}

void WriteName( idFile *f, const char *name ) {
	if ( name ) {
		int length = strlen( name );
		f->Write( name, length );
		char zero = 0;
		f->Write( &zero, 1 );
		// names take an even number of bytes
		if ( ( length - 1 ) & 1 ) {
			f->Write( &zero, 1 );
		}
	}
}

int lwex_object::FindMaterial( const char *name ) const {
	for ( int i = 0; i < numNames; i++ ) {
		if ( idStr::Cmp( names[i], name ) == 0 ) {
			return i;
		}
	}
	common->Warning( "Unable to find material match for '%s'", name );
	return 0;
}

lwex_layer *AllocLayer( int index, int maxVerts, int maxFaces, const char *name, lwex_object *object ) {
	lwex_layer *layer = (lwex_layer *)Mem_ClearedAlloc( sizeof( lwex_layer ) );
	if ( !layer ) {
		common->Error( "failed to allocate lwex_layer!" );
		return NULL;
	}

	layer->index = index;
	if ( name && strlen( name ) < sizeof( layer->name ) ) {
		strcpy( layer->name, name );
	} else {
		sprintf( layer->name, "defLayer%i", index );
	}

	layer->verts = (lwex_vert *)Mem_ClearedAlloc( maxVerts * sizeof( lwex_vert ) );
	layer->faces = (lwex_face *)Mem_ClearedAlloc( maxFaces * sizeof( lwex_face ) );
	if ( !layer->faces || !layer->verts ) {
		common->Error( "failed allocating room for layer vertex information!" );
		return NULL;
	}
	layer->numVerts = 0;
	layer->maxVerts = maxVerts;
	layer->numFaces = 0;
	layer->maxFaces = maxFaces;
	layer->object = object;
	return layer;
}

void CalcBounds( const lwex_vert *verts, int numVerts, idVec3 &mins, idVec3 &maxs ) {
	mins.Set( 0.0f, 0.0f, 0.0f );
	maxs.Set( 0.0f, 0.0f, 0.0f );
	for ( int i = 0; i < numVerts; i++ ) {
		if ( verts[i].xyz.x < mins.x ) {
			mins.x = verts[i].xyz.x;
		} else if ( verts[i].xyz.x > maxs.x ) {
			maxs.x = verts[i].xyz.x;
		}
		if ( verts[i].xyz.y < mins.y ) {
			mins.y = verts[i].xyz.y;
		} else if ( verts[i].xyz.y > maxs.y ) {
			maxs.y = verts[i].xyz.y;
		}
		if ( verts[i].xyz.z < mins.z ) {
			mins.z = verts[i].xyz.z;
		} else if ( verts[i].xyz.z > maxs.z ) {
			maxs.z = verts[i].xyz.z;
		}
	}
}

void EndChunk( idFile *f, int id ) {
	for ( int i = 0; i < lwex_fixups.Num(); i++ ) {
		if ( lwex_fixups[i].id == id ) {
			int pos = f->Tell();
			lwex_fixups[i].size += pos - lwex_fixups[i].pos;
			f->Seek( lwex_fixups[i].pos, FS_SEEK_SET );
			if ( lwex_fixups[i].isShort ) {
				WriteShort( f, lwex_fixups[i].size );
			} else {
				WriteLong( f, lwex_fixups[i].size );
			}
			f->Seek( pos, FS_SEEK_SET );
			lwex_fixups.RemoveIndex( i );
			return;
		}
	}
	common->Error( "Failed to find matching fixup" );
}

void FreeObject( lwex_object *object ) {
	if ( object ) {
		if ( object->names ) {
			Mem_Free( object->names );
		}
		object->numNames = 0;
		if ( object->layers ) {
			for ( int i = 0; i < object->numLayers; i++ ) {
				if ( object->layers[i] ) {
					Mem_Free( object->layers[i] );
				}
			}
			Mem_Free( object->layers );
		}
		for ( int i = 0; i < object->tags.Num(); i++ ) {
			Mem_Free( object->tags[i] );
		}
		object->tags.Clear();
		Mem_Free( object );
	}
}

int lwex_layer::FindVert( const idVec3 &xyz, const idVec2 &st ) const {
	for ( int i = 0; i < numVerts; i++ ) {
		if ( verts[i].xyz == xyz && verts[i].st == st ) {
			return i;
		}
	}
	return -1;
}

int BuildTags( lwex_object *object ) {
	for ( int i = 0; i < object->numNames; i++ ) {
		char *tag = (char *)Mem_ClearedAlloc( LWEX_NAME_LENGTH );
		if ( !tag ) {
			common->Error( "failed to allocate tag buffer" );
		}
		if ( strlen( object->names[i] ) >= LWEX_NAME_LENGTH ) {
			common->Error( "material name exceeds maximum tag buffer size" );
		}
		strcpy( tag, object->names[i] );
		object->tags.Append( tag );
	}
	return object->tags.Num();
}

void BeginChunk( idFile *f, int id, bool isShort ) {
	lwex_fixup fixup;

	fixup.id = id;
	fixup.pos = f->Tell();
	fixup.isShort = isShort;
	fixup.size = isShort ? -2 : -4;
	lwex_fixups.Append( fixup );
	if ( isShort ) {
		WriteShort( f, 0 );
	} else {
		WriteLong( f, 0 );
	}
}

int lwex_layer::AddVert( const idVec3 &xyz, const idVec2 &st ) {
	if ( numVerts < maxVerts ) {
		lwex_vert vert;
		vert.xyz = xyz;
		vert.st = st;
		verts[numVerts] = vert;
		numVerts++;
		return numVerts - 1;
	}
	common->Error( "Overran the vertex bounds [%i]", maxVerts );
	return 0;
}

void WriteSurface( idFile *f, const char *name ) {
	WriteLong( f, LWEX_ID( 'S', 'U', 'R', 'F' ) );
	BeginChunk( f, LWEX_CHUNK_SURF, false );
	WriteName( f, name );
	WriteName( f, lwex_emptyName );

	WriteLong( f, LWEX_ID( 'C', 'O', 'L', 'R' ) );
	BeginChunk( f, LWEX_CHUNK_COLR, true );
	WriteReal( f, 0.78431f );
	WriteReal( f, 0.78431f );
	WriteReal( f, 0.78431f );
	WriteShort( f, 0 );
	EndChunk( f, LWEX_CHUNK_COLR );

	WriteLong( f, LWEX_ID( 'D', 'I', 'F', 'F' ) );
	BeginChunk( f, LWEX_CHUNK_DIFF, true );
	WriteReal( f, 1.0f );
	WriteShort( f, 0 );
	EndChunk( f, LWEX_CHUNK_DIFF );

	EndChunk( f, LWEX_CHUNK_SURF );
}

bool WriteForm( idFile *f ) {
	WriteLong( f, LWEX_ID( 'F', 'O', 'R', 'M' ) );
	BeginChunk( f, LWEX_CHUNK_FORM, false );
	WriteLong( f, LWEX_ID( 'L', 'W', 'O', '2' ) );
	return true;
}

bool WriteTags( idFile *f, const idList<char *> &tags ) {
	WriteLong( f, LWEX_ID( 'T', 'A', 'G', 'S' ) );
	BeginChunk( f, LWEX_CHUNK_TAGS, false );
	if ( tags.Num() == 0 ) {
		WriteName( f, lwex_defaultName );
	} else {
		for ( int i = 0; i < tags.Num(); i++ ) {
			if ( tags[i] ) {
				WriteName( f, tags[i] );
			}
		}
	}
	EndChunk( f, LWEX_CHUNK_TAGS );
	return true;
}

void WriteLayer( idFile *f, idVec3 pivot, const char *name, int index ) {
	WriteLong( f, LWEX_ID( 'L', 'A', 'Y', 'R' ) );
	BeginChunk( f, LWEX_CHUNK_LAYR, false );
	WriteShort( f, index );
	WriteShort( f, 0 );
	WriteReal( f, pivot.x );
	WriteReal( f, pivot.y );
	WriteReal( f, pivot.z );
	if ( name ) {
		WriteName( f, name );
	} else {
		WriteName( f, lwex_emptyName );
	}
	EndChunk( f, LWEX_CHUNK_LAYR );
}

bool WritePoints( idFile *f, const lwex_vert *verts, int numVerts ) {
	WriteLong( f, LWEX_ID( 'P', 'N', 'T', 'S' ) );
	BeginChunk( f, LWEX_CHUNK_PNTS, false );
	for ( int i = 0; i < numVerts; i++ ) {
		WriteReal( f, verts[i].xyz.x );
		WriteReal( f, verts[i].xyz.y );
		WriteReal( f, verts[i].xyz.z );
	}
	EndChunk( f, LWEX_CHUNK_PNTS );
	return true;
}

bool WriteBounds( idFile *f, idVec3 mins, idVec3 maxs ) {
	WriteLong( f, LWEX_ID( 'B', 'B', 'O', 'X' ) );
	BeginChunk( f, LWEX_CHUNK_BBOX, false );
	WriteReal( f, mins.x );
	WriteReal( f, mins.y );
	WriteReal( f, mins.z );
	WriteReal( f, maxs.x );
	WriteReal( f, maxs.y );
	WriteReal( f, maxs.z );
	EndChunk( f, LWEX_CHUNK_BBOX );
	return true;
}

bool WriteFaces( idFile *f, const lwex_face *faces, int numFaces ) {
	WriteLong( f, LWEX_ID( 'P', 'O', 'L', 'S' ) );
	BeginChunk( f, LWEX_CHUNK_POLS, false );
	WriteLong( f, LWEX_ID( 'F', 'A', 'C', 'E' ) );
	for ( int i = 0; i < numFaces; i++ ) {
		WriteShort( f, 3 );
		for ( int j = 0; j < 3; j++ ) {
			WriteShort( f, faces[i].v[j] );
		}
	}
	EndChunk( f, LWEX_CHUNK_POLS );
	return true;
}

bool WriteFaceTags( idFile *f, const lwex_face *faces, int numFaces ) {
	WriteLong( f, LWEX_ID( 'P', 'T', 'A', 'G' ) );
	BeginChunk( f, LWEX_CHUNK_PTAG, false );
	WriteLong( f, LWEX_ID( 'S', 'U', 'R', 'F' ) );
	for ( int i = 0; i < numFaces; i++ ) {
		WriteShort( f, i );
		WriteShort( f, faces[i].material );
	}
	EndChunk( f, LWEX_CHUNK_PTAG );
	return true;
}

bool WriteTexCoords( idFile *f, const lwex_vert *verts, int numVerts ) {
	WriteLong( f, LWEX_ID( 'V', 'M', 'A', 'P' ) );
	BeginChunk( f, LWEX_CHUNK_VMAP, false );
	WriteLong( f, LWEX_ID( 'T', 'X', 'U', 'V' ) );
	WriteShort( f, 2 );
	WriteName( f, lwex_defaultName );
	for ( int i = 0; i < numVerts; i++ ) {
		WriteShort( f, i );
		WriteReal( f, verts[i].st.x );
		WriteReal( f, verts[i].st.y );
	}
	EndChunk( f, LWEX_CHUNK_VMAP );
	return true;
}

bool WriteLayerData( idFile *f, const lwex_layer *layer ) {
	if ( !layer ) {
		common->Error( "encountered empy layer data!" );
		return false;
	}

	WriteLayer( f, layer->pivot, layer->name, layer->index );
	WritePoints( f, layer->verts, layer->numVerts );

	idVec3 mins, maxs;
	CalcBounds( layer->verts, layer->numVerts, mins, maxs );
	WriteBounds( f, mins, maxs );

	WriteFaces( f, layer->faces, layer->numFaces );
	WriteFaceTags( f, layer->faces, layer->numFaces );
	WriteTexCoords( f, layer->verts, layer->numVerts );
	return true;
}

void WriteObject( idFile *f, lwex_object *object ) {
	BuildTags( object );
	WriteForm( f );
	WriteTags( f, object->tags );
	for ( int i = 0; i < object->numLayers; i++ ) {
		WriteLayerData( f, object->layers[i] );
	}
	for ( int i = 0; i < object->numNames; i++ ) {
		WriteSurface( f, object->names[i] );
	}
	EndChunk( f, LWEX_CHUNK_FORM );
}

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

	for ( i = 0; i < tris->Num(); i++ ) {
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
				idVec3 swapped;
				swapped.x = v.xyz.x - origin.x;
				swapped.z = v.xyz.y - origin.y;
				swapped.y = v.xyz.z - origin.z;
				idVec3 xyz;
				xyz = swapped;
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
