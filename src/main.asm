; Away So Much (ASM) - 程式進入點
INCLUDE Irvine32.inc

.data
title_msg BYTE "Away So Much!", 0

.code
main PROC
    mov  edx, OFFSET title_msg
    call WriteString
    call Crlf
    call WaitMsg
    exit
main ENDP
END main
