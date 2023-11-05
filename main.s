	.text
	.file	"main.elz"
	.globl	"str::size"                     # -- Begin function str::size
	.p2align	4, 0x90
	.type	"str::size",@function
"str::size":                            # @"str::size"
	.cfi_startproc
# %bb.0:                                # %entry
	movq	%rdi, -8(%rsp)
	movq	$0, -16(%rsp)
	movb	(%rdi), %al
	movb	%al, -17(%rsp)
	cmpb	$0, -17(%rsp)
	je	.LBB0_3
	.p2align	4, 0x90
.LBB0_2:                                # %while.loop
                                        # =>This Inner Loop Header: Depth=1
	movq	-8(%rsp), %rax
	movq	-16(%rsp), %rcx
	movzbl	(%rax,%rcx), %eax
	movb	%al, -17(%rsp)
	incq	%rcx
	movq	%rcx, -16(%rsp)
	cmpb	$0, -17(%rsp)
	jne	.LBB0_2
.LBB0_3:                                # %while.end
	cvtsi2sdq	-16(%rsp), %xmm0
	xorpd	%xmm1, %xmm1
	ucomisd	%xmm1, %xmm0
	jbe	.LBB0_5
# %bb.4:                                # %if.then
	movq	-16(%rsp), %rax
	decq	%rax
	retq
.LBB0_5:                                # %if.else
	xorl	%eax, %eax
	retq
.Lfunc_end0:
	.size	"str::size", .Lfunc_end0-"str::size"
	.cfi_endproc
                                        # -- End function
	.globl	"str::c_size"                   # -- Begin function str::c_size
	.p2align	4, 0x90
	.type	"str::c_size",@function
"str::c_size":                          # @"str::c_size"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	callq	"str::size"@PLT
	incq	%rax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end1:
	.size	"str::c_size", .Lfunc_end1-"str::c_size"
	.cfi_endproc
                                        # -- End function
	.globl	"String::new"                   # -- Begin function String::new
	.p2align	4, 0x90
	.type	"String::new",@function
"String::new":                          # @"String::new"
	.cfi_startproc
# %bb.0:                                # %entry
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movl	$1024, %edi                     # imm = 0x400
	callq	malloc@PLT
	movq	%rax, 8(%rsp)
	testq	%rax, %rax
	jne	.LBB2_2
# %bb.1:                                # %if.then
	movl	$.Lconst.str, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	movl	$1, %edi
	callq	exit@PLT
.LBB2_2:                                # %if.end
	movq	$1024, 24(%rsp)                 # imm = 0x400
	movq	8(%rsp), %rcx
	movq	%rcx, 32(%rsp)
	movq	$0, 16(%rsp)
	movl	$1024, %edx                     # imm = 0x400
	xorl	%eax, %eax
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end2:
	.size	"String::new", .Lfunc_end2-"String::new"
	.cfi_endproc
                                        # -- End function
	.globl	"String::get"                   # -- Begin function String::get
	.p2align	4, 0x90
	.type	"String::get",@function
"String::get":                          # @"String::get"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%r14
	.cfi_def_cfa_offset 16
	pushq	%rbx
	.cfi_def_cfa_offset 24
	subq	$88, %rsp
	.cfi_def_cfa_offset 112
	.cfi_offset %rbx, -24
	.cfi_offset %r14, -16
	movq	%rdi, 8(%rsp)
	callq	"str::c_size"@PLT
	movq	%rax, 56(%rsp)
	leaq	(%rax,%rax), %rdi
	movq	%rdi, 24(%rsp)
                                        # kill: def $edi killed $edi killed $rdi
	callq	malloc@PLT
	movq	%rax, 16(%rsp)
	testq	%rax, %rax
	jne	.LBB3_2
# %bb.1:                                # %if.then
	movl	$.Lconst.str.4, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	movl	$1, %edi
	callq	exit@PLT
.LBB3_2:                                # %if.end
	movq	16(%rsp), %r14
	movq	8(%rsp), %rbx
	movq	%rbx, %rdi
	callq	"str::size"@PLT
	movq	%r14, %rdi
	movq	%rbx, %rsi
	movl	%eax, %edx
	callq	memcpy@PLT
	movq	24(%rsp), %rax
	movq	%rax, 40(%rsp)
	movq	16(%rsp), %rax
	movq	%rax, 48(%rsp)
	movq	8(%rsp), %rdi
	callq	"str::size"@PLT
	movq	%rax, 32(%rsp)
	movq	40(%rsp), %rdx
	movq	48(%rsp), %rcx
	movq	%rax, 64(%rsp)
	movq	%rcx, 80(%rsp)
	movq	%rdx, 72(%rsp)
	addq	$88, %rsp
	.cfi_def_cfa_offset 24
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end3:
	.size	"String::get", .Lfunc_end3-"String::get"
	.cfi_endproc
                                        # -- End function
	.globl	"String::data"                  # -- Begin function String::data
	.p2align	4, 0x90
	.type	"String::data",@function
"String::data":                         # @"String::data"
	.cfi_startproc
# %bb.0:                                # %entry
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movq	%rdx, 32(%rsp)
	movq	%rsi, 24(%rsp)
	movq	%rdi, 16(%rsp)
	incl	%edi
                                        # kill: def $edi killed $edi killed $rdi
	callq	malloc@PLT
	movq	%rax, 8(%rsp)
	movq	32(%rsp), %rsi
	movl	16(%rsp), %edx
	movq	%rax, %rdi
	callq	memcpy@PLT
	movq	8(%rsp), %rax
	movq	16(%rsp), %rcx
	movb	$0, 1(%rcx,%rax)
	movq	8(%rsp), %rax
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end4:
	.size	"String::data", .Lfunc_end4-"String::data"
	.cfi_endproc
                                        # -- End function
	.globl	"String::size"                  # -- Begin function String::size
	.p2align	4, 0x90
	.type	"String::size",@function
"String::size":                         # @"String::size"
	.cfi_startproc
# %bb.0:                                # %entry
	movq	%rdi, %rax
	movq	%rdx, -8(%rsp)
	movq	%rsi, -16(%rsp)
	movq	%rdi, -24(%rsp)
	retq
.Lfunc_end5:
	.size	"String::size", .Lfunc_end5-"String::size"
	.cfi_endproc
                                        # -- End function
	.globl	"String::assign"                # -- Begin function String::assign
	.p2align	4, 0x90
	.type	"String::assign",@function
"String::assign":                       # @"String::assign"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%r14
	.cfi_def_cfa_offset 16
	pushq	%rbx
	.cfi_def_cfa_offset 24
	subq	$24, %rsp
	.cfi_def_cfa_offset 48
	.cfi_offset %rbx, -24
	.cfi_offset %r14, -16
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	cvtsi2sdq	8(%rdi), %xmm0
	movsd	%xmm0, 16(%rsp)                 # 8-byte Spill
	movq	%rsi, %rdi
	callq	"str::c_size"@PLT
	xorps	%xmm0, %xmm0
	cvtsi2sd	%rax, %xmm0
	ucomisd	16(%rsp), %xmm0                 # 8-byte Folded Reload
	jb	.LBB6_3
# %bb.1:                                # %if.then
	movq	(%rsp), %rbx
	movq	8(%rsp), %rdi
	callq	"str::c_size"@PLT
	addq	%rax, %rax
	movq	%rax, 8(%rbx)
	movq	(%rsp), %rax
	movq	16(%rax), %rdi
	callq	free@PLT
	movq	(%rsp), %rbx
	movl	8(%rbx), %edi
	callq	malloc@PLT
	movq	%rax, 16(%rbx)
	movq	(%rsp), %rax
	cmpq	$0, 16(%rax)
	jne	.LBB6_3
# %bb.2:                                # %if.then23
	movl	$.Lconst.str.5, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	movl	$1, %edi
	callq	exit@PLT
.LBB6_3:                                # %if.end
	movq	(%rsp), %rax
	movq	16(%rax), %r14
	movq	8(%rsp), %rbx
	movq	%rbx, %rdi
	callq	"str::size"@PLT
	movq	%r14, %rdi
	movq	%rbx, %rsi
	movl	%eax, %edx
	callq	memcpy@PLT
	movq	(%rsp), %rbx
	movq	8(%rsp), %rdi
	callq	"str::size"@PLT
	movq	%rax, (%rbx)
	addq	$24, %rsp
	.cfi_def_cfa_offset 24
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end6:
	.size	"String::assign", .Lfunc_end6-"String::assign"
	.cfi_endproc
                                        # -- End function
	.globl	"String::push"                  # -- Begin function String::push
	.p2align	4, 0x90
	.type	"String::push",@function
"String::push":                         # @"String::push"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$16, %rsp
	.cfi_def_cfa_offset 32
	.cfi_offset %rbx, -16
	movq	%rdi, 8(%rsp)
	movb	%sil, 7(%rsp)
	movq	(%rdi), %rax
	incq	%rax
	cvtsi2sd	%rax, %xmm0
	cvtsi2sdq	8(%rdi), %xmm1
	ucomisd	%xmm1, %xmm0
	jb	.LBB7_3
# %bb.1:                                # %if.then
	movq	8(%rsp), %rax
	movq	(%rax), %rcx
	leaq	2(%rcx,%rcx), %rcx
	movq	%rcx, 8(%rax)
	movq	8(%rsp), %rbx
	movq	8(%rbx), %rsi
	movq	16(%rbx), %rdi
	callq	realloc@PLT
	movq	%rax, 16(%rbx)
	movq	8(%rsp), %rax
	cmpq	$0, 16(%rax)
	jne	.LBB7_3
# %bb.2:                                # %if.then24
	movl	$.Lconst.str.6, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	movl	$1, %edi
	callq	exit@PLT
.LBB7_3:                                # %if.end
	movq	8(%rsp), %rax
	movq	(%rax), %rcx
	movq	16(%rax), %rax
	movb	7(%rsp), %dl
	movb	%dl, (%rax,%rcx)
	movq	8(%rsp), %rax
	incq	(%rax)
	addq	$16, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end7:
	.size	"String::push", .Lfunc_end7-"String::push"
	.cfi_endproc
                                        # -- End function
	.globl	"String::__eq__"                # -- Begin function String::__eq__
	.p2align	4, 0x90
	.type	"String::__eq__",@function
"String::__eq__":                       # @"String::__eq__"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$64, %rsp
	.cfi_def_cfa_offset 80
	.cfi_offset %rbx, -16
	movq	%rdx, 24(%rsp)
	movq	%rsi, 16(%rsp)
	movq	%rdi, 8(%rsp)
	movq	%rcx, 32(%rsp)
	movq	%r8, 40(%rsp)
	movq	%r9, 48(%rsp)
	movq	$0, (%rsp)
	callq	"String::size"@PLT
	movq	%rax, %rbx
	movq	32(%rsp), %rdi
	movq	40(%rsp), %rsi
	movq	48(%rsp), %rdx
	callq	"String::size"@PLT
	cmpq	%rax, %rbx
	je	.LBB8_3
.LBB8_1:                                # %if.then
	xorl	%eax, %eax
	jmp	.LBB8_2
	.p2align	4, 0x90
.LBB8_3:                                # %while.cond
                                        # =>This Inner Loop Header: Depth=1
	movq	24(%rsp), %rdx
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	xorps	%xmm0, %xmm0
	cvtsi2sdq	(%rsp), %xmm0
	movsd	%xmm0, 56(%rsp)                 # 8-byte Spill
	callq	"String::size"@PLT
	xorps	%xmm0, %xmm0
	cvtsi2sd	%rax, %xmm0
	ucomisd	56(%rsp), %xmm0                 # 8-byte Folded Reload
	jbe	.LBB8_6
# %bb.4:                                # %while.loop
                                        #   in Loop: Header=BB8_3 Depth=1
	movq	24(%rsp), %rax
	movq	(%rsp), %rcx
	movzbl	(%rax,%rcx), %eax
	movq	48(%rsp), %rdx
	cmpb	(%rdx,%rcx), %al
	jne	.LBB8_1
# %bb.5:                                # %if.end20
                                        #   in Loop: Header=BB8_3 Depth=1
	incq	(%rsp)
	jmp	.LBB8_3
.LBB8_6:                                # %while.end
	movb	$1, %al
.LBB8_2:                                # %if.then
	addq	$64, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end8:
	.size	"String::__eq__", .Lfunc_end8-"String::__eq__"
	.cfi_endproc
                                        # -- End function
	.globl	"String::__ne__"                # -- Begin function String::__ne__
	.p2align	4, 0x90
	.type	"String::__ne__",@function
"String::__ne__":                       # @"String::__ne__"
	.cfi_startproc
# %bb.0:                                # %entry
	subq	$56, %rsp
	.cfi_def_cfa_offset 64
	movq	%rdx, 24(%rsp)
	movq	%rsi, 16(%rsp)
	movq	%rdi, 8(%rsp)
	movq	%rcx, 32(%rsp)
	movq	%r8, 40(%rsp)
	movq	%r9, 48(%rsp)
	callq	"String::__eq__"@PLT
	xorb	$1, %al
	addq	$56, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end9:
	.size	"String::__ne__", .Lfunc_end9-"String::__ne__"
	.cfi_endproc
                                        # -- End function
	.globl	"File::open"                    # -- Begin function File::open
	.p2align	4, 0x90
	.type	"File::open",@function
"File::open":                           # @"File::open"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$96, %rsp
	.cfi_def_cfa_offset 112
	.cfi_offset %rbx, -16
	movq	%rdi, %rbx
	movq	%rsi, 40(%rsp)
	movq	%rdx, 48(%rsp)
	movq	%rsi, %rdi
	movq	%rdx, %rsi
	callq	fopen@PLT
	movq	%rax, 88(%rsp)
	movb	$0, 84(%rsp)
	movq	48(%rsp), %rcx
	movq	%rcx, 64(%rsp)
	movq	40(%rsp), %rdx
	movq	%rdx, 72(%rsp)
	movq	%rax, 56(%rsp)
	movl	80(%rsp), %esi
	movq	%rax, 8(%rsp)
	movq	%rcx, 16(%rsp)
	movq	%rdx, 24(%rsp)
	movl	%esi, 32(%rsp)
	movb	$0, 36(%rsp)
	testq	%rax, %rax
	jne	.LBB10_2
# %bb.1:                                # %if.then
	movl	$1, 32(%rsp)
.LBB10_2:                               # %if.end
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rcx
	movq	24(%rsp), %rdx
	movl	32(%rsp), %esi
	movb	36(%rsp), %al
	movb	%al, 28(%rbx)
	movl	%esi, 24(%rbx)
	movq	%rdx, 16(%rbx)
	movq	%rcx, 8(%rbx)
	movq	%rdi, (%rbx)
	movq	%rbx, %rax
	addq	$96, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end10:
	.size	"File::open", .Lfunc_end10-"File::open"
	.cfi_endproc
                                        # -- End function
	.section	.rodata.cst8,"aM",@progbits,8
	.p2align	3                               # -- Begin function File::failed
.LCPI11_0:
	.quad	0x3ff0000000000000              # double 1
	.text
	.globl	"File::failed"
	.p2align	4, 0x90
	.type	"File::failed",@function
"File::failed":                         # @"File::failed"
	.cfi_startproc
# %bb.0:                                # %entry
	movl	%ecx, -8(%rsp)
	movq	%rdx, -16(%rsp)
	movq	%rsi, -24(%rsp)
	movq	%rdi, -32(%rsp)
	andl	$1, %r8d
	movb	%r8b, -4(%rsp)
	cvtsi2sd	%ecx, %xmm0
	ucomisd	.LCPI11_0(%rip), %xmm0
	setae	%al
	retq
.Lfunc_end11:
	.size	"File::failed", .Lfunc_end11-"File::failed"
	.cfi_endproc
                                        # -- End function
	.globl	"File::getError"                # -- Begin function File::getError
	.p2align	4, 0x90
	.type	"File::getError",@function
"File::getError":                       # @"File::getError"
	.cfi_startproc
# %bb.0:                                # %entry
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movl	%ecx, 32(%rsp)
	movq	%rdx, 24(%rsp)
	movq	%rsi, 16(%rsp)
	movq	%rdi, 8(%rsp)
	andl	$1, %r8d
	movb	%r8b, 36(%rsp)
	testl	%ecx, %ecx
	je	.LBB12_1
# %bb.3:                                # %if.end
	cmpl	$1, 32(%rsp)
	jne	.LBB12_5
# %bb.4:                                # %if.then5
	movl	$.Lconst.str.9, %edi
	jmp	.LBB12_2
.LBB12_1:                               # %if.then
	movl	$.Lconst.str.8, %edi
	jmp	.LBB12_2
.LBB12_5:                               # %if.end6
	movl	$.Lconst.str.10, %edi
.LBB12_2:                               # %if.then
	callq	"String::get"@PLT
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end12:
	.size	"File::getError", .Lfunc_end12-"File::getError"
	.cfi_endproc
                                        # -- End function
	.globl	"File::read"                    # -- Begin function File::read
	.p2align	4, 0x90
	.type	"File::read",@function
"File::read":                           # @"File::read"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$64, %rsp
	.cfi_def_cfa_offset 80
	.cfi_offset %rbx, -16
	movq	%rdi, (%rsp)
	movl	24(%rdi), %ecx
	movq	16(%rdi), %rdx
	movq	(%rdi), %rax
	movq	8(%rdi), %rsi
	movl	28(%rdi), %r8d
	movq	%rax, %rdi
	callq	"File::failed"@PLT
	testb	$1, %al
	je	.LBB13_2
# %bb.1:                                # %if.then
	callq	"String::new"@PLT
	jmp	.LBB13_10
.LBB13_2:                               # %if.end
	movq	(%rsp), %rax
	cmpb	$1, 28(%rax)
	jne	.LBB13_4
# %bb.3:                                # %if.then6
	movl	$.Lconst.str.11, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	callq	"String::new"@PLT
	jmp	.LBB13_10
.LBB13_4:                               # %if.end7
	movq	(%rsp), %rax
	cmpq	$.Lconst.str.12, 8(%rax)
	je	.LBB13_6
# %bb.5:                                # %if.then12
	movq	(%rsp), %rbx
	movq	16(%rbx), %rsi
	leaq	32(%rsp), %rdi
	movl	$.Lconst.str.13, %edx
	callq	"File::open"@PLT
	movq	32(%rsp), %rdi
	movq	40(%rsp), %rcx
	movq	48(%rsp), %rdx
	movl	56(%rsp), %esi
	movb	60(%rsp), %al
	movb	%al, 28(%rbx)
	movl	%esi, 24(%rbx)
	movq	%rdx, 16(%rbx)
	movq	%rcx, 8(%rbx)
	movq	%rdi, (%rbx)
.LBB13_6:                               # %if.end13
	callq	"String::new"@PLT
	movq	%rax, 8(%rsp)
	movq	%rdx, 16(%rsp)
	movq	%rcx, 24(%rsp)
	leaq	8(%rsp), %rbx
	.p2align	4, 0x90
.LBB13_7:                               # %while.cond
                                        # =>This Inner Loop Header: Depth=1
	movq	(%rsp), %rax
	movq	(%rax), %rdi
	callq	feof@PLT
	testb	$1, %al
	jne	.LBB13_9
# %bb.8:                                # %while.loop
                                        #   in Loop: Header=BB13_7 Depth=1
	movq	(%rsp), %rax
	movq	(%rax), %rdi
	callq	fgetc@PLT
	movq	%rbx, %rdi
	movl	%eax, %esi
	callq	"String::push"@PLT
	jmp	.LBB13_7
.LBB13_9:                               # %while.end
	movq	8(%rsp), %rax
	movq	16(%rsp), %rdx
	movq	24(%rsp), %rcx
.LBB13_10:                              # %while.end
	addq	$64, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end13:
	.size	"File::read", .Lfunc_end13-"File::read"
	.cfi_endproc
                                        # -- End function
	.globl	"File::close"                   # -- Begin function File::close
	.p2align	4, 0x90
	.type	"File::close",@function
"File::close":                          # @"File::close"
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	movl	24(%rdi), %ecx
	movq	16(%rdi), %rdx
	movq	(%rdi), %rax
	movq	8(%rdi), %rsi
	movl	28(%rdi), %r8d
	movq	%rax, %rdi
	callq	"File::failed"@PLT
	testb	$1, %al
	jne	.LBB14_3
# %bb.1:                                # %if.end
	movq	(%rsp), %rax
	cmpq	$0, (%rax)
	je	.LBB14_3
# %bb.2:                                # %if.end6
	movq	(%rsp), %rax
	movq	(%rax), %rdi
	callq	fclose@PLT
	movq	(%rsp), %rax
	movb	$1, 28(%rax)
.LBB14_3:                               # %if.then5
	popq	%rax
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end14:
	.size	"File::close", .Lfunc_end14-"File::close"
	.cfi_endproc
                                        # -- End function
	.globl	"File::closed"                  # -- Begin function File::closed
	.p2align	4, 0x90
	.type	"File::closed",@function
"File::closed":                         # @"File::closed"
	.cfi_startproc
# %bb.0:                                # %entry
	movq	%rdi, -8(%rsp)
	movb	28(%rdi), %al
	retq
.Lfunc_end15:
	.size	"File::closed", .Lfunc_end15-"File::closed"
	.cfi_endproc
                                        # -- End function
	.globl	main                            # -- Begin function main
	.p2align	4, 0x90
	.type	main,@function
main:                                   # @main
	.cfi_startproc
# %bb.0:                                # %entry
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$96, %rsp
	.cfi_def_cfa_offset 112
	.cfi_offset %rbx, -16
	leaq	32(%rsp), %rdi
	movl	$.Lconst.str.14, %esi
	movl	$.Lconst.str.15, %edx
	callq	"File::open"@PLT
	movb	60(%rsp), %al
	movl	56(%rsp), %ecx
	movq	48(%rsp), %rdx
	movq	32(%rsp), %rsi
	movq	40(%rsp), %rdi
	movq	%rsi, 64(%rsp)
	movq	%rdi, 72(%rsp)
	movq	%rdx, 80(%rsp)
	movl	%ecx, 88(%rsp)
	movb	%al, 92(%rsp)
	leaq	64(%rsp), %rbx
	movq	%rbx, %rdi
	callq	"File::read"@PLT
	movq	%rax, 8(%rsp)
	movq	%rdx, 16(%rsp)
	movq	%rcx, 24(%rsp)
	movl	$.Lconst.str.16, %edi
	xorl	%eax, %eax
	callq	Println@PLT
	movq	24(%rsp), %rdx
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	callq	"String::data"@PLT
	movl	$.Lconst.str.17, %edi
	movq	%rax, %rsi
	xorl	%eax, %eax
	callq	Println@PLT
	movq	%rbx, %rdi
	callq	"File::close"@PLT
	xorl	%eax, %eax
	addq	$96, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end16:
	.size	main, .Lfunc_end16-main
	.cfi_endproc
                                        # -- End function
	.type	.Lconst.str,@object             # @const.str
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lconst.str:
	.asciz	"[ESL:String] Failed to allocate memory for the String"
	.size	.Lconst.str, 54

	.type	.Lconst.str.4,@object           # @const.str.4
.Lconst.str.4:
	.asciz	"[ESL:String] Failed to allocate memory for the String"
	.size	.Lconst.str.4, 54

	.type	.Lconst.str.5,@object           # @const.str.5
.Lconst.str.5:
	.asciz	"[ESL:String] Failed to reallocate memory for the String"
	.size	.Lconst.str.5, 56

	.type	.Lconst.str.6,@object           # @const.str.6
.Lconst.str.6:
	.asciz	"[ESL:String] Failed to reallocate memory for the String"
	.size	.Lconst.str.6, 56

	.type	.Lconst.str.8,@object           # @const.str.8
.Lconst.str.8:
	.asciz	"No error"
	.size	.Lconst.str.8, 9

	.type	.Lconst.str.9,@object           # @const.str.9
.Lconst.str.9:
	.asciz	"File does not exist"
	.size	.Lconst.str.9, 20

	.type	.Lconst.str.10,@object          # @const.str.10
.Lconst.str.10:
	.asciz	"<unknown-error>"
	.size	.Lconst.str.10, 16

	.type	.Lconst.str.11,@object          # @const.str.11
.Lconst.str.11:
	.asciz	"[ESL:File] Attempt to read a closed file"
	.size	.Lconst.str.11, 41

	.type	.Lconst.str.12,@object          # @const.str.12
.Lconst.str.12:
	.asciz	"r"
	.size	.Lconst.str.12, 2

	.type	.Lconst.str.13,@object          # @const.str.13
.Lconst.str.13:
	.asciz	"r"
	.size	.Lconst.str.13, 2

	.type	.Lconst.str.14,@object          # @const.str.14
.Lconst.str.14:
	.asciz	"commits.txt"
	.size	.Lconst.str.14, 12

	.type	.Lconst.str.15,@object          # @const.str.15
.Lconst.str.15:
	.asciz	"r"
	.size	.Lconst.str.15, 2

	.type	.Lconst.str.16,@object          # @const.str.16
.Lconst.str.16:
	.asciz	"File content: "
	.size	.Lconst.str.16, 15

	.type	.Lconst.str.17,@object          # @const.str.17
.Lconst.str.17:
	.asciz	"{s}"
	.size	.Lconst.str.17, 4

	.section	".note.GNU-stack","",@progbits
