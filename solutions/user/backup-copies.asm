; user/backup-copies - Backup Copies: two loops, push/pop keeps the outer CX safe
.data
arr WORD 16 DUP(0)
n   WORD 0

.code
main PROC
    call Forward            ; onto the input port
    mov  si, 0
readLoop:
    call ReadInt
    jc   walk
    mov  arr[si], ax
    add  si, 2
    inc  n
    jmp  readLoop
walk:
    call Forward
    call Forward            ; output port
    mov  cx, 3              ; three copies
outer:
    push cx                 ; the inner loop also uses CX
    mov  cx, n
    mov  si, 0
inner:
    mov  ax, arr[si]
    call WriteInt
    add  si, 2
    loop inner
    pop  cx
    loop outer
    exit
main ENDP
