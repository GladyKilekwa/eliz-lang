; This was an Eliz program (powered by LLVM)
; Generated on 26/1/2024 at 17:54:48
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Window = type { i8* }

@__panic.base.text = private unnamed_addr constant [73 x i8] c"[ELIZ] PANIC! The program panicked at %s:\0A  %s\0A-- Exiting with code: %d\0A\00", align 1
@const.str = private unnamed_addr constant [30 x i8] c"[debug] Window '{s}' created!\00", align 1
@const.str.1 = private unnamed_addr constant [32 x i8] c"[debug] Window '{s}' destroyed.\00", align 1
@const.str.2 = private unnamed_addr constant [10 x i8] c"My window\00", align 1
@const.str.3 = private unnamed_addr constant [16 x i8] c"Doing things...\00", align 1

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

declare void @free(i8*)

declare i8* @memcpy(i8*, i8*, i32)

declare i8* @realloc(i8*, i64)

define %struct.Window* @"Window::create"(i8* %title) {
entry:
  %ptr = alloca %struct.Window*, align 8
  %title1 = alloca i8*, align 8
  store i8* %title, i8** %title1, align 8
  %call.expr = call i8* @malloc(i32 8)
  %cast.bitcast = bitcast i8* %call.expr to %struct.Window*
  store %struct.Window* %cast.bitcast, %struct.Window** %ptr, align 8
  %var.load = load %struct.Window*, %struct.Window** %ptr, align 8
  %member.ptr = getelementptr %struct.Window, %struct.Window* %var.load, i32 0, i32 0
  %var.load2 = load i8*, i8** %title1, align 8
  store i8* %var.load2, i8** %member.ptr, align 8
  %var.load3 = load i8*, i8** %title1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([30 x i8], [30 x i8]* @const.str, i32 0, i32 0), i8* %var.load3)
  %var.load4 = load %struct.Window*, %struct.Window** %ptr, align 8
  ret %struct.Window* %var.load4
}

define void @"Window::destroy"(%struct.Window* %w) {
entry:
  %t = alloca i8*, align 8
  %w1 = alloca %struct.Window*, align 8
  store %struct.Window* %w, %struct.Window** %w1, align 8
  %var.load = load %struct.Window*, %struct.Window** %w1, align 8
  %member.ptr = getelementptr %struct.Window, %struct.Window* %var.load, i32 0, i32 0
  %member.load = load i8*, i8** %member.ptr, align 8
  store i8* %member.load, i8** %t, align 8
  %var.load2 = load i8*, i8** %t, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([32 x i8], [32 x i8]* @const.str.1, i32 0, i32 0), i8* %var.load2)
  %var.load3 = load %struct.Window*, %struct.Window** %w1, align 8
  %cast.bitcast = bitcast %struct.Window* %var.load3 to i8*
  call void @free(i8* %cast.bitcast)
  ret void
}

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main() #0 {
entry:
  %win = alloca %struct.Window*, align 8
  call void @eliz.init.globals()
  %call.expr = call %struct.Window* @"Window::create"(i8* getelementptr inbounds ([10 x i8], [10 x i8]* @const.str.2, i32 0, i32 0))
  store %struct.Window* %call.expr, %struct.Window** %win, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([16 x i8], [16 x i8]* @const.str.3, i32 0, i32 0))
  %var.load = load %struct.Window*, %struct.Window** %win, align 8
  call void @"Window::destroy"(%struct.Window* %var.load)
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
