#ifdef _WIN32
.section .rdata,"dr"
#else
.section .rodata
#endif
.global music_data
.global music_bytes
music_data:
.incbin "assets/megalovania.ogg"
music_end:
.balign 4
music_bytes:
.long music_end - music_data
#ifndef _WIN32
.section .note.GNU-stack,"",@progbits
#endif
