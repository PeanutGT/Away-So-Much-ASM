; user/diff - Diff: compare arrays
.data
a WORD 16 DUP(0)
b WORD 16 DUP(0)
n WORD 0

.code
main PROC
    call Forward        ; onto I
    call ReadInt
    mov  n, ax
    mov  cx, ax
    mov  di, OFFSET a
readA:
    call ReadInt
    mov  [di], ax
    add  di, 2
    loop readA
    mov  cx, n
    mov  di, OFFSET b
readB:
    call ReadInt
    mov  [di], ax
    add  di, 2
    loop readB
    mov  si, OFFSET a
    mov  di, OFFSET b
    mov  cx, n
    repe cmpsw
    mov  ax, 0
count:
    cmp  cx, n
    je   found
    inc  ax
    inc  cx
    jmp  count
found:
    dec  ax
    call Forward        ; onto U
    call WriteInt
    exit
main ENDP
