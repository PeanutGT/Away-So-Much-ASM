; you/timer-irq - Timer Interrupt: main
; waits, the Interrupt PROC does the work
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
idle:
    jmp  idle       ; wait for the timer
main ENDP

Interrupt PROC
    call ReadInt
    jc   done
    add  ax, ax
    call Forward    ; onto U
    call WriteInt
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    iret
done:
    exit
Interrupt ENDP
