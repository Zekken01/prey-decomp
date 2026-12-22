/*
===========================================================================

PunkBuster SDK glue: shared declarations.

Reconstructed from the Mac PREY binary. Structure layouts are recovered from
field offsets in the binary; member names are UNVERIFIED unless a string or
symbol in the binary gives them.

===========================================================================
*/

#ifndef __PBSDK_H__
#define __PBSDK_H__

typedef unsigned long UINT4;

typedef struct {
	UINT4			i[2];			// bit count, low then high
	UINT4			buf[4];			// state
	unsigned char	in[64];			// input buffer
	unsigned char	digest[16];		// result of MD5Final
} MD5_CTX;

void MD5Init( MD5_CTX *mdContext, unsigned long pseudoRandomNumber );
void MD5Update( MD5_CTX *mdContext, unsigned char *inBuf, unsigned int inLen );
void MD5Final( MD5_CTX *mdContext );


/*
================================================================================

PunkBuster instance layout

One global stPbSdk (PbSdkInstance, 0x79c bytes) holds the client half, the
server half and the table of engine callbacks that PBsdk_SetPointers fills.
Offsets are checked against the static constructor, ___tcf_0 and the
PBsdk_* functions in the binary. Member names are UNVERIFIED.

================================================================================
*/

#include <stdio.h>
#include <string.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>

struct stPbSdk;
extern stPbSdk *pbsdk;

typedef struct {						// filled by PBsdk_GetClientInfo
	char			name[33];			// 0x00
	char			guid[33];			// 0x21
	char			ip[33];				// 0x42
	int				unknown64;			// 0x64, UNVERIFIED
} stPbClientInfo;

typedef int		( *tdPbGlQuery )( int queryType );

struct stPbSv;

typedef int		( *tdPbClAddEvent )( struct stPbCl *cl, int event, int datalen, char *data, int unused );
typedef int		( *tdPbClProcessEvents )( struct stPbCl *cl, int level );

int		PbClGameCommand( char *cmd, char *arg );
char *	PbClGameQuery( int queryType, char *query );
int		PbClGameMsg( char *msg, int flags );
int		PbClSendToServer( int datalen, char *data );
int		PbClSendToAddrPort( char *addr, unsigned short port, int datalen, char *data );

struct stPbCl {							// 0x3b0 bytes
	int				m_Magic;			// 0x000
	int				m_unk004;			// 0x004
	void *			m_hDll;				// 0x008, pbcl.mac
	void *			m_hDllNew;			// 0x00c
	int				m_ReloadDll;		// 0x010, set by init, cleared once pbcl.mac loads
	char			m_Guid[33];			// 0x014, written by PbSetGuid
	char			m_Name[49];			// 0x035
	char			m_BasePath[259];	// 0x066, from the getBasePath callback
	char			m_HomePath[259];	// 0x169, from the getHomePath callback
	char			m_PbDir[256];		// 0x26c, built by makefn
	int				m_unk36c[5];		// 0x36c
	int				( *m_GameCommand )( char *cmd, char *arg );		// 0x380
	char *			( *m_GameQuery )( int queryType, char *query );	// 0x384
	int				( *m_GameMsg )( char *msg, int flags );			// 0x388
	int				( *m_SendToServer )( int datalen, char *data );	// 0x38c
	tdPbClAddEvent		m_AddEvent;		// 0x390, "cb" in pbcl.mac
	tdPbClProcessEvents	m_ProcessEvents;	// 0x394, "ca" in pbcl.mac
	int				( *m_SendToAddrPort )( char *addr, unsigned short port, int datalen, char *data );	// 0x398
	tdPbGlQuery		m_GlQuery;			// 0x39c
	void *			m_fn3a0;			// 0x3a0, used by PbClientConnecting
	void *			m_fn3a4;			// 0x3a4, used by PbTrapPreExecCmd
	void *			m_fn3a8;			// 0x3a8, used by PbClientTrapConsole
	stPbSv *		m_sv;				// 0x3ac, set by PbClientInitialize

	void init( void ) {
		memset( this, 0, sizeof( *this ) );
		m_Magic = 0x264b8bb0;
		strcpy( m_Name, "PunkBuster Client" );
		m_hDllNew = NULL;
		m_hDll = NULL;
		m_ReloadDll = 1;
		m_GameCommand = NULL;
		m_GameQuery = NULL;
		m_GameMsg = NULL;
		m_SendToServer = NULL;
		m_unk004 = 0;
		m_AddEvent = NULL;
		m_ProcessEvents = NULL;
		m_SendToAddrPort = NULL;
		m_GlQuery = NULL;
		m_fn3a0 = NULL;
		m_fn3a4 = NULL;
		m_fn3a8 = NULL;
	}
	void unloadDll( void ) {
		m_ProcessEvents = NULL;
		m_AddEvent = NULL;
		if ( m_hDll != NULL ) {
			dlclose( m_hDll );
			m_hDll = NULL;
			m_fn3a0 = NULL;
			m_fn3a4 = NULL;
			m_fn3a8 = NULL;
		}
	}
	void unload( void ) {
		unloadDll();
		if ( m_hDllNew != NULL ) {
			dlclose( m_hDllNew );
			m_hDllNew = NULL;
		}
		init();
		pbsdk = NULL;
	}
	// loads pb/pbcl.mac, first moving a downloaded pbclnew.mac into place
	char *loadDll( void ) {	// returns NULL, or an error message
		char fn[511], fn2[511];		// sizes UNVERIFIED, offsets match
		FILE *f;

		unloadDll();
		f = fopen( makefn( fn, "pbclnew.mac" ), "rb" );
		if ( f != NULL ) {
			fclose( f );
			makefn( fn, "pbclold.mac" );	// result unused in the binary too
			remove( makefn( fn, "pbclold.mac" ) );
			rename( makefn( fn, "pbcl.mac" ), makefn( fn2, "pbclold.mac" ) );
			makefn( fn, "pbcl.mac" );
			remove( makefn( fn, "pbcl.mac" ) );
			rename( makefn( fn, "pbclnew.mac" ), makefn( fn2, "pbcl.mac" ) );
		}
		m_hDll = dlopen( makefn( fn, "pbcl.mac" ), RTLD_LAZY );
		if ( m_hDll == NULL ) {
			return "PB Error: Client DLL Load Failure";
		}
		m_ProcessEvents = ( tdPbClProcessEvents )dlsym( m_hDll, "ca" );
		m_AddEvent = ( tdPbClAddEvent )dlsym( m_hDll, "cb" );
		if ( m_ProcessEvents == NULL || m_AddEvent == NULL ) {
			unloadDll();
			return "PB Error: Client DLL Get Procedure Failure";
		}
		m_ReloadDll = 0;
		return NULL;
	}
	unsigned int AddEvent( int event, int datalen, char *data ) {	// return type UNVERIFIED, see stPbSv::AddEvent
		if ( m_GameCommand == NULL ) {
			return 0;
		}
		if ( m_ReloadDll || m_hDll == NULL ) {
			if ( m_hDll != NULL ) {
				unloadDll();
				return 0;
			}
			// a failed load hands back the loader's message, except to the
			// enabled check (event 0x71), which reads 0; form UNVERIFIED
			char *err = loadDll();
			if ( err != NULL ) {
				if ( event == 0x71 ) {
					return 0;
				}
				return (unsigned int)err;
			}
		}
		return m_AddEvent( this, event, datalen, data, 0 );
	}
	int ProcessEvents( int level ) {
		if ( m_GameCommand == NULL ) {
			return 0;
		}
		if ( m_hDll == NULL ) {
			if ( m_ReloadDll ) {
				return AddEvent( 16, 0, "" );
			}
			return 0;
		}
		if ( m_ReloadDll ) {
			unloadDll();
			return 0;
		}
		return m_ProcessEvents( this, level );
	}
	stPbCl() { init(); }
	~stPbCl() { unload(); }
	char *makefn( char *buf, char *fn ) {
		if ( m_PbDir[0] == 0 ) {
			char *dir = m_PbDir;
			strncpy( dir, m_HomePath, 255 );
			dir[255] = 0;
			if ( m_PbDir[0] == 0 ) {
				getcwd( m_PbDir, 251 );
			}
			if ( m_PbDir[0] != 0 && *( m_PbDir + strlen( m_PbDir ) - 1 ) != '/' ) {
				strcat( m_PbDir, "/" );
			}
			strcat( m_PbDir, "pb/" );
		}
		strcpy( buf, m_PbDir );
		strcat( buf, fn );
		return buf;
	}
};

typedef int		( *tdPbSvAddEvent )( struct stPbSv *sv, int event, int clientIndex, int datalen, char *data, int unused );
typedef int		( *tdPbSvProcessEvents )( struct stPbSv *sv, int level );

int		PbSvGameCommand( char *cmd, char *arg );
char *	PbSvGameQuery( int queryType, char *query );
int		PbSvGameMsg( char *msg, int flags );
int		PbSvSendToClient( int datalen, char *data, int index );
int		PbSvSendToAddrPort( char *addr, unsigned short port, int datalen, char *data );

struct stPbSv {							// 0x380 bytes
	int				m_Magic;			// 0x000
	int				m_unk004;			// 0x004
	void *			m_hDll;				// 0x008, pbsv.mac
	void *			m_hDllNew;			// 0x00c
	void *			m_hDllOld;			// 0x010
	char			m_Name[32];			// 0x014
	char			m_BasePath[259];	// 0x034, from the getBasePath callback
	char			m_HomePath[259];	// 0x137, from the getHomePath callback
	char			m_PbDir[262];		// 0x23a, built by makefn
	int				m_ReloadDll;		// 0x340, set by init, cleared once pbsv.mac loads
	int				( *m_GameCommand )( char *cmd, char *arg );		// 0x344
	char *			( *m_GameQuery )( int queryType, char *query );	// 0x348
	int				( *m_GameMsg )( char *msg, int flags );			// 0x34c
	int				( *m_SendToClient )( int datalen, char *data, int index );	// 0x350
	tdPbSvAddEvent		m_AddEvent;		// 0x354, "sb" in pbsv.mac
	tdPbSvProcessEvents	m_ProcessEvents;	// 0x358, "sa" in pbsv.mac
	int				( *m_SendToAddrPort )( char *addr, unsigned short port, int datalen, char *data );	// 0x35c
	void			( *m_PassConnectString )( stPbSv *sv, char *fromAddr, char *connectString );	// 0x360
	char *			( *m_AuthClient )( stPbSv *sv, char *fromAddr, int cl_pb, char *cl_guid );		// 0x364
	void			( *m_CaptureConsoleOutput )( stPbSv *sv, char *msg, int len );				// 0x368
	void *			m_fn36c;			// 0x36c
	int				m_unk370;			// 0x370
	char *			m_ExeName;			// 0x374, set by PbClientInitialize; name UNVERIFIED
	char *			m_ConsoleCapture;	// 0x378, set by "ConCapBuf"
	int				m_ConsoleCaptureMax;	// 0x37c, set by "ConCapBufLen"

	void init( void ) {
		m_Magic = 0x357afe25;
		strcpy( m_Name, "PunkBuster Server" );
		m_hDll = NULL;
		m_ReloadDll = 1;
		m_GameCommand = NULL;
		m_GameQuery = NULL;
		m_GameMsg = NULL;
		m_SendToClient = NULL;
		m_unk004 = 0;
		m_AddEvent = NULL;
		m_ProcessEvents = NULL;
		m_SendToAddrPort = NULL;
		m_PassConnectString = NULL;
		m_AuthClient = NULL;
		m_CaptureConsoleOutput = NULL;
	}
	void unloadDll( void ) {
		m_ProcessEvents = NULL;
		m_AddEvent = NULL;
		if ( m_hDll != NULL ) {
			dlclose( m_hDll );
		}
		m_hDll = NULL;
		m_PassConnectString = NULL;
		m_AuthClient = NULL;
		m_CaptureConsoleOutput = NULL;
	}
	void unload( void ) {
		unloadDll();
		if ( m_hDllNew != NULL ) {
			dlclose( m_hDllNew );
		}
		m_hDllNew = NULL;
		m_fn36c = NULL;
		if ( m_hDllOld != NULL ) {
			dlclose( m_hDllOld );
		}
		m_hDllOld = NULL;
		init();
		pbsdk = NULL;
	}
	// loads pb/pbsv.mac, first moving a downloaded pbsvnew.mac into place
	int loadDll( void ) {
		char fn[511], fn2[511];		// sizes UNVERIFIED, offsets match
		FILE *f;

		unloadDll();
		f = fopen( makefn( fn, "pbsvnew.mac" ), "rb" );
		if ( f != NULL ) {
			fclose( f );
			makefn( fn, "pbsvold.mac" );	// result unused in the binary too
			remove( makefn( fn, "pbsvold.mac" ) );
			rename( makefn( fn, "pbsv.mac" ), makefn( fn2, "pbsvold.mac" ) );
			makefn( fn, "pbsv.mac" );
			remove( makefn( fn, "pbsv.mac" ) );
			rename( makefn( fn, "pbsvnew.mac" ), makefn( fn2, "pbsv.mac" ) );
		}
		m_hDll = dlopen( makefn( fn, "pbsv.mac" ), RTLD_LAZY );
		if ( m_hDll == NULL ) {
			return 0;
		}
		m_ProcessEvents = ( tdPbSvProcessEvents )dlsym( m_hDll, "sa" );
		m_AddEvent = ( tdPbSvAddEvent )dlsym( m_hDll, "sb" );
		if ( m_ProcessEvents == NULL || m_AddEvent == NULL ) {
			unloadDll();
			return 0;
		}
		m_ReloadDll = 0;
		return 1;
	}
	unsigned int AddEvent( int event, int clientIndex, int datalen, char *data ) {	// return type UNVERIFIED: a signed int does not reproduce isPbSvEnabled
		if ( m_GameCommand == NULL ) {
			return 0;
		}
		if ( m_ReloadDll || m_hDll == NULL ) {
			if ( m_hDll != NULL ) {
				unloadDll();
				return 0;
			}
			if ( !loadDll() ) {
				return 0;
			}
		}
		return m_AddEvent( this, event, clientIndex, datalen, data, 0 );
	}
	int ProcessEvents( int level ) {
		if ( m_GameCommand == NULL ) {
			return 0;
		}
		if ( m_hDll == NULL ) {
			if ( m_ReloadDll ) {
				return AddEvent( 16, -1, 0, "" );
			}
			return 0;
		}
		if ( m_ReloadDll ) {
			unloadDll();
			return 0;
		}
		return m_ProcessEvents( this, level );
	}
	stPbSv() { init(); }
	~stPbSv() { unload(); }
	static void copyfile( char *dst, char *src );
	static void needfile( char *path, char *from, char *dir, char *base, char *name );
	char *makefn( char *buf, char *fn );		// inline, defined in pbsv.cpp (uses idStr)
};

struct stPbSdk {						// 0x79c bytes
	int				m_Magic;			// 0x000
	stPbCl			cl;					// 0x004
	stPbSv			sv;					// 0x3b4

	// engine callbacks, set by PBsdk_SetPointers
	char *			( *m_getBasePath )( char *path, int len );			// 0x734
	char *			( *m_getHomePath )( char *path, int len );			// 0x738
	void			( *m_CvarSet )( const char *name, const char *value );	// 0x73c
	void			( *m_SetClPunkBuster )( char *value );				// 0x740
	void			( *m_ExecCmd )( const char *cmd );					// 0x744
	int				( *m_DllHandle )( const char *modname );			// 0x748
	void			( *m_CvarValidate )( char *buf );					// 0x74c
	int				( *m_CvarWalk )( char **name, char **string, int *flags, char **resetString );	// 0x750
	char *			( *m_GetKeyName )( int keynum );					// 0x754
	char *			( *m_GetKeyBinding )( int keynum );					// 0x758
	int				( *m_GetMaxKeys )( void );							// 0x75c
	char *			( *m_GetServerAddr )( void );						// 0x760
	char *			( *m_GetKeyValue )( char *s, char *k );				// 0x764
	char *			( *m_GetServerInfo )( void );						// 0x768
	char *			( *m_GetCvarValue )( char *var_name, int type );	// 0x76c
	void			( *m_Out )( char *msg, int level );					// 0x770
	void			( *m_SendClPacket )( int datalen, char *data );		// 0x774
	void			( *m_SendUdpPacket )( char *addr, unsigned short port, int datalen, char *data, bool isFromClient );	// 0x778
	tdPbGlQuery		m_GlQuery;											// 0x77c
	void			( *m_SetSvPunkBuster )( char *value );				// 0x780
	void			( *m_DropClient )( int clientIndex, char *reason );	// 0x784
	void			( *m_ForceTeam )( int clientIndex, int team );		// 0x788
	int				( *m_GetMaxClients )( void );						// 0x78c
	int				( *m_GetClientInfo )( int index, stPbClientInfo *ci );	// 0x790
	int				( *m_GetClientStats )( int index, char *data );		// 0x794
	void			( *m_SendSvPacket )( int datalen, char *data, int index );	// 0x798

	stPbSdk() {
		memset( this, 0, sizeof( *this ) );
		m_Magic = 0xff80ff1e;
		cl.m_GlQuery = m_GlQuery;
		cl.init();
		sv.init();
	}
	~stPbSdk() {
		sv.unload();
		cl.unload();
	}
	void pb_Outf( unsigned long level, char *fmt, ... ) {
		if ( m_Out == NULL ) {
			return;
		}
		char buf[4150];				// size UNVERIFIED, offsets match
		va_list va;
		va_start( va, fmt );
		if ( strlen( fmt ) > 2048 ) {
			strncpy( buf, fmt, 4096 );
			buf[4096] = 0;
		} else {
			vsprintf( buf, fmt, va );
		}
		m_Out( buf, level );
	}
};

/*
================
PbSdkSendUdpPacket

The wrappers in pbcl.cpp and pbsv.cpp reach the engine callbacks through
small inline helpers: the binary keeps a separate copy of the port inside
the pbsdk test, which only an inlined parameter gives.  Name UNVERIFIED.
================
*/
inline void PbSdkSendUdpPacket( char *addr, unsigned short port, int datalen, char *data, bool isFromClient ) {
	if ( pbsdk->m_SendUdpPacket != NULL ) {
		pbsdk->m_SendUdpPacket( addr, port, datalen, data, isFromClient );
	}
}

inline void PbSdkCvarSet( const char *name, const char *value ) {
	if ( pbsdk->m_CvarSet != NULL ) {
		pbsdk->m_CvarSet( name, value );
	}
}

inline int PbSdkCvarWalk( char **name, char **string, int *flags, char **resetString ) {
	if ( pbsdk->m_CvarWalk == NULL ) {
		return 0;
	}
	return pbsdk->m_CvarWalk( name, string, flags, resetString );
}

inline void PbSdkDropClient( int clientIndex, char *reason ) {
	if ( pbsdk->m_DropClient != NULL ) {
		pbsdk->m_DropClient( clientIndex, reason );
	}
}

inline void PbSdkExecCmd( const char *cmd ) {
	if ( pbsdk->m_ExecCmd != NULL ) {
		pbsdk->m_ExecCmd( cmd );
	}
}

inline void PbSdkForceTeam( int clientIndex, int team ) {
	if ( pbsdk->m_ForceTeam != NULL ) {
		pbsdk->m_ForceTeam( clientIndex, team );
	}
}

inline int PbSdkGetClientInfo( int index, stPbClientInfo *ci ) {
	if ( pbsdk->m_GetClientInfo == NULL ) {
		return 0;
	}
	return pbsdk->m_GetClientInfo( index, ci );
}

inline int PbSdkGetClientStats( int index, char *data ) {
	if ( pbsdk->m_GetClientStats == NULL ) {
		return 0;
	}
	return pbsdk->m_GetClientStats( index, data );
}

inline char *PbSdkGetCvarValue( char *var_name, int type ) {
	if ( pbsdk->m_GetCvarValue == NULL ) {
		return "";
	}
	return pbsdk->m_GetCvarValue( var_name, type );
}

inline char *PbSdkGetKeyBinding( int keynum ) {
	if ( pbsdk->m_GetKeyBinding == NULL ) {
		return "";
	}
	return pbsdk->m_GetKeyBinding( keynum );
}

inline char *PbSdkGetKeyName( int keynum ) {
	if ( pbsdk->m_GetKeyName == NULL ) {
		return "";
	}
	return pbsdk->m_GetKeyName( keynum );
}

inline int PbSdkGetMaxClients( void ) {
	if ( pbsdk->m_GetMaxClients == NULL ) {
		return 0;
	}
	return pbsdk->m_GetMaxClients();
}

inline int PbSdkGetMaxKeys( void ) {
	if ( pbsdk->m_GetMaxKeys == NULL ) {
		return 0;
	}
	return pbsdk->m_GetMaxKeys();
}

inline char *PbSdkGetServerAddr( void ) {
	if ( pbsdk->m_GetServerAddr == NULL ) {
		return "";
	}
	return pbsdk->m_GetServerAddr();
}

inline void PbSdkSetClPunkBuster( char *value ) {
	if ( pbsdk->m_SetClPunkBuster != NULL ) {
		pbsdk->m_SetClPunkBuster( value );
	}
}

inline void PbSdkSetSvPunkBuster( char *value ) {
	if ( pbsdk->m_SetSvPunkBuster != NULL ) {
		pbsdk->m_SetSvPunkBuster( value );
	}
}

inline void PbSdkGetBasePath( char *path, int len ) {
	if ( pbsdk->m_getBasePath != NULL ) {
		pbsdk->m_getBasePath( path, len );
	} else {
		path[0] = 0;
	}
}

inline void PbSdkGetHomePath( char *path, int len ) {
	if ( pbsdk->m_getHomePath != NULL ) {
		pbsdk->m_getHomePath( path, len );
	} else {
		path[0] = 0;
	}
}

#define PB_EV_PACKET		13			// UNVERIFIED name
#define PB_MAX_PACKET		1100		// UNVERIFIED name

extern "C" {
void	PbServerInitialize( void );
void	PbClAddEvent( int event, int datalen, char *data );
void	PbSvAddEvent( int event, int clientIndex, int datalen, char *data );
}

#endif /* !__PBSDK_H__ */
