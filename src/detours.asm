; UnifiedLimitAdjuster detours, MASM x64.
; Each detour is entered by a jump from the middle of a game function and
; runs in that function's register context.

extrn g_fill:QWORD
extrn g_resumeA:QWORD
extrn g_resumeB:QWORD
extrn g_resumeD0:QWORD
extrn g_resumeD1:QWORD
extrn g_resumeD2:QWORD
extrn g_resumeT2:QWORD
extrn g_resumeBvh:QWORD
extrn g_resumeG0:QWORD
extrn g_resumeG1:QWORD
extrn g_resumeG2:QWORD

_TEXT SEGMENT

; --------------------------------------------------------------- BoneRemapInit
; Replaces game code 0x1709a6b to 0x1709ad0. The hook is 5 bytes at 0x1709a6b.
; On entry rax is the per-bone word table, r13d the bone count and rbp the
; game frame.
; Rebuilds the 256-byte bone remap table at [rbp-180h]. Fills it with 0xff.
; For each bone i it reads the low byte v of wordtable[i]. If [rbp+3608h] is
; set, v becomes the low byte of remap2[v]. If v is 7Fh or less, out[i] is
; table2[v]. table2 is the 128 entries at [rbp+2C0h].
; Leaves the word table in rbx as the original code did. Resumes at 0x1709ad1.
BoneRemapInit PROC
    push    rsi
    sub     rsp, 28h
    mov     rbx, rax
    lea     rcx, [rbp-180h]
    mov     edx, 0FFh
    mov     r8d, 100h
    call    qword ptr [g_fill]
    mov     r10d, r13d
    cmp     r10d, 100h
    jbe     cnt_ok
    mov     r10d, 100h
cnt_ok:
    xor     esi, esi
    test    r10d, r10d
    je      done
    mov     r9, qword ptr [rbp+3608h]
loop1:
    movzx   edx, byte ptr [rbx+rsi*2]
    test    r9, r9
    je      nomap
    movzx   edx, byte ptr [r9+rdx*2]
nomap:
    cmp     edx, 7Fh
    ja      skip
    movzx   eax, byte ptr [rbp+rdx+2C0h]
    mov     byte ptr [rbp+rsi-180h], al
skip:
    inc     rsi
    cmp     esi, r10d
    jb      loop1
done:
    add     rsp, 28h
    pop     rsi
    jmp     qword ptr [g_resumeA]
BoneRemapInit ENDP

; ---------------------------------------------------------------- EntryInitExt
; Replaces game code 0x1707aa2 to 0x1707c2f. The hook is 6 bytes at 0x1707aa2.
; On entry rdi is the object and rbp the game frame. rsi must be preserved.
; Builds tableA, the 128-byte inverse map at [rbp+60h]. Then builds tableB,
; 256 bytes at [rbp-180h]. tableB is either tableA followed by 0xff, or 0xff
; with one write per bone.
EntryInitExt PROC
    push    rsi
    push    rdi
    push    rbx
    sub     rsp, 28h
    lea     rcx, [rbp+60h]
    mov     edx, 0FFh
    mov     r8d, 80h
    call    qword ptr [g_fill]
    movzx   r10d, byte ptr [rdi+3A8h]
    mov     rdx, qword ptr [rbp+260h]
    mov     r9,  qword ptr [rbp+268h]
    mov     r11d, dword ptr [rbp+248h]
    xor     eax, eax
    xor     ecx, ecx
    test    r10d, r10d
    je      l2
l1:
    cmp     eax, r10d
    jae     l1c
    mov     r8d, eax
    cmp     byte ptr [rdx+r8], cl
    jne     l1c
    test    r9, r9
    je      store
    movzx   r8d, byte ptr [r9+r8]
    cmp     r8d, r11d
    jne     l1b
store:
    mov     byte ptr [rbp+rcx+60h], al
l1b:
    inc     eax
l1c:
    inc     ecx
    cmp     ecx, 80h
    jb      l1
l2:
    movzx   ebx, byte ptr [rdi+3A9h]
    lea     rcx, [rbp-180h]
    mov     edx, 0FFh
    mov     r8d, 100h
    call    qword ptr [g_fill]
    test    ebx, ebx
    jne     l3
    xor     ecx, ecx
cp:
    mov     al, byte ptr [rbp+rcx+60h]
    mov     byte ptr [rbp+rcx-180h], al
    inc     ecx
    cmp     ecx, 80h
    jb      cp
    jmp     l4
l3:
    mov     rcx, qword ptr [rbp+270h]
    xor     eax, eax
    test    ebx, ebx
    je      l4
l3l:
    movzx   edx, byte ptr [rcx+rax*2]
    cmp     edx, 7Fh
    ja      l3f
    mov     r8b, byte ptr [rbp+rdx+60h]
    jmp     l3w
l3f:
    mov     r8b, 0FFh
l3w:
    mov     byte ptr [rbp+rax-180h], r8b
    inc     eax
    cmp     eax, ebx
    jb      l3l
l4:
    add     rsp, 28h
    pop     rbx
    pop     rdi
    pop     rsi
    jmp     qword ptr [g_resumeB]
EntryInitExt ENDP

; ------------------------------------------------------------- Table2WriteGuard
; Replaces the 7 bytes at game 0x1709856, mov [rbp+rbx+2C0h], al.
; ebx is the zero-extended bone id, 0 to 255. table2 has only 128 entries.
Table2WriteGuard PROC
    cmp     ebx, 80h
    jae     @F
    mov     byte ptr [rbp+rbx+2C0h], al
@@:
    jmp     qword ptr [g_resumeT2]
Table2WriteGuard ENDP

; ------------------------------------------------------------------ decal guards
; Clamp the bone index to 80h, so bones 128 and up never index the
; 128-entry decal tables.
DecalGuard0 PROC
    movzx   eax, word ptr [rax+5Eh]
    cmp     eax, 80h
    jbe     @F
    mov     eax, 80h
@@:
    add     r15, 0Fh
    jmp     qword ptr [g_resumeD0]
DecalGuard0 ENDP

DecalGuard1 PROC
    movzx   r13d, word ptr [rax+5Eh]
    cmp     r13d, 80h
    jbe     @F
    mov     r13d, 80h
@@:
    add     r14, 0Fh
    jmp     qword ptr [g_resumeD1]
DecalGuard1 ENDP

DecalGuard2 PROC
    mov     r14d, dword ptr [rax+20h]
    cmp     r14d, 80h
    jbe     @F
    mov     r14d, 80h
@@:
    mov     rax, qword ptr [rdi]
    jmp     qword ptr [g_resumeD2]
DecalGuard2 ENDP

; ------------------------------------------------------------------ BvhCloneCap
; Replaces the 5 bytes at game 0x1546007, movzx r12d, word ptr [rdx+78h].
; rdx is the source BVH. rax is live and preserved. ecx is free here.
; The clone allocates capacity*16 bytes for subtree headers. A rebuild writes
; two or more headers for a BVH with more than 128 nodes, which is 65 or more
; physics children. So raise the capacity to maxNodes/2, the rule the game's
; own builder uses. A BVH with 128 nodes or fewer is unchanged.
BvhCloneCap PROC
    movzx   r12d, word ptr [rdx+78h]
    mov     ecx, dword ptr [rdx+0Ch]
    cmp     ecx, 80h
    jle     @F
    sar     ecx, 1
    cmp     r12d, ecx
    cmovb   r12d, ecx
@@:
    jmp     qword ptr [g_resumeBvh]
BvhCloneCap ENDP

; ---------------------------------------------------------------- glass clears
; Each replaces the two qword stores, 8 bytes, that zero the vehicle glass
; bitsets. rax is the glass extension, now 28h bytes. A is 16 bytes at +8 and
; B is 16 bytes at +18h. The named register holds zero at its site.
GlassClearRcx PROC
    mov     qword ptr [rax+8], rcx
    mov     qword ptr [rax+10h], rcx
    mov     qword ptr [rax+18h], rcx
    mov     qword ptr [rax+20h], rcx
    jmp     qword ptr [g_resumeG0]
GlassClearRcx ENDP

GlassClearR12 PROC
    mov     qword ptr [rax+8], r12
    mov     qword ptr [rax+10h], r12
    mov     qword ptr [rax+18h], r12
    mov     qword ptr [rax+20h], r12
    jmp     qword ptr [g_resumeG1]
GlassClearR12 ENDP

GlassClearR15 PROC
    mov     qword ptr [rax+8], r15
    mov     qword ptr [rax+10h], r15
    mov     qword ptr [rax+18h], r15
    mov     qword ptr [rax+20h], r15
    jmp     qword ptr [g_resumeG2]
GlassClearR15 ENDP

_TEXT ENDS
END
