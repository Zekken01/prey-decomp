# DECOMP: STAND-IN, NOT RECOVERED CODE.
# The original engine links one object between tools/compilers/dmap/usurface.o
# and sys/osx/macosx_cdcheck.o that adds only an unwind CIE to __eh_frame: a
# C++ file with no functions of its own, no data and no static initializer,
# whose inline functions' records all coalesce into earlier copies. Nothing in
# the binary names it. This file gives the link the same 28-byte CIE, in the
# form GCC 4.0 writes it, so the rest of the binary lands at the original's
# addresses. Replace it with the real source if that is ever found.
	.section __TEXT,__eh_frame,coalesced,no_toc+strip_static_syms+live_support
EH_frame1:
	.set L$set$0,LECIE1-LSCIE1
	.long L$set$0
LSCIE1:
	.long	0x0
	.byte	0x1
	.ascii "zPR\0"
	.byte	0x1
	.byte	0x7c
	.byte	0x8
	.byte	0x6
	.byte	0x9b
	.long	L___gxx_personality_v0$non_lazy_ptr-.
	.byte	0x10
	.byte	0xc
	.byte	0x5
	.byte	0x4
	.byte	0x88
	.byte	0x1
	.align 2
LECIE1:
	.section __IMPORT,__pointers,non_lazy_symbol_pointers
L___gxx_personality_v0$non_lazy_ptr:
	.indirect_symbol ___gxx_personality_v0
	.long	0
	.subsections_via_symbols
