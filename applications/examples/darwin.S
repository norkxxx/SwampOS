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
