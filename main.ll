; This was an Eliz Program (powered by LLVM)
; Generated on 16/2/2024 at 19:48:39
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.FString = type opaque

@__panic.base.text = private unnamed_addr constant [73 x i8] c"[ELIZ] PANIC! The Program panicked at %s:\0A  %s\0A-- Exiting with code: %d\0A\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define void @eliz.init.globals() {
entry:
  ret void
}

define void @eliz.panic(i32 %0, i8* %1, i8* %2) {
entry:
  %3 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([73 x i8], [73 x i8]* @__panic.base.text, i32 0, i32 0), i8* %2, i8* %1, i32 %0)
  call void @exit(i32 %0)
  ret void
}

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare void @Prints(i8*)

declare void @"FString::__mul__"(%struct.FString*, i32)

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main(i32 %argc, i8** %argv) #0 {
entry:
  %_fs = alloca %struct.FString, align 8
  %argv2 = alloca i8**, align 8
  %argc1 = alloca i32, align 4
  call void @eliz.init.globals()
  store i32 %argc, i32* %argc1, align 4
  store i8** %argv, i8*** %argv2, align 8
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
