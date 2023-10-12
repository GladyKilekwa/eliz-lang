; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@const.str = private unnamed_addr constant [4 x i8] c"%s\0A\00", align 1
@const.str.1 = private unnamed_addr constant [16 x i8] c"({f}, {s}, {d})\00", align 1
@const.str.2 = private unnamed_addr constant [4 x i8] c"%f\0A\00", align 1
@const.str.3 = private unnamed_addr constant [4 x i8] c"{f}\00", align 1
@const.str.4 = private unnamed_addr constant [4 x i8] c"{f}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i32 @"bsc::print"(i8* %arg) {
entry:
  %arg1 = alloca i8*, align 8
  store i8* %arg, i8** %arg1, align 8
  %var.load = load i8*, i8** %arg1, align 8
  %0 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str, i32 0, i32 0), i8* %var.load)
  ret i32 0
}

define i32 @f(double %x, i8* %y, i64 %z) {
entry:
  %z3 = alloca i64, align 8
  %y2 = alloca i8*, align 8
  %x1 = alloca double, align 8
  store double %x, double* %x1, align 8
  store i8* %y, i8** %y2, align 8
  store i64 %z, i64* %z3, align 8
  %var.load = load double, double* %x1, align 8
  %var.load4 = load i8*, i8** %y2, align 8
  %var.load5 = load i64, i64* %z3, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([16 x i8], [16 x i8]* @const.str.1, i32 0, i32 0), double %var.load, i8* %var.load4, i64 %var.load5)
  ret i32 0
}

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main() #0 {
entry:
  %z = alloca double, align 8
  %y = alloca double, align 8
  %x = alloca double, align 8
  store double 5.000000e+01, double* %x, align 8
  store double 2.900000e+00, double* %y, align 8
  %var.load = load double, double* %x, align 8
  %var.load1 = load double, double* %y, align 8
  %bin.fp.mul = fmul double %var.load, %var.load1
  store double %bin.fp.mul, double* %z, align 8
  %var.load2 = load double, double* %z, align 8
  %0 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.2, i32 0, i32 0), double %var.load2)
  %var.load3 = load double, double* %z, align 8
  %var.load4 = load double, double* %x, align 8
  %cmp.ogt = fcmp ogt double %var.load3, %var.load4
  br i1 %cmp.ogt, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %var.load5 = load double, double* %z, align 8
  %var.load6 = load double, double* %x, align 8
  %cmp.ogt7 = fcmp ogt double %var.load5, %var.load6
  br i1 %cmp.ogt7, label %if.then8, label %if.end9

if.end:                                           ; preds = %if.end9, %entry
  ret i32 0

if.then8:                                         ; preds = %if.then
  %var.load10 = load double, double* %z, align 8
  %bin.fp.add = fadd double %var.load10, 1.000000e+00
  store double %bin.fp.add, double* %z, align 8
  br label %while.cond

if.end9:                                          ; preds = %while.end, %if.then
  %var.load16 = load double, double* %x, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.4, i32 0, i32 0), double %var.load16)
  br label %if.end

while.cond:                                       ; preds = %while.loop, %if.then8
  %var.load11 = load double, double* %z, align 8
  %var.load12 = load double, double* %x, align 8
  %cmp.ogt13 = fcmp ogt double %var.load11, %var.load12
  br i1 %cmp.ogt13, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %var.load14 = load double, double* %x, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.3, i32 0, i32 0), double %var.load14)
  %var.load15 = load double, double* %z, align 8
  %bin.fp.sub = fsub double %var.load15, 1.000000e+00
  store double %bin.fp.sub, double* %z, align 8
  br label %while.cond

while.end:                                        ; preds = %while.cond
  br label %if.end9
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
