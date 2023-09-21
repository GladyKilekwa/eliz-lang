; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@const.str = private unnamed_addr constant [5 x i8] c"true\00", align 1
@const.str.1 = private unnamed_addr constant [6 x i8] c"false\00", align 1
@const.str.2 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i8* @"bool::toString"(i1 %self) {
entry:
  %self1 = alloca i1, align 1
  store i1 %self, i1* %self1, align 1
  %var.load = load i1, i1* %self1, align 1
  br i1 %var.load, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  ret i8* getelementptr inbounds ([5 x i8], [5 x i8]* @const.str, i32 0, i32 0)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  ret i8* getelementptr inbounds ([6 x i8], [6 x i8]* @const.str.1, i32 0, i32 0)
}

define dso_local i32 @main() {
entry:
  %q = alloca i32, align 4
  %p = alloca i32, align 4
  store i32 32, i32* %p, align 4
  store i32 0, i32* %q, align 4
  %var.load = load i32, i32* %p, align 4
  %var.load1 = load i32, i32* %q, align 4
  %cast.int = trunc i32 %var.load to i1
  %cast.int2 = trunc i32 %var.load1 to i1
  %bin.and = and i1 %cast.int, %cast.int2
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.2, i32 0, i32 0), i1 %bin.and)
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
