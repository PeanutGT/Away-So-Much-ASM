; dev/needle - Needle: store the inputs with
; STOSW, then REPNE SCASW finds the first
; copy of the last input (the needle).
.data
buf  WORD 32 DUP(0)
.code
main PROC
    call Forward       ; onto the input port
    mov  di, OFFSET buf
    mov  bx, 0         ; how many were read
read:
    call ReadInt
    jc   search
    stosw              ; [DI] = AX, DI + 2
    inc  bx
    jmp  read
search:
    mov  ax, [di-2]    ; the needle
    sub  bx, 1         ; numbers before it
    mov  cx, bx
    mov  di, OFFSET buf
    repne scasw        ; stops on the first match
    sub  bx, cx        ; position, first = 1
    mov  ax, bx
    call Forward
    call Forward
    call Forward
    call Forward
    call WriteInt
    exit
main ENDP
