// Copyright (C) 2001-2003 Even Balance, Inc.
//
//
// pbsv.cpp
//
// EVEN BALANCE - T.RAY
//


#define _cplusplus



#include "../idlib/precompiled.h"
#pragma hdrstop

#define PbSdk_DEFINED
#include "pbsdk.h"
#include "pbmd5.h"

#if !defined(NOT_USE_PUNKBUSTER_SDK)

#ifdef __WITH_PB__



//
// Functions and wrappers 
//   these are declared in pbcommon.h

extern "C" { 

void __cdecl PbSvAddEvent ( int event , int clientIndex , int datalen , char *data )
{
	if ( pbsdk == NULL ) return ;
	pbsdk->pbsv.AddPbEvent ( event , clientIndex , datalen , data , 0 ) ;
}

void __cdecl PbServerInitialize ( void )
{
	static int inited = 0 ;
	if ( inited || pbsdk == NULL ) return ;
	inited = 1 ;
	pbsdk->pbsv.initialize() ;

	pbsdk->pb_getBasePath ( pbsdk->pbsv.m_basepath , PB_Q_MAXRESULTLEN ) ;
	pbsdk->pb_getHomePath ( pbsdk->pbsv.m_homepath , PB_Q_MAXRESULTLEN ) ;

	PbSvAddEvent ( PB_EV_CONFIG , -1 , 0 , "" ) ;
	if ( pbsdk->pbsv.m_AddPbEvent == NULL ) pbsdk->pb_SetSvPunkBuster ( "0" ) ;
}

void __cdecl PbServerProcessEvents ( void )
{
	if ( pbsdk == NULL ) return ;
	PbServerInitialize() ;
	pbsdk->pbsv.ProcessPbEvents() ;
}

void __cdecl PbServerForceProcess ( void )
{
	if ( pbsdk == NULL ) return ;
	pbsdk->pbsv.ProcessPbEvents ( -1 ) ;
}

void __cdecl PbServerCompleteCommand ( char *buf , int buflen )
{
	if ( pbsdk == NULL ) return ;
	pbsdk->pbsv.AddPbEvent ( PB_EV_CMDCOMPL , -1 , buflen , buf ) ;
}

void __cdecl PbPassConnectString ( char *fromAddr , char *connectString )
{
	if ( pbsdk == NULL ) return ;
	if ( pbsdk->pbsv.m_PassConnectString == NULL ) return ;//means PB not installed/enabled
	pbsdk->pbsv.m_PassConnectString ( &pbsdk->pbsv , fromAddr , connectString ) ;
}

char * __cdecl PbAuthClient ( char *fromAddr , int cl_pb , char *cl_guid )
{
	if ( pbsdk == NULL ) return NULL ;
	if ( pbsdk->pbsv.m_AuthClient == NULL ) return NULL ;//means PB not installed/enabled

	//Prey: PB gets a hash of the game's guid
	char hash[33] ;
	memset ( hash , 0 , sizeof ( hash ) ) ;
	strncpy ( hash , cl_guid , 32 ) ;
	idStr::ToLower ( hash ) ;

	MD5_CTX m ;
	MD5Init ( &m , 73827 ) ;
	MD5Update ( &m , (unsigned char *) hash , 32 ) ;
	MD5Final ( &m ) ;
	sprintf ( hash , "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x" , m.digest[0] , m.digest[1] , m.digest[2] , m.digest[3] , m.digest[4] , m.digest[5] , m.digest[6] , m.digest[7] , m.digest[8] , m.digest[9] , m.digest[10] , m.digest[11] , m.digest[12] , m.digest[13] , m.digest[14] , m.digest[15] ) ;

	MD5_CTX m2 ;
	MD5Init ( &m2 , 72837 ) ;
	MD5Update ( &m2 , (unsigned char *) hash , 32 ) ;
	MD5Final ( &m2 ) ;
	sprintf ( hash , "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x" , m2.digest[0] , m2.digest[1] , m2.digest[2] , m2.digest[3] , m2.digest[4] , m2.digest[5] , m2.digest[6] , m2.digest[7] , m2.digest[8] , m2.digest[9] , m2.digest[10] , m2.digest[11] , m2.digest[12] , m2.digest[13] , m2.digest[14] , m2.digest[15] ) ;

	return pbsdk->pbsv.m_AuthClient ( &pbsdk->pbsv , fromAddr , cl_pb , hash ) ;
}

int __cdecl isPbSvEnabled ( void )
{
	if ( pbsdk == NULL ) return 0 ;
	return (int) pbsdk->pbsv.AddPbEvent ( PB_EV_ISENABLED , -1 , 0 , NULL ) ;
}

void __cdecl EnablePbSv ( void )
{
	if ( pbsdk == NULL ) return ;
	pbsdk->pbsv.AddPbEvent ( PB_EV_ENABLE , -1 , 0 , NULL ) ;
}

void __cdecl DisablePbSv ( void )
{
	if ( pbsdk == NULL ) return ;
	pbsdk->pbsv.AddPbEvent ( PB_EV_DISABLE , -1 , 0 , NULL ) ;
}

} //extern "C"

extern void __cdecl PbClientTrapConsole ( char *msg , int msglen ) ;//in pbcl.cpp
void __cdecl PbCaptureConsoleOutput ( char *msg , int msglen )
{
	if ( pbsdk == NULL ) return ;

#ifndef ID_DEDICATED	//the server has no PunkBuster client
	PbClientTrapConsole ( msg , msglen ) ;
#endif

	if ( pbsdk->pbsv.m_TrapConsole != NULL ) pbsdk->pbsv.m_TrapConsole ( &pbsdk->pbsv , msg , msglen ) ;

	if ( pbsdk->ConsoleCaptureBuf == NULL ) return ;
	int sl = strlen ( pbsdk->ConsoleCaptureBuf ) ;
	if ( sl + (int) strlen ( msg ) >= pbsdk->ConsoleCaptureBufLen ) return ;
	strcpy ( pbsdk->ConsoleCaptureBuf + sl , msg ) ;
}

//
// PbSvGameCommand
//
char * __cdecl PbSvGameCommand ( char *Cmd , char *Result )
{
	if ( pbsdk == NULL ) return NULL ;
	if ( !stricmp ( Cmd , "set_sv_punkbuster" ) ) pbsdk->pb_SetSvPunkBuster ( Result ) ;
	else if ( !stricmp ( Cmd , "ConCapBufLen" ) ) pbsdk->ConsoleCaptureBufLen = (int) Result ;
	else if ( !stricmp ( Cmd , "ConCapBuf" ) ) pbsdk->ConsoleCaptureBuf = Result ;
	else if ( !stricmp ( Cmd , "Cmd_Exec" ) ) {
		if ( !strnicmp ( Result , "Cmd_ForceTeam" , 13 ) ) {
			while ( *Result && *Result != ' ' ) ++Result ;
			*Result = 0 ;
			++Result ;
			while ( *Result && *Result == ' ' ) ++Result ;
			char *arg1 = Result ;
			while ( *Result && *Result != ' ' ) ++Result ;
			int clientIndex = atoi ( arg1 ) ;
			int team = atoi ( Result ) ;
			pbsdk->pb_ForceTeam ( clientIndex , team ) ;
		} else {
			int pb = !strnicmp ( Result , "pb_" , 3 ) ;
			pbsdk->pb_ExecCmd ( Result ) ;
			if ( pb ) PbServerForceProcess() ;
		}
	} else {
		char *arg1 = Result ;
		while ( *arg1 == ' ' ) ++arg1 ;
		while ( *arg1 && *arg1 != ' ' ) ++arg1 ;
		char *endResult = arg1 ;
		while ( *arg1 == ' ' ) ++arg1 ;

		if ( !stricmp ( Cmd , "DropClient" ) ) pbsdk->pb_DropClient ( atoi ( Result ) , arg1 ) ;
		else if ( !stricmp ( Cmd , "Cvar_Set" ) ) {
			char hold = *endResult ;
			*endResult = 0 ;
			pbsdk->pb_CvarSet ( Result , arg1 ) ;
			*endResult = hold ;
		}
	}
	
	return NULL ;
}



//
// PbSvGameQuery
//
// assumes Data buffer is appropriately size/allocated for Qtype call
char * __cdecl PbSvGameQuery ( int Qtype , char *Data )
{
	if ( pbsdk == NULL ) return NULL ;
	Data[PB_Q_MAXRESULTLEN] = 0 ;

	int i ;
	switch ( Qtype ) {
	case PB_Q_MAXCLIENTS: itoa ( pbsdk->pb_GetMaxClients() , Data , 10 ) ; break ;
	case PB_Q_CLIENT:
		i = atoi ( Data ) ;
		if ( !pbsdk->pb_GetClientInfo ( i , (stPb_Sv_Client *) Data ) ) return PbsQueryFail ;
		break ;
	case PB_Q_CVAR: strncpy ( Data , pbsdk->pb_GetCvarValue ( Data , 1 ) , PB_Q_MAXRESULTLEN ) ; break ;
	case PB_Q_STATS:
		i = atoi ( Data ) ;
		if ( !pbsdk->pb_GetClientStats ( i , Data ) ) return PbsQueryFail ;
		break ;
	}
	return NULL ;
}



//
// PbSvGameMsg
//
char * __cdecl PbSvGameMsg ( char *Msg , int Type )
{
	if ( pbsdk == NULL ) return NULL ;

	if ( !( Type & PB_MSG_CONSOLE ) ) return NULL ;
	pbsdk->pb_Outf ( 0xffffff00 , "%s: %s\n" , pbsdk->pbsv.m_msgPrefix , Msg ) ;
	return NULL ;
}



//
// PbSvSendToClient
//
char * __cdecl PbSvSendToClient ( int DataLen , char *Data , int clientIndex )
{
	if ( pbsdk != NULL ) pbsdk->pb_SendSvPacket ( DataLen , Data , clientIndex ) ;
	return NULL ;
}



//
// PbSvSendToAddrPort
//
char * __cdecl PbSvSendToAddrPort ( char *addr , unsigned short port , int DataLen , char *Data )
{
	if ( pbsdk != NULL ) pbsdk->pb_SendUdpPacket ( addr , port , DataLen , Data , true ) ;
	return NULL ;
}




#endif //#ifdef __WITHPB__
#endif // NOT_USE_PUNKBUSTER_SDK