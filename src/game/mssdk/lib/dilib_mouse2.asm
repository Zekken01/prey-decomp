; ===========================================================================
;
; DirectInput's description of a mouse's data, as dinput.lib defines it:
; three axes and eight buttons. The library keeps the table with the code.
;
; ===========================================================================

	.686

_TEXT	SEGMENT PARA PUBLIC 'CODE'
_TEXT	ENDS
_RDATA	SEGMENT DWORD PUBLIC 'CONST'
_RDATA	ENDS
	EXTERN	_GUID_XAxis:DWORD, _GUID_YAxis:DWORD, _GUID_ZAxis:DWORD
	PUBLIC	_c_dfDIMouse2

DIDF_RELAXIS		EQU 2
DIDFT_AXIS			EQU 3
DIDFT_BUTTON		EQU 0Ch
DIDFT_ANYINSTANCE	EQU 0FFFF00h
DIDFT_OPTIONAL		EQU 80000000h

_TEXT	SEGMENT
mouseObjects LABEL DWORD
	DD	_GUID_XAxis, 0, DIDFT_AXIS OR DIDFT_ANYINSTANCE, 0
	DD	_GUID_YAxis, 4, DIDFT_AXIS OR DIDFT_ANYINSTANCE, 0
	DD	_GUID_ZAxis, 8, DIDFT_OPTIONAL OR DIDFT_AXIS OR DIDFT_ANYINSTANCE, 0
	DD	0, 12, DIDFT_BUTTON OR DIDFT_ANYINSTANCE, 0
	DD	0, 13, DIDFT_BUTTON OR DIDFT_ANYINSTANCE, 0
button = 14
REPT 6
	DD	0, button, DIDFT_OPTIONAL OR DIDFT_BUTTON OR DIDFT_ANYINSTANCE, 0
	button = button + 1
ENDM
_TEXT	ENDS

_RDATA	SEGMENT
_c_dfDIMouse2	DD	24, 16, DIDF_RELAXIS, 20, 11, mouseObjects
_RDATA	ENDS

	END
