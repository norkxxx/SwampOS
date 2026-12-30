/* Linux x86-64, static, no runtime dependency. Print arguments using write. */
.global _start
.text
_start:
 mov $1,%eax
 mov $1,%edi
 lea banner(%rip),%rsi
 mov $(end-banner),%edx
 syscall
 test %rax,%rax
 js denied
 mov (%rsp),%r12
 mov $1,%r13
next:
 cmp %r12,%r13
 jae done
 mov 8(%rsp,%r13,8),%rsi
 xor %edx,%edx
scan:
 cmpb $0,(%rsi,%rdx)
 je print
 inc %rdx
 jmp scan
print:
 mov $1,%eax
 syscall
 mov $1,%eax
 lea end-1(%rip),%rsi
 mov $1,%edx
 syscall
 inc %r13
 jmp next
done:
 xor %edi,%edi
 jmp exit
denied:
 mov $13,%edi
exit:
 mov $60,%eax
 syscall
 ud2
.section .rodata
banner: .ascii "Linux x86_64 write OK\n"
end:
