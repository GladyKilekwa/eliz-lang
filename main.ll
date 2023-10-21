; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@const.str = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.1 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.2 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i32 @main() {
entry:
  %v2 = alloca i32, align 4
  %v1 = alloca i32, align 4
  %v = alloca i32, align 4
  store i32 5, i32* %v, align 4
  store i32 10, i32* %v1, align 4
  store i32 90, i32* %v2, align 4
  %var.load = load i32, i32* %v2, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str, i32 0, i32 0), i32 %var.load)
  %var.load3 = load i32, i32* %v1, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.1, i32 0, i32 0), i32 %var.load3)
  %var.load4 = load i32, i32* %v, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.2, i32 0, i32 0), i32 %var.load4)
  ret i32 0
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
