/*
===========================================================================

HUMANHEAD: CPU model deformations driven by renderEntity shader parms
(SHADERPARM_ANY_DEFORM and its two parameters).

Not part of the Doom 3 GPL release. Written from the Mac binary of Prey 1.2;
the file name and local names are UNVERIFIED.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "tr_local.h"
#include "Model_local.h"

static idRandom randomMac;	// name from the binary

idCVar r_skipDeformations( "r_skipDeformations", "0", CVAR_RENDERER | CVAR_BOOL, "skips dynamic model deformations" );
idCVar r_debugDeformations( "r_debugDeformations", "0", CVAR_RENDERER | CVAR_BOOL, "generic var for deformation debugging" );


static const char *HH_InstanceName = "Instance";

/*
=================
HH_DeformSquish

Flattens everything above a height, optionally with random jitter.
=================
*/
void HH_DeformSquish( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float jitter = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float height = ent->bounds[0].z + ( ent->bounds[1].z - ent->bounds[0].z ) * ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];

	if ( jitter != 0.0f ) {
		for ( int i = 0; i < tri->numVerts; i++ ) {
			if ( tri->verts[i].xyz.z > height ) {
				tri->verts[i].xyz.z = height + randomMac.RandomFloat() * jitter;
			}
		}
	} else {
		for ( int i = 0; i < tri->numVerts; i++ ) {
			if ( tri->verts[i].xyz.z > height ) {
				tri->verts[i].xyz.z = height;
			}
		}
	}
}

/*
=================
HH_DeformMelt
=================
*/
void HH_DeformMelt( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float wave = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float minZ = ent->bounds[0].z;
	float time = 5.0f * tr.frameShaderTime;
	float height = minZ + amount * ( ent->bounds[1].z - minZ );

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idDrawVert *v = &tri->verts[i];
		float z = v->xyz.z;
		float newZ = ( (float)( ( sin( ( time + v->xyz.x ) * 0.2f ) + cos( ( time + v->xyz.y ) * 0.2f ) ) * wave ) * ( 1.0f - amount ) + height ) * amount;
		newZ = newZ < 0.0f ? 0.0f : newZ;
		if ( z > newZ ) {
			v->xyz.z = newZ;
		}
	}
}

/*
=================
HH_EntityWantsDynamicModel
=================
*/
int HH_EntityWantsDynamicModel( const renderEntity_t *ent ) {	// HUMANHEAD: int, the caller tests all 32 bits
	return !r_skipDeformations.GetInteger() && ent->shaderParms[SHADERPARM_ANY_DEFORM] != 0.0f;
}

/*
=================
HH_DeformFatten

Pushes every vertex out along its normal.
=================
*/
void HH_DeformFatten( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] * ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	for ( int i = 0; i < tri->numVerts; i++ ) {
		tri->verts[i].xyz += tri->verts[i].normal * amount;
	}
}

/*
=================
HH_DeformScale
=================
*/
void HH_DeformScale( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float scale = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	if ( scale > 0.0f && scale != 1.0f ) {
		for ( int i = 0; i < tri->numVerts; i++ ) {
			tri->verts[i].xyz *= scale;
		}
	}
}

/*
=================
HH_DeformVertexColor

Sets every vertex to an opaque grey level.
=================
*/
void HH_DeformVertexColor( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float f = idMath::ClampFloat( 0.0f, 1.0f, ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] ) * 255.0f;
	byte c = (byte)f;
	dword color = ( 255 << 24 ) + ( c << 16 ) + ( c << 8 ) + c;
	for ( int i = 0; i < tri->numVerts; i++ ) {
		*(dword *)tri->verts[i].color = color;
	}
}

/*
=================
HH_DeformPod

Radial pulsing around the model's vertical axis.
=================
*/
void HH_DeformPod( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float speed = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float scale = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float radius = ent->bounds[1].LengthFast();
	float time = speed * tr.frameShaderTime;
	float offset = ( ent->origin.x + ent->origin.y + ent->origin.z ) * 0.2f;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 v = tri->verts[i].xyz * scale;
		float height = v.z;
		v.z = 0.0f;
		float len = 0.0f;
		float sqrLen = v.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			v.x *= invLen;
			v.y *= invLen;
			len = sqrLen * invLen;
		}
		float r = idMath::Sin( height * idMath::TWO_PI / radius + time + offset ) * 1.1f + len;
		tri->verts[i].xyz = idVec3( v.x * r, v.y * r, height );
	}
}

/*
=================
HH_DeformVibrate

Applies a random near-identity matrix.
=================
*/
void HH_DeformVibrate( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	idMat3 mat = mat3_identity;
	for ( int i = 0; i < 3; i++ ) {
		for ( int j = 0; j < 3; j++ ) {
			mat[i][j] += randomMac.CRandomFloat() * amount;
		}
	}
	for ( int i = 0; i < tri->numVerts; i++ ) {
		tri->verts[i].xyz = tri->verts[i].xyz * mat;
	}
}

/*
=================
HH_DeformTurbulent

Swirls the texture coordinates.
=================
*/
void HH_DeformTurbulent( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float time = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] * tr.frameShaderTime;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		float phase = ( tri->verts[i].xyz.x * 0.003f + tri->verts[i].xyz.y * 0.007f + tri->verts[i].xyz.z * 0.011f ) * 10.0f + time + time;
		tri->verts[i].st.x += idMath::Sin( phase ) * amplitude;
		tri->verts[i].st.y += idMath::Sin( phase + 0.5f ) * amplitude;
	}
}

/*
=================
HH_DeformPinchPoint

Squeezes the model toward a point on its x axis.
=================
*/
void HH_DeformPinchPoint( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	idBounds tmp;
	float pinchX = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	idBounds bounds = ent->bounds;
	float width = ( bounds[1].x - bounds[0].x ) * 0.2f;
	idVec3 center = bounds.GetCenter();
	idVec3 pinch( pinchX, center.y, center.z );
	idVec3 offset( vec3_origin.x - pinch.x, vec3_origin.y - pinch.y, vec3_origin.z - pinch.z );
	idVec3 end = ( center + idVec3( bounds[1].x, 0.0f, 0.0f ) ) * ent->axis;
	idVec3 start = ( center + idVec3( bounds[0].x, 0.0f, 0.0f ) ) * ent->axis;

	if ( r_debugDeformations.GetBool() && view && view->renderWorld ) {
		tmp.FromTransformedBounds( bounds, vec3_origin, ent->axis );
		idBounds worldBounds = tmp;
		view->renderWorld->DebugBounds( colorBlue, worldBounds, ent->origin, 0 );
		view->renderWorld->DebugArrow( colorYellow, ent->origin + start, ent->origin + end, 5, 0 );
		view->renderWorld->DebugAxis( pinch, mat3_identity );
	}

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 p = tri->verts[i].xyz + offset;
		float dist = idMath::Fabs( p.x );
		if ( width > dist ) {
			float scale = dist / width;
			p.y *= scale;
			p.z *= scale;
		}
		tri->verts[i].xyz = p - offset;
	}
}

/*
=================
HH_DeformSphere

Blends every vertex toward a sphere of the given radius.
=================
*/
void HH_DeformSphere( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float radius = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 dir;
		dir.x = tri->verts[i].xyz.x;
		dir.y = tri->verts[i].xyz.y;
		dir.z = tri->verts[i].xyz.z;
		float len = 0.0f;
		float sqrLen = dir.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			dir *= invLen;
			len = sqrLen * invLen;
		}
		tri->verts[i].xyz += dir * ( ( radius - len ) * amount );
	}
}

/*
=================
HH_DeformRipple

Radial ripple travelling up the model's vertical axis.
=================
*/
void HH_DeformRipple( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float speed = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float radius = ent->bounds[1].LengthFast();
	float time = speed * tr.frameShaderTime;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 v = tri->verts[i].xyz;
		float height = v.z;
		v.z = 0.0f;
		float len = 0.0f;
		float sqrLen = v.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			v.x *= invLen;
			v.y *= invLen;
			len = sqrLen * invLen;
		}
		float r = idMath::Sin( height * idMath::TWO_PI / radius + time ) * amplitude + len;
		tri->verts[i].xyz = idVec3( v.x * r, v.y * r, height );
	}
}

/*
=================
HH_DeformRippleCenter

Ripple around the centre of the bounds, fading out toward the edge.
=================
*/
void HH_DeformRippleCenter( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float time = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] * tr.frameShaderTime;
	float falloff;
	idVec3 center = ent->bounds.GetCenter();
	float radius = ( ent->bounds[1] - center ).LengthFast();
	float invRadius = 1.0f / radius;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 v = tri->verts[i].xyz - center;
		falloff = 1.0f - v.LengthFast() * invRadius;
		float height = v.z;
		v.z = 0.0f;
		float len = 0.0f;
		float sqrLen = v.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			v.x *= invLen;
			v.y *= invLen;
			len = sqrLen * invLen;
		}
		float r = idMath::Sin( height * idMath::TWO_PI / radius + time ) * amplitude * falloff * falloff + len;
		tri->verts[i].xyz = idVec3( v.x * r, v.y * r, height ) + center;
	}
}


/*
=================
HH_DeformAlphaGlow

Pulses the model outward and sets a vertex glow that fades toward the edge
of the bounds.
=================
*/
void HH_DeformAlphaGlow( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float glow = ent->shaderParms[8];
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float time = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] * tr.frameShaderTime;
	idVec3 center = ent->bounds.GetCenter();
	float invRadius = 1.0f / ( ent->bounds[1] - center ).LengthFast();
	float pulse = ( idMath::Sin( time ) * 0.5f + 0.5f ) * amplitude;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		float f = 1.0f - ( tri->verts[i].xyz - center ).LengthFast() * invRadius;
		float val = ( idMath::Sin( i + time * 8.0f ) * 0.5f + 0.5f ) * glow * f * ( f * 255.0f );
		int ic;
		if ( val < 0.0f ) {
			ic = 0;
		} else if ( val > 255.0f ) {
			ic = -1;
		} else {
			ic = (int)val;
		}
		byte c = ic;
		*(dword *)tri->verts[i].color = ( c << 24 ) + ( c << 16 ) + ( c << 8 ) + c;
		tri->verts[i].xyz += tri->verts[i].normal * pulse;
	}
}

/*
=================
HH_DeformPlantSway

Bends the model along x or y, more the further a vertex is from the origin.
=================
*/
void HH_DeformPlantSway( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri, bool xAxis ) {
	float speed = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	idVec3 dir = xAxis ? idVec3( 1.0f, 0.0f, 0.0f ) : idVec3( 0.0f, 1.0f, 0.0f );
	float height = ent->bounds[1].LengthFast();
	float sway = idMath::Sin( speed * tr.frameShaderTime );

	for ( int i = 0; i < tri->numVerts; i++ ) {
		float len = 0.0f;
		float sqrLen = tri->verts[i].xyz.LengthSqr();
		if ( sqrLen != 0.0f ) {
			len = idMath::RSqrt( sqrLen ) * sqrLen;
		}
		tri->verts[i].xyz += dir * ( len / height ) * sway * amplitude;
	}
}

/*
=================
HH_DeformWindBlast

Random shake plus a gust along x that grows with distance from the origin.
=================
*/
void HH_DeformWindBlast( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	idMat3 mat;
	float strength = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float height = ent->bounds[1].LengthFast();

	mat = mat3_identity;
	float freq = amount * 7.5f;
	for ( int i = 0; i < 3; i++ ) {
		for ( int j = 0; j < 3; j++ ) {
			mat[i][j] += randomMac.CRandomFloat() * 0.035 * amount;
		}
	}

	float gust = ( idMath::Sin( freq * tr.frameShaderTime ) + strength ) * 5.5f;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		float len = 0.0f;
		float sqrLen = tri->verts[i].xyz.LengthSqr();
		if ( sqrLen != 0.0f ) {
			len = idMath::RSqrt( sqrLen ) * sqrLen;
		}
		tri->verts[i].xyz *= mat;
		tri->verts[i].xyz += idVec3( len / height * gust, 0.0f, 0.0f );
	}
}

/*
=================
HH_DeformFlatten

Scales the model's height, keeping each vertex at its original distance
from the origin.
=================
*/
void HH_DeformFlatten( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float amount = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1];

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 v;
		v.x = tri->verts[i].xyz.x;
		v.y = tri->verts[i].xyz.y;
		v.z = tri->verts[i].xyz.z;
		float len = v.LengthFast();
		v.z = amount * v.z;
		float sqrLen = v.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			v.x *= invLen;
			v.y *= invLen;
			v.z *= invLen;
		}
		v *= len;
		tri->verts[i].xyz = v;
	}
}

/*
=================
HH_DeformRays

Wobbles the vertex normals.
=================
*/
void HH_DeformRays( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float phase;
	float amplitude = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	float time = ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] * tr.frameShaderTime;

	for ( int i = 0; i < tri->numVerts; i++ ) {
		idVec3 n;
		n = tri->verts[i].normal;
		phase = time + i;
		n.x += idMath::Sin( 0.0f + phase ) * amplitude;
		n.y += idMath::Sin( phase + 0.3f ) * amplitude;
		n.z += idMath::Sin( 0.6f + phase ) * amplitude;
		float sqrLen = n.LengthSqr();
		if ( sqrLen != 0.0f ) {
			float invLen = idMath::RSqrt( sqrLen );
			n.x *= invLen;
			n.y *= invLen;
			n.z *= invLen;
		}
		tri->verts[i].normal = n;
	}
}

/*
=================
HH_DeformDeathEffect

Melts the model down into the floor over a time span.
parm1: start time in milliseconds, parm2: duration in milliseconds.
=================
*/
void HH_DeformDeathEffect( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	float now = SEC2MS( tr.frameShaderTime );
	float amount = 1.0f - ( now - ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM1] ) / ent->shaderParms[SHADERPARM_ANY_DEFORM_PARM2];
	if ( amount < 0.0f ) {
		amount = 0.0f;
	} else if ( amount >= 1.0f ) {
		return;
	}

	idBounds bounds;
	idVec3 p;
	bounds.Clear();
	for ( int i = 0; i < tri->numVerts; i++ ) {
		p = tri->verts[i].xyz * ent->axis;
		bounds.AddPoint( p );
	}

	float minZ = bounds[0].z;
	float height = bounds[1].z - minZ;
	float time = 5.0f * tr.frameShaderTime;
	float level = amount * height;

	if ( r_debugDeformations.GetBool() && view && view->renderWorld ) {
		view->renderWorld->DebugBounds( colorBlue, bounds, ent->origin, 0 );
		idVec3 start = ent->origin + idVec3( 0.0f, 0.0f, minZ );
		view->renderWorld->DebugArrow( colorYellow, start, start + idVec3( 0.0f, 0.0f, height ), 5, 0 );
		view->renderWorld->DebugArrow( colorRed, start, start + idVec3( 0.0f, 0.0f, level ), 5, 0 );
		bounds[0].z = minZ + level;
		bounds[1].z = bounds[0].z + 1.0f;
		view->renderWorld->DebugBounds( colorRed, bounds, ent->origin, 0 );
	}

	for ( int i = 0; i < tri->numVerts; i++ ) {
		p = tri->verts[i].xyz * ent->axis;
		float z = (float)( ( sin( ( time + p.x ) * 0.2f ) + cos( ( time + p.y ) * 0.2f ) ) * 10.0 ) * ( 1.0f - amount ) + level;
		z = Max( 0.0f, z * amount ) + minZ;
		if ( p.z > z ) {
			idVec3 start = ent->origin + p;
			p.z = z;
			if ( r_debugDeformations.GetBool() && view && view->renderWorld ) {
				view->renderWorld->DebugArrow( colorWhite, start, ent->origin + p, 1, 0 );
			}
			tri->verts[i].xyz = p * ent->axis.Inverse();
		}
	}
}

/*
=================
HH_DeformPortal

Pulls the far side of the model in as the viewer approaches.
=================
*/
void HH_DeformPortal( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri ) {
	idBounds bounds;
	bounds.Clear();
	if ( !view ) {
		return;
	}

	for ( int i = 0; i < tri->numVerts; i++ ) {
		bounds.AddPoint( tri->verts[i].xyz );
	}

	idVec3 worldCenter = ent->origin + bounds.GetCenter() * ent->axis;

	if ( r_debugDeformations.GetBool() && view->renderWorld ) {
		view->renderWorld->DebugArrow( colorRed, worldCenter - idVec3( 0.0f, 0.0f, 10.0f ), worldCenter, 5, 0 );
		view->renderWorld->DebugBounds( colorBlue, bounds, ent->origin, 0 );
	}

	idVec3 local = ( view->renderView.vieworg - ent->origin ) * ent->axis.Transpose() - bounds.GetCenter();

	float scale = 1.0f;
	for ( int j = 0; j < 3; j++ ) {
		float f = 1.0f - ( fabsf( local[j] ) - ( bounds[1][j] - bounds[0][j] ) * 0.5f ) * 0.0625f;
		scale = Min( idMath::ClampFloat( 0.1f, 1.0f, f ), scale );
	}

	for ( int i = 0; i < tri->numVerts; i++ ) {
		float d = tri->verts[i].xyz.x - bounds[1].x;
		if ( fabsf( d ) > ( bounds[1].x - bounds[0].x ) * 0.5f ) {
			tri->verts[i].xyz.x = bounds[1].x + d * scale;
		}
	}
}

/*
=================
HH_HandleDeformations

Applies the deformation selected by SHADERPARM_ANY_DEFORM to a copy of a
model surface.
=================
*/
void HH_HandleDeformations( const viewDef_t *view, const renderEntity_t *ent, srfTriangles_t *tri, modelSurface_t *surf ) {
	switch( (int)ent->shaderParms[SHADERPARM_ANY_DEFORM] ) {
		case DEFORMTYPE_SCALE:
			HH_DeformScale( view, ent, tri );
			break;
		case DEFORMTYPE_VERTEXCOLOR:
			HH_DeformVertexColor( view, ent, tri );
			break;
		case DEFORMTYPE_SPHERE:
			HH_DeformSphere( view, ent, tri );
			break;
		case DEFORMTYPE_RIPPLE:
			HH_DeformRipple( view, ent, tri );
			break;
		case DEFORMTYPE_PLANTSWAYX:
			HH_DeformPlantSway( view, ent, tri, true );
			break;
		case DEFORMTYPE_PLANTSWAYY:
			HH_DeformPlantSway( view, ent, tri, false );
			break;
		case DEFORMTYPE_FLATTEN:
			HH_DeformFlatten( view, ent, tri );
			break;
		case DEFORMTYPE_VIBRATE:
			HH_DeformVibrate( view, ent, tri );
			break;
		case DEFORMTYPE_SQUISH:
			HH_DeformSquish( view, ent, tri );
			break;
		case DEFORMTYPE_TURBULENT:
			HH_DeformTurbulent( view, ent, tri );
			break;
		case DEFORMTYPE_RAYS:
			HH_DeformRays( view, ent, tri );
			break;
		case DEFORMTYPE_ALPHAGLOW:
			HH_DeformAlphaGlow( view, ent, tri );
			break;
		case DEFORMTYPE_FATTEN:
			HH_DeformFatten( view, ent, tri );
			break;
		case DEFORMTYPE_RIPPLECENTER:
			HH_DeformRippleCenter( view, ent, tri );
			break;
		case DEFORMTYPE_MELT:
			HH_DeformMelt( view, ent, tri );
			break;
		case DEFORMTYPE_POD:
			HH_DeformPod( view, ent, tri );
			break;
		case DEFORMTYPE_DEATHEFFECT:
			HH_DeformDeathEffect( view, ent, tri );
			break;
		case DEFORMTYPE_WINDBLAST:
			HH_DeformWindBlast( view, ent, tri );
			break;
		case DEFORMTYPE_PINCHPOINT:
			HH_DeformPinchPoint( view, ent, tri );
			break;
		case DEFORMTYPE_PORTAL:
			if ( surf->shader && surf->shader->GetSubviewClass() == SC_PORTAL ) {
				HH_DeformPortal( view, ent, tri );
			}
			break;
	}
}

/*
=================
idRenderModelStatic::HH_UpdateSurface

Copies a surface of the static model and runs the entity's deformation on
the copy.
=================
*/
void idRenderModelStatic::HH_UpdateSurface( const viewDef_t *view, const renderEntity_t *ent, modelSurface_t *surf, const int surfaceIndex ) {
	srfTriangles_t *srcTri = surfaces[surfaceIndex].geometry;
	srfTriangles_t *tri;

	tr.pc.c_deformedSurfaces++;
	tr.pc.c_deformedVerts += srcTri->numVerts;
	tr.pc.c_deformedIndexes += srcTri->numIndexes;

	surf->shader = surfaces[surfaceIndex].shader;
	surf->id = surfaceIndex;

	if ( surf->geometry ) {
		if ( surf->geometry->numVerts == srcTri->numVerts && surf->geometry->numIndexes == srcTri->numIndexes ) {
			R_FreeStaticTriSurfVertexCaches( surf->geometry );
		} else {
			R_FreeStaticTriSurf( surf->geometry );
			surf->geometry = R_AllocStaticTriSurf();
		}
	} else {
		surf->geometry = R_AllocStaticTriSurf();
	}
	tri = surf->geometry;

	tri->deformedSurface = true;
	tri->tangentsCalculated = false;
	tri->facePlanesCalculated = false;

	tri->numIndexes = srcTri->numIndexes;
	tri->indexes = srcTri->indexes;
	tri->silIndexes = srcTri->silIndexes;
	tri->numMirroredVerts = srcTri->numMirroredVerts;
	tri->mirroredVerts = srcTri->mirroredVerts;
	tri->numDupVerts = srcTri->numDupVerts;
	tri->dupVerts = srcTri->dupVerts;
	tri->numSilEdges = srcTri->numSilEdges;
	tri->silEdges = srcTri->silEdges;
	tri->dominantTris = srcTri->dominantTris;

	tri->numVerts = srcTri->numVerts;
	if ( !tri->verts ) {
		R_AllocStaticTriSurfVerts( tri, tri->numVerts );
	}
	memcpy( tri->verts, srcTri->verts, tri->numVerts * sizeof( tri->verts[0] ) );

	if ( ent->shaderParms[SHADERPARM_ANY_DEFORM] != 0.0f ) {
		HH_HandleDeformations( view, ent, tri, surf );
	}

	R_BoundTriSurf( tri );

	if ( !tri->generateNormals ) {
		R_DeriveFacePlanes( tri );
		R_DeriveTangentsWithoutNormals( tri );
	} else {
		R_DeriveTangents( tri, true );
	}
}

/*
=================
idRenderModelStatic::HH_InstantiateDynamicModel

Builds a deformed copy of a static model for an entity that asks for
SHADERPARM_ANY_DEFORM.
=================
*/
idRenderModel *idRenderModelStatic::HH_InstantiateDynamicModel( const struct renderEntity_s *ent, const struct viewDef_s *view, idRenderModel *cachedModel ) {
	int i;
	idRenderModelStatic *staticModel;

	if ( cachedModel && !r_useCachedDynamicModels.GetBool() ) {
		delete cachedModel;
		cachedModel = NULL;
	}

	if ( purged ) {
		common->DWarning( "model %s instantiated while purged\n", Name() );
		LoadModel();
	}

	if ( cachedModel ) {
		staticModel = static_cast<idRenderModelStatic *>( cachedModel );
	} else {
		staticModel = new idRenderModelStatic;
		staticModel->InitEmpty( HH_InstanceName );
	}

	staticModel->bounds.Clear();

	for ( i = 0; i < surfaces.Num(); i++ ) {
		modelSurface_t *surf;
		int surfIndex;

		if ( staticModel->FindSurfaceWithId( i, surfIndex ) ) {
			surf = &staticModel->surfaces[surfIndex];
		} else {
			surf = &staticModel->surfaces.Alloc();
			surf->geometry = NULL;
			surf->shader = NULL;
			surf->id = i;
		}

		HH_UpdateSurface( view, ent, surf, i );

		staticModel->bounds.AddPoint( surf->geometry->bounds[0] );
		staticModel->bounds.AddPoint( surf->geometry->bounds[1] );
	}

	return staticModel;
}
