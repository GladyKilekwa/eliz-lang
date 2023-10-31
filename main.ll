; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@PI = global double 0x400921FB54442D18, align 4
@E = global double 0x4005BF0A8B145769, align 4
@TAU = global double 0x401921FB54442D18, align 4
@const.str = private unnamed_addr constant [4 x i8] c"{d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

declare double @sin(double)

declare double @cos(double)

declare double @tan(double)

declare double @sinh(double)

declare double @cosh(double)

declare double @tanh(double)

declare double @asin(double)

declare double @acos(double)

declare double @atan(double)

declare double @atan2(double, double)

declare double @exp(double)

declare double @log(double)

declare double @log10(double)

declare double @pow(double, double)

declare double @sqrt(double)

declare double @ceil(double)

declare double @floor(double)

define i32 @main() {
entry:
  %x = alloca i32, align 4
  store i32 10, i32* %x, align 4
  %var.load = load i32, i32* %x, align 4
  %cast.sitofp = sitofp i32 %var.load to double
  %bin.fp.mul = fmul double %cast.sitofp, 5.000000e-01
  %cast.fptosi = fptosi double %bin.fp.mul to i32
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str, i32 0, i32 0), i32 %cast.fptosi)
  ret i32 0
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
