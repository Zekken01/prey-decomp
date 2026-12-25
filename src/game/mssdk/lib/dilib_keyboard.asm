; ===========================================================================
;
; DirectInput's description of a keyboard's data, as dinput.lib defines it:
; one byte for each of 256 keys. The library keeps the table with the code.
;
; ===========================================================================

	.686

_TEXT	SEGMENT PARA PUBLIC 'CODE'
_TEXT	ENDS
CONST	SEGMENT DWORD PUBLIC 'CONST'
CONST	ENDS
	EXTERN	_GUID_Key:DWORD
	PUBLIC	_c_dfDIKeyboard

DIDF_RELAXIS		EQU 2
DIDFT_BUTTON		EQU 0Ch
DIDFT_OPTIONAL		EQU 80000000h

_TEXT	SEGMENT
keyboardObjects LABEL DWORD
key = 0
REPT 256
	DD	_GUID_Key, key, DIDFT_OPTIONAL OR DIDFT_BUTTON OR (key SHL 8), 0
	key = key + 1
ENDM
_TEXT	ENDS

CONST	SEGMENT
_c_dfDIKeyboard	DD	24, 16, DIDF_RELAXIS, 256, 256, keyboardObjects
CONST	ENDS

	END
