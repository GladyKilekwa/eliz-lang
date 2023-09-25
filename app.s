	.text
	.file	"app.elz"
	.globl	"std::cout<<"
	.p2align	4, 0x90
	.type	"std::cout<<",@function
"std::cout<<":
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, %rsi
	movq	%rdi, (%rsp)
	movl	$.Lconst.str, %edi
	xorl	%eax, %eax
	callq	printf@PLT
	xorl	%eax, %eax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	"std::cout<<", .Lfunc_end0-"std::cout<<"
	.cfi_endproc

	.type	.Lconst.str,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lconst.str:
	.asciz	"%s"
	.size	.Lconst.str, 3

	.section	".note.GNU-stack","",@progbits
