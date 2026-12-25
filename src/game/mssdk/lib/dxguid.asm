; ===========================================================================
;
; DirectInput's identifiers that the game uses, as dxguid.lib defines them.
;
; ===========================================================================

	.686

_RDATA	SEGMENT DWORD PUBLIC 'CONST'
_RDATA	ENDS
	PUBLIC	_GUID_SysKeyboard, _GUID_SysMouse, _GUID_Key
	PUBLIC	_GUID_ZAxis, _GUID_YAxis, _GUID_XAxis

_RDATA	SEGMENT
_GUID_SysKeyboard	DD	06F1D2B61h
	DW	0D5A0h, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_GUID_SysMouse	DD	06F1D2B60h
	DW	0D5A0h, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_GUID_Key	DD	055728220h
	DW	0D33Ch, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_GUID_ZAxis	DD	0A36D02E2h
	DW	0C9F3h, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_GUID_YAxis	DD	0A36D02E1h
	DW	0C9F3h, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_GUID_XAxis	DD	0A36D02E0h
	DW	0C9F3h, 011CFh
	DB	0BFh, 0C7h, 044h, 045h, 053h, 054h, 000h, 000h
_RDATA	ENDS

	END
