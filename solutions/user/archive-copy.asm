; user/archive-copy - Archive Copy: copy
; the first K records behind the last one,
; then write N records from K on
.data
arr WORD 32 DUP(0)
k   WORD 0
n   WORD 0

.code
main PROC
    call Forward    ; onto the input port
    call ReadInt
    mov  k, ax
    mov  di, OFFSET arr
read:
    call ReadInt
    jc   copy
    mov  [di], ax
    add  di, 2
    inc  n
    jmp  read
copy:
    ; DI is right behind the last record
    mov  si, OFFSET arr
    mov  cx, k
    rep movsw
    ; now SI is at record K: start there
    call Forward
    call Forward    ; output port
    mov  cx, n
out1:
    lodsw           ; AX = [SI], SI + 2
    call WriteInt
    loop out1
    exit
main ENDP
