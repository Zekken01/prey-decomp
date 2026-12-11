// HUMANHEAD CJR: beam render model. Written from the Mac binary; file name UNVERIFIED.

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "tr_local.h"
#include "Model_local.h"

static const char *BEAM_SnapshotName = "_BEAM_Snapshot_";

/*
===============
hhRenderModelBeam::UpdateSurface
===============
*/
void hhRenderModelBeam::UpdateSurface( const struct renderEntity_s *ent, const int index, const hhBeamNodes_t *beam, modelSurface_t *surf ) {
	srfTriangles_t	*tri;
	int				i;
	int				base;

	tr.pc.c_deformedSurfaces++;
	tr.pc.c_deformedVerts += deformInfo->numOutputVerts;
	tr.pc.c_deformedIndexes += deformInfo->numIndexes;

	surf->shader = declBeam->shader[index];

	if ( surf->geometry ) {
		// if the number of verts and indexes are the same we can re-use the triangle surface
		if ( surf->geometry->numVerts == deformInfo->numOutputVerts && surf->geometry->numIndexes == deformInfo->numIndexes ) {
			R_FreeStaticTriSurfVertexCaches( surf->geometry );
		} else {
			R_FreeStaticTriSurf( surf->geometry );
			surf->geometry = R_AllocStaticTriSurf();
		}
	} else {
		surf->geometry = R_AllocStaticTriSurf();
	}

	tri = surf->geometry;

	// note that some of the data is references, and should not be freed
	tri->deformedSurface = true;
	tri->tangentsCalculated = false;
	tri->facePlanesCalculated = false;

	tri->numIndexes = deformInfo->numIndexes;
	tri->indexes = deformInfo->indexes;
	tri->silIndexes = deformInfo->silIndexes;
	tri->numMirroredVerts = deformInfo->numMirroredVerts;
	tri->mirroredVerts = deformInfo->mirroredVerts;
	tri->numDupVerts = deformInfo->numDupVerts;
	tri->dupVerts = deformInfo->dupVerts;
	tri->numSilEdges = deformInfo->numSilEdges;
	tri->silEdges = deformInfo->silEdges;
	tri->dominantTris = deformInfo->dominantTris;

	tri->numVerts = deformInfo->numOutputVerts;

	if ( tri->verts == NULL ) {
		R_AllocStaticTriSurfVerts( tri, tri->numVerts );
		for ( i = 0; i < deformInfo->numSourceVerts; i++ ) {
			tri->verts[i].xyz = verts[i].xyz;
			tri->verts[i].st = verts[i].st;
		}
	}

	float length = ( beam->nodes[declBeam->numNodes - 1] - beam->nodes[0] ).Length();
	float texScale = length * 0.001f;

	idDrawVert *v = tri->verts;

	idVec3 offset1, offset2;
	if ( declBeam->bFlat[index] ) {
		offset1.Set( 0.0f, declBeam->thickness[index] * 0.5f, 0.0f );
		offset2.Set( 0.0f, declBeam->thickness[index] * -0.5f, 0.0f );
	} else {
		offset1.Set( 0.0f, declBeam->thickness[index] * 0.5f, declBeam->thickness[index] * -0.5f );
		offset2.Set( 0.0f, declBeam->thickness[index] * -0.5f, declBeam->thickness[index] * -0.5f );
	}

	idVec3 pos;
	for ( i = 0; i < declBeam->numNodes; i++ ) {
		pos = beam->nodes[i];
		v[i + declBeam->numNodes].xyz = pos;
		v[i].xyz = pos + offset1;
		v[i + declBeam->numNodes * 2].xyz = pos + offset2;
	}

	for ( i = 0; i < declBeam->numNodes * 3; i++ ) {
		v[i].st.x = verts[i].st.x * texScale;
	}

	if ( declBeam->bTaperEndPoints[index] ) {
		v[0].xyz = beam->nodes[0];
		v[declBeam->numNodes * 2].xyz = beam->nodes[0];
		v[declBeam->numNodes - 1].xyz = beam->nodes[declBeam->numNodes - 1];
		v[declBeam->numNodes * 3 - 1].xyz = beam->nodes[declBeam->numNodes - 1];
	}

	// replicate the mirror seam vertexes
	base = deformInfo->numOutputVerts - deformInfo->numMirroredVerts;
	for ( i = 0 ; i < deformInfo->numMirroredVerts ; i++ ) {
		tri->verts[base + i] = tri->verts[deformInfo->mirroredVerts[i]];
	}

	R_BoundTriSurf( tri );

	if ( !r_useDeferredTangents.GetBool() ) {
		R_DeriveTangents( tri );
	}
}

/*
===============
hhRenderModelBeam::UpdateQuadSurface
===============
*/
void hhRenderModelBeam::UpdateQuadSurface( const struct renderEntity_s *ent, const int index, int quadIndex, const hhBeamNodes_t *beam, modelSurface_t *surf ) {
	srfTriangles_t	*tri;
	int				i;

	if ( quadIndex < 0 ) {
		quadIndex = 0;
	} else if ( quadIndex > 1 ) {
		quadIndex = 1;
	}

	tr.pc.c_deformedSurfaces++;
	tr.pc.c_deformedVerts += quadDeformInfo[quadIndex]->numOutputVerts;
	tr.pc.c_deformedIndexes += quadDeformInfo[quadIndex]->numIndexes;

	surf->shader = declBeam->quadShader[index][quadIndex];

	if ( surf->geometry ) {
		// if the number of verts and indexes are the same we can re-use the triangle surface
		if ( surf->geometry->numVerts == quadDeformInfo[quadIndex]->numOutputVerts && surf->geometry->numIndexes == quadDeformInfo[quadIndex]->numIndexes ) {
			R_FreeStaticTriSurfVertexCaches( surf->geometry );
		} else {
			R_FreeStaticTriSurf( surf->geometry );
			surf->geometry = R_AllocStaticTriSurf();
		}
	} else {
		surf->geometry = R_AllocStaticTriSurf();
	}

	tri = surf->geometry;

	// note that some of the data is references, and should not be freed
	tri->deformedSurface = true;
	tri->tangentsCalculated = false;
	tri->facePlanesCalculated = false;

	tri->numIndexes = quadDeformInfo[quadIndex]->numIndexes;
	tri->indexes = quadDeformInfo[quadIndex]->indexes;
	tri->silIndexes = quadDeformInfo[quadIndex]->silIndexes;
	tri->numMirroredVerts = quadDeformInfo[quadIndex]->numMirroredVerts;
	tri->mirroredVerts = quadDeformInfo[quadIndex]->mirroredVerts;
	tri->numDupVerts = quadDeformInfo[quadIndex]->numDupVerts;
	tri->dupVerts = quadDeformInfo[quadIndex]->dupVerts;
	tri->numSilEdges = quadDeformInfo[quadIndex]->numSilEdges;
	tri->silEdges = quadDeformInfo[quadIndex]->silEdges;
	tri->dominantTris = quadDeformInfo[quadIndex]->dominantTris;

	tri->numVerts = quadDeformInfo[quadIndex]->numOutputVerts;

	if ( tri->verts == NULL ) {
		R_AllocStaticTriSurfVerts( tri, tri->numVerts );
		for ( i = 0; i < quadDeformInfo[quadIndex]->numSourceVerts; i++ ) {
			tri->verts[i].xyz = verts[i].xyz;	// UNVERIFIED: the binary copies from verts, not quadVerts
			tri->verts[i].st = verts[i].st;
		}
	}

	idDrawVert *v = tri->verts;
	idVec3 pos = quadIndex ? beam->nodes[declBeam->numNodes - 1] : beam->nodes[0];

	float size = declBeam->quadSize[index][quadIndex];
	v[0].xyz = pos + idVec3( 0.0f, size, size );
	v[1].xyz = pos + idVec3( 0.0f, size, -size );
	v[2].xyz = pos + idVec3( 0.0f, -size, -size );
	v[3].xyz = pos + idVec3( 0.0f, -size, size );

	R_BoundTriSurf( tri );

	if ( !r_useDeferredTangents.GetBool() ) {
		R_DeriveTangents( tri );
	}
}

/*
===============
hhRenderModelBeam::InitFromFile
===============
*/
void hhRenderModelBeam::InitFromFile( const char *fileName ) {
	name = fileName;
	LoadModel();
}

/*
===============
hhRenderModelBeam::IsDynamicModel
===============
*/
dynamicModel_t hhRenderModelBeam::IsDynamicModel() const {
	return DM_CONTINUOUS;
}

/*
===============
hhRenderModelBeam::LoadModel
===============
*/
void hhRenderModelBeam::LoadModel() {
	idList<int> indexes;
	int i;

	declBeam = declManager->FindBeam( name );

	verts.SetNum( declBeam->numNodes * 3 );

	indexes.SetNum( ( declBeam->numNodes - 1 ) * 12 );

	idDrawVert *v = verts.Ptr();
	float st = 0.0f;
	float stStep = 1.0f / ( declBeam->numNodes - 1 );
	for ( i = 0; i < declBeam->numNodes; i++ ) {
		v[i].xyz.Set( 0.0f, 0.0f, 0.0f );
		v[i + declBeam->numNodes].xyz.Set( 0.0f, 0.0f, 0.0f );
		v[i + declBeam->numNodes * 2].xyz.Set( 0.0f, 0.0f, 0.0f );

		v[i].st.Set( st, 0.0f );
		v[i + declBeam->numNodes].st.Set( st, 0.5f );
		v[i + declBeam->numNodes * 2].st.Set( st, 1.0f );

		st += stStep;
	}

	for ( i = 0; i < declBeam->numNodes - 1; i++ ) {
		indexes[i * 12 + 0] = i;
		indexes[i * 12 + 1] = i + 1;
		indexes[i * 12 + 2] = i + declBeam->numNodes;
		indexes[i * 12 + 3] = i + declBeam->numNodes;
		indexes[i * 12 + 4] = i + 1;
		indexes[i * 12 + 5] = i + declBeam->numNodes + 1;
		indexes[i * 12 + 6] = i + declBeam->numNodes;
		indexes[i * 12 + 7] = i + declBeam->numNodes + 1;
		indexes[i * 12 + 8] = i + declBeam->numNodes * 2;
		indexes[i * 12 + 9] = i + declBeam->numNodes * 2;
		indexes[i * 12 + 10] = i + declBeam->numNodes + 1;
		indexes[i * 12 + 11] = i + declBeam->numNodes * 2 + 1;
	}

	deformInfo = R_BuildDeformInfo( verts.Num(), verts.Ptr(), indexes.Num(), indexes.Ptr(), true );

	// endpoint quads
	for ( i = 0; i < 2; i++ ) {
		quadVerts[i].SetNum( 4 );

		indexes.Clear();
		indexes.SetNum( 6 );

		quadVerts[i][0].xyz.Set( 0.0f, 1.0f, 1.0f );
		quadVerts[i][1].xyz.Set( 0.0f, 1.0f, -1.0f );
		quadVerts[i][2].xyz.Set( 0.0f, -1.0f, -1.0f );
		quadVerts[i][3].xyz.Set( 0.0f, -1.0f, 1.0f );

		quadVerts[i][0].st[0] = 0.0f;
		quadVerts[i][0].st[1] = 0.0f;
		quadVerts[i][1].st[0] = 0.0f;
		quadVerts[i][1].st[1] = 1.0f;
		quadVerts[i][2].st[0] = 1.0f;
		quadVerts[i][2].st[1] = 1.0f;
		quadVerts[i][3].st[0] = 1.0f;
		quadVerts[i][3].st[1] = 0.0f;

		indexes[0] = 0;
		indexes[1] = 3;
		indexes[2] = 1;
		indexes[3] = 3;
		indexes[4] = 2;
		indexes[5] = 1;

		quadDeformInfo[i] = R_BuildDeformInfo( quadVerts[i].Num(), quadVerts[i].Ptr(), indexes.Num(), indexes.Ptr(), true );
	}

	bounds.Clear();
	bounds.AddPoint( idVec3( 0.0f, 0.0f, 0.0f ) );
	bounds.AddPoint( idVec3( 1.0f, 1.0f, 1.0f ) );

	purged = false;
}

/*
===============
hhRenderModelBeam::InstantiateDynamicModel
===============
*/
idRenderModel *hhRenderModelBeam::InstantiateDynamicModel( const struct renderEntity_s *ent, const struct viewDef_s *view, idRenderModel *cachedModel ) {
	idRenderModelStatic	*staticModel;
	modelSurface_t		*surf;
	int					surfaceNum;
	int					i;

	if ( r_skipBeams.GetBool() ) {
		delete cachedModel;
		return NULL;
	}

	if ( cachedModel && !r_useCachedDynamicModels.GetBool() ) {
		delete cachedModel;
		cachedModel = NULL;
	}

	if ( purged ) {
		common->DWarning( "model %s instantiated while purged\n", Name() );
		LoadModel();
	}

	if ( !ent->beamNodes ) {
		delete cachedModel;
		return NULL;
	}

	if ( cachedModel ) {
		staticModel = static_cast<idRenderModelStatic *>( cachedModel );
	} else {
		staticModel = new idRenderModelStatic;
		staticModel->InitEmpty( BEAM_SnapshotName );
	}

	staticModel->bounds.Clear();

	// beams
	for ( i = 0; i < ent->declBeam->numBeams; i++ ) {
		if ( staticModel->FindSurfaceWithId( i, surfaceNum ) ) {
			surf = &staticModel->surfaces[surfaceNum];
		} else {
			surf = &staticModel->surfaces.Alloc();
			surf->geometry = NULL;
			surf->shader = NULL;
			surf->id = i;
		}

		UpdateSurface( ent, i, &ent->beamNodes[i], surf );

		if ( surf->geometry ) {
			staticModel->bounds.AddPoint( surf->geometry->bounds[0] );
			staticModel->bounds.AddPoint( surf->geometry->bounds[1] );
		}
	}

	// start quads
	for ( i = 0; i < ent->declBeam->numBeams; i++ ) {
		int surfId = i + ent->declBeam->numBeams;
		if ( staticModel->FindSurfaceWithId( surfId, surfaceNum ) ) {
			surf = &staticModel->surfaces[surfaceNum];
		} else {
			surf = &staticModel->surfaces.Alloc();
			surf->geometry = NULL;
			surf->shader = NULL;
			surf->id = surfId;
		}

		UpdateQuadSurface( ent, i, 0, &ent->beamNodes[i], surf );

		if ( surf->geometry ) {
			staticModel->bounds.AddPoint( surf->geometry->bounds[0] );
			staticModel->bounds.AddPoint( surf->geometry->bounds[1] );
		}
	}

	// end quads
	for ( i = 0; i < ent->declBeam->numBeams; i++ ) {
		int surfId = i + ent->declBeam->numBeams * 2;
		if ( staticModel->FindSurfaceWithId( surfId, surfaceNum ) ) {
			surf = &staticModel->surfaces[surfaceNum];
		} else {
			surf = &staticModel->surfaces.Alloc();
			surf->geometry = NULL;
			surf->shader = NULL;
			surf->id = surfId;
		}

		UpdateQuadSurface( ent, i, 1, &ent->beamNodes[i], surf );

		if ( surf->geometry ) {
			staticModel->bounds.AddPoint( surf->geometry->bounds[0] );
			staticModel->bounds.AddPoint( surf->geometry->bounds[1] );
		}
	}

	return staticModel;
}

/*
===============
hhRenderModelBeam::Bounds
===============
*/
idBounds hhRenderModelBeam::Bounds( const struct renderEntity_s *ent ) const {
	idBounds b;

	b.Clear();
	if ( ent && ent->beamNodes && declBeam ) {
		float maxThickness = 0.0f;
		for ( int i = 0; i < declBeam->numBeams; i++ ) {
			hhBeamNodes_t *beam = &ent->beamNodes[i];
			if ( !beam ) {
				continue;
			}
			for ( int j = declBeam->numNodes - 1; j >= 0; j-- ) {
				b.AddPoint( beam->nodes[j] );
			}
			maxThickness = Max( declBeam->thickness[i], maxThickness );
		}
		float half = maxThickness * 0.5f;
		if ( b[1][1] - b[0][1] < maxThickness ) {
			b[0][1] = -half;
			b[1][1] = half;
		}
		if ( b[1][2] - b[0][2] < maxThickness ) {
			b[0][2] = -half;
			b[1][2] = half;
		}
	} else {
		b.AddPoint( idVec3( -16.0f, -16.0f, -16.0f ) );
		b.AddPoint( idVec3( 16.0f, 16.0f, 16.0f ) );
	}
	return b;
}
