; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Error = type { i8*, i32 }
%"struct.Result<i32, Error>" = type { i32, %struct.Error }
%"struct.Result<i32, Error>.1" = type { i32, %struct.Error }
%"struct.Result<i32, Error>.0" = type { i32, %struct.Error }
%"struct.Result<i32, Error>.2" = type { i32, %struct.Error }

@const.str = private unnamed_addr constant [9 x i8] c"<no-msg>\00", align 1
@const.str.1 = private unnamed_addr constant [19 x i8] c"Number less than 5\00", align 1
@const.str.2 = private unnamed_addr constant [19 x i8] c"[Panic] Error: {s}\00", align 1
@const.str.3 = private unnamed_addr constant [24 x i8] c"Here is the result: {d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

declare i32 @strcmp(i8*, i8*)

define %struct.Error @"Error::default"() {
entry:
  %structlit = alloca %struct.Error, align 8
  %structlit.access.1 = getelementptr %struct.Error, %struct.Error* %structlit, i32 0, i32 1
  store i32 0, i32* %structlit.access.1, align 4
  %structlit.access.0 = getelementptr %struct.Error, %struct.Error* %structlit, i32 0, i32 0
  store i8* getelementptr inbounds ([9 x i8], [9 x i8]* @const.str, i32 0, i32 0), i8** %structlit.access.0, align 8
  %structlit.load = load %struct.Error, %struct.Error* %structlit, align 8
  ret %struct.Error %structlit.load
}

define %struct.Error @"Error::new"(i8* %message, i32 %code) {
entry:
  %structlit = alloca %struct.Error, align 8
  %code2 = alloca i32, align 4
  %message1 = alloca i8*, align 8
  store i8* %message, i8** %message1, align 8
  store i32 %code, i32* %code2, align 4
  %structlit.access.1 = getelementptr %struct.Error, %struct.Error* %structlit, i32 0, i32 1
  %var.load = load i32, i32* %code2, align 4
  store i32 %var.load, i32* %structlit.access.1, align 4
  %structlit.access.0 = getelementptr %struct.Error, %struct.Error* %structlit, i32 0, i32 0
  %var.load3 = load i8*, i8** %message1, align 8
  store i8* %var.load3, i8** %structlit.access.0, align 8
  %structlit.load = load %struct.Error, %struct.Error* %structlit, align 8
  ret %struct.Error %structlit.load
}

define i1 @"Error::__eq__"(%struct.Error %a, %struct.Error %b) {
entry:
  %b2 = alloca %struct.Error, align 8
  %a1 = alloca %struct.Error, align 8
  store %struct.Error %a, %struct.Error* %a1, align 8
  store %struct.Error %b, %struct.Error* %b2, align 8
  %member.ptr = getelementptr %struct.Error, %struct.Error* %a1, i32 0, i32 0
  %member.load = load i8*, i8** %member.ptr, align 8
  %member.ptr3 = getelementptr %struct.Error, %struct.Error* %b2, i32 0, i32 0
  %member.load4 = load i8*, i8** %member.ptr3, align 8
  %0 = call i32 @strcmp(i8* %member.load, i8* %member.load4)
  %cmp.eq = icmp eq i32 %0, 0
  %member.ptr5 = getelementptr %struct.Error, %struct.Error* %a1, i32 0, i32 1
  %member.load6 = load i32, i32* %member.ptr5, align 4
  %member.ptr7 = getelementptr %struct.Error, %struct.Error* %b2, i32 0, i32 1
  %member.load8 = load i32, i32* %member.ptr7, align 4
  %cmp.eq9 = icmp eq i32 %member.load6, %member.load8
  %bin.and = and i1 %cmp.eq, %cmp.eq9
  ret i1 %bin.and
}

define i1 @"Error::__ne__"(%struct.Error %a, %struct.Error %b) {
entry:
  %b2 = alloca %struct.Error, align 8
  %a1 = alloca %struct.Error, align 8
  store %struct.Error %a, %struct.Error* %a1, align 8
  store %struct.Error %b, %struct.Error* %b2, align 8
  %member.ptr = getelementptr %struct.Error, %struct.Error* %a1, i32 0, i32 0
  %member.load = load i8*, i8** %member.ptr, align 8
  %member.ptr3 = getelementptr %struct.Error, %struct.Error* %b2, i32 0, i32 0
  %member.load4 = load i8*, i8** %member.ptr3, align 8
  %0 = call i32 @strcmp(i8* %member.load, i8* %member.load4)
  %cmp.ne = icmp ne i32 %0, 0
  %member.ptr5 = getelementptr %struct.Error, %struct.Error* %a1, i32 0, i32 1
  %member.load6 = load i32, i32* %member.ptr5, align 4
  %member.ptr7 = getelementptr %struct.Error, %struct.Error* %b2, i32 0, i32 1
  %member.load8 = load i32, i32* %member.ptr7, align 4
  %cmp.ne9 = icmp ne i32 %member.load6, %member.load8
  %bin.and = and i1 %cmp.ne, %cmp.ne9
  ret i1 %bin.and
}

define i1 @"Error::ok"(%struct.Error %self) {
entry:
  %self1 = alloca %struct.Error, align 8
  store %struct.Error %self, %struct.Error* %self1, align 8
  %var.load = load %struct.Error, %struct.Error* %self1, align 8
  %0 = call %struct.Error @"Error::default"()
  %call.overload = call i1 @"Error::__eq__"(%struct.Error %var.load, %struct.Error %0)
  ret i1 %call.overload
}

define %"struct.Result<i32, Error>" @f(i32 %x) {
entry:
  %structlit3 = alloca %"struct.Result<i32, Error>.1", align 8
  %structlit = alloca %"struct.Result<i32, Error>.0", align 8
  %x1 = alloca i32, align 4
  store i32 %x, i32* %x1, align 4
  %var.load = load i32, i32* %x1, align 4
  %cast.sitofp = sitofp i32 %var.load to double
  %cmp.ogt = fcmp ogt double %cast.sitofp, 5.000000e+00
  br i1 %cmp.ogt, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %structlit.access.0 = getelementptr %"struct.Result<i32, Error>.0", %"struct.Result<i32, Error>.0"* %structlit, i32 0, i32 0
  %var.load2 = load i32, i32* %x1, align 4
  store i32 %var.load2, i32* %structlit.access.0, align 4
  %structlit.access.1 = getelementptr %"struct.Result<i32, Error>.0", %"struct.Result<i32, Error>.0"* %structlit, i32 0, i32 1
  %0 = call %struct.Error @"Error::default"()
  store %struct.Error %0, %struct.Error* %structlit.access.1, align 8
  %structlit.load = load %"struct.Result<i32, Error>.0", %"struct.Result<i32, Error>.0"* %structlit, align 8
  ret %"struct.Result<i32, Error>.0" %structlit.load
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %structlit.access.04 = getelementptr %"struct.Result<i32, Error>.1", %"struct.Result<i32, Error>.1"* %structlit3, i32 0, i32 0
  store i32 0, i32* %structlit.access.04, align 4
  %structlit.access.15 = getelementptr %"struct.Result<i32, Error>.1", %"struct.Result<i32, Error>.1"* %structlit3, i32 0, i32 1
  %1 = call %struct.Error @"Error::new"(i8* getelementptr inbounds ([19 x i8], [19 x i8]* @const.str.1, i32 0, i32 0), i32 1)
  store %struct.Error %1, %struct.Error* %structlit.access.15, align 8
  %structlit.load6 = load %"struct.Result<i32, Error>.1", %"struct.Result<i32, Error>.1"* %structlit3, align 8
  ret %"struct.Result<i32, Error>.1" %structlit.load6
}

define void @Panic(%struct.Error %E) {
entry:
  %E1 = alloca %struct.Error, align 8
  store %struct.Error %E, %struct.Error* %E1, align 8
  %member.ptr = getelementptr %struct.Error, %struct.Error* %E1, i32 0, i32 0
  %member.load = load i8*, i8** %member.ptr, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([19 x i8], [19 x i8]* @const.str.2, i32 0, i32 0), i8* %member.load)
  %member.ptr2 = getelementptr %struct.Error, %struct.Error* %E1, i32 0, i32 1
  %member.load3 = load i32, i32* %member.ptr2, align 4
  call void @exit(i32 %member.load3)
  ret void
}

define i32 @main() {
entry:
  %x = alloca %"struct.Result<i32, Error>.2", align 8
  %0 = call %"struct.Result<i32, Error>" @f(i32 1)
  store %"struct.Result<i32, Error>" %0, %"struct.Result<i32, Error>.2"* %x, align 8
  %member.ptr = getelementptr %"struct.Result<i32, Error>.2", %"struct.Result<i32, Error>.2"* %x, i32 0, i32 1
  %member.load = load %struct.Error, %struct.Error* %member.ptr, align 8
  %member.ptr1 = getelementptr %"struct.Result<i32, Error>.2", %"struct.Result<i32, Error>.2"* %x, i32 0, i32 1
  %member.load2 = load %struct.Error, %struct.Error* %member.ptr1, align 8
  %1 = call i1 @"Error::ok"(%struct.Error %member.load2)
  %logical.not = icmp eq i1 %1, false
  br i1 %logical.not, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %member.ptr3 = getelementptr %"struct.Result<i32, Error>.2", %"struct.Result<i32, Error>.2"* %x, i32 0, i32 1
  %member.load4 = load %struct.Error, %struct.Error* %member.ptr3, align 8
  call void @Panic(%struct.Error %member.load4)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %member.ptr5 = getelementptr %"struct.Result<i32, Error>.2", %"struct.Result<i32, Error>.2"* %x, i32 0, i32 0
  %member.load6 = load i32, i32* %member.ptr5, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([24 x i8], [24 x i8]* @const.str.3, i32 0, i32 0), i32 %member.load6)
  ret i32 0
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
