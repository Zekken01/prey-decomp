; ===========================================================================
;
; Logitech keyboard display library, version 1, as linked into the game.
;
; Finds Logitech's display program through the registry, loads it and passes
; every call on to the table of functions it returns.
;
; Logitech shipped this as a compiled library, made with an older compiler
; than the game's, so it is kept in assembly here.
;
; ===========================================================================

	.686

_TEXT	SEGMENT BYTE PUBLIC 'CODE'
_TEXT	ENDS
_DATA	SEGMENT PARA PUBLIC 'DATA'
_DATA	ENDS
_BSS	SEGMENT DWORD PUBLIC 'BSS'
_BSS	ENDS
	ASSUME	CS:FLAT, DS:FLAT, ES:FLAT, SS:FLAT

ERROR_ALREADY_INITIALIZED	EQU 1247
ERROR_SERVICE_NOT_ACTIVE	EQU 1062
RPC_S_SERVER_UNAVAILABLE	EQU 1722
HKEY_LOCAL_MACHINE			EQU 80000002h
KEY_READ					EQU 20019h
MAX_PATH					EQU 260

; the table of functions Logitech's program returns
lcdInit				EQU 0
lcdDeInit			EQU 4
lcdConnect			EQU 12
lcdDisconnect		EQU 16
lcdEnumerate		EQU 20
lcdOpen				EQU 24
lcdClose			EQU 28
lcdUpdateBitmap		EQU 36

	EXTERN	__imp__RegOpenKeyExA@20:DWORD
	EXTERN	__imp__RegQueryValueExA@24:DWORD
	EXTERN	__imp__RegCloseKey@4:DWORD
	EXTERN	__imp__LoadLibraryA@4:DWORD
	EXTERN	__imp__GetProcAddress@8:DWORD
	EXTERN	__imp__FreeLibrary@4:DWORD

	COMM	_lcdInterface:DWORD

_DATA	SEGMENT
serverKey		DD	serverKeyName
serverKeyName	DB	'SOFTWARE\Classes\CLSID\{FE750200-B72E-11d9-829B-0050DA1A72D3}\ServerBinary', 0
	ALIGN	4
interfaceName	DB	'GetInterface', 0
_DATA	ENDS

_BSS	SEGMENT
library			DD	?
getInterface	DD	?
libraryPath		DB	MAX_PATH DUP (?)
initialized		DD	?
_BSS	ENDS

_TEXT	SEGMENT

	PUBLIC	_lgLcdInit@0, _lgLcdDeInit@0, _lgLcdConnect@4, _lgLcdDisconnect@4, _lgLcdEnumerate@12
	PUBLIC	_lgLcdOpen@4, _lgLcdClose@4, _lgLcdUpdateBitmap@12

; DWORD lgLcdInit( void )
_lgLcdInit@0 PROC
	cmp	initialized, 0
	je	load
	mov	eax, ERROR_ALREADY_INITIALIZED
	ret
load:
	call	LoadServer
	test	eax, eax
	je	failed
	mov	eax, _lcdInterface
	mov	initialized, 1
	jmp	dword ptr [eax + lcdInit]
failed:
	mov	eax, RPC_S_SERVER_UNAVAILABLE
	ret
_lgLcdInit@0 ENDP

; Load Logitech's program and ask it for its functions. Returns whether that worked.
LoadServer PROC
	push	ebp
	mov	ebp, esp
	sub	esp, 12
	lea	eax, [ebp - 4]				; key
	push	ebx
	xor	ebx, ebx
	push	eax
	push	KEY_READ
	push	ebx
	push	serverKey
	push	HKEY_LOCAL_MACHINE
	call	__imp__RegOpenKeyExA@20
	test	eax, eax
	jne	return
	lea	eax, [ebp - 8]				; size of the path
	push	esi
	push	eax
	mov	esi, OFFSET libraryPath
	lea	eax, [ebp - 12]				; type of the value
	push	esi
	push	eax
	push	ebx
	push	ebx
	mov	dword ptr [ebp - 8], MAX_PATH
	push	dword ptr [ebp - 4]
	call	__imp__RegQueryValueExA@24
	test	eax, eax
	jne	close
	push	esi
	call	__imp__LoadLibraryA@4
	test	eax, eax
	mov	library, eax
	je	close
	push	OFFSET interfaceName
	push	eax
	call	__imp__GetProcAddress@8
	test	eax, eax
	mov	getInterface, eax
	je	unload
	push	1							; version
	call	eax
	test	eax, eax
	setne	bl
	test	ebx, ebx
	mov	_lcdInterface, eax
	jne	close
unload:
	call	FreeServer
close:
	push	dword ptr [ebp - 4]
	call	__imp__RegCloseKey@4
	pop	esi
return:
	mov	eax, ebx
	pop	ebx
	leave
	ret
LoadServer ENDP

FreeServer PROC
	mov	eax, library
	test	eax, eax
	je	forget
	push	eax
	call	__imp__FreeLibrary@4
	and	library, 0
forget:
	and	_lcdInterface, 0
	push	1
	pop	eax
	ret
FreeServer ENDP

; DWORD lgLcdDeInit( void )
_lgLcdDeInit@0 PROC
	cmp	initialized, 0
	jne	unload
	xor	eax, eax
	ret
unload:
	mov	eax, _lcdInterface
	push	esi
	call	dword ptr [eax + lcdDeInit]
	mov	esi, eax
	call	FreeServer
	and	initialized, 0
	mov	eax, esi
	pop	esi
	ret
_lgLcdDeInit@0 ENDP

; DWORD lgLcdConnect( lgLcdConnectContext *ctx )
_lgLcdConnect@4 PROC
	cmp	initialized, 0
	jne	callConnect
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneConnect
callConnect:
	push	dword ptr [esp + 4]
	mov	eax, _lcdInterface
	call	dword ptr [eax + lcdConnect]
doneConnect:
	ret	4
_lgLcdConnect@4 ENDP

; DWORD lgLcdDisconnect( int connection )
_lgLcdDisconnect@4 PROC
	cmp	initialized, 0
	jne	callDisconnect
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneDisconnect
callDisconnect:
	push	dword ptr [esp + 4]
	mov	eax, _lcdInterface
	call	dword ptr [eax + lcdDisconnect]
doneDisconnect:
	ret	4
_lgLcdDisconnect@4 ENDP

; DWORD lgLcdEnumerate( int connection, int index, lgLcdDeviceDesc *description )
_lgLcdEnumerate@12 PROC
	cmp	initialized, 0
	jne	callEnumerate
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneEnumerate
callEnumerate:
	push	dword ptr [esp + 12]
	mov	eax, _lcdInterface
	push	dword ptr [esp + 12]
	push	dword ptr [esp + 12]
	call	dword ptr [eax + lcdEnumerate]
doneEnumerate:
	ret	12
_lgLcdEnumerate@12 ENDP

; DWORD lgLcdOpen( lgLcdOpenContext *ctx )
_lgLcdOpen@4 PROC
	cmp	initialized, 0
	jne	callOpen
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneOpen
callOpen:
	push	dword ptr [esp + 4]
	mov	eax, _lcdInterface
	call	dword ptr [eax + lcdOpen]
doneOpen:
	ret	4
_lgLcdOpen@4 ENDP

; DWORD lgLcdClose( int device )
_lgLcdClose@4 PROC
	cmp	initialized, 0
	jne	callClose
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneClose
callClose:
	push	dword ptr [esp + 4]
	mov	eax, _lcdInterface
	call	dword ptr [eax + lcdClose]
doneClose:
	ret	4
_lgLcdClose@4 ENDP

; DWORD lgLcdUpdateBitmap( int device, const lgLcdBitmapHeader *bitmap, DWORD priority )
_lgLcdUpdateBitmap@12 PROC
	cmp	initialized, 0
	jne	callUpdateBitmap
	mov	eax, ERROR_SERVICE_NOT_ACTIVE
	jmp	doneUpdateBitmap
callUpdateBitmap:
	push	dword ptr [esp + 12]
	mov	eax, _lcdInterface
	push	dword ptr [esp + 12]
	push	dword ptr [esp + 12]
	call	dword ptr [eax + lcdUpdateBitmap]
doneUpdateBitmap:
	ret	12
_lgLcdUpdateBitmap@12 ENDP

_TEXT	ENDS

	END
