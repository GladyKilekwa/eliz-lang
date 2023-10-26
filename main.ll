; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.Vector<Vector<Allocator>>" = type { i64, %"struct.Vector<Allocator>"* }
%"struct.Vector<Allocator>" = type { i64, %struct.Allocator* }
%struct.Allocator = type { i32 }

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i32 @main() {
entry:
  %p = alloca %"struct.Vector<Vector<Allocator>>"*, align 8
  %a = alloca %struct.Allocator, align 8
  %structlit = alloca %struct.Allocator, align 8
  %structlit.load = load %struct.Allocator, %struct.Allocator* %structlit, align 4
  store %struct.Allocator %structlit.load, %struct.Allocator* %a, align 4
  %var.load = load %struct.Allocator, %struct.Allocator* %a, align 4
  %0 = call %"struct.Vector<Vector<Allocator>>"* @"Allocator::allocate<Vector<Vector<Allocator>>>"(%struct.Allocator* %a, i64 90)
  store %"struct.Vector<Vector<Allocator>>"* %0, %"struct.Vector<Vector<Allocator>>"** %p, align 8
  ret i32 0
}

define %"struct.Vector<Vector<Allocator>>"* @"Allocator::allocate<Vector<Vector<Allocator>>>"(%struct.Allocator* byref %self, i64 %n) {
entry:
  %n2 = alloca i64, align 8
  %self1 = alloca %struct.Allocator*, align 8
  store %struct.Allocator* %self, %struct.Allocator** %self1, align 8
  store i64 %n, i64* %n2, align 8
  %var.load = load i64, i64* %n2, align 8
  %bin.mul = mul i64 %var.load, 16
  %cast.int = trunc i64 %bin.mul to i32
  %0 = call i8* @malloc(i32 %cast.int)
  %cast.bitcast = bitcast i8* %0 to %"struct.Vector<Vector<Allocator>>"*
  ret %"struct.Vector<Vector<Allocator>>"* %cast.bitcast
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
