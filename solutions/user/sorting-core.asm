; user/sorting-core - Sorting Core: store the input in an array, bubble sort (signed), write it out
.data
arr WORD 16 DUP(0)
n   WORD 0

.code
main PROC
    call Forward            ; step onto the input port
    mov  si, 0
readLoop:
    call ReadInt
    jc   sort
    mov  arr[si], ax
    add  si, 2              ; next WORD
    inc  n
    jmp  readLoop
sort:
    mov  cx, n
    dec  cx                 ; n - 1 passes
outer:
    push cx                 ; inner loop also uses CX
    mov  si, 0
inner:
    mov  ax, arr[si]
    cmp  ax, arr[si+2]
    jle  noSwap             ; signed: -7 is smaller than 0
    mov  bx, arr[si+2]
    mov  arr[si+2], ax
    mov  arr[si], bx
noSwap:
    add  si, 2
    loop inner
    pop  cx
    loop outer
    call Forward            ; on the output port
    mov  cx, n
    mov  si, 0
write:
    mov  ax, arr[si]
    call WriteInt
    add  si, 2
    loop write
    exit
main ENDP
