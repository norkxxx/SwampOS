/* PE32+ console subsystem. Microsoft x64 ABI with a real import table. */
.text
.global start
start:
 sub $56,%rsp
 mov $-11,%ecx
 call *__imp_GetStdHandle(%rip)
 mov %rax,%rcx
 lea banner(%rip),%rdx
 mov $(end-banner),%r8d
 lea 40(%rsp),%r9
 movq $0,32(%rsp)
 call *__imp_WriteFile(%rip)
 test %eax,%eax
 mov $13,%ecx
 jz done
 xor %ecx,%ecx
done:
 call *__imp_ExitProcess(%rip)
 ud2
banner: .ascii "Win64 KERNEL32 WriteFile OK\n"
end:
