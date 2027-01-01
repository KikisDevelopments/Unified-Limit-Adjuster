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
extrn g_rand:QWORD
extrn g_resumeReq:QWORD
extrn g_boneNext:QWORD
extrn g_boneClear:QWORD
extrn g_boneKeep:QWORD
extrn g_buildMask:QWORD
extrn g_resumeW0:QWORD
extrn g_resumeW1:QWORD
extrn g_resumePool:QWORD
extrn g_poolFloor:DWORD
extrn g_poolFound:DWORD
extrn g_resumeWord:QWORD
extrn g_resumeReset:QWORD
extrn g_decalUsed:DWORD
extrn g_resumeNamed:QWORD
extrn NamedBoneMissing:PROC
extrn g_fullList:WORD
extrn g_gameFree:QWORD
extrn g_resumeList:QWORD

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

; ---------------------------------------------------------------- RequiredPick
; Replaces game code 0xf75daf to 0xf75dff. The hook is 6 bytes at 0xf75daf.
; A vehicle has required extras and all of them are off. Turns one of them back
; on, chosen at random. On entry edx is the required mask, not zero, rdi is the
; vehicle and xmm6 is 1/32768. The game lists the set bits in a 16-entry stack
; array, which has no room for more extras. This counts the set bits and then
; drops the lowest one until the chosen bit is the lowest. For bits 0 to 15 the
; choice is the same as the game's. rsp is unchanged since the game's own call
; here, so the call needs no extra stack. Resumes at 0xf75e00.
RequiredPick PROC
    mov     ebx, edx
    call    qword ptr [g_rand]
    movzx   ecx, ax
    xor     eax, eax
    mov     edx, ebx
count:
    inc     eax
    lea     r8d, [rdx-1]
    and     edx, r8d
    jnz     count
    cvtsi2ss xmm0, eax
    cvtsi2ss xmm1, ecx
    mulss   xmm1, xmm6
    mulss   xmm0, xmm1
    cvttss2si ecx, xmm0
drop:
    lea     r8d, [rbx-1]
    test    ecx, ecx
    jz      found
    and     ebx, r8d
    dec     ecx
    jmp     drop
found:
    not     r8d
    and     ebx, r8d                    ; only the lowest set bit is left
    not     ebx
    and     dword ptr [rdi+0AACh], ebx
    jmp     qword ptr [g_resumeReq]
RequiredPick ENDP

; --------------------------------------------------------------- BoneMaskSplit
; Replaces the 6 bytes at game 0x65287d, cmp r10, 47h and jbe 0x65289a.
; r10 is the bone id minus 38h. The game clears a mask bit for the bones with
; ids 38h to 7fh. Ids 48h to 51h now hold break_extra_1 to 10, and the game
; never cleared those, so skip them. rax is free here.
BoneMaskSplit PROC
    cmp     r10, 47h
    ja      next
    lea     rax, [r10-10h]
    cmp     rax, 9
    jbe     keep
    jmp     qword ptr [g_boneClear]
next:
    jmp     qword ptr [g_boneNext]
keep:
    jmp     qword ptr [g_boneKeep]
BoneMaskSplit ENDP

; ------------------------------------------------------------- wheel draw mask
; Each replaces one 5-byte call of the game routine that builds two 64-bit
; masks with one bit per physics child. rcx is the fragment instance, rdx
; points to the "present" mask and r8 to the "broken" mask. The call site has
; already made room for the callee, so the stack is aligned for a call here.
MaskSiteGeneric PROC            ; site 0x55bfc4, rsi = entity of any type
    mov     r9, rsi
    call    VehicleMask
    jmp     qword ptr [g_resumeW0]
MaskSiteGeneric ENDP

MaskSiteModded PROC             ; site 0x55d715, rdi = vehicle
    mov     r9, rdi
    call    VehicleMask
    jmp     qword ptr [g_resumeW1]
MaskSiteModded ENDP

; Runs the game routine, then repairs the broken mask. The game shifts by the
; child index, so child 64 and up wrap onto bits 0 to 63. Here bits 0 to 63
; stand for children 0 to 63 only. A wheel at child w of 64 or higher then
; gets bit w-64, which is the bit the wheel drawing code tests for it.
; The game's own result stays when nothing is broken off, when the entity is
; not a vehicle, or when it has 64 children or fewer.
VehicleMask PROC
    push    rbx
    push    rsi
    push    rdi
    sub     rsp, 20h
    mov     rbx, rcx                    ; fragment instance
    mov     rsi, r8                     ; broken mask
    mov     rdi, r9                     ; entity
    call    qword ptr [g_buildMask]
    cmp     qword ptr [rsi], 0
    je      vm_done                     ; nothing broken off
    cmp     byte ptr [rdi+28h], 3
    jne     vm_done                     ; not a vehicle
    mov     rax, qword ptr [rbx+78h]
    mov     rax, qword ptr [rax+0F0h]
    test    rax, rax
    je      vm_done
    mov     ecx, dword ptr [rbx+0B8h]
    cmp     ecx, 2
    ja      vm_done
    mov     rax, qword ptr [rax+rcx*8+10h]  ; physics detail level in use
    test    rax, rax
    je      vm_done
    movzx   r11d, byte ptr [rax+11Eh]   ; child count
    cmp     r11d, 40h
    jbe     vm_done                     ; 64 children or fewer
    mov     r8, qword ptr [rax+0D0h]    ; child pointers
    mov     rax, qword ptr [rbx+68h]
    test    rax, rax
    je      vm_done
    mov     rax, qword ptr [rax+160h]
    mov     r9, qword ptr [rax]         ; broken bits, one per group
    xor     r10d, r10d                  ; new mask
    xor     ecx, ecx
vm_low:                                 ; children 0 to 63
    mov     rax, qword ptr [r8+rcx*8]
    movzx   eax, byte ptr [rax+10h]     ; group of this child
    mov     edx, eax
    shr     edx, 5
    mov     edx, dword ptr [r9+rdx*4]
    bt      edx, eax                    ; tests bit eax mod 32
    jnc     @F
    bts     r10, rcx
@@:
    inc     ecx
    cmp     ecx, 40h
    jb      vm_low
    mov     rax, qword ptr [rdi+20h]    ; model info
    mov     rax, qword ptr [rax+0B0h]
    test    rax, rax
    je      vm_store
    mov     rdi, qword ptr [rax]
    test    rdi, rdi
    je      vm_store
    xor     ecx, ecx
vm_wheel:                               ; ten wheel slots, signed child index
    movsx   eax, byte ptr [rdi+rcx*2+294h]
    cmp     eax, 40h
    jl      vm_next                     ; no wheel, or done above
    cmp     eax, r11d
    jae     vm_next
    mov     ebx, eax
    mov     rax, qword ptr [r8+rax*8]
    movzx   eax, byte ptr [rax+10h]
    mov     edx, eax
    shr     edx, 5
    mov     edx, dword ptr [r9+rdx*4]
    btr     r10, rbx                    ; clears bit rbx mod 64
    bt      edx, eax
    jnc     vm_next
    bts     r10, rbx
vm_next:
    inc     ecx
    cmp     ecx, 0Ah
    jb      vm_wheel
vm_store:
    mov     qword ptr [rsi], r10
vm_done:
    add     rsp, 20h
    pop     rdi
    pop     rsi
    pop     rbx
    ret
VehicleMask ENDP

; ---------------------------------------------------------- vehicle model pool
; Replaces the 7 bytes at game 0x632641, mov r8d, [rbx+324h]. rbx is the
; loaded gameconfig and r8d the pool size. rax and edx are live and preserved.
; Stores the size the game asked for, then raises it to g_poolFloor if lower.
ModelPoolFloor PROC
    mov     r8d, dword ptr [rbx+324h]
    mov     dword ptr [g_poolFound], r8d
    cmp     r8d, dword ptr [g_poolFloor]
    jge     @F
    mov     r8d, dword ptr [g_poolFloor]
@@:
    jmp     qword ptr [g_resumePool]
ModelPoolFloor ENDP

; ------------------------------------------------- decals on bones 128 to 254
; These four run only with DecalsHighBones on. BoneRemapHigh and EntryInitHigh
; then stand in for BoneRemapInit and EntryInitExt at the same two sites.

; Hook 0x1709a6b, resume 0x1709ad1. Same job as BoneRemapInit. table2 has 128
; entries, so a bone of 80h or more is looked up in the list the game keeps
; beside it: the bone of each slot, 16 bytes at [rbp+68h], with the number of
; slots in use at [rbp-30h]. The last match counts, as it does in table2.
BoneRemapHigh PROC
    push    rsi
    sub     rsp, 28h
    mov     rbx, rax
    lea     rcx, [rbp-180h]
    mov     edx, 0FFh
    mov     r8d, 100h
    call    qword ptr [g_fill]
    mov     r10d, r13d
    cmp     r10d, 100h
    jbe     @F
    mov     r10d, 100h
@@:
    test    r10d, r10d
    je      br_done
    mov     r9, qword ptr [rbp+3608h]
    mov     r11d, dword ptr [rbp-30h]
    xor     esi, esi
br_loop:
    movzx   edx, byte ptr [rbx+rsi*2]
    test    r9, r9
    je      @F
    movzx   edx, byte ptr [r9+rdx*2]
@@:
    cmp     edx, 80h
    jae     br_high
    movzx   eax, byte ptr [rbp+rdx+2C0h]
    jmp     br_store
br_high:
    mov     eax, r11d
br_find:
    sub     eax, 1
    jb      br_next                     ; no slot, the entry stays 0ffh
    cmp     byte ptr [rbp+rax+68h], dl
    jne     br_find
br_store:
    mov     byte ptr [rbp+rsi-180h], al
br_next:
    inc     esi
    cmp     esi, r10d
    jb      br_loop
br_done:
    add     rsp, 28h
    pop     rsi
    jmp     qword ptr [g_resumeA]
BoneRemapHigh ENDP

; Hook 0x1707aa2, resume 0x1707c30. Same job as EntryInitExt. tableA, the list
; entry of each bone, is 256 bytes at [rsp+20h] here. Nothing after this chunk
; reads the game's 128-byte copy at [rbp+60h].
EntryInitHigh PROC
    push    rsi
    push    rdi
    push    rbx
    sub     rsp, 128h
    lea     rcx, [rsp+20h]
    mov     edx, 0FFh
    mov     r8d, 100h
    call    qword ptr [g_fill]
    movzx   r10d, byte ptr [rdi+3A8h]   ; list length
    mov     rdx, qword ptr [rbp+260h]   ; bone ids, rising
    mov     r9,  qword ptr [rbp+268h]   ; detail level ids or 0
    mov     r11d, dword ptr [rbp+248h]  ; detail level wanted
    xor     eax, eax
    xor     ecx, ecx
ei_bone:
    cmp     eax, r10d
    jae     ei_mesh
    cmp     byte ptr [rdx+rax], cl
    jne     ei_next
    test    r9, r9
    je      ei_store
    movzx   r8d, byte ptr [r9+rax]
    cmp     r8d, r11d
    jne     ei_skip
ei_store:
    mov     byte ptr [rsp+rcx+20h], al
ei_skip:
    inc     eax
ei_next:
    inc     ecx
    cmp     ecx, 100h
    jb      ei_bone
ei_mesh:
    movzx   ebx, byte ptr [rdi+3A9h]    ; mesh bone count, 0 when it has no list
    lea     rcx, [rbp-180h]
    mov     edx, 0FFh
    mov     r8d, 100h
    call    qword ptr [g_fill]
    xor     eax, eax
    test    ebx, ebx
    jne     ei_list
ei_copy:
    mov     cl, byte ptr [rsp+rax+20h]
    mov     byte ptr [rbp+rax-180h], cl
    inc     eax
    cmp     eax, 100h
    jb      ei_copy
    jmp     ei_done
ei_list:
    mov     rcx, qword ptr [rbp+270h]
ei_word:
    movzx   edx, byte ptr [rcx+rax*2]
    mov     dl, byte ptr [rsp+rdx+20h]
    mov     byte ptr [rbp+rax-180h], dl
    inc     eax
    cmp     eax, ebx
    jb      ei_word
ei_done:
    add     rsp, 128h
    pop     rbx
    pop     rdi
    pop     rsi
    jmp     qword ptr [g_resumeB]
EntryInitHigh ENDP

; Hook 0x1708066, resume 0x170806e. Replaces movsx ebx, bl and mov [rsp+50h], bx.
; The decal stores this bone index. 0ffh still means none and becomes -1.
; rax is live and preserved.
DecalBoneWord PROC
    movzx   ebx, bl
    cmp     ebx, 0FFh
    jne     @F
    or      ebx, -1
@@:
    mov     word ptr [rsp+50h], bx
    jmp     qword ptr [g_resumeWord]
DecalBoneWord ENDP

; Hook 0x1710434, resume 0x171043a. Replaces add rax, 2000h. The game empties
; its decal matrix memory here, so ULA's own is emptied too.
DecalArenaReset PROC
    add     rax, 2000h
    mov     dword ptr [g_decalUsed], 0
    jmp     qword ptr [g_resumeReset]
DecalArenaReset ENDP

; -------------------------------------------------------------- NamedBoneStore
; Hook 0x65225f, resume 0x652267. Replaces mov al, [r8+42h] and
; mov [rdx+rcx+10h], al. The vehicle model loader stores the index of one named
; bone here, once per name. r8 is the bone, rdx the bone id, rcx the per model
; structure, r14 the name table entry and rdi the model info. An index of 127 or
; less is stored as before. Above that the entry becomes 0ffh, which means the
; model has no such bone. The registers a call may change are free here, and the
; game makes its own calls with this rsp, so the call needs no extra stack.
NamedBoneStore PROC
    movzx   eax, word ptr [r8+42h]
    cmp     eax, 7Fh
    ja      @F
    mov     byte ptr [rdx+rcx+10h], al
    jmp     qword ptr [g_resumeNamed]
@@:
    mov     byte ptr [rdx+rcx+10h], 0FFh
    mov     rcx, rdi
    mov     rdx, r14
    mov     r8d, eax
    call    NamedBoneMissing
    jmp     qword ptr [g_resumeNamed]
NamedBoneStore ENDP

; ---------------------------------------------------------------- MeshListFree
; Hook 0x141bfca, resume 0x141bfd3. Replaces mov rcx, [rbx+68h] and the call
; that frees it. A mesh that is destroyed frees its bone list here. rbx is the
; mesh. The list AutoBoneFix gives to repaired meshes belongs to ULA, so the
; game must not free it. The registers a call may change are free here, and the
; game makes its own call with this rsp, so the call needs no extra stack.
MeshListFree PROC
    mov     rcx, qword ptr [rbx+68h]
    lea     rax, g_fullList
    cmp     rcx, rax
    je      @F
    call    qword ptr [g_gameFree]
@@:
    jmp     qword ptr [g_resumeList]
MeshListFree ENDP

_TEXT ENDS
END
