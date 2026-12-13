; dev/legacy-patch - Legacy Patch: the
; count must start at 0 for every batch,
; and the readings are signed: jle
main PROC
    call Forward  ; onto the input port
    mov  dx, 0    ; DX = batches done
batch:
    mov  bx, 0    ; fix 1: reset per batch
    mov  cx, 4    ; 4 readings per batch
read:
    call ReadInt
    cmp  ax, 0
    jle  skip     ; fix 2: signed compare
    inc  bx
skip:
    loop read
    mov  ax, bx
    call Forward
    call Forward  ; output port
    call WriteInt
    ; walk back to the input port
    call TurnRight
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnRight
    call Forward
    call TurnRight
    inc  dx
    cmp  dx, 3    ; 3 batches
    jne  batch
    exit
main ENDP
