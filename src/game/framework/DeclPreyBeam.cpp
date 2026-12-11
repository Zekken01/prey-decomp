// HUMANHEAD CJR: beam decls. Written from the Mac binary; file name UNVERIFIED.

#include "../idlib/precompiled.h"
#pragma hdrstop

/*
=================
hhDeclBeam::hhDeclBeam
=================
*/
hhDeclBeam::hhDeclBeam() {
	numBeams = 0;
	numNodes = 0;
	for ( int i = 0; i < MAX_BEAMS; i++ ) {
		thickness[i] = 0.0f;
		bFlat[i] = false;
		bTaperEndPoints[0] = false;	// UNVERIFIED: the binary clears only [0]; [i] typo in the original?
		shader[i] = NULL;
		quadShader[i][0] = NULL;
		quadSize[i][0] = 0.0f;
		quadSize[i][1] = 0.0f;
	}
}

/*
=================
hhDeclBeam::DefaultDefinition
=================
*/
const char *hhDeclBeam::DefaultDefinition() const {
	return "{ numNodes 2 numBeams 1 _white { NodeLinearToTarget } }";
}

/*
=================
hhDeclBeam::Parse
=================
*/
bool hhDeclBeam::Parse( const char *text, const int textLength ) {
	idLexer src;
	idToken token;

	src.LoadMemory( text, textLength, GetFileName(), GetLineNum() );
	src.SetFlags( DECL_LEXER_FLAGS );
	src.SkipUntilString( "{" );

	src.ExpectTokenString( "numNodes" );
	numNodes = src.ParseInt();
	if ( numNodes > 32 ) {
		numNodes = 32;
	}

	src.ExpectTokenString( "numBeams" );
	numBeams = src.ParseInt();
	if ( numBeams > MAX_BEAMS ) {
		numBeams = MAX_BEAMS;
	}

	if ( numBeams == 0 ) {
		src.Warning( "Beam decl '%s' had a parse error", GetName() );
		return false;
	}

	for ( int i = 0; i < numBeams; i++ ) {
		thickness[i] = 1.0f;
		bFlat[i] = false;
		bTaperEndPoints[i] = false;
		quadShader[i][0] = NULL;
		quadShader[i][1] = NULL;
		quadSize[i][0] = 1.0f;
		quadSize[i][1] = 1.0f;

		src.ReadToken( &token );
		shader[i] = declManager->FindMaterial( token );
		src.ExpectTokenString( "{" );

		while ( 1 ) {
			src.ReadToken( &token );
			if ( !token.Icmp( "thickness" ) ) {
				src.ReadToken( &token );
				thickness[i] = token.GetFloatValue();
			} else if ( !token.Icmp( "taperEnds" ) ) {
				src.ReadToken( &token );
				bTaperEndPoints[i] = token.GetIntValue();
			} else if ( !token.Icmp( "flat" ) ) {
				src.ReadToken( &token );
				bFlat[i] = token.GetIntValue();
			} else if ( !token.Icmp( "quadOriginShader" ) ) {
				src.ReadToken( &token );
				quadShader[i][0] = declManager->FindMaterial( token );
			} else if ( !token.Icmp( "quadEndShader" ) ) {
				src.ReadToken( &token );
				quadShader[i][1] = declManager->FindMaterial( token );
			} else if ( !token.Icmp( "quadOriginSize" ) ) {
				src.ReadToken( &token );
				quadSize[i][0] = token.GetFloatValue();
			} else if ( !token.Icmp( "quadEndSize" ) ) {
				src.ReadToken( &token );
				quadSize[i][1] = token.GetFloatValue();
			} else if ( !token.Icmp( "}" ) ) {
				break;
			} else if ( !token.Icmp( "SplineLinearToTarget" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineLinearToTarget;
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "SplineArcToTarget" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineArcToTarget;
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "SplineAdd" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineAdd;
				src.ReadToken( &token );
				cmd.index = token.GetIntValue();
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.offset.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "SplineAddSin" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineAddSin;
				src.ReadToken( &token );
				cmd.index = token.GetIntValue();
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.phase.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.offset.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "SplineAddSinTime" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineAddSinTim;
				src.ReadToken( &token );
				cmd.index = token.GetIntValue();
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.phase.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.offset.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "SplineAddSinTimeScaled" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_SplineAddSinTimeScaled;
				src.ReadToken( &token );
				cmd.index = token.GetIntValue();
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.phase.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.phase.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.offset.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "ConvertSplineToNodes" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_ConvertSplineToNodes;
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "NodeLinearToTarget" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_NodeLinearToTarget;
				cmds[i].Append( cmd );
			} else if ( !token.Icmp( "NodeElectric" ) ) {
				beamCmd_t cmd;
				cmd.type = BEAMCMD_NodeElectric;
				src.ExpectTokenString( "(" );
				src.ReadToken( &token );
				cmd.offset.x = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.y = token.GetFloatValue();
				src.ExpectTokenString( "," );
				src.ReadToken( &token );
				cmd.offset.z = token.GetFloatValue();
				src.ExpectTokenString( ")" );
				cmds[i].Append( cmd );
			}
		}
	}

	return true;
}

/*
=================
hhDeclBeam::FreeData
=================
*/
void hhDeclBeam::FreeData() {
	if ( GetState() == DS_PARSED ) {
		for ( int i = 0; i < numBeams; i++ ) {
			cmds[i].Clear();
		}
		numBeams = 0;
		numNodes = 0;
	}
}
