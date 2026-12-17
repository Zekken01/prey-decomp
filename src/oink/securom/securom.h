/*
 * SecuROM for Mac: declarations shared by the check module's files.
 * Our reconstruction; the original header is not available.
 */
#ifndef SECUROM_H
#define SECUROM_H

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

typedef unsigned char Boolean;
typedef short SInt16;
typedef unsigned short UInt16;
typedef const unsigned char *ConstStringPtr;
typedef void *ModalFilterUPP;

#pragma options align=mac68k
typedef struct AlertStdAlertParamRec {
	Boolean movable;
	Boolean helpButton;
	ModalFilterUPP filterProc;
	ConstStringPtr defaultText;
	ConstStringPtr cancelText;
	ConstStringPtr otherText;
	SInt16 defaultButton;
	SInt16 cancelButton;
	UInt16 position;
} AlertStdAlertParamRec;
#pragma options align=reset

extern int StandardAlert( SInt16 alertType, ConstStringPtr error, ConstStringPtr explanation,
	const AlertStdAlertParamRec *param, SInt16 *outItemHit );

typedef struct KEY {
	unsigned int d[4];
} KEY;

/* the block the loader passes to do_main */
struct checkParams {
	int unknown0;
	int mode;
	int base;
	int projectID;
	unsigned char key_base[16];
	unsigned char checker_key[16];
};

/* the same block, as the hardware check reads it */
struct hwParams {
	int unknown0;
	int mode;
	unsigned char id[3][16];
};

/* data */
extern unsigned char hwid[64];
extern unsigned char protectiontitle[8];
extern unsigned char protectiontext[0xb7];
extern unsigned char protectionbutton[9];
extern unsigned char hwprotectiontitle[0xc];
extern unsigned char hwprotectiontext[0x7c];
extern int base;
extern int projectID;
extern KEY key_base;
extern KEY checker_key;

/* functions defined in other files */
unsigned char *loadPreferences( void );
void storePreferences( void );
void printBinData( unsigned char *data );
void initReadFramework( void );
void finalizeReadFramework( void );
void initReadDevices( void );
void closeDevice( void );
Boolean hasMoreReadDevices( void );
void nextReadDevice( void );
void initClockFramework( void );
int checkdisc( unsigned char *binData );
char *enc2strNew( unsigned char *enc );
unsigned char *cstring2pascal( char *s );
void get_HWID( unsigned char *out );

#endif
