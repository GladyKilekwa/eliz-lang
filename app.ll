; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@const.str = private unnamed_addr constant [17 x i8] c"Enter number 1: \00", align 1
@const.str.1 = private unnamed_addr constant [4 x i8] c" %d\00", align 1
@const.str.2 = private unnamed_addr constant [17 x i8] c"Enter number 2: \00", align 1
@const.str.3 = private unnamed_addr constant [4 x i8] c" %d\00", align 1
@const.str.4 = private unnamed_addr constant [21 x i8] c"Enter the operator: \00", align 1
@const.str.5 = private unnamed_addr constant [4 x i8] c" %c\00", align 1
@const.str.6 = private unnamed_addr constant [12 x i8] c"{d} {c} {d}\00", align 1
@const.str.7 = private unnamed_addr constant [5 x i8] c"+-*/\00", align 1
@const.str.8 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.9 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.10 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.11 = private unnamed_addr constant [4 x i8] c"{f}\00", align 1
@zerodivcheck.msg = private unnamed_addr constant [61 x i8] c"[ELIZ] (DivisionByZeroError): Division by zero not possible!\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define dso_local i32 @main() {
entry:
  %ops = alloca i8*, align 8
  %n2 = alloca i32, align 4
  %n1 = alloca i32, align 4
  %op = alloca i8, align 1
  store i32 0, i32* %n1, align 4
  store i32 0, i32* %n2, align 4
  %0 = call i32 @Prints(i8* getelementptr inbounds ([17 x i8], [17 x i8]* @const.str, i32 0, i32 0))
  %1 = call i32 (i8*, ...) @scanf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.1, i32 0, i32 0), i32* %n1)
  %2 = call i32 @Prints(i8* getelementptr inbounds ([17 x i8], [17 x i8]* @const.str.2, i32 0, i32 0))
  %3 = call i32 (i8*, ...) @scanf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.3, i32 0, i32 0), i32* %n2)
  %4 = call i32 @Prints(i8* getelementptr inbounds ([21 x i8], [21 x i8]* @const.str.4, i32 0, i32 0))
  %5 = call i32 (i8*, ...) @scanf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.5, i32 0, i32 0), i8* %op)
  %var.load = load i32, i32* %n1, align 4
  %var.load1 = load i8, i8* %op, align 1
  %var.load2 = load i32, i32* %n2, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([12 x i8], [12 x i8]* @const.str.6, i32 0, i32 0), i32 %var.load, i8 %var.load1, i32 %var.load2)
  store i8* getelementptr inbounds ([5 x i8], [5 x i8]* @const.str.7, i32 0, i32 0), i8** %ops, align 8
  %var.load3 = load i8, i8* %op, align 1
  %subscript.ptr.load = load i8*, i8** %ops, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i32 0
  %subscript.load = load i8, i8* %subscript.ptr, align 1
  %cmp.eq = icmp eq i8 %var.load3, %subscript.load
  br i1 %cmp.eq, label %if.then, label %if.else

if.then:                                          ; preds = %entry
  %var.load4 = load i32, i32* %n1, align 4
  %var.load5 = load i32, i32* %n2, align 4
  %bin.add = add i32 %var.load4, %var.load5
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.8, i32 0, i32 0), i32 %bin.add)
  br label %if.end

if.else:                                          ; preds = %entry
  %var.load6 = load i8, i8* %op, align 1
  %subscript.ptr.load7 = load i8*, i8** %ops, align 8
  %subscript.ptr8 = getelementptr i8, i8* %subscript.ptr.load7, i32 1
  %subscript.load9 = load i8, i8* %subscript.ptr8, align 1
  %cmp.eq10 = icmp eq i8 %var.load6, %subscript.load9
  br i1 %cmp.eq10, label %if.then11, label %if.else12

if.end:                                           ; preds = %if.end13, %if.then
  ret i32 0

if.then11:                                        ; preds = %if.else
  %var.load14 = load i32, i32* %n1, align 4
  %var.load15 = load i32, i32* %n2, align 4
  %bin.sub = sub i32 %var.load14, %var.load15
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.9, i32 0, i32 0), i32 %bin.sub)
  br label %if.end13

if.else12:                                        ; preds = %if.else
  %var.load16 = load i8, i8* %op, align 1
  %subscript.ptr.load17 = load i8*, i8** %ops, align 8
  %subscript.ptr18 = getelementptr i8, i8* %subscript.ptr.load17, i32 2
  %subscript.load19 = load i8, i8* %subscript.ptr18, align 1
  %cmp.eq20 = icmp eq i8 %var.load16, %subscript.load19
  br i1 %cmp.eq20, label %if.then21, label %if.else22

if.end13:                                         ; preds = %if.end23, %if.then11
  br label %if.end

if.then21:                                        ; preds = %if.else12
  %var.load24 = load i32, i32* %n1, align 4
  %var.load25 = load i32, i32* %n2, align 4
  %bin.mul = mul i32 %var.load24, %var.load25
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.10, i32 0, i32 0), i32 %bin.mul)
  br label %if.end23

if.else22:                                        ; preds = %if.else12
  %var.load26 = load i8, i8* %op, align 1
  %subscript.ptr.load27 = load i8*, i8** %ops, align 8
  %subscript.ptr28 = getelementptr i8, i8* %subscript.ptr.load27, i32 3
  %subscript.load29 = load i8, i8* %subscript.ptr28, align 1
  %cmp.eq30 = icmp eq i8 %var.load26, %subscript.load29
  br i1 %cmp.eq30, label %if.then31, label %if.end32

if.end23:                                         ; preds = %if.end32, %if.then21
  br label %if.end13

if.then31:                                        ; preds = %if.else22
  %var.load33 = load i32, i32* %n1, align 4
  %var.load34 = load i32, i32* %n2, align 4
  %cast.sitofp = sitofp i32 %var.load34 to double
  %cast.sitofp35 = sitofp i32 %var.load33 to double
  %zerodivcheck.cond = fcmp ueq double %cast.sitofp, 0.000000e+00
  br i1 %zerodivcheck.cond, label %zerodivcheck.zeroexception, label %zerodivcheck.ok

if.end32:                                         ; preds = %zerodivcheck.ok, %if.else22
  br label %if.end23

zerodivcheck.zeroexception:                       ; preds = %if.then31
  %6 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([61 x i8], [61 x i8]* @zerodivcheck.msg, i32 0, i32 0))
  call void @exit(i32 1)
  br label %zerodivcheck.ok

zerodivcheck.ok:                                  ; preds = %zerodivcheck.zeroexception, %if.then31
  %bin.div = fdiv double %cast.sitofp35, %cast.sitofp
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.11, i32 0, i32 0), double %bin.div)
  br label %if.end32
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
