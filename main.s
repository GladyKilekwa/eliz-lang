	.text
	.file	"main.elz"
	.globl	main
	.p2align	4, 0x90
	.type	main,@function
main:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movb	$32, 7(%rsp)
	leaq	.Lconst.str(%rip), %rdi
	movl	$32, %esi
	xorl	%eax, %eax
	callq	Println@PLT
	xorl	%eax, %eax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	main, .Lfunc_end0-main
	.cfi_endproc

	.type	.Lconst.str,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lconst.str:
	.asciz	"Mon nombre est: {d}"
	.size	.Lconst.str, 20

	.section	".note.GNU-stack","",@progbits
