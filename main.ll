; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.Vector<i32>" = type { i64, i64, i64, i32* }
%"struct.Vector<i32>.1" = type { i64, i64, i64, i32* }
%"struct.Vector<i32>.0" = type { i64, i64, i64, i32* }

@const.str = private unnamed_addr constant [14 x i8] c"Vec size: {d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i32 @main() {
entry:
  %v = alloca %"struct.Vector<i32>", align 8
  %0 = call %"struct.Vector<i32>" @"Vector::new<i32>"()
  store %"struct.Vector<i32>" %0, %"struct.Vector<i32>"* %v, align 8
  %cast.bitcast = bitcast %"struct.Vector<i32>"* %v to %"struct.Vector<i32>.1"*
  %1 = call i64 @"Vector::size<i32>"(%"struct.Vector<i32>.1"* %cast.bitcast)
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([14 x i8], [14 x i8]* @const.str, i32 0, i32 0), i64 %1)
  ret i32 0
}

define %"struct.Vector<i32>" @"Vector::new<i32>"() {
entry:
  %structlit = alloca %"struct.Vector<i32>.0", align 8
  %structlit.access.1 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 1
  store i32 100, i64* %structlit.access.1, align 4
  %structlit.access.2 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 2
  store i32 100, i64* %structlit.access.2, align 4
  %structlit.access.0 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 0
  store i32 0, i64* %structlit.access.0, align 4
  %structlit.access.3 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 3
  %0 = call i8* @malloc(i32 400)
  store i8* %0, i32** %structlit.access.3, align 8
  %structlit.load = load %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, align 8
  ret %"struct.Vector<i32>.0" %structlit.load
}

define i64 @"Vector::size<i32>"(%"struct.Vector<i32>.1"* byref %this) {
entry:
  %this1 = alloca %"struct.Vector<i32>.1"*, align 8
  store %"struct.Vector<i32>.1"* %this, %"struct.Vector<i32>.1"** %this1, align 8
  %deref = load %"struct.Vector<i32>.1"*, %"struct.Vector<i32>.1"** %this1, align 8
  %member.ptr = getelementptr %"struct.Vector<i32>.1", %"struct.Vector<i32>.1"* %deref, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  ret i64 %member.load
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
