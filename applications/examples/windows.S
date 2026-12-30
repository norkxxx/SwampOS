/* PE32+ console subsystem. Microsoft x64 ABI with a real import table. */
.text
.global start
start:
 sub $184,%rsp
 movq $0,32(%rsp)
 mov $-11,%ecx
 call *__imp_GetStdHandle(%rip)
 mov %rax,48(%rsp)
 mov %rax,%rcx
 lea banner(%rip),%rdx
 mov $(end-banner),%r8d
 lea 40(%rsp),%r9
 call *__imp_WriteFile(%rip)
 test %eax,%eax
 jz denied
read:
 mov $-10,%ecx
 call *__imp_GetStdHandle(%rip)
 mov %rax,%rcx
 lea 56(%rsp),%rdx
 mov $128,%r8d
 lea 40(%rsp),%r9
 call *__imp_ReadFile(%rip)
 test %eax,%eax
 jz denied
 mov 40(%rsp),%r8d
 test %r8d,%r8d
 jz done
 mov 48(%rsp),%rcx
 lea 56(%rsp),%rdx
 lea 40(%rsp),%r9
 call *__imp_WriteFile(%rip)
 test %eax,%eax
 jnz read
denied:
 mov $13,%ecx
 jmp exit
done:
 xor %ecx,%ecx
exit:
 call *__imp_ExitProcess(%rip)
 ud2
banner: .ascii "Win64 KERNEL32 WriteFile OK\n"
end:
