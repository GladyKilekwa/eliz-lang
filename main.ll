; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.Vector<i32>" = type { i64, i64, i32* }
%"struct.Vector<i32>.0" = type { i64, i64, i32* }
%"struct.Vector<i32>.1" = type { i64, i64, i32* }

@const.str = private unnamed_addr constant [5 x i8] c"true\00", align 1
@const.str.1 = private unnamed_addr constant [6 x i8] c"false\00", align 1
@const.str.2 = private unnamed_addr constant [4 x i8] c"{d}\00", align 1
@const.str.3 = private unnamed_addr constant [34 x i8] c"Terminated due to Vector overflow\00", align 1
@const.str.4 = private unnamed_addr constant [18 x i8] c"Element appended!\00", align 1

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

define i32 @main() {
entry:
  %v = alloca %"struct.Vector<i32>", align 8
  %0 = call %"struct.Vector<i32>" @"Vector::new<i32>"()
  store %"struct.Vector<i32>" %0, %"struct.Vector<i32>"* %v, align 8
  %var.load = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %v, align 8
  call void @"Vector::push<i32>"(%"struct.Vector<i32>"* %v, i32 60)
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.2, i32 0, i32 0), void <badref>)
  ret i32 0
}

define %"struct.Vector<i32>" @"Vector::new<i32>"() {
entry:
  %structlit = alloca %"struct.Vector<i32>.0", align 8
  %structlit.access.1 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 1
  store i32 100, i64* %structlit.access.1, align 4
  %structlit.access.0 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 0
  store i32 0, i64* %structlit.access.0, align 4
  %structlit.access.2 = getelementptr %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, i32 0, i32 2
  %0 = call i8* @malloc(i32 400)
  store i8* %0, i32** %structlit.access.2, align 8
  %structlit.load = load %"struct.Vector<i32>.0", %"struct.Vector<i32>.0"* %structlit, align 8
  ret %"struct.Vector<i32>.0" %structlit.load
}

define void @"Vector::push<i32>"(%"struct.Vector<i32>.1"* byref %this, i32 %element) {
entry:
  %element2 = alloca i32, align 4
  %this1 = alloca %"struct.Vector<i32>.1"*, align 8
  store %"struct.Vector<i32>.1"* %this, %"struct.Vector<i32>.1"** %this1, align 8
  store i32 %element, i32* %element2, align 4
  %deref = load %"struct.Vector<i32>.1"*, %"struct.Vector<i32>.1"** %this1, align 8
  %member.ptr = getelementptr %"struct.Vector<i32>.1", %"struct.Vector<i32>.1"* %deref, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %deref3 = load %"struct.Vector<i32>.1"*, %"struct.Vector<i32>.1"** %this1, align 8
  %member.ptr4 = getelementptr %"struct.Vector<i32>.1", %"struct.Vector<i32>.1"* %deref3, i32 0, i32 1
  %member.load5 = load i64, i64* %member.ptr4, align 8
  %cmp.eq = icmp eq i64 %member.load, %member.load5
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([34 x i8], [34 x i8]* @const.str.3, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([18 x i8], [18 x i8]* @const.str.4, i32 0, i32 0))
  ret void
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
