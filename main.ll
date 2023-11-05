; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.String = type { i64, i64, i8* }
%struct.CFile = type { i8*, i32, i8*, i32, i32, i32, i32, i8* }
%struct.File = type { %struct.CFile*, i8*, i8*, i32, i1 }

@const.str = private unnamed_addr constant [54 x i8] c"[ESL:String] Failed to allocate memory for the String\00", align 1
@const.str.4 = private unnamed_addr constant [54 x i8] c"[ESL:String] Failed to allocate memory for the String\00", align 1
@const.str.5 = private unnamed_addr constant [56 x i8] c"[ESL:String] Failed to reallocate memory for the String\00", align 1
@const.str.6 = private unnamed_addr constant [56 x i8] c"[ESL:String] Failed to reallocate memory for the String\00", align 1
@const.str.8 = private unnamed_addr constant [9 x i8] c"No error\00", align 1
@const.str.9 = private unnamed_addr constant [20 x i8] c"File does not exist\00", align 1
@const.str.10 = private unnamed_addr constant [16 x i8] c"<unknown-error>\00", align 1
@const.str.11 = private unnamed_addr constant [41 x i8] c"[ESL:File] Attempt to read a closed file\00", align 1
@const.str.12 = private unnamed_addr constant [2 x i8] c"r\00", align 1
@const.str.13 = private unnamed_addr constant [2 x i8] c"r\00", align 1
@const.str.14 = private unnamed_addr constant [12 x i8] c"commits.txt\00", align 1
@const.str.15 = private unnamed_addr constant [2 x i8] c"r\00", align 1
@const.str.16 = private unnamed_addr constant [15 x i8] c"File content: \00", align 1
@const.str.17 = private unnamed_addr constant [4 x i8] c"{s}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

declare void @Println.1(i8*, ...)

declare void @Printf.2(i8*, ...)

declare i32 @Prints.3(i8*)

declare void @free(i8*)

declare i8* @memcpy(i8*, i8*, i32)

declare i8* @realloc(i8*, i64)

define i64 @"str::size"(i8* %self) {
entry:
  %c = alloca i8, align 1
  %i = alloca i64, align 8
  %self1 = alloca i8*, align 8
  store i8* %self, i8** %self1, align 8
  store i64 0, i64* %i, align 8
  %subscript.ptr.load = load i8*, i8** %self1, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i32 0
  %subscript.load = load i8, i8* %subscript.ptr, align 1
  store i8 %subscript.load, i8* %c, align 1
  br label %while.cond

while.cond:                                       ; preds = %while.loop, %entry
  %var.load = load i8, i8* %c, align 1
  %cmp.ne = icmp ne i8 %var.load, 0
  br i1 %cmp.ne, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %subscript.ptr.load2 = load i8*, i8** %self1, align 8
  %var.load3 = load i64, i64* %i, align 8
  %subscript.ptr4 = getelementptr i8, i8* %subscript.ptr.load2, i64 %var.load3
  %subscript.load5 = load i8, i8* %subscript.ptr4, align 1
  store i8 %subscript.load5, i8* %c, align 1
  %var.load6 = load i64, i64* %i, align 8
  %bin.add = add i64 %var.load6, 1
  store i64 %bin.add, i64* %i, align 8
  br label %while.cond

while.end:                                        ; preds = %while.cond
  %var.load7 = load i64, i64* %i, align 8
  %cast.sitofp = sitofp i64 %var.load7 to double
  %cmp.ogt = fcmp ogt double %cast.sitofp, 0.000000e+00
  br i1 %cmp.ogt, label %if.then, label %if.else

if.then:                                          ; preds = %while.end
  %var.load8 = load i64, i64* %i, align 8
  %bin.sub = sub i64 %var.load8, 1
  ret i64 %bin.sub
  br label %if.end

if.else:                                          ; preds = %while.end
  ret i64 0
  br label %if.end

if.end:                                           ; preds = %if.else, %if.then
  ret i64 0
}

define i64 @"str::c_size"(i8* %self) {
entry:
  %self1 = alloca i8*, align 8
  store i8* %self, i8** %self1, align 8
  %var.load = load i8*, i8** %self1, align 8
  %var.load2 = load i8*, i8** %self1, align 8
  %call.expr = call i64 @"str::size"(i8* %var.load2)
  %bin.add = add i64 %call.expr, 1
  ret i64 %bin.add
}

define %struct.String @"String::new"() {
entry:
  %structlit = alloca %struct.String, align 8
  %allocated = alloca i8*, align 8
  %call.expr = call i8* @malloc(i32 1024)
  store i8* %call.expr, i8** %allocated, align 8
  %var.load = load i8*, i8** %allocated, align 8
  %cmp.eq = icmp eq i8* %var.load, null
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([54 x i8], [54 x i8]* @const.str, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %structlit.access.1 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 1
  store i64 1024, i64* %structlit.access.1, align 8
  %structlit.access.2 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 2
  %var.load1 = load i8*, i8** %allocated, align 8
  store i8* %var.load1, i8** %structlit.access.2, align 8
  %structlit.access.0 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 0
  store i64 0, i64* %structlit.access.0, align 8
  %structlit.load = load %struct.String, %struct.String* %structlit, align 8
  ret %struct.String %structlit.load
}

define %struct.String @"String::get"(i8* %str) {
entry:
  %s = alloca %struct.String, align 8
  %structlit = alloca %struct.String, align 8
  %alloc_mem = alloca i8*, align 8
  %mem_to_alloc = alloca i64, align 8
  %str_size = alloca i64, align 8
  %str1 = alloca i8*, align 8
  store i8* %str, i8** %str1, align 8
  %var.load = load i8*, i8** %str1, align 8
  %var.load2 = load i8*, i8** %str1, align 8
  %call.expr = call i64 @"str::c_size"(i8* %var.load2)
  store i64 %call.expr, i64* %str_size, align 8
  %var.load3 = load i64, i64* %str_size, align 8
  %bin.mul = mul i64 %var.load3, 2
  store i64 %bin.mul, i64* %mem_to_alloc, align 8
  %var.load4 = load i64, i64* %mem_to_alloc, align 8
  %cast.int = trunc i64 %var.load4 to i32
  %call.expr5 = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr5, i8** %alloc_mem, align 8
  %var.load6 = load i8*, i8** %alloc_mem, align 8
  %cmp.eq = icmp eq i8* %var.load6, null
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([54 x i8], [54 x i8]* @const.str.4, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %var.load7 = load i8*, i8** %alloc_mem, align 8
  %var.load8 = load i8*, i8** %str1, align 8
  %var.load9 = load i8*, i8** %str1, align 8
  %var.load10 = load i8*, i8** %str1, align 8
  %call.expr11 = call i64 @"str::size"(i8* %var.load10)
  %cast.int12 = trunc i64 %call.expr11 to i32
  %call.expr13 = call i8* @memcpy(i8* %var.load7, i8* %var.load8, i32 %cast.int12)
  %structlit.access.1 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 1
  %var.load14 = load i64, i64* %mem_to_alloc, align 8
  store i64 %var.load14, i64* %structlit.access.1, align 8
  %structlit.access.2 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 2
  %var.load15 = load i8*, i8** %alloc_mem, align 8
  store i8* %var.load15, i8** %structlit.access.2, align 8
  %structlit.access.0 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 0
  %var.load16 = load i8*, i8** %str1, align 8
  %var.load17 = load i8*, i8** %str1, align 8
  %call.expr18 = call i64 @"str::size"(i8* %var.load17)
  store i64 %call.expr18, i64* %structlit.access.0, align 8
  %structlit.load = load %struct.String, %struct.String* %structlit, align 8
  store %struct.String %structlit.load, %struct.String* %s, align 8
  %var.load19 = load %struct.String, %struct.String* %s, align 8
  ret %struct.String %var.load19
}

define i8* @"String::data"(%struct.String %self) {
entry:
  %s = alloca i8*, align 8
  %self1 = alloca %struct.String, align 8
  store %struct.String %self, %struct.String* %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %bin.add = add i64 %member.load, 1
  %cast.int = trunc i64 %bin.add to i32
  %call.expr = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr, i8** %s, align 8
  %var.load = load i8*, i8** %s, align 8
  %member.ptr2 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 2
  %member.load3 = load i8*, i8** %member.ptr2, align 8
  %member.ptr4 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load5 = load i64, i64* %member.ptr4, align 8
  %cast.int6 = trunc i64 %member.load5 to i32
  %call.expr7 = call i8* @memcpy(i8* %var.load, i8* %member.load3, i32 %cast.int6)
  %subscript.ptr.load = load i8*, i8** %s, align 8
  %member.ptr8 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load9 = load i64, i64* %member.ptr8, align 8
  %bin.add10 = add i64 %member.load9, 1
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %bin.add10
  store i8 0, i8* %subscript.ptr, align 1
  %var.load11 = load i8*, i8** %s, align 8
  ret i8* %var.load11
}

define i64 @"String::size"(%struct.String %self) {
entry:
  %self1 = alloca %struct.String, align 8
  store %struct.String %self, %struct.String* %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  ret i64 %member.load
}

define void @"String::assign"(%struct.String*  %self, i8* %str) {
entry:
  %str2 = alloca i8*, align 8
  %self1 = alloca %struct.String*, align 8
  store %struct.String* %self, %struct.String** %self1, align 8
  store i8* %str, i8** %str2, align 8
  %var.load = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %var.load, i32 0, i32 1
  %member.load = load i64, i64* %member.ptr, align 8
  %var.load3 = load i8*, i8** %str2, align 8
  %var.load4 = load i8*, i8** %str2, align 8
  %call.expr = call i64 @"str::c_size"(i8* %var.load4)
  %cast.sitofp = sitofp i64 %call.expr to double
  %cast.sitofp5 = sitofp i64 %member.load to double
  %cmp.ole = fcmp ole double %cast.sitofp5, %cast.sitofp
  br i1 %cmp.ole, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %var.load6 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr7 = getelementptr %struct.String, %struct.String* %var.load6, i32 0, i32 1
  %var.load8 = load i8*, i8** %str2, align 8
  %var.load9 = load i8*, i8** %str2, align 8
  %call.expr10 = call i64 @"str::c_size"(i8* %var.load9)
  %bin.mul = mul i64 %call.expr10, 2
  store i64 %bin.mul, i64* %member.ptr7, align 8
  %var.load11 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr12 = getelementptr %struct.String, %struct.String* %var.load11, i32 0, i32 2
  %member.load13 = load i8*, i8** %member.ptr12, align 8
  call void @free(i8* %member.load13)
  %var.load14 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr15 = getelementptr %struct.String, %struct.String* %var.load14, i32 0, i32 2
  %var.load16 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr17 = getelementptr %struct.String, %struct.String* %var.load16, i32 0, i32 1
  %member.load18 = load i64, i64* %member.ptr17, align 8
  %cast.int = trunc i64 %member.load18 to i32
  %call.expr19 = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr19, i8** %member.ptr15, align 8
  %var.load20 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr21 = getelementptr %struct.String, %struct.String* %var.load20, i32 0, i32 2
  %member.load22 = load i8*, i8** %member.ptr21, align 8
  %cmp.eq = icmp eq i8* %member.load22, null
  br i1 %cmp.eq, label %if.then23, label %if.end24

if.end:                                           ; preds = %if.end24, %entry
  %var.load25 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr26 = getelementptr %struct.String, %struct.String* %var.load25, i32 0, i32 2
  %member.load27 = load i8*, i8** %member.ptr26, align 8
  %var.load28 = load i8*, i8** %str2, align 8
  %var.load29 = load i8*, i8** %str2, align 8
  %var.load30 = load i8*, i8** %str2, align 8
  %call.expr31 = call i64 @"str::size"(i8* %var.load30)
  %cast.int32 = trunc i64 %call.expr31 to i32
  %call.expr33 = call i8* @memcpy(i8* %member.load27, i8* %var.load28, i32 %cast.int32)
  %var.load34 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr35 = getelementptr %struct.String, %struct.String* %var.load34, i32 0, i32 0
  %var.load36 = load i8*, i8** %str2, align 8
  %var.load37 = load i8*, i8** %str2, align 8
  %call.expr38 = call i64 @"str::size"(i8* %var.load37)
  store i64 %call.expr38, i64* %member.ptr35, align 8
  ret void

if.then23:                                        ; preds = %if.then
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([56 x i8], [56 x i8]* @const.str.5, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end24

if.end24:                                         ; preds = %if.then23, %if.then
  br label %if.end
}

define void @"String::push"(%struct.String*  %self, i8 %ch) {
entry:
  %ch2 = alloca i8, align 1
  %self1 = alloca %struct.String*, align 8
  store %struct.String* %self, %struct.String** %self1, align 8
  store i8 %ch, i8* %ch2, align 1
  %var.load = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %var.load, i32 0, i32 1
  %member.load = load i64, i64* %member.ptr, align 8
  %var.load3 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr4 = getelementptr %struct.String, %struct.String* %var.load3, i32 0, i32 0
  %member.load5 = load i64, i64* %member.ptr4, align 8
  %bin.add = add i64 %member.load5, 1
  %cast.sitofp = sitofp i64 %bin.add to double
  %cast.sitofp6 = sitofp i64 %member.load to double
  %cmp.ole = fcmp ole double %cast.sitofp6, %cast.sitofp
  br i1 %cmp.ole, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %var.load7 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr8 = getelementptr %struct.String, %struct.String* %var.load7, i32 0, i32 1
  %var.load9 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr10 = getelementptr %struct.String, %struct.String* %var.load9, i32 0, i32 0
  %member.load11 = load i64, i64* %member.ptr10, align 8
  %bin.add12 = add i64 %member.load11, 1
  %bin.mul = mul i64 %bin.add12, 2
  store i64 %bin.mul, i64* %member.ptr8, align 8
  %var.load13 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr14 = getelementptr %struct.String, %struct.String* %var.load13, i32 0, i32 2
  %var.load15 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr16 = getelementptr %struct.String, %struct.String* %var.load15, i32 0, i32 2
  %member.load17 = load i8*, i8** %member.ptr16, align 8
  %var.load18 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr19 = getelementptr %struct.String, %struct.String* %var.load18, i32 0, i32 1
  %member.load20 = load i64, i64* %member.ptr19, align 8
  %call.expr = call i8* @realloc(i8* %member.load17, i64 %member.load20)
  store i8* %call.expr, i8** %member.ptr14, align 8
  %var.load21 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr22 = getelementptr %struct.String, %struct.String* %var.load21, i32 0, i32 2
  %member.load23 = load i8*, i8** %member.ptr22, align 8
  %cmp.eq = icmp eq i8* %member.load23, null
  br i1 %cmp.eq, label %if.then24, label %if.end25

if.end:                                           ; preds = %if.end25, %entry
  %var.load26 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr27 = getelementptr %struct.String, %struct.String* %var.load26, i32 0, i32 2
  %subscript.ptr.load = load i8*, i8** %member.ptr27, align 8
  %var.load28 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr29 = getelementptr %struct.String, %struct.String* %var.load28, i32 0, i32 0
  %member.load30 = load i64, i64* %member.ptr29, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %member.load30
  %var.load31 = load i8, i8* %ch2, align 1
  store i8 %var.load31, i8* %subscript.ptr, align 1
  %var.load32 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr33 = getelementptr %struct.String, %struct.String* %var.load32, i32 0, i32 0
  %var.load34 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr35 = getelementptr %struct.String, %struct.String* %var.load34, i32 0, i32 0
  %member.load36 = load i64, i64* %member.ptr35, align 8
  %bin.add37 = add i64 %member.load36, 1
  store i64 %bin.add37, i64* %member.ptr33, align 8
  ret void

if.then24:                                        ; preds = %if.then
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([56 x i8], [56 x i8]* @const.str.6, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end25

if.end25:                                         ; preds = %if.then24, %if.then
  br label %if.end
}

define i1 @"String::__eq__"(%struct.String %lhs, %struct.String %rhs) {
entry:
  %ctr = alloca i64, align 8
  %rhs2 = alloca %struct.String, align 8
  %lhs1 = alloca %struct.String, align 8
  store %struct.String %lhs, %struct.String* %lhs1, align 8
  store %struct.String %rhs, %struct.String* %rhs2, align 8
  store i64 0, i64* %ctr, align 8
  %var.load = load %struct.String, %struct.String* %lhs1, align 8
  %var.load3 = load %struct.String, %struct.String* %lhs1, align 8
  %call.expr = call i64 @"String::size"(%struct.String %var.load3)
  %var.load4 = load %struct.String, %struct.String* %rhs2, align 8
  %var.load5 = load %struct.String, %struct.String* %rhs2, align 8
  %call.expr6 = call i64 @"String::size"(%struct.String %var.load5)
  %cmp.ne = icmp ne i64 %call.expr, %call.expr6
  br i1 %cmp.ne, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  ret i1 false
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  br label %while.cond

while.cond:                                       ; preds = %if.end20, %if.end
  %var.load7 = load i64, i64* %ctr, align 8
  %var.load8 = load %struct.String, %struct.String* %lhs1, align 8
  %var.load9 = load %struct.String, %struct.String* %lhs1, align 8
  %call.expr10 = call i64 @"String::size"(%struct.String %var.load9)
  %cast.sitofp = sitofp i64 %call.expr10 to double
  %cast.sitofp11 = sitofp i64 %var.load7 to double
  %cmp.olt = fcmp olt double %cast.sitofp11, %cast.sitofp
  br i1 %cmp.olt, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %member.ptr = getelementptr %struct.String, %struct.String* %lhs1, i32 0, i32 2
  %subscript.ptr.load = load i8*, i8** %member.ptr, align 8
  %var.load12 = load i64, i64* %ctr, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %var.load12
  %subscript.load = load i8, i8* %subscript.ptr, align 1
  %member.ptr13 = getelementptr %struct.String, %struct.String* %rhs2, i32 0, i32 2
  %subscript.ptr.load14 = load i8*, i8** %member.ptr13, align 8
  %var.load15 = load i64, i64* %ctr, align 8
  %subscript.ptr16 = getelementptr i8, i8* %subscript.ptr.load14, i64 %var.load15
  %subscript.load17 = load i8, i8* %subscript.ptr16, align 1
  %cmp.ne18 = icmp ne i8 %subscript.load, %subscript.load17
  br i1 %cmp.ne18, label %if.then19, label %if.end20

while.end:                                        ; preds = %while.cond
  ret i1 true

if.then19:                                        ; preds = %while.loop
  ret i1 false
  br label %if.end20

if.end20:                                         ; preds = %if.then19, %while.loop
  %var.load21 = load i64, i64* %ctr, align 8
  %bin.add = add i64 %var.load21, 1
  store i64 %bin.add, i64* %ctr, align 8
  br label %while.cond
}

define i1 @"String::__ne__"(%struct.String %lhs, %struct.String %rhs) {
entry:
  %rhs2 = alloca %struct.String, align 8
  %lhs1 = alloca %struct.String, align 8
  store %struct.String %lhs, %struct.String* %lhs1, align 8
  store %struct.String %rhs, %struct.String* %rhs2, align 8
  %var.load = load %struct.String, %struct.String* %lhs1, align 8
  %var.load3 = load %struct.String, %struct.String* %rhs2, align 8
  %call.overload = call i1 @"String::__eq__"(%struct.String %var.load, %struct.String %var.load3)
  %logical.not = icmp eq i1 %call.overload, false
  ret i1 %logical.not
}

declare i64 @fwrite(i8*, i64, i64, %struct.CFile*)

declare %struct.CFile* @fopen(i8*, i8*)

declare i8* @fgets(i8*, i32, %struct.CFile*)

declare i32 @fgetc(%struct.CFile*)

declare i32 @feof(%struct.CFile*)

declare i32 @ferror(%struct.CFile*)

declare i32 @fclose(%struct.CFile*)

declare i64 @fread(i8*, i64, i64, %struct.CFile*)

declare void @free.7(i8*)

declare i32 @fprintf(%struct.CFile*, i8*, ...)

declare i32 @sprintf(i8*, i8*, ...)

define %struct.File @"File::open"(i8* %path, i8* %mode) {
entry:
  %file = alloca %struct.File, align 8
  %structlit = alloca %struct.File, align 8
  %fptr = alloca %struct.CFile*, align 8
  %mode2 = alloca i8*, align 8
  %path1 = alloca i8*, align 8
  store i8* %path, i8** %path1, align 8
  store i8* %mode, i8** %mode2, align 8
  %var.load = load i8*, i8** %path1, align 8
  %var.load3 = load i8*, i8** %mode2, align 8
  %call.expr = call %struct.CFile* @fopen(i8* %var.load, i8* %var.load3)
  store %struct.CFile* %call.expr, %struct.CFile** %fptr, align 8
  %structlit.access.4 = getelementptr %struct.File, %struct.File* %structlit, i32 0, i32 4
  store i1 false, i1* %structlit.access.4, align 1
  %structlit.access.1 = getelementptr %struct.File, %struct.File* %structlit, i32 0, i32 1
  %var.load4 = load i8*, i8** %mode2, align 8
  store i8* %var.load4, i8** %structlit.access.1, align 8
  %structlit.access.2 = getelementptr %struct.File, %struct.File* %structlit, i32 0, i32 2
  %var.load5 = load i8*, i8** %path1, align 8
  store i8* %var.load5, i8** %structlit.access.2, align 8
  %structlit.access.0 = getelementptr %struct.File, %struct.File* %structlit, i32 0, i32 0
  %var.load6 = load %struct.CFile*, %struct.CFile** %fptr, align 8
  store %struct.CFile* %var.load6, %struct.CFile** %structlit.access.0, align 8
  %structlit.load = load %struct.File, %struct.File* %structlit, align 8
  store %struct.File %structlit.load, %struct.File* %file, align 8
  %var.load7 = load %struct.CFile*, %struct.CFile** %fptr, align 8
  %cmp.eq = icmp eq %struct.CFile* %var.load7, null
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %member.ptr = getelementptr %struct.File, %struct.File* %file, i32 0, i32 3
  store i32 1, i32* %member.ptr, align 4
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %var.load8 = load %struct.File, %struct.File* %file, align 8
  ret %struct.File %var.load8
}

define i1 @"File::failed"(%struct.File %self) {
entry:
  %self1 = alloca %struct.File, align 8
  store %struct.File %self, %struct.File* %self1, align 8
  %member.ptr = getelementptr %struct.File, %struct.File* %self1, i32 0, i32 3
  %member.load = load i32, i32* %member.ptr, align 4
  %cast.sitofp = sitofp i32 %member.load to double
  %cmp.oge = fcmp oge double %cast.sitofp, 1.000000e+00
  ret i1 %cmp.oge
}

define %struct.String @"File::getError"(%struct.File %self) {
entry:
  %self1 = alloca %struct.File, align 8
  store %struct.File %self, %struct.File* %self1, align 8
  %member.ptr = getelementptr %struct.File, %struct.File* %self1, i32 0, i32 3
  %member.load = load i32, i32* %member.ptr, align 4
  %cmp.eq = icmp eq i32 %member.load, 0
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %call.expr = call %struct.String @"String::get"(i8* getelementptr inbounds ([9 x i8], [9 x i8]* @const.str.8, i32 0, i32 0))
  ret %struct.String %call.expr
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %member.ptr2 = getelementptr %struct.File, %struct.File* %self1, i32 0, i32 3
  %member.load3 = load i32, i32* %member.ptr2, align 4
  %cmp.eq4 = icmp eq i32 %member.load3, 1
  br i1 %cmp.eq4, label %if.then5, label %if.end6

if.then5:                                         ; preds = %if.end
  %call.expr7 = call %struct.String @"String::get"(i8* getelementptr inbounds ([20 x i8], [20 x i8]* @const.str.9, i32 0, i32 0))
  ret %struct.String %call.expr7
  br label %if.end6

if.end6:                                          ; preds = %if.then5, %if.end
  %call.expr8 = call %struct.String @"String::get"(i8* getelementptr inbounds ([16 x i8], [16 x i8]* @const.str.10, i32 0, i32 0))
  ret %struct.String %call.expr8
}

define %struct.String @"File::read"(%struct.File*  %self) {
entry:
  %str = alloca %struct.String, align 8
  %self1 = alloca %struct.File*, align 8
  store %struct.File* %self, %struct.File** %self1, align 8
  %var.load = load %struct.File*, %struct.File** %self1, align 8
  %deref = load %struct.File, %struct.File* %var.load, align 8
  %var.load2 = load %struct.File*, %struct.File** %self1, align 8
  %deref3 = load %struct.File, %struct.File* %var.load2, align 8
  %call.expr = call i1 @"File::failed"(%struct.File %deref3)
  br i1 %call.expr, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %call.expr4 = call %struct.String @"String::new"()
  ret %struct.String %call.expr4
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %var.load5 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr = getelementptr %struct.File, %struct.File* %var.load5, i32 0, i32 4
  %member.load = load i1, i1* %member.ptr, align 1
  br i1 %member.load, label %if.then6, label %if.end7

if.then6:                                         ; preds = %if.end
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([41 x i8], [41 x i8]* @const.str.11, i32 0, i32 0))
  %call.expr8 = call %struct.String @"String::new"()
  ret %struct.String %call.expr8
  br label %if.end7

if.end7:                                          ; preds = %if.then6, %if.end
  %var.load9 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr10 = getelementptr %struct.File, %struct.File* %var.load9, i32 0, i32 1
  %member.load11 = load i8*, i8** %member.ptr10, align 8
  %cmp.ne = icmp ne i8* %member.load11, getelementptr inbounds ([2 x i8], [2 x i8]* @const.str.12, i32 0, i32 0)
  br i1 %cmp.ne, label %if.then12, label %if.end13

if.then12:                                        ; preds = %if.end7
  %var.load14 = load %struct.File*, %struct.File** %self1, align 8
  %var.load15 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr16 = getelementptr %struct.File, %struct.File* %var.load15, i32 0, i32 2
  %member.load17 = load i8*, i8** %member.ptr16, align 8
  %call.expr18 = call %struct.File @"File::open"(i8* %member.load17, i8* getelementptr inbounds ([2 x i8], [2 x i8]* @const.str.13, i32 0, i32 0))
  store %struct.File %call.expr18, %struct.File* %var.load14, align 8
  br label %if.end13

if.end13:                                         ; preds = %if.then12, %if.end7
  %call.expr19 = call %struct.String @"String::new"()
  store %struct.String %call.expr19, %struct.String* %str, align 8
  br label %while.cond

while.cond:                                       ; preds = %while.loop, %if.end13
  %var.load20 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr21 = getelementptr %struct.File, %struct.File* %var.load20, i32 0, i32 0
  %member.load22 = load %struct.CFile*, %struct.CFile** %member.ptr21, align 8
  %call.expr23 = call i32 @feof(%struct.CFile* %member.load22)
  %cast.int = trunc i32 %call.expr23 to i1
  %logical.not = icmp eq i1 %cast.int, false
  br i1 %logical.not, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %var.load24 = load %struct.String, %struct.String* %str, align 8
  %var.load25 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr26 = getelementptr %struct.File, %struct.File* %var.load25, i32 0, i32 0
  %member.load27 = load %struct.CFile*, %struct.CFile** %member.ptr26, align 8
  %call.expr28 = call i32 @fgetc(%struct.CFile* %member.load27)
  %cast.int29 = trunc i32 %call.expr28 to i8
  call void @"String::push"(%struct.String* %str, i8 %cast.int29)
  br label %while.cond

while.end:                                        ; preds = %while.cond
  %var.load30 = load %struct.String, %struct.String* %str, align 8
  ret %struct.String %var.load30
}

define void @"File::close"(%struct.File*  %self) {
entry:
  %self1 = alloca %struct.File*, align 8
  store %struct.File* %self, %struct.File** %self1, align 8
  %var.load = load %struct.File*, %struct.File** %self1, align 8
  %deref = load %struct.File, %struct.File* %var.load, align 8
  %var.load2 = load %struct.File*, %struct.File** %self1, align 8
  %deref3 = load %struct.File, %struct.File* %var.load2, align 8
  %call.expr = call i1 @"File::failed"(%struct.File %deref3)
  br i1 %call.expr, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  ret void
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %var.load4 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr = getelementptr %struct.File, %struct.File* %var.load4, i32 0, i32 0
  %member.load = load %struct.CFile*, %struct.CFile** %member.ptr, align 8
  %cmp.eq = icmp eq %struct.CFile* %member.load, null
  br i1 %cmp.eq, label %if.then5, label %if.end6

if.then5:                                         ; preds = %if.end
  ret void
  br label %if.end6

if.end6:                                          ; preds = %if.then5, %if.end
  %var.load7 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr8 = getelementptr %struct.File, %struct.File* %var.load7, i32 0, i32 0
  %member.load9 = load %struct.CFile*, %struct.CFile** %member.ptr8, align 8
  %call.expr10 = call i32 @fclose(%struct.CFile* %member.load9)
  %var.load11 = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr12 = getelementptr %struct.File, %struct.File* %var.load11, i32 0, i32 4
  store i1 true, i1* %member.ptr12, align 1
  ret void
}

define i1 @"File::closed"(%struct.File*  %self) {
entry:
  %self1 = alloca %struct.File*, align 8
  store %struct.File* %self, %struct.File** %self1, align 8
  %var.load = load %struct.File*, %struct.File** %self1, align 8
  %member.ptr = getelementptr %struct.File, %struct.File* %var.load, i32 0, i32 4
  %member.load = load i1, i1* %member.ptr, align 1
  ret i1 %member.load
}

define i32 @main() {
entry:
  %content = alloca %struct.String, align 8
  %f = alloca %struct.File, align 8
  %call.expr = call %struct.File @"File::open"(i8* getelementptr inbounds ([12 x i8], [12 x i8]* @const.str.14, i32 0, i32 0), i8* getelementptr inbounds ([2 x i8], [2 x i8]* @const.str.15, i32 0, i32 0))
  store %struct.File %call.expr, %struct.File* %f, align 8
  %var.load = load %struct.File, %struct.File* %f, align 8
  %call.expr1 = call %struct.String @"File::read"(%struct.File* %f)
  store %struct.String %call.expr1, %struct.String* %content, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([15 x i8], [15 x i8]* @const.str.16, i32 0, i32 0))
  %var.load2 = load %struct.String, %struct.String* %content, align 8
  %var.load3 = load %struct.String, %struct.String* %content, align 8
  %call.expr4 = call i8* @"String::data"(%struct.String %var.load3)
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str.17, i32 0, i32 0), i8* %call.expr4)
  %var.load5 = load %struct.File, %struct.File* %f, align 8
  call void @"File::close"(%struct.File* %f)
  ret i32 0
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
