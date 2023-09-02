; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@const.str = private unnamed_addr constant [5 x i8] c"true\00", align 1
@const.str.1 = private unnamed_addr constant [6 x i8] c"false\00", align 1
@const.str.2 = private unnamed_addr constant [7 x i8] c"Hello!\00", align 1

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
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([7 x i8], [7 x i8]* @const.str.2, i32 0, i32 0))
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
