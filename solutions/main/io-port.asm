; main/io-port - I/O Port: read at I, walk the 2x2 loop to U, write, walk back; JC leaves when input runs out
main PROC
    call Forward            ; onto the input port
again:
    call ReadInt
    jc   done               ; no more input
    call Forward
    call TurnRight
    call Forward            ; output port
    call WriteInt
    call TurnRight
    call Forward
    call TurnRight
    call Forward            ; back on the input port
    call TurnRight
    jmp  again
done:
    exit
main ENDP
