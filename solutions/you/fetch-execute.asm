; you/fetch-execute - Fetch Decode
; Execute: load the program, be the CPU.
; SI is the instruction pointer
.data
rom WORD 32 DUP(0)

.code
main PROC
    call Forward    ; onto the input port
    mov  si, 0
load:
    call ReadInt
    jc   run
    mov  rom[si], ax
    add  si, 2
    jmp  load
run:
    mov  si, 0      ; IP = 0

fetch:
    mov  ax, rom[si]
    add  si, 2      ; IP + 1

    ; decode: AH = opcode, AL = n
    cmp  ah, 1
    je   fwd
    cmp  ah, 2
    je   left
    cmp  ah, 3
    je   right
    cmp  ah, 4
    je   grab
    cmp  ah, 5
    je   write
    exit            ; opcode 0

    ; execute
fwd:
    mov  ah, 0
    mov  cx, ax
walk:
    call Forward
    loop walk
    jmp  fetch
left:
    call TurnLeft
    jmp  fetch
right:
    call TurnRight
    jmp  fetch
grab:
    call Pick
    jmp  fetch
write:
    mov  ah, 0
    call WriteInt
    jmp  fetch
main ENDP
