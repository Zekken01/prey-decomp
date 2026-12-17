/* enc2strNew.cpp: decodes the scrambled strings SecuROM keeps in its data
   (int length, then bytes each XORed with the next). From SecuROM's Mac
   sources (/Volumes/Projects/Projekte/subversion/mixer/src/enc2str/); built
   with -g as C++, the functions with C linkage. Names, types and line
   numbers come from the bundle's stabs. */
#include <string.h>

extern "C" {
char *enc2strNew_r( char *sBuff, char *sDest, int iDestSize );
char *enc2strNew( char *sBuff );
}





char *enc2strNew_r( char *sBuff, char *sDest, int iDestSize )
{
	int iC;
	int iLen;
	char *pRet;
	char sTmp[4096];

	pRet = sBuff + 4;
	iLen = *(int *)sBuff;
	if ( iLen > 0xfff || iLen < 0 ) {
		return sBuff;
	}
	memset( sTmp, 0, sizeof( sTmp ) );
	memcpy( sTmp, pRet, iLen );
	for ( iC = iLen - 2; iC >= 0; iC-- ) {
		sTmp[iC] = sTmp[iC] ^ sTmp[iC + 1];
	}
	int iSize = iLen + 1;
	if ( iSize > iDestSize )
		iSize = iDestSize;
	memcpy( sDest, sTmp, iSize );
	return sDest;
}

static char gEnc2StrBuf[4096];

char *enc2strNew( char *sBuff )
{
	return enc2strNew_r( sBuff, gEnc2StrBuf, 4096 );
}
