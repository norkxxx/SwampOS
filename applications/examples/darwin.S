/* Mach-O x86-64 using direct Darwin UNIX syscall numbers. */
.text
.global start
start:
 mov $0x2000004,%eax
 mov $1,%edi
 lea banner(%rip),%rsi
 mov $(end-banner),%edx
 syscall
 jc denied
 sub $256,%rsp
read:
 mov $0x2000003,%eax
 xor %edi,%edi
 mov %rsp,%rsi
 mov $256,%edx
 syscall
 jc denied
 test %rax,%rax
 jz done
 mov %rax,%rdx
 mov $0x2000004,%eax
 mov $1,%edi
 syscall
 jc denied
 jmp read
done:
 xor %edi,%edi
 jmp exit
denied:
 mov $13,%edi
exit:
 mov $0x2000001,%eax
 syscall
 ud2
banner: .ascii "Darwin x86_64 write OK\n"
end:
