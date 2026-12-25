/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/
#include "../idlib/precompiled.h"
#pragma hdrstop

#include "tr_local.h"

//#define WRITE_GUIS

typedef struct {
	int		version;
	int		sizeofRenderEntity;
	int		sizeofRenderLight;
	char	mapname[256];
} demoHeader_t;


/*
==============
StartWritingDemo
==============
*/
void		idRenderWorldLocal::StartWritingDemo( idDemoFile *demo ) {
	int		i;

	// FIXME: we should track the idDemoFile locally, instead of snooping into session for it

	WriteLoadMap();

	// write the door portal state
	for ( i = 0 ; i < numInterAreaPortals ; i++ ) {
		if ( doublePortals[i].blockingBits ) {
			SetPortalState( i+1, doublePortals[i].blockingBits );
		}
	}

	// HUMANHEAD: and the game portal state
	for ( i = 0 ; i < numGamePortals ; i++ ) {
		SetPortalState( gamePortals[i].portal.portalHandle, gamePortals[i].portal.blockingBits );
	}
	// HUMANHEAD END

	// clear the archive counter on all defs
	for ( i = 0 ; i < lightDefs.Num() ; i++ ) {
		if ( lightDefs[i] ) {
			lightDefs[i]->archived = false;
		}
	}
	for ( i = 0 ; i < entityDefs.Num() ; i++ ) {
		if ( entityDefs[i] ) {
			entityDefs[i]->archived = false;
		}
	}
}

void idRenderWorldLocal::StopWritingDemo() {
//	writeDemo = NULL;
}

/*
===============================================================================

	HUMANHEAD: smoke particles for render demo playback.

	Demos record each smoke emission; on playback the engine keeps its own
	pool of smoke particles and draws them through one world-covering entity
	with a fixed handle. Written from the Mac binary.

===============================================================================
*/

static const char *smokeParticle_SnapshotName = "_SmokeParticle_Snapshot_";

const int RENDERDEMO_SMOKE_HANDLE = 9999;

typedef struct demoSmoke_s {
	struct demoSmoke_s *	next;
	int						privateStartTime;
	int						index;
	idRandom				random;
	idVec3					origin;
	idMat3					axis;
} demoSmoke_t;

typedef struct {
	const idParticleStage *	stage;
	demoSmoke_t *			smokes;
} demoSmokeStage_t;

class hhRenderDemoSmokeParticles {
public:
							hhRenderDemoSmokeParticles( void );

	void					Init( void );
	void					Shutdown( void );
	void					ForceModelCallback( void );
	bool					EmitSmoke( const idDeclParticle *smoke, const int systemStartTime, const float diversity,
										const idVec3 &origin, const idMat3 &axis );
	void					FreeSmokes( void );

private:
	bool					initialized;
	renderEntity_t			renderEntity;
	int						renderEntityHandle;

	static const int		MAX_SMOKE_PARTICLES = 10000;
	demoSmoke_t				smokes[MAX_SMOKE_PARTICLES];

	idList<demoSmokeStage_t> activeStages;
	demoSmoke_t *			freeSmokes;
	int						numActiveSmokes;
	int						currentParticleTime;

	bool					UpdateRenderEntity( renderEntity_s *renderEntity, const renderView_t *renderView );
	static bool				ModelCallback( renderEntity_s *renderEntity, const renderView_t *renderView );
};

void hhRenderDemoSmokeParticles::FreeSmokes( void ) {
	if ( !tr.primaryView ) {
		return;
	}

	for ( int stageNum = 0 ; stageNum < activeStages.Num() ; stageNum++ ) {
		demoSmokeStage_t *active = &activeStages[stageNum];
		const idParticleStage *stage = active->stage;
		demoSmoke_t *last = NULL;
		demoSmoke_t *next;

		for ( demoSmoke_t *smoke = active->smokes ; smoke ; smoke = next ) {
			next = smoke->next;

			float frac = (float)( tr.primaryView->renderView.time - smoke->privateStartTime ) / ( stage->particleLife * 1000 );
			if ( frac >= 1.0f ) {
				if ( last ) {
					last->next = smoke->next;
				} else {
					active->smokes = smoke->next;
				}
				smoke->next = freeSmokes;
				freeSmokes = smoke;
				numActiveSmokes--;
				continue;
			}

			last = smoke;
		}

		if ( !active->smokes ) {
			activeStages.RemoveIndex( stageNum );
			stageNum--;
		}
	}
}

/*
================
hhRenderDemoSmokeParticles::Shutdown
================
*/
void hhRenderDemoSmokeParticles::Shutdown( void ) {
	if ( !session || !session->rw ) {
		return;
	}
	if ( renderEntityHandle != -1 ) {
		session->rw->FreeEntityDef( renderEntityHandle );
		renderEntityHandle = -1;
	}
	if ( renderEntity.hModel ) {
		renderModelManager->FreeModel( renderEntity.hModel );
		renderEntity.hModel = NULL;
	}
	initialized = false;
}

/*
================
hhRenderDemoSmokeParticles::ForceModelCallback

Puts the smoke entity into the playback world under its fixed handle.
================
*/
void hhRenderDemoSmokeParticles::ForceModelCallback( void ) {
	renderEntityHandle = RENDERDEMO_SMOKE_HANDLE;
	session->rw->UpdateEntityDef( RENDERDEMO_SMOKE_HANDLE, &renderEntity );
}

static hhRenderDemoSmokeParticles g_rdSmokeParticles;

/*
================
hhRenderDemoSmokeParticles::UpdateRenderEntity
================
*/
bool hhRenderDemoSmokeParticles::UpdateRenderEntity( renderEntity_s *renderEntity, const renderView_t *renderView ) {
	if ( !renderView ) {
		return false;
	}

	// only regenerate once per view time
	if ( renderView->time == currentParticleTime && !renderView->forceUpdate ) {
		return false;
	}
	currentParticleTime = renderView->time;

	renderEntity->hModel->InitEmpty( smokeParticle_SnapshotName );

	particleGen_t g;
	g.renderEnt = renderEntity;
	g.renderView = renderView;

	for ( int stageNum = 0 ; stageNum < activeStages.Num() ; stageNum++ ) {
		demoSmoke_t *next;
		demoSmokeStage_t *active = &activeStages[stageNum];
		const idParticleStage *stage = active->stage;

		if ( !stage->material ) {
			continue;
		}

		int count = 0;
		for ( demoSmoke_t *smoke = active->smokes ; smoke ; smoke = smoke->next ) {
			count++;
		}

		int quads = count * stage->NumQuadsPerParticle();
		srfTriangles_t *tri = renderEntity->hModel->AllocSurfaceTriangles( quads * 4, quads * 6 );
		tri->numIndexes = quads * 6;
		tri->bounds[0][0] = tri->bounds[0][1] = tri->bounds[0][2] = -199999;
		tri->bounds[1][0] = tri->bounds[1][1] = tri->bounds[1][2] = 199999;
		tri->numVerts = 0;

		demoSmoke_t *last = NULL;
		for ( demoSmoke_t *smoke = active->smokes ; smoke ; smoke = next ) {
			next = smoke->next;

			g.frac = (float)( tr.primaryView->renderView.time - smoke->privateStartTime ) / ( stage->particleLife * 1000 );
			if ( g.frac >= 1.0f ) {
				// expired: unlink it and return it to the pool
				if ( last ) {
					last->next = smoke->next;
				} else {
					active->smokes = smoke->next;
				}
				smoke->next = freeSmokes;
				freeSmokes = smoke;
				numActiveSmokes--;
				continue;
			}

			g.index = smoke->index;
			g.random = smoke->random;
			g.origin = smoke->origin;
			g.axis = smoke->axis;
			g.originalRandom = g.random;
			g.age = g.frac * stage->particleLife;

			tri->numVerts += stage->CreateParticle( &g, tri->verts + tri->numVerts );

			last = smoke;
		}

		if ( tri->numVerts > quads * 4 ) {
			common->Error( "idSmokeParticles::UpdateRenderEntity: miscounted verts" );
		}

		if ( tri->numVerts == 0 ) {
			renderEntity->hModel->FreeSurfaceTriangles( tri );
			if ( !active->smokes ) {
				activeStages.RemoveIndex( stageNum );
				stageNum--;
			}
			continue;
		}

		int numIndexes = 0;
		for ( int i = 0 ; i < tri->numVerts ; i += 4 ) {
			tri->indexes[numIndexes+0] = i;
			tri->indexes[numIndexes+1] = i+2;
			tri->indexes[numIndexes+2] = i+3;
			tri->indexes[numIndexes+3] = i;
			tri->indexes[numIndexes+4] = i+3;
			tri->indexes[numIndexes+5] = i+1;
			numIndexes += 6;
		}
		tri->numIndexes = numIndexes;

		modelSurface_t surf;
		surf.geometry = tri;
		surf.shader = stage->material;
		surf.id = 0;
		renderEntity->hModel->AddSurface( surf );
	}
	return true;
}

/*
================
hhRenderDemoSmokeParticles::ModelCallback
================
*/
bool hhRenderDemoSmokeParticles::ModelCallback( renderEntity_s *renderEntity, const renderView_t *renderView ) {
	return g_rdSmokeParticles.UpdateRenderEntity( renderEntity, renderView );
}


/*
================
ReadRenderEntity
================
*/
void	idRenderWorldLocal::ReadRenderEntity() {
	renderEntity_t		ent;
	int				index, i;

	session->readDemo->ReadInt( index );
	if ( index < 0 ) {
		common->Error( "ReadRenderEntity: index < 0" );
	}

	session->readDemo->ReadInt( (int&)ent.hModel );
	session->readDemo->ReadInt( ent.entityNum );
	session->readDemo->ReadInt( ent.bodyId );
	session->readDemo->ReadVec3( ent.bounds[0] );
	session->readDemo->ReadVec3( ent.bounds[1] );
	session->readDemo->ReadInt( (int&)ent.callback );
	session->readDemo->ReadInt( (int&)ent.callbackData );
	session->readDemo->ReadInt( ent.suppressSurfaceInViewID );
	session->readDemo->ReadInt( ent.suppressShadowInViewID );
	session->readDemo->ReadInt( ent.suppressShadowInLightID );
	session->readDemo->ReadInt( ent.allowSurfaceInViewID );
	session->readDemo->ReadVec3( ent.origin );
	session->readDemo->ReadMat3( ent.axis );
	session->readDemo->ReadInt( (int&)ent.customShader );
	session->readDemo->ReadInt( (int&)ent.referenceShader );
	session->readDemo->ReadInt( (int&)ent.customSkin );
	session->readDemo->ReadInt( (int&)ent.referenceSound );
	for ( i = 0; i < MAX_ENTITY_SHADER_PARMS; i++ ) {
		session->readDemo->ReadFloat( ent.shaderParms[i] );
	}
	for ( i = 0; i < MAX_RENDERENTITY_GUI; i++ ) {
		session->readDemo->ReadInt( (int&)ent.gui[i] );
	}
	session->readDemo->ReadInt( (int&)ent.remoteRenderView );
	session->readDemo->ReadInt( ent.numJoints );
	session->readDemo->ReadInt( (int&)ent.joints );
	session->readDemo->ReadFloat( ent.modelDepthHack );
	session->readDemo->ReadBool( ent.noSelfShadow );
	session->readDemo->ReadBool( ent.noShadow );
	session->readDemo->ReadBool( ent.noDynamicInteractions );
	session->readDemo->ReadBool( ent.weaponDepthHack );
	session->readDemo->ReadBool( ent.forceUpdate );	// HUMANHEAD: forceUpdate is a bool in Prey
	// HUMANHEAD: Prey's render entity fields
	session->readDemo->ReadInt( (int&)ent.declBeam );
	session->readDemo->ReadInt( (int&)ent.beamNodes );
	session->readDemo->ReadBool( ent.onlyVisibleInSpirit );
	session->readDemo->ReadBool( ent.onlyInvisibleInSpirit );
	session->readDemo->ReadFloat( ent.eyeDistance );
	session->readDemo->ReadBool( ent.notInRenderDemos );
	session->readDemo->ReadBool( ent.lowSkippable );
	ent.callback = NULL;
	if ( ent.customShader ) {
		ent.customShader = declManager->FindMaterial( session->readDemo->ReadHashString() );
	}
	if ( ent.customSkin ) {
		ent.customSkin = declManager->FindSkin( session->readDemo->ReadHashString() );
	}
	if ( ent.hModel ) {
		const char *modelName = session->readDemo->ReadHashString();
		ent.hModel = renderModelManager->FindModel( modelName );

		// HUMANHEAD: a model the game rebuilds itself comes back surface by surface
		bool present;
		session->readDemo->Read( &present, sizeof( present ) );
		if ( present ) {
			PROFILE_SCOPE( "DemoParticles", PROFMASK_NORMAL );
			ent.hModel->InitEmpty( modelName );
			ent.hModel->SetBounds( ent.bounds );
			int numSurfaces;
			session->readDemo->ReadInt( numSurfaces );
			for ( i = 0; i < numSurfaces; i++ ) {
				modelSurface_t surf;
				session->readDemo->ReadInt( surf.id );
				session->readDemo->Read( &present, sizeof( present ) );
				if ( present ) {
					const char *name = session->readDemo->ReadHashString();
					surf.shader = declManager->FindMaterial( name );
				} else {
					surf.shader = NULL;
				}
				session->readDemo->Read( &present, sizeof( present ) );
				if ( present ) {
					srfTriangles_t *tri = R_AllocStaticTriSurf();
					session->readDemo->ReadVec3( tri->bounds[0] );
					session->readDemo->ReadVec3( tri->bounds[1] );
					session->readDemo->ReadInt( tri->ambientViewCount );
					session->readDemo->ReadBool( tri->generateNormals );
					session->readDemo->ReadBool( tri->tangentsCalculated );
					session->readDemo->ReadBool( tri->facePlanesCalculated );
					session->readDemo->ReadBool( tri->perfectHull );
					session->readDemo->ReadBool( tri->deformedSurface );
					session->readDemo->ReadInt( tri->numVerts );
					session->readDemo->ReadInt( tri->numIndexes );
					session->readDemo->ReadInt( tri->numMirroredVerts );
					session->readDemo->ReadInt( tri->numDupVerts );
					session->readDemo->ReadInt( tri->numSilEdges );
					session->readDemo->ReadInt( tri->numShadowIndexesNoFrontCaps );
					session->readDemo->ReadInt( tri->numShadowIndexesNoCaps );
					session->readDemo->ReadInt( tri->shadowCapPlaneBits );
					tri->verts = NULL;
					tri->dominantTris = NULL;
					tri->indexes = NULL;
					tri->silIndexes = NULL;
					tri->facePlanes = NULL;
					tri->silEdges = NULL;
					tri->shadowVertexes = NULL;
					tri->ambientSurface = NULL;
					tri->nextDeferredFree = NULL;
					tri->indexCache = NULL;
					tri->ambientCache = NULL;
					tri->lightingCache = NULL;
					tri->shadowCache = NULL;
					tri->ambientViewCount = tr.viewCount;
					R_AllocStaticTriSurfVerts( tri, tri->numVerts );
					R_AllocStaticTriSurfIndexes( tri, tri->numIndexes );
					tri->numSilEdges = 0;
					for ( int j = 0; j < tri->numVerts; j++ ) {
						session->readDemo->ReadVec3( tri->verts[j].xyz );
						session->readDemo->ReadVec2( tri->verts[j].st );
						session->readDemo->ReadVec3( tri->verts[j].normal );
						session->readDemo->ReadVec3( tri->verts[j].tangents[0] );
						session->readDemo->ReadVec3( tri->verts[j].tangents[1] );
						session->readDemo->ReadUnsignedChar( tri->verts[j].color[0] );
						session->readDemo->ReadUnsignedChar( tri->verts[j].color[1] );
						session->readDemo->ReadUnsignedChar( tri->verts[j].color[2] );
						session->readDemo->ReadUnsignedChar( tri->verts[j].color[3] );
					}
					for ( int j = 0; j < tri->numIndexes; j++ ) {
						session->readDemo->ReadInt( (int&)tri->indexes[j] );
					}
					surf.geometry = tri;
				} else {
					surf.geometry = NULL;
				}
				ent.hModel->AddSurface( surf );
			}
		}
	}
	if ( ent.referenceShader ) {
		ent.referenceShader = declManager->FindMaterial( session->readDemo->ReadHashString() );
	}
	if ( ent.referenceSound ) {
		int	index;
		session->readDemo->ReadInt( index );
		ent.referenceSound = session->sw->EmitterForIndex( index );
	}
	if ( ent.numJoints ) {
		ent.joints = (idJointMat *)Mem_Alloc16( ent.numJoints * sizeof( ent.joints[0] ) ); 
		for ( int i = 0; i < ent.numJoints; i++) {
			float *data = ent.joints[i].ToFloatPtr();
			for ( int j = 0; j < 12; ++j)
				session->readDemo->ReadFloat( data[j] );
		}
	}

	ent.callbackData = NULL;

	// HUMANHEAD: beams, the remote view and the guis come back from the demo too
	if ( ent.declBeam ) {
		ent.declBeam = declManager->FindBeam( session->readDemo->ReadHashString() );
	}
	if ( ent.beamNodes ) {
		PROFILE_SCOPE( "DemoBeams", PROFMASK_NORMAL );
		ent.beamNodes = (hhBeamNodes_t *)Mem_Alloc( ent.declBeam->numBeams * sizeof( hhBeamNodes_t ) );
		for ( i = 0; i < ent.declBeam->numBeams; i++ ) {
			for ( int j = 0; j < MAX_BEAM_NODES; j++ ) {
				session->readDemo->ReadVec3( ent.beamNodes[i].nodes[j] );
			}
		}
	}

	if ( ent.remoteRenderView ) {
		PROFILE_SCOPE( "DemoRemoteView", PROFMASK_NORMAL );
		ent.remoteRenderView = new renderView_t;
		session->readDemo->ReadInt( ent.remoteRenderView->viewID );
		session->readDemo->ReadInt( ent.remoteRenderView->x );
		session->readDemo->ReadInt( ent.remoteRenderView->y );
		session->readDemo->ReadInt( ent.remoteRenderView->width );
		session->readDemo->ReadInt( ent.remoteRenderView->height );
		session->readDemo->ReadFloat( ent.remoteRenderView->fov_x );
		session->readDemo->ReadFloat( ent.remoteRenderView->fov_y );
		session->readDemo->ReadVec3( ent.remoteRenderView->vieworg );
		session->readDemo->ReadMat3( ent.remoteRenderView->viewaxis );
		session->readDemo->ReadInt( ent.remoteRenderView->time );
		for ( i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ ) {
			session->readDemo->ReadFloat( ent.remoteRenderView->shaderParms[i] );
		}
	}

	for ( i = 0; i < MAX_RENDERENTITY_GUI; i++ ) {
		if ( ent.gui[ i ] ) {
			PROFILE_SCOPE( "DemoGUI", PROFMASK_NORMAL );
			const char *guiName = session->readDemo->ReadHashString();
			ent.gui[ i ] = uiManager->FindDemoGui( guiName );
			if ( !ent.gui[ i ] ) {
				ent.gui[ i ] = uiManager->Alloc();
			}
			ent.gui[ i ]->SetDemoGuiSource( guiName );
			ent.gui[ i ]->ReadFromDemoFile( session->readDemo );
		}
	}

	UpdateEntityDef( index, &ent );

	// HUMANHEAD: the overlay is rebuilt on the entity def
	idRenderEntityLocal *def = entityDefs[index];
	bool hasOverlay;
	session->readDemo->Read( &hasOverlay, sizeof( hasOverlay ) );
	if ( hasOverlay ) {
		PROFILE_SCOPE( "DemoOverlays", PROFMASK_NORMAL );
		if ( def->overlay ) {
			idRenderModelOverlay::Free( def->overlay );
		}
		def->overlay = idRenderModelOverlay::Alloc();
		def->overlay->ReadFromDemoFile( session->readDemo );
	}

	// >= Doom3 v1.2 only
	if ( session->renderdemoVersion >= 2 ) {
		session->readDemo->ReadInt( ent.timeGroup );
	} else {
		ent.timeGroup = 0;
	}
	// HUMANHEAD: playback runs every entity in the normal time group
	ent.timeGroup = 0;
	def->parms.timeGroup = 0;

	if ( r_showDemo.GetBool() ) {
		common->Printf( "DC_UPDATE_ENTITYDEF: %i = %s\n", index, ent.hModel ? ent.hModel->Name() : "NULL" );
	}
}

/*
================
hhRenderDemoSmokeParticles::FreeSmokes
================
*/

/*
================
hhRenderDemoSmokeParticles::hhRenderDemoSmokeParticles
================
*/
hhRenderDemoSmokeParticles::hhRenderDemoSmokeParticles( void ) {
	initialized = false;
	memset( &renderEntity, 0, sizeof( renderEntity ) );
	renderEntityHandle = -1;
	memset( smokes, 0, sizeof( smokes ) );
	freeSmokes = NULL;
	numActiveSmokes = 0;
	currentParticleTime = -1;
}

idCVar r_demoAspectHack( "r_demoAspectHack", "0", CVAR_RENDERER | CVAR_INTEGER, "demo aspect ratio hack" );

/*
================
RenderDemoSmokeCallback
================
*/
void RenderDemoSmokeCallback( void ) {
	g_rdSmokeParticles.ForceModelCallback();
}

/*
================
RenderDemoSmokeFreeSmokes
================
*/
void RenderDemoSmokeFreeSmokes( void ) {
	g_rdSmokeParticles.FreeSmokes();
}

/*
================
hhRenderDemoSmokeParticles::EmitSmoke

Spawns the particles a recorded smoke emission has due by now. Returns
false once the system will never emit again.
================
*/
bool hhRenderDemoSmokeParticles::EmitSmoke( const idDeclParticle *smoke, const int systemStartTime, const float diversity, const idVec3 &origin, const idMat3 &axis ) {
	bool	continues = false;

	if ( !tr.primaryView || !smoke ) {
		return false;
	}

	idRandom steppingRandom( 0xffff * diversity );

	// for each stage in the smoke that is still emitting particles, emit a new demoSmoke_t
	for ( int stageNum = 0; stageNum < smoke->stages.Num(); stageNum++ ) {
		const idParticleStage *stage = smoke->stages[stageNum];

		if ( !stage->cycleMsec ) {
			continue;
		}

		if ( !stage->material ) {
			continue;
		}

		if ( stage->particleLife <= 0 ) {
			continue;
		}

		// see how many particles we should emit this tic
		int		systemTime = tr.primaryView->renderView.time - systemStartTime - SEC2MS( stage->timeOffset );
		int		currentCycle = ( systemTime / stage->cycleMsec ) + 1;

		if ( stage->cycles && currentCycle > stage->cycles ) {
			// all done with this stage
			continue;
		}

		int		inCycleTime = systemTime - ( currentCycle - 1 ) * stage->cycleMsec;
		float	currentStageFrac = MS2SEC( inCycleTime ) / stage->particleLife;
		if ( currentStageFrac < 0.0f ) {
			// this stage hasn't started yet
			continues = true;
			continue;
		} else if ( currentStageFrac > 1.0f ) {
			// this stage is in its deadTime
			continues = true;
			continue;
		}

		// we assume that inCycleTime >= 0
		inCycleTime = hhMath::hhMax<int>( 16, inCycleTime );
		int		finalParticleTime = hhMath::hhMax<int>( 16, SEC2MS( stage->particleLife ) * stage->spawnBunching );

		float	currentBunchingFrac = MS2SEC( inCycleTime ) / MS2SEC( finalParticleTime );
		int		nowCount = floor( currentBunchingFrac * stage->totalParticles );
		nowCount = hhMath::ClampInt( 0, stage->totalParticles, nowCount );

		float	previousBunchingFrac = currentBunchingFrac - MS2SEC( 16 ) / MS2SEC( finalParticleTime );
		int		prevCount = floor( previousBunchingFrac * stage->totalParticles );
		prevCount = hhMath::ClampInt( -1, stage->totalParticles, prevCount );

		continues = true;
		if ( currentBunchingFrac > 1.0f && previousBunchingFrac > 1.0f ) {
			// don't spawn any more particles until next cycle
			continue;
		}

		// find an active stage that matches this
		demoSmokeStage_t	*active;
		int i;
		for ( i = 0 ; i < activeStages.Num() ; i++ ) {
			active = &activeStages[i];
			if ( active->stage == stage ) {
				break;
			}
		}
		if ( i == activeStages.Num() ) {
			// add a new one
			demoSmokeStage_t	newActive;

			newActive.smokes = NULL;
			newActive.stage = stage;
			i = activeStages.Append( newActive );
			active = &activeStages[i];
		}

		// add all the required particles
		for ( prevCount++ ; prevCount <= nowCount ; prevCount++ ) {
			if ( !freeSmokes ) {
				common->Printf( "idSmokeParticles::EmitSmoke: no free smokes with %d active stages\n", activeStages.Num() );
				return true;
			}
			demoSmoke_t	*newSmoke = freeSmokes;
			freeSmokes = freeSmokes->next;
			numActiveSmokes++;

			newSmoke->index = prevCount;
			newSmoke->axis = axis;
			newSmoke->origin = origin;
			newSmoke->random = steppingRandom;
			newSmoke->privateStartTime = tr.primaryView->renderView.time;
			newSmoke->next = active->smokes;
			active->smokes = newSmoke;

			steppingRandom.RandomInt();	// advance the random
		}
	}

	return continues;
}

/*
================
hhRenderDemoSmokeParticles::Init
================
*/
void hhRenderDemoSmokeParticles::Init( void ) {
	if ( !session || !session->rw ) {
		return;
	}

	if ( initialized ) {
		Shutdown();
	}

	// link every smoke into the free pool
	for ( int i = 0 ; i < MAX_SMOKE_PARTICLES - 1 ; i++ ) {
		smokes[i].next = &smokes[i+1];
	}
	smokes[MAX_SMOKE_PARTICLES-1].next = NULL;
	freeSmokes = &smokes[0];
	numActiveSmokes = 0;

	activeStages.Clear();

	memset( &renderEntity, 0, sizeof( renderEntity ) );

	renderEntity.bounds.Clear();
	renderEntity.axis = mat3_identity;
	renderEntity.shaderParms[ SHADERPARM_RED ] = 1;
	renderEntity.shaderParms[ SHADERPARM_GREEN ] = 1;
	renderEntity.shaderParms[ SHADERPARM_BLUE ] = 1;
	renderEntity.shaderParms[3] = 1;

	renderEntity.hModel = renderModelManager->AllocModel();
	renderEntity.hModel->InitEmpty( smokeParticle_SnapshotName );

	renderEntity.noShadow = true;

	// cover the whole world, deathwalk included
	renderEntity.bounds.AddPoint( idVec3( -100000, -100000, -100000 ) );
	renderEntity.bounds.AddPoint( idVec3( 100000, 100000, 150000 ) );

	renderEntity.callback = hhRenderDemoSmokeParticles::ModelCallback;

	currentParticleTime = -1;
	initialized = true;
}

/*
================
RenderDemoSmokeShutdown
================
*/
void RenderDemoSmokeShutdown( void ) {
	g_rdSmokeParticles.Shutdown();
}

/*
==============
ProcessDemoCommand
==============
*/
extern bool g_scratchRendering;
extern const char *g_rdRenderScratch;	// HUMANHEAD
extern int g_rdRenderCrop[3];			// HUMANHEAD
extern bool g_rdRenderUncrop;			// HUMANHEAD

bool		idRenderWorldLocal::ProcessDemoCommand( idDemoFile *readDemo, renderView_t *renderView, int *demoTimeOffset ) {
	PROFILE_SCOPE( "ProcessDemoCommand", PROFMASK_NORMAL );

	if ( !readDemo ) {
		return false;
	}

	demoCommand_t	dc;
	qhandle_t		h;

	if ( !readDemo->ReadInt( (int&)dc ) ) {
		// a demoShot may not have an endFrame, but it is still valid
		return false;
	}

	switch( dc ) {
	case DC_LOADMAP:
		// read the initial data
		demoHeader_t	header;

		readDemo->ReadInt( header.version );
		readDemo->ReadInt( header.sizeofRenderEntity );
		readDemo->ReadInt( header.sizeofRenderLight );
		for ( int i = 0; i < 256; i++ )
			readDemo->ReadChar( header.mapname[i] );
		// the internal version value got replaced by DS_VERSION at toplevel
		if ( header.version != 4 ) {
				common->Error( "Demo version mismatch.\n" );
		}

		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_LOADMAP: %s\n", header.mapname );
		}

		// HUMANHEAD: deathwalk map, demo smoke and game portals
		session->SetDeathwalkMapForMap();
		session->EnsureDeathwalkMapExists();
		session->AddDeathwalkServerInfo();

		g_rdSmokeParticles.Init();

		InitFromMap( header.mapname );

		{
			// the game portals come from the .map file; parse it without precaching
			bool precache = com_precache.GetBool();
			com_precache.SetBool( false );
			idMapFile *mapFile = new idMapFile;
			if ( !mapFile->Parse( idStr( header.mapname ) + ".map" ) ) {
				delete mapFile;
				common->Error( "Couldn't load map: %s\n", header.mapname );
			}
			RegisterGamePortals( mapFile );
			com_precache.SetBool( precache );
			delete mapFile;
		}
		LevelInitSoundAreas();
		uiManager->StartReadingDemo( readDemo );
		// HUMANHEAD END

		break;

	case DC_RENDERVIEW: {
		PROFILE_SCOPE( "DemoRenderView", PROFMASK_NORMAL );
		readDemo->ReadInt( renderView->viewID );
		readDemo->ReadInt( renderView->x );
		readDemo->ReadInt( renderView->y );
		readDemo->ReadInt( renderView->width );
		readDemo->ReadInt( renderView->height );
		readDemo->ReadFloat( renderView->fov_x );
		readDemo->ReadFloat( renderView->fov_y );
		readDemo->ReadVec3( renderView->vieworg );
		readDemo->ReadMat3( renderView->viewaxis );
		readDemo->ReadBool( renderView->cramZNear );
		readDemo->ReadBool( renderView->forceUpdate );
		// binary compatibility with win32 padded structures
		char tmp;
		readDemo->ReadChar( tmp );
		readDemo->ReadChar( tmp );
		readDemo->ReadInt( renderView->time );
		for ( int i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ )
			readDemo->ReadFloat( renderView->shaderParms[i] );

		if ( !readDemo->ReadInt( (int&)renderView->globalMaterial ) ) {
			 return false;
		 }

		// HUMANHEAD: the scope and shuttle view flags travel with the view
		bool view;
		readDemo->Read( &view, 1 );
		renderSystem->SetScopeView( view );
		readDemo->Read( &view, 1 );
		renderSystem->SetShuttleView( view );

		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_RENDERVIEW: %i\n", renderView->time );
		}

		// HUMANHEAD: optionally widen the recorded field of view for other aspect ratios
		if ( r_demoAspectHack.GetInteger() == 2 ) {
			float fovX = renderView->fov_y / 9.0f + renderView->fov_y + renderView->fov_x / 16.0f + renderView->fov_x / renderView->fov_y;
			float x = 640.0f / tan( fovX / 360.0f * idMath::PI );
			float y = atan2( 480.0f, x );
			float fovY = y * 360.0f / idMath::PI;
			renderView->fov_x = fovX;
			renderView->fov_y = fovY;
		} else if ( r_demoAspectHack.GetInteger() ) {
			float fovY = renderView->fov_y;
			float x = 9.0f / tan( fovY / 360.0f * idMath::PI );
			float fovX = atan2( 16.0f, x ) * 360.0f / idMath::PI;
			if ( renderView->fov_x > fovX ) {
				fovX = renderView->fov_x;
				x = 16.0f / tan( fovX / 360.0f * idMath::PI );
				fovY = atan2( 9.0f, x ) * 360.0f / idMath::PI;
			}
			renderView->fov_x = fovX;
			renderView->fov_y = fovY;
		}
		// HUMANHEAD END
		return false;
	}

	case DC_UPDATE_ENTITYDEF:
		ReadRenderEntity();
		break;

	case DC_DELETE_ENTITYDEF:
		if ( !readDemo->ReadInt( h ) ) {
			return false;
		}
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_DELETE_ENTITYDEF: %i\n", h );
		}
		FreeEntityDef( h );
		break;

	case DC_UPDATE_LIGHTDEF:
		ReadRenderLight();
		break;

	case DC_DELETE_LIGHTDEF:
		if ( !readDemo->ReadInt( h ) ) {
			return false;
		}
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_DELETE_LIGHTDEF: %i\n", h );
		}
		FreeLightDef( h );
		break;

	// HUMANHEAD: Prey demo commands
	case DC_PROJECT_DECAL: {
		PROFILE_SCOPE( "DemoProjectDecal", PROFMASK_NORMAL );
		int				entityHandle;
		idVec5			point;
		int				numPoints;
		bool			parallel;
		int				startTime;
		idFixedWinding	winding;
		idVec3			projectionOrigin;
		float			fadeDepth;
		bool			hasMaterial;
		const idMaterial *material;

		readDemo->ReadInt( entityHandle );
		readDemo->ReadInt( numPoints );
		for ( int i = 0; i < numPoints; i++ ) {
			readDemo->Read( point.ToFloatPtr(), sizeof( idVec5 ) );
			winding.AddPoint( point );
		}
		readDemo->ReadVec3( projectionOrigin );
		readDemo->ReadBool( parallel );
		readDemo->ReadFloat( fadeDepth );
		readDemo->ReadInt( startTime );
		readDemo->ReadBool( hasMaterial );
		material = NULL;
		if ( hasMaterial ) {
			material = declManager->FindMaterial( readDemo->ReadHashString() );
		}
		if ( entityHandle == -1 ) {
			ProjectDecalOntoWorld( winding, projectionOrigin, parallel, fadeDepth, material, renderView->time + startTime );
		} else {
			ProjectDecal( entityHandle, winding, projectionOrigin, parallel, fadeDepth, material, renderView->time + startTime );
		}
		return false;
	}

	case DC_LOG_VIEW_RENDER:
		readDemo->ReadBool( g_scratchRendering );
		return false;

	case DC_SMOKE_EVENT: {
		PROFILE_SCOPE( "DemoEmitSmoke", PROFMASK_NORMAL );
		int			systemTimeOffset;
		float		diversity;
		idVec3		origin;
		idMat3		axis;

		const idDeclParticle *smoke = static_cast<const idDeclParticle *>( declManager->FindType( DECL_PARTICLE, readDemo->ReadHashString() ) );
		readDemo->ReadInt( systemTimeOffset );
		readDemo->ReadFloat( diversity );
		readDemo->ReadFloat( origin.x );
		readDemo->ReadFloat( origin.y );
		readDemo->ReadFloat( origin.z );
		readDemo->ReadFloat( axis[0].x );
		readDemo->ReadFloat( axis[0].y );
		readDemo->ReadFloat( axis[0].z );
		readDemo->ReadFloat( axis[1].x );
		readDemo->ReadFloat( axis[1].y );
		readDemo->ReadFloat( axis[1].z );
		readDemo->ReadFloat( axis[2].x );
		readDemo->ReadFloat( axis[2].y );
		readDemo->ReadFloat( axis[2].z );
		if ( !smoke ) {
			return false;
		}
		g_rdSmokeParticles.EmitSmoke( smoke, renderView->time - systemTimeOffset, diversity, origin, axis );
		return false;
	}
	// HUMANHEAD END

	case DC_CAPTURE_RENDER: {
		PROFILE_SCOPE( "DemoCaptureRender", PROFMASK_NORMAL );
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_CAPTURE_RENDER\n" );
		}
		// HUMANHEAD: while scratch rendering, the session captures after the frame
		g_rdRenderScratch = readDemo->ReadHashString();
		if ( !g_scratchRendering ) {
			renderSystem->CaptureRenderToImage( g_rdRenderScratch );
			g_rdRenderScratch = NULL;
		}
		break;
	}

	case DC_CROP_RENDER:
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_CROP_RENDER\n" );
		}
		// HUMANHEAD: while scratch rendering, the session crops before it captures
		readDemo->ReadInt( g_rdRenderCrop[0] );
		readDemo->ReadInt( g_rdRenderCrop[1] );
		readDemo->ReadInt( g_rdRenderCrop[2] );
		if ( !g_scratchRendering ) {
			renderSystem->CropRenderSize( g_rdRenderCrop[0], g_rdRenderCrop[1], g_rdRenderCrop[2] != 0 );
		}
		break;

	case DC_UNCROP_RENDER:
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_UNCROP\n" );
		}
		if ( g_scratchRendering ) {	// HUMANHEAD: the session uncrops after the capture
			g_rdRenderUncrop = true;
		} else {
			renderSystem->UnCrop();
		}
		break;

	case DC_GUI_MODEL:
		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_GUI_MODEL\n" );
		}
		tr.demoGuiModel->ReadFromDemo( readDemo );
		break;

	case DC_DEFINE_MODEL:
		{
		PROFILE_SCOPE( "DemoDefineModel", PROFMASK_NORMAL );
		idRenderModel	*model = renderModelManager->AllocModel();
		model->ReadFromDemoFile( session->readDemo );
		// add to model manager, so we can find it
		renderModelManager->AddModel( model );

		// save it in the list to free when clearing this map
		localModels.Append( model );

		if ( r_showDemo.GetBool() ) {
			common->Printf( "DC_DEFINE_MODEL\n" );
		}
		break;
		}

	case DC_SET_PORTAL_STATE:
		{
			int		data[2];
			readDemo->ReadInt( data[0] );
			readDemo->ReadInt( data[1] );
			SetPortalState( data[0], data[1] );
			if ( r_showDemo.GetBool() ) {
				common->Printf( "DC_SET_PORTAL_STATE: %i %i\n", data[0], data[1] );
			}
		}
		
		break;

	case DC_END_FRAME:
		readDemo->FrameRead();	// HUMANHEAD
		return true;

	default:
		common->Error( "Bad token in demo stream" );
	}

	return false;
}

/*
================
WriteLoadMap
================
*/
void	idRenderWorldLocal::WriteLoadMap() {

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_LOADMAP );

	demoHeader_t	header;
	strncpy( header.mapname, mapName.c_str(), sizeof( header.mapname ) - 1 );
	header.version = 4;
	header.sizeofRenderEntity = sizeof( renderEntity_t );
	header.sizeofRenderLight = sizeof( renderLight_t );
	session->writeDemo->WriteInt( header.version );
	session->writeDemo->WriteInt( header.sizeofRenderEntity );
	session->writeDemo->WriteInt( header.sizeofRenderLight );
	for ( int i = 0; i < 256; i++ )
		session->writeDemo->WriteChar( header.mapname[i] );
	
	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_DELETE_LIGHTDEF: %s\n", mapName.c_str() );
	}
}

/*
================
WriteVisibleDefs

================
*/
void	idRenderWorldLocal::WriteVisibleDefs( const viewDef_t *viewDef ) {
	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	// make sure all necessary entities and lights are updated
	for ( viewEntity_t *viewEnt = viewDef->viewEntitys ; viewEnt ; viewEnt = viewEnt->next ) {
		idRenderEntityLocal *ent = viewEnt->entityDef;

		if ( ent->archived && !ent->callbackChanged ) {	// HUMANHEAD: callbackChanged
			// still up to date
			continue;
		}

		// write it out
		WriteRenderEntity( ent->index, &ent->parms );
		ent->archived = true;
		ent->callbackChanged = false;	// HUMANHEAD
	}

	for ( viewLight_t *viewLight = viewDef->viewLights ; viewLight ; viewLight = viewLight->next ) {
		idRenderLightLocal *light = viewLight->lightDef;

		if ( light->archived ) {
			// still up to date
			continue;
		}
		// write it out
		WriteRenderLight( light->index, &light->parms );
		light->archived = true;
	}
}


/*
================
WriteRenderView
================
*/
void	idRenderWorldLocal::WriteRenderView( const renderView_t *renderView ) {
	int i;

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}
	
	// write the actual view command
	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_RENDERVIEW );
	session->writeDemo->WriteInt( renderView->viewID );
	session->writeDemo->WriteInt( renderView->x );
	session->writeDemo->WriteInt( renderView->y );
	session->writeDemo->WriteInt( renderView->width );
	session->writeDemo->WriteInt( renderView->height );
	session->writeDemo->WriteFloat( renderView->fov_x );
	session->writeDemo->WriteFloat( renderView->fov_y );
	session->writeDemo->WriteVec3( renderView->vieworg );
	session->writeDemo->WriteMat3( renderView->viewaxis );
	session->writeDemo->WriteBool( renderView->cramZNear );
	session->writeDemo->WriteBool( renderView->forceUpdate );
	// binary compatibility with old win32 version writing padded structures directly to disk
	session->writeDemo->WriteUnsignedChar( 0 );
	session->writeDemo->WriteUnsignedChar( 0 );
	session->writeDemo->WriteInt( renderView->time );
	for ( i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ )
		session->writeDemo->WriteFloat( renderView->shaderParms[i] );
	session->writeDemo->WriteInt( (int&)renderView->globalMaterial );
	// HUMANHEAD: scope and shuttle view state
	bool view = renderSystem->IsScopeView();
	session->writeDemo->Write( &view, sizeof( view ) );
	view = renderSystem->IsShuttleView();
	session->writeDemo->Write( &view, sizeof( view ) );
	// HUMANHEAD END
	
	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_RENDERVIEW: %i\n", renderView->time );
	}
}

/*
================
WriteFreeEntity
================
*/
void	idRenderWorldLocal::WriteFreeEntity( qhandle_t handle ) {

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_DELETE_ENTITYDEF );
	session->writeDemo->WriteInt( handle );

	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_DELETE_ENTITYDEF: %i\n", handle );
	}
}

/*
================
WriteFreeLightEntity
================
*/
void	idRenderWorldLocal::WriteFreeLight( qhandle_t handle ) {

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_DELETE_LIGHTDEF );
	session->writeDemo->WriteInt( handle );

	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_DELETE_LIGHTDEF: %i\n", handle );
	}
}

/*
================
WriteRenderLight
================
*/
void	idRenderWorldLocal::WriteRenderLight( qhandle_t handle, const renderLight_t *light ) {

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_UPDATE_LIGHTDEF );
	session->writeDemo->WriteInt( handle );

	session->writeDemo->WriteMat3( light->axis );
	session->writeDemo->WriteVec3( light->origin );
	session->writeDemo->WriteInt( light->suppressLightInViewID );
	session->writeDemo->WriteInt( light->allowLightInViewID );
	session->writeDemo->WriteBool( light->noShadows );
	session->writeDemo->WriteBool( light->noSpecular );
	session->writeDemo->WriteBool( light->lowSkippable );	// HUMANHEAD
	session->writeDemo->WriteBool( light->pointLight );
	session->writeDemo->WriteBool( light->parallel );
	session->writeDemo->WriteVec3( light->lightRadius );
	session->writeDemo->WriteVec3( light->lightCenter );
	session->writeDemo->WriteVec3( light->target );
	session->writeDemo->WriteVec3( light->right );
	session->writeDemo->WriteVec3( light->up );
	session->writeDemo->WriteVec3( light->start );
	session->writeDemo->WriteVec3( light->end );
	session->writeDemo->WriteInt( (int&)light->prelightModel );
	session->writeDemo->WriteInt( light->lightId );
	session->writeDemo->WriteInt( (int&)light->shader );
	for ( int i = 0; i < MAX_ENTITY_SHADER_PARMS; i++)
		session->writeDemo->WriteFloat( light->shaderParms[i] );
	session->writeDemo->WriteInt( (int&)light->referenceSound );

	if ( light->prelightModel ) {
		session->writeDemo->WriteHashString( light->prelightModel->Name() );
	}
	if ( light->shader ) {
		session->writeDemo->WriteHashString( light->shader->GetName() );
	}
	if ( light->referenceSound ) {
		int	index = light->referenceSound->Index();
		session->writeDemo->WriteInt( index );
	}

	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_UPDATE_LIGHTDEF: %i\n", handle );
	}
}

/*
================
ReadRenderLight
================
*/
void	idRenderWorldLocal::ReadRenderLight( ) {
	PROFILE_SCOPE( "DemoLightDef", PROFMASK_NORMAL );

	renderLight_t	light;
	int				index;

	session->readDemo->ReadInt( index );
	if ( index < 0 ) {
		common->Error( "ReadRenderLight: index < 0 " );
	}

	session->readDemo->ReadMat3( light.axis );
	session->readDemo->ReadVec3( light.origin );
	session->readDemo->ReadInt( light.suppressLightInViewID );
	session->readDemo->ReadInt( light.allowLightInViewID );
	session->readDemo->ReadBool( light.noShadows );
	session->readDemo->ReadBool( light.noSpecular );
	session->readDemo->ReadBool( light.lowSkippable );	// HUMANHEAD
	session->readDemo->ReadBool( light.pointLight );
	session->readDemo->ReadBool( light.parallel );
	session->readDemo->ReadVec3( light.lightRadius );
	session->readDemo->ReadVec3( light.lightCenter );
	session->readDemo->ReadVec3( light.target );
	session->readDemo->ReadVec3( light.right );
	session->readDemo->ReadVec3( light.up );
	session->readDemo->ReadVec3( light.start );
	session->readDemo->ReadVec3( light.end );
	session->readDemo->ReadInt( (int&)light.prelightModel );
	session->readDemo->ReadInt( light.lightId );
	session->readDemo->ReadInt( (int&)light.shader );
	for ( int i = 0; i < MAX_ENTITY_SHADER_PARMS; i++)
		session->readDemo->ReadFloat( light.shaderParms[i] );
	session->readDemo->ReadInt( (int&)light.referenceSound );
	if ( light.prelightModel ) {
		light.prelightModel = renderModelManager->FindModel( session->readDemo->ReadHashString() );
	}
	if ( light.shader ) {
		light.shader = declManager->FindMaterial( session->readDemo->ReadHashString() );
	}
	if ( light.referenceSound ) {
		int	index;
		session->readDemo->ReadInt( index );
		light.referenceSound = session->sw->EmitterForIndex( index );
	}

	UpdateLightDef( index, &light );

	if ( r_showDemo.GetBool() ) {
		common->Printf( "DC_UPDATE_LIGHTDEF: %i\n", index );
	}
}

/*
================
WriteRenderEntity
================
*/
void	idRenderWorldLocal::WriteRenderEntity( qhandle_t handle, const renderEntity_t *ent ) {

	// only the main renderWorld writes stuff to demos, not the wipes or
	// menu renders
	if ( this != session->rw ) {
		return;
	}

	// HUMANHEAD: entities flagged out of render demos are not written
	if ( ent->notInRenderDemos ) {
		return;
	}

	session->writeDemo->WriteInt( DS_RENDER );
	session->writeDemo->WriteInt( DC_UPDATE_ENTITYDEF );
	session->writeDemo->WriteInt( handle );
	
	session->writeDemo->WriteInt( (int&)ent->hModel );
	session->writeDemo->WriteInt( ent->entityNum );
	session->writeDemo->WriteInt( ent->bodyId );
	session->writeDemo->WriteVec3( ent->bounds[0] );
	session->writeDemo->WriteVec3( ent->bounds[1] );
	session->writeDemo->WriteInt( (int&)ent->callback );
	session->writeDemo->WriteInt( (int&)ent->callbackData );
	session->writeDemo->WriteInt( ent->suppressSurfaceInViewID );
	session->writeDemo->WriteInt( ent->suppressShadowInViewID );
	session->writeDemo->WriteInt( ent->suppressShadowInLightID );
	session->writeDemo->WriteInt( ent->allowSurfaceInViewID );
	session->writeDemo->WriteVec3( ent->origin );
	session->writeDemo->WriteMat3( ent->axis );
	session->writeDemo->WriteInt( (int&)ent->customShader );
	session->writeDemo->WriteInt( (int&)ent->referenceShader );
	session->writeDemo->WriteInt( (int&)ent->customSkin );
	session->writeDemo->WriteInt( (int&)ent->referenceSound );
	for ( int i = 0; i < MAX_ENTITY_SHADER_PARMS; i++ )
		session->writeDemo->WriteFloat( ent->shaderParms[i] );
	for ( int i = 0; i < MAX_RENDERENTITY_GUI; i++ )
		session->writeDemo->WriteInt( (int&)ent->gui[i] );
	session->writeDemo->WriteInt( (int&)ent->remoteRenderView );
	session->writeDemo->WriteInt( ent->numJoints );
	session->writeDemo->WriteInt( (int&)ent->joints );
	session->writeDemo->WriteFloat( ent->modelDepthHack );
	session->writeDemo->WriteBool( ent->noSelfShadow );
	session->writeDemo->WriteBool( ent->noShadow );
	session->writeDemo->WriteBool( ent->noDynamicInteractions );
	session->writeDemo->WriteBool( ent->weaponDepthHack );
	session->writeDemo->WriteBool( ent->forceUpdate );
	// HUMANHEAD: Prey's render entity fields
	session->writeDemo->WriteInt( (int&)ent->declBeam );
	session->writeDemo->WriteInt( (int&)ent->beamNodes );
	session->writeDemo->WriteBool( ent->onlyVisibleInSpirit );
	session->writeDemo->WriteBool( ent->onlyInvisibleInSpirit );
	session->writeDemo->WriteFloat( ent->eyeDistance );
	session->writeDemo->WriteBool( ent->notInRenderDemos );
	session->writeDemo->WriteBool( ent->lowSkippable );

	if ( ent->customShader ) {
		session->writeDemo->WriteHashString( ent->customShader->GetName() );
	}
	if ( ent->customSkin ) {
		session->writeDemo->WriteHashString( ent->customSkin->GetName() );
	}
	if ( ent->hModel ) {
		session->writeDemo->WriteHashString( ent->hModel->Name() );

		// HUMANHEAD: a model the game rebuilds itself is written out surface by surface
		bool present;
		if ( ent->hModel->IsGameUpdatedModel() ) {
			idList<modelSurface_t> &surfaces = ent->hModel->GetSurfaces();
			present = true;
			session->writeDemo->Write( &present, sizeof( present ) );
			int numSurfaces = surfaces.Num();
			session->writeDemo->WriteInt( numSurfaces );
			for ( int i = 0; i < numSurfaces; i++ ) {
				session->writeDemo->WriteInt( surfaces[i].id );
				if ( surfaces[i].shader ) {
					present = true;
					session->writeDemo->Write( &present, sizeof( present ) );
					session->writeDemo->WriteHashString( surfaces[i].shader->GetName() );
				} else {
					present = false;
					session->writeDemo->Write( &present, sizeof( present ) );
				}
				if ( surfaces[i].geometry ) {
					present = true;
					session->writeDemo->Write( &present, sizeof( present ) );
					const srfTriangles_t *tri = surfaces[i].geometry;
					session->writeDemo->WriteVec3( tri->bounds[0] );
					session->writeDemo->WriteVec3( tri->bounds[1] );
					session->writeDemo->WriteInt( tri->ambientViewCount );
					session->writeDemo->WriteBool( tri->generateNormals );
					session->writeDemo->WriteBool( tri->tangentsCalculated );
					session->writeDemo->WriteBool( tri->facePlanesCalculated );
					session->writeDemo->WriteBool( tri->perfectHull );
					session->writeDemo->WriteBool( tri->deformedSurface );
					session->writeDemo->WriteInt( tri->numVerts );
					session->writeDemo->WriteInt( tri->numIndexes );
					session->writeDemo->WriteInt( tri->numMirroredVerts );
					session->writeDemo->WriteInt( tri->numDupVerts );
					session->writeDemo->WriteInt( tri->numSilEdges );
					session->writeDemo->WriteInt( tri->numShadowIndexesNoFrontCaps );
					session->writeDemo->WriteInt( tri->numShadowIndexesNoCaps );
					session->writeDemo->WriteInt( tri->shadowCapPlaneBits );
					for ( int j = 0; j < tri->numVerts; j++ ) {
						session->writeDemo->WriteVec3( tri->verts[j].xyz );
						session->writeDemo->WriteVec2( tri->verts[j].st );
						session->writeDemo->WriteVec3( tri->verts[j].normal );
						session->writeDemo->WriteVec3( tri->verts[j].tangents[0] );
						session->writeDemo->WriteVec3( tri->verts[j].tangents[1] );
						session->writeDemo->WriteUnsignedChar( tri->verts[j].color[0] );
						session->writeDemo->WriteUnsignedChar( tri->verts[j].color[1] );
						session->writeDemo->WriteUnsignedChar( tri->verts[j].color[2] );
						session->writeDemo->WriteUnsignedChar( tri->verts[j].color[3] );
					}
					for ( int j = 0; j < tri->numIndexes; j++ ) {
						session->writeDemo->WriteInt( tri->indexes[j] );
					}
				} else {
					present = false;
					session->writeDemo->Write( &present, sizeof( present ) );
				}
			}
		} else {
			present = false;
			session->writeDemo->Write( &present, sizeof( present ) );
		}
	}
	if ( ent->referenceShader ) {
		session->writeDemo->WriteHashString( ent->referenceShader->GetName() );
	}
	if ( ent->referenceSound ) {
		int	index = ent->referenceSound->Index();
		session->writeDemo->WriteInt( index );
	}
	if ( ent->numJoints ) {
		for ( int i = 0; i < ent->numJoints; i++) {
			float *data = ent->joints[i].ToFloatPtr();
			for ( int j = 0; j < 12; ++j)
				session->writeDemo->WriteFloat( data[j] );
		}
	}

	// HUMANHEAD: beams, the remote view, the guis and the overlay go into the demo too
	if ( ent->declBeam ) {
		session->writeDemo->WriteHashString( ent->declBeam->GetName() );
	}
	if ( ent->beamNodes ) {
		for ( int i = 0; i < ent->declBeam->numBeams; i++ ) {
			for ( int j = 0; j < MAX_BEAM_NODES; j++ ) {
				session->writeDemo->WriteVec3( ent->beamNodes[i].nodes[j] );
			}
		}
	}

	if ( ent->remoteRenderView ) {
		session->writeDemo->WriteInt( ent->remoteRenderView->viewID );
		session->writeDemo->WriteInt( ent->remoteRenderView->x );
		session->writeDemo->WriteInt( ent->remoteRenderView->y );
		session->writeDemo->WriteInt( ent->remoteRenderView->width );
		session->writeDemo->WriteInt( ent->remoteRenderView->height );
		session->writeDemo->WriteFloat( ent->remoteRenderView->fov_x );
		session->writeDemo->WriteFloat( ent->remoteRenderView->fov_y );
		session->writeDemo->WriteVec3( ent->remoteRenderView->vieworg );
		session->writeDemo->WriteMat3( ent->remoteRenderView->viewaxis );
		session->writeDemo->WriteInt( ent->remoteRenderView->time );
		for ( int i = 0; i < MAX_GLOBAL_SHADER_PARMS; i++ ) {
			session->writeDemo->WriteFloat( ent->remoteRenderView->shaderParms[i] );
		}
	}

	for ( int i = 0; i < MAX_RENDERENTITY_GUI; i++ ) {
		if ( ent->gui[i] ) {
			session->writeDemo->WriteHashString( ent->gui[i]->Name() );
			ent->gui[i]->WriteToDemoFile( session->writeDemo );
		}
	}

	idRenderEntityLocal *def = entityDefs[handle];
	bool hasOverlay = ( def->overlay != NULL );
	session->writeDemo->Write( &hasOverlay, sizeof( hasOverlay ) );
	if ( def->overlay ) {
		def->overlay->WriteToDemoFile( session->writeDemo );
	}

	// RENDERDEMO_VERSION >= 2 ( Doom3 1.2 )
	session->writeDemo->WriteInt( ent->timeGroup );

	if ( r_showDemo.GetBool() ) {
		common->Printf( "write DC_UPDATE_ENTITYDEF: %i = %s\n", handle, ent->hModel ? ent->hModel->Name() : "NULL" );
	}
}
