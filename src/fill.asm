; void fill32(uint32_t *dst, uint32_t rgba, size_t count)
; Адрес начала строки может быть не выровнен на 16 байт
bits 64
section .text
global fill32
fill32:
%ifidn __OUTPUT_FORMAT__, win64
    mov r10, rcx
    mov eax, edx
    mov rcx, r8
%else
    mov r10, rdi
    mov eax, esi
    mov rcx, rdx
%endif
    movd xmm0, eax
    pshufd xmm0, xmm0, 0
    mov rdx, rcx
    shr rdx, 2
    jz .tail
.loop:
    movdqu [r10], xmm0
    add r10, 16
    dec rdx
    jnz .loop
.tail:
    and ecx, 3
    jz .done
.last:
    mov [r10], eax
    add r10, 4
    dec ecx
    jnz .last
.done:
    ret
%ifidn __OUTPUT_FORMAT__, elf64
section .note.GNU-stack noalloc noexec nowrite progbits
%endif
