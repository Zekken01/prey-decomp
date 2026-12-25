/*
===========================================================================

PunkBuster SDK glue: engine callbacks (pbsdk translation unit).

Reconstructed from the Mac PREY binary for the byte-matching decompilation.
Every function here is written from the binary's disassembly; names come
from the binary's symbols and strings.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../framework/Session_local.h"
#define DEFINE_PbSdk	// this file holds the one instance of stPbSdk
#include "pbsdk.h"

/*
================================================================================

Engine callbacks

PunkBuster calls back into the engine through the table in stPbSdk.
PBsdk_SetPointers fills it the first time it runs.

================================================================================
*/

extern "C" void	PBsdk_CvarSet( const char *var_name, const char *value );
extern "C" void *		PBsdk_DllHandle( const char *modname );
extern "C" char *	PBsdk_CvarValidate( char *buf );
extern "C" int		PBsdk_CvarWalk( char **name, char **string, int *flags, char **resetString );
extern "C" int		PBsdk_GetMaxKeys( void );
extern "C" char *	PBsdk_GetKeyValue( char *s, char *k );
extern "C" char *	PBsdk_GetServerInfo( void );
extern "C" char *	PBsdk_GetCvarValue( char *var_name, int type );
extern "C" void	PBsdk_SendClPacket( int datalen, char *data );
extern "C" void	PBsdk_SendSvPacket( int datalen, char *data, int index );
extern "C" int		PBsdk_GetClientInfo( int index, stPb_Sv_Client *ci );
extern "C" void	PBsdk_Out( char *msg, int level );
extern "C" char *	PBsdk_GetServerAddr( void );

extern "C" char *PBsdk_GetCvarValue( char *var_name, int type ) {
	static char result[256] = "";

	if ( !idStr::Icmpn( var_name, "mapname", 7 ) ) {
		if ( type ) {
			idStr::Copynz( result, pbsdk->pb_GetCvarValue( "si_map", 1 ), 255 );
		} else {
			idStr::snPrintf( result, 255, "%s", session->GetCurrentMapName() );
		}
	} else if ( !idStr::Icmpn( var_name, "server", 6 ) ) {
		if ( type ) {
			char port[10];
			idStr::Copynz( port, pbsdk->pb_GetCvarValue( "net_port", 1 ), sizeof( port ) );
			if ( !idStr::Icmp( port, "0" ) ) {
				idStr::snPrintf( result, 255, "%s:%d", cvarSystem->GetCVarString( "net_ip" ), PORT_SERVER );
			} else {
				idStr::snPrintf( result, 255, "%s:%d", cvarSystem->GetCVarString( "net_ip" ), cvarSystem->GetCVarString( "net_port" ) );
			}
		} else {
			idStr::snPrintf( result, 255, "%s", Sys_NetAdrToString( idAsyncNetwork::client.GetServerAddress() ) );
		}
	} else if ( !idStr::Icmpn( var_name, "sv_hostname", 11 ) ) {
		idStr::snPrintf( result, 255, "%s", cvarSystem->GetCVarString( "si_name" ) );
	} else if ( !idStr::Cmpn( var_name, "version", 7 ) ) {
		idStr::snPrintf( result, 255, "%s", cvarSystem->GetCVarString( "si_version" ) );
	} else if ( !idStr::Cmpn( var_name, "name", 4 ) ) {
		idStr::snPrintf( result, 255, "%s", cvarSystem->GetCVarString( "ui_name" ) );
	} else {
		idStr::snPrintf( result, 255, "%s", cvarSystem->GetCVarString( var_name ) );
	}
	result[255] = 0;
	return result;
}

extern "C" void PBsdk_SetClPunkBuster( char *value ) {
	cvarSystem->SetCVarString( "cl_punkbuster", value );
}

extern "C" void PBsdk_SetSvPunkBuster( char *value ) {
	cvarSystem->SetCVarString( "sv_punkbuster", value );
}

extern "C" int PBsdk_GetMaxClients( void ) {
	return cvarSystem->GetCVarInteger( "si_maxPlayers" );
}

extern "C" char *PBsdk_getBasePath( char *path, int len ) {
	*path = 0;
	idStr::snPrintf( path, len, "%s", cvarSystem->GetCVarString( "fs_basepath" ) );
	return path;
}

extern "C" char *PBsdk_getHomePath( char *path, int len ) {
	*path = 0;
	idStr::snPrintf( path, len, "%s", cvarSystem->GetCVarString( "fs_savepath" ) );
	return path;
}

extern "C" int PBsdk_GetClientStats( int index, char *data ) {
	int numClients = idAsyncNetwork::server.GetNumClients();
	if ( index < 0 || index >= numClients ) {
		return 0;
	}
	*data = 0;
	game->GetClientStats( index, data, 255 );
	return 1;
}

/*
================
PbShutdown

Unloads both PunkBuster halves.
================
*/
extern "C" void PBsdk_SendUdpPacket( char *addr, unsigned short port, int datalen, char *data, bool isFromClient ) {
	char buf[256];
	netadr_t adr;

	idStr::snPrintf( buf, sizeof( buf ), "%s:%d", addr, port );
	Sys_StringToNetAdr( buf, &adr, false );
	if ( isFromClient ) {
		idAsyncNetwork::server.PbSendPacket( adr, data, datalen );
	} else {
		idAsyncNetwork::client.PbSendPacket( adr, data, datalen );
	}
}

extern "C" void PBsdk_ExecCmd( const char *cmd ) {
	cmdSystem->BufferCommandText( CMD_EXEC_APPEND, cmd );
	cmdSystem->ExecuteCommandBuffer();
}

char *PB_Q_Serverinfo( void ) {
	return "";
}

extern "C" void PBsdk_DropClient( int clientIndex, char *reason ) {
	idAsyncNetwork::server.DropClient( clientIndex, reason );
}

extern "C" void PBsdk_ForceTeam( int clientIndex, int team ) {
	game->SwitchTeam( clientIndex, team );
}

extern "C" char *PBsdk_GlQuery( int queryType ) {
	switch ( queryType ) {
		case 101:
			return ( char * )PBsdk_GlQuery;
		case 102:
			return ( char * )640;
		case 103:
			return ( char * )480;
		case 104:
		case 105:
			return 0;
	}
	return 0;
}

extern "C" char *PBsdk_GetKeyName( int keynum ) {
	return ( char * )idKeyInput::KeyNumToString( keynum, false );
}

extern "C" char *PBsdk_GetKeyBinding( int keynum ) {
	return ( char * )idKeyInput::GetBinding( keynum );
}

char *Info_ValueForKey( const char *s, const char *key ) {
	return "";
}

int PbMaxKeys( void ) {
	return 0;
}

void Cvar_Set( const char *var_name, const char *value ) {
}

int PbDllHandle( const char *modname ) {
	return 0;
}

void PbCvarValidate( char *buf ) {
	*buf = 0;
}

int PbCvarWalk( char **name, char **string, int *flags, char **resetString ) {
	return 0;
}

extern "C" int PBsdk_CvarWalk( char **name, char **string, int *flags, char **resetString ) {
	return 0;
}

extern "C" char *PBsdk_GetKeyValue( char *s, char *k ) {
	return "";
}

extern "C" void PBsdk_CvarSet( const char *var_name, const char *value ) {
}

extern "C" void * PBsdk_DllHandle( const char *modname ) {
	return 0;
}

extern "C" int PBsdk_GetMaxKeys( void ) {
	return 0;
}

extern "C" char *PBsdk_GetServerInfo( void ) {
	return "";
}

extern "C" char * PBsdk_CvarValidate( char *buf ) {
	*buf = 0;
	return buf;
}

extern "C" void PbShutdown( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->shutdown();
}

extern "C" int PBsdk_GetClientInfo( int index, stPb_Sv_Client *ci ) {
	memset( ci, 0, sizeof( *ci ) );
	if ( !idAsyncNetwork::server.IsActive() || ( unsigned )index > MAX_ASYNC_CLIENTS ) {
		return 0;
	}
	serverClient_t *client = idAsyncNetwork::server.GetClientInfo( index );
	if ( client->clientState <= SCS_CONNECTED ) {
		return 0;
	}
	netadr_t adr = client->channel.GetRemoteAddress();
	idStr::snPrintf( ci->guid, sizeof( ci->guid ), "%s", client->guid );
	const idKeyValue *kv = sessLocal.mapSpawnData.userInfo[ index ].FindKey( "ui_name" );
	idStr::snPrintf( ci->name, sizeof( ci->name ), "%s", kv ? kv->GetValue().c_str() : "Player" );
	if ( idAsyncNetwork::server.GetLocalClientNum() == index || adr.type == NA_LOOPBACK ) {
		idStr::snPrintf( ci->ip, sizeof( ci->ip ), "localhost" );
		return 1;
	}
	if ( adr.type == NA_IP ) {
		idStr::snPrintf( ci->ip, sizeof( ci->ip ), "%s", Sys_NetAdrToString( adr ) );
		return 1;
	}
	ci->ip[0] = 0;
	return 0;
}

extern "C" char *PBsdk_GetServerAddr( void ) {
	static char saddr[128] = "";

	netadr_t adr;

	adr = idAsyncNetwork::client.GetServerAddress();
	if ( adr.type != NA_BAD ) {
		idStr::snPrintf( saddr, sizeof( saddr ), "%s", Sys_NetAdrToString( adr ) );
	} else if ( idAsyncNetwork::server.IsActive() ) {
		idStr::snPrintf( saddr, sizeof( saddr ), "localhost" );
		return saddr;
	}
	if ( !idStr::Cmp( saddr, "" ) || idAsyncNetwork::client.GetClientState() != CS_INGAME ) {
		idStr::snPrintf( saddr, sizeof( saddr ), "bot" );
	}
	return saddr;
}

extern "C" void PBsdk_SendClPacket( int datalen, char *data ) {
	netadr_t adr;
	int len;

	adr = idAsyncNetwork::client.GetServerAddress();
	if ( idAsyncNetwork::server.GetLocalClientNum() == idAsyncNetwork::client.GetLocalClientNum() ) {
		PbSvAddEvent( PB_EV_PACKET, idAsyncNetwork::client.GetLocalClientNum(), datalen, data );
		return;
	}
	if ( adr.type == NA_BAD ) {
		return;
	}
	len = datalen + 4;
	if ( len > 1100 ) {
		return;
	}
	memmove( data + 4, data, datalen );
	data[0] = ( char )0xff;
	data[1] = ( char )0xff;
	data[2] = ( char )0xff;
	data[3] = ( char )0xff;
	idAsyncNetwork::client.PbSendPacket( adr, data, len );
}

extern "C" void PBsdk_SendSvPacket( int datalen, char *data, int index ) {
	serverClient_t *client = idAsyncNetwork::server.GetClientInfo( index );
	netadr_t adr = client->channel.GetRemoteAddress();

	if ( idAsyncNetwork::server.GetLocalClientNum() == index ) {
#ifndef ID_DEDICATED
		PbClAddEvent( PB_EV_PACKET, datalen, data );
#endif
		return;
	}
	if ( adr.type == NA_BAD ) {
		return;
	}
	if ( datalen + 4 > 1100 ) {
		return;
	}
	memmove( data + 4, data, datalen );
	data[0] = ( char )0xff;
	data[1] = ( char )0xff;
	data[2] = ( char )0xff;
	data[3] = ( char )0xff;
	idAsyncNetwork::server.PbSendPacket( adr, data, datalen + 4 );
}

extern "C" void PBsdk_Out( char *msg, int level ) {
	bool notify = true;
	char *text = msg;
	if ( !idStr::Icmpn( msg, "[skipnotify]", 12 ) ) {
		notify = false;
		text = msg + 12;
	}
	if ( notify ) {
		idCmdArgs args;
		char *start = text;
		char *p = text;
		while ( *p ) {
			while ( *p && *p != '\n' ) {
				p++;
			}
			*p = 0;
			idStr line = start;
			args.AppendArg( "addChatLine" );
			args.AppendArg( "\"" );
			args.AppendArg( line );
			args.AppendArg( "\"" );
			cmdSystem->BufferCommandText( CMD_EXEC_NOW, args.Args( 0, -1, false ) );
			cmdSystem->ExecuteCommandBuffer();
			args.Clear();
			start = ++p;
		}
	} else {
		common->Printf( text );
	}
}

extern "C" void PBsdk_SetPointers( void ) {
	if ( pbsdk != NULL ) {
		return;
	}
	pbsdk = &PbSdkInstance;
	PbSdkInstance.m_CvarSet = PBsdk_CvarSet;
	PbSdkInstance.m_CvarValidate = PBsdk_CvarValidate;
	PbSdkInstance.m_CvarWalk = PBsdk_CvarWalk;
	PbSdkInstance.m_DllHandle = PBsdk_DllHandle;
	PbSdkInstance.m_DropClient = PBsdk_DropClient;
	PbSdkInstance.m_ForceTeam = PBsdk_ForceTeam;
	PbSdkInstance.m_ExecCmd = PBsdk_ExecCmd;
	PbSdkInstance.m_getBasePath = PBsdk_getBasePath;
	PbSdkInstance.m_GetClientInfo = PBsdk_GetClientInfo;
	PbSdkInstance.m_GetClientStats = PBsdk_GetClientStats;
	PbSdkInstance.m_GetCvarValue = PBsdk_GetCvarValue;
	PbSdkInstance.m_getHomePath = PBsdk_getHomePath;
	PbSdkInstance.m_GetKeyBinding = PBsdk_GetKeyBinding;
	PbSdkInstance.m_GetKeyName = PBsdk_GetKeyName;
	PbSdkInstance.m_GetKeyValue = PBsdk_GetKeyValue;
	PbSdkInstance.m_GetMaxClients = PBsdk_GetMaxClients;
	PbSdkInstance.m_GetMaxKeys = PBsdk_GetMaxKeys;
	PbSdkInstance.m_GetServerAddr = PBsdk_GetServerAddr;
	PbSdkInstance.m_GetServerInfo = PBsdk_GetServerInfo;
	PbSdkInstance.m_GlQuery = PBsdk_GlQuery;
	PbSdkInstance.m_Out = PBsdk_Out;
	PbSdkInstance.m_SendClPacket = PBsdk_SendClPacket;
	PbSdkInstance.m_SendSvPacket = PBsdk_SendSvPacket;
	PbSdkInstance.m_SendUdpPacket = PBsdk_SendUdpPacket;
	PbSdkInstance.m_SetClPunkBuster = PBsdk_SetClPunkBuster;
	PbSdkInstance.m_SetSvPunkBuster = PBsdk_SetSvPunkBuster;
	PbSdkInstance.pbcl.m_GlQuery = PBsdk_GlQuery;
}
