; user/record-array - Record Array: store the inputs in an array, write them back from the end
.data
arr WORD 16 DUP(0)

.code
main PROC
    call Forward            ; onto the input port
    mov  si, 0
readLoop:
    call ReadInt
    jc   walk
    mov  arr[si], ax
    add  si, 2              ; next WORD
    jmp  readLoop
walk:
    call Forward
    call Forward            ; output port
writeLoop:
    cmp  si, 0
    je   done
    dec  si
    dec  si                 ; back one WORD
    mov  ax, arr[si]
    call WriteInt
    jmp  writeLoop
done:
    exit
main ENDP
