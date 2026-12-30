/* Regression sample: stack is non-executable. */
.global _start
.text
_start:
 pushq $0xc3
 jmp *%rsp
