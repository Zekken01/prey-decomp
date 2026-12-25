#ifndef __LWO_EXPORT_H__
#define __LWO_EXPORT_H__

// HUMANHEAD: writes Lightwave 6 objects

#define LWEX_NAME_LENGTH		512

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

lwex_layer *	AllocLayer( int index, int maxVerts, int maxFaces, const char *name, lwex_object *object );
void			FreeObject( lwex_object *object );
void			WriteObject( idFile *f, lwex_object *object );

#endif /* !__LWO_EXPORT_H__ */
