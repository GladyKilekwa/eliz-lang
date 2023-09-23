; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Pointer = type { i8* }

@const.str = private unnamed_addr constant [21 x i8] c"Pointer dtor called!\00", align 1
@const.str.1 = private unnamed_addr constant [4 x i8] c"{p}\00", align 1
@const.str.2 = private unnamed_addr constant [4 x i8] c"{p}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define %struct.Pointer @"Pointer::new"() {
entry:
  %structlit = alloca %struct.Pointer, align 8
  %structlit.access.0 = getelementptr %struct.Pointer, %struct.Pointer* %structlit, i32 0, i32 0
  %0 = call i8* @malloc(i32 1)
  store i8* %0, i8** %structlit.access.0, align 8
  %structlit.load = load %struct.Pointer, %struct.Pointer* %structlit, align 8
  ret %struct.Pointer %structlit.load
}

define i32 @"Pointer::__destroy__"(%struct.Pointer* byref %self) {
entry:
  %self1 = alloca %struct.Pointer*, align 8
  store %struct.Pointer* %self, %struct.Pointer** %self1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([21 x i8], [21 x i8]* @const.str, i32 0, i32 0))
  ret i32 0
}

define dso_local i32 @main() {
entry:
  %p1 = alloca %struct.Pointer, align 8
  %p = alloca %struct.Pointer, align 8
  %0 = call %struct.Pointer @"Pointer::new"()
  store %struct.Pointer %0, %struct.Pointer* %p, align 8
  %1 = call %struct.Pointer @"Pointer::new"()
  store %struct.Pointer %1, %struct.Pointer* %p1, align 8
  %member.ptr = getelementptr %struct.Pointer, %struct.Pointer* %p, i32 0, i32 0
  %member.load = load i8*, i8** %member.ptr, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.1, i32 0, i32 0), i8* %member.load)
  %member.ptr1 = getelementptr %struct.Pointer, %struct.Pointer* %p1, i32 0, i32 0
  %member.load2 = load i8*, i8** %member.ptr1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.2, i32 0, i32 0), i8* %member.load2)
  %2 = call i32 @"Pointer::__destroy__"(%struct.Pointer* %p)
  %3 = call i32 @"Pointer::__destroy__"(%struct.Pointer* %p1)
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
