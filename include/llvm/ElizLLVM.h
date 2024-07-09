#pragma once

#include "../AST.h"

namespace eliz
{
    std::string wstr_to_str(std::basic_string<wchar_t> ws)
    {
        std::string s(ws.begin(), ws.end());
        return s;
    }
    std::string wstr_to_str(std::basic_string<char> ws)
    {
        return ws;
    }
    std::map<std::string, std::string> OVERLOADED_OP{
        {"PLUS", "__add__"},
        {"MINUS", "__sub__"},
        {"MUL", "__mul__"},
        {"LOW", "__lt__"},
        {"DIV", "__div__"},
        {"SUP", "__gt__"},
        {"NOT_EQ", "__ne__"},
        {"EQ_EQ", "__eq__"},
        {"LOW_EQ", "__le__"},
        {"SUP_EQ", "__ge__"},
        {"SUBSCRIPT", "__ss__"},
        {"DESTROY", "__destroy__"},
        {"CAST", "__cast__"}};

    class Variable;
    class Scope;

    std::map<llvm::Function *, Scope *> fnScopes;
    std::map<std::string, Variable *> globalValues;
    static std::map<std::string, llvm::Type *> typeMap;
    static std::map<llvm::Type *, ast::EType *> reverseTypeMap;
    std::map<Variable *, ast::Expr *> futureInit;
    std::map<llvm::Type *, std::map<std::string, uint64_t>> structsFields;
    std::map<llvm::Type *, std::map<std::string, llvm::Function *>> structsMethods;
    llvm::Type *defaultReturnType = nullptr;

    class ElizLLVM
    {
    private:
        llvm::Function *_initGlobalsFn = nullptr;
        llvm::Function *_panicFn = nullptr;

    public:
        llvm::LLVMContext *ctx;
        llvm::Module *module;
        llvm::IRBuilder<> *builder;

        llvm::Function *currFn = nullptr;
        Scope *currScope = nullptr;

        fs::path fileName;
        fs::path outputFile;

        llvm::Target *target;
        std::string targetTriple;
        llvm::TargetMachine *targetMachine;

        typedef enum OutputFileType
        {
            OBJECT_CODE,
            ASM_FILE,
            LLVM_IR,
            EXECUTABLE_FILE
        } OutputFileType;

        ElizLLVM(fs::path fileName)
            : fileName(fileName)
        {
            moduleInit();
            setupExternFns();
        }

        ElizLLVM()
        {
            moduleInit();
            setupExternFns();
        }

        void produceIR(ast::Program *prog, fs::path file)
        {
            saveModuleToFile(file.string());
        }

        /**
         * Produce an output using an Eliz Program AST
         *
         * @param prog
         * @param outputFilename
         * @param outputFileType
         * @param links
         * @return int
         */
        int produceOutput(ast::Program *prog, fs::path outputFilename, OutputFileType outputFileType = OutputFileType::OBJECT_CODE, std::vector<std::string> links = {})
        {
            debug("Start: ELLVM::produceOutput()");
            this->compile(prog);

            // // Closes the eliz.init.globals function
            // builder->SetInsertPoint(&getInitGlobalsFn()->getEntryBlock());
            // builder->CreateRetVoid();
            // builder->ClearInsertionPoint();
            // // -----
            this->initGlobalValues();

            llvm::verifyModule(*module);

            std::string stroutll;
            llvm::raw_string_ostream logll{stroutll};
            module->print(logll, nullptr);
            DEBUG << logll.str();

            llvm::CodeGenFileType FileType = llvm::CodeGenFileType::CGFT_Null;
            fs::path Filename = outputFilename;

            if (Filename.empty())
                Filename = fileName.stem();

            switch (outputFileType)
            {
            case eliz::ElizLLVM::OutputFileType::ASM_FILE:
                FileType = llvm::CodeGenFileType::CGFT_AssemblyFile;
                Filename += ".s";
                break;
            case eliz::ElizLLVM::OutputFileType::OBJECT_CODE:
                FileType = llvm::CodeGenFileType::CGFT_ObjectFile;
                Filename += ".o";
                break;
            case eliz::ElizLLVM::OutputFileType::LLVM_IR:
                Filename += ".ll";
                produceIR(prog, Filename);
                break;
            case eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE:
                FileType = llvm::CodeGenFileType::CGFT_ObjectFile;
                Filename += ".o";
                break;
            default:
                std::cerr << "Undefined file output type\n";
                break;
            }

            if (FileType == llvm::CodeGenFileType::CGFT_Null)
            {
                outputFile = Filename;
                DEBUG << "Output file created: '" << Filename << "'\n";
                return 0;
            }

            std::error_code EC;

            try
            {
                if (fs::path(Filename).has_parent_path())
                {
                    if (!fs::is_directory(fs::path(Filename).parent_path()))
                    {
                        fs::create_directory(fs::path(Filename).parent_path());
                    }
                }
            }
            catch (fs::filesystem_error &e)
            {
                errLog(e.what(), NodePos());
            }

            llvm::raw_fd_ostream dest(Filename.string(), EC, llvm::sys::fs::OF_None);

            if (EC)
            {
                errLog("Could not open file: " + EC.message(), NodePos({0, 0, fileName.string()}));
                return (EXIT_FAILURE);
            }

            llvm::legacy::PassManager pass;

            if (targetMachine->addPassesToEmitFile(pass, dest, nullptr, FileType))
            {
                errLog("The target machine can't emit a file of this type", NodePos({0, 0, fileName.string()}));
                return (EXIT_FAILURE);
            }

            pass.run(*module);
            dest.flush();

            if (!module->getFunction("main"))
            {
                Exception(COMPILATION_ERROR, Exception::WARNING, "The main function of the program was not found", fileName.string()).log();
                return 0;
            }

            if (outputFileType == eliz::ElizLLVM::OutputFileType::EXECUTABLE_FILE)
            {
                std::string linkStr;
                std::for_each(
                    links.begin(),
                    links.end(),
                    [&](std::string l)
                    {
                        if (!fs::is_regular_file(l))
                        {
                            errLog("Not found library '" + l + "'", NodePos({0, 0, fileName.string()}));
                            return;
                        }
                        linkStr += " " + l;
                    });
                std::string eliz_io_obj;

#ifdef __ELIZ_WINDOWS__
                eliz_io_obj = "import/ESL/lib/win/eliz_io.o";
#else
                eliz_io_obj = "import/ESL/lib/linux/eliz_io.o";
#endif

                system(("gcc -no-pie -lm -o " + wstr_to_str(Filename.stem().c_str()) + " " + Filename.string() + " " + eliz_io_obj + " " + linkStr).c_str());
                fs::remove(Filename);
                Filename = wstr_to_str(fs::path(Filename).stem());
            }

            outputFile = Filename;
            DEBUG << "Output file created: '" << Filename << "'\n";
            return 0;
        }

        /**
         * @brief Create a Entry BB Alloca object
         *
         * @param fn
         * @param varName
         * @param ty
         * @return llvm::AllocaInst*
         */
        llvm::AllocaInst *createEntryBBAlloca(llvm::Function *fn, const std::string &varName, llvm::Type *ty)
        {
            llvm::IRBuilder<> TmpB(&fn->getEntryBlock(), fn->getEntryBlock().begin());
            return TmpB.CreateAlloca(ty, nullptr, varName);
        }

        /**
         * @brief Create a LLVM function
         *
         * @param fnName
         * @param fnType
         * @param position
         * @return llvm::Function*
         */
        llvm::Function *createFn(
            std::string fnName,
            llvm::FunctionType *fnType,
            NodePos position = NodePos())
        {
            llvm::Function *fn = nullptr;
            fn = module->getFunction(fnName);

            if (fn != nullptr)
                warnLog("Function '" + fnName + "' has already been defined in this module", position);

            else
                fn = createFnProto(fnName, fnType);

            if (fn)
                if (fnName == "main")
                {
                    fn->setDSOLocal(true);
                    fn->addFnAttr(llvm::Attribute::MustProgress);
                    fn->addFnAttr(llvm::Attribute::NoInline);
                    fn->addFnAttr(llvm::Attribute::OptimizeNone);
                }

            createFnBlock(fn);

            return fn;
        }

        /**
         * @brief Create a LLVM function prototype
         *
         * @param fnName
         * @param fnType
         * @return llvm::Function*
         */
        llvm::Function *createFnProto(
            std::string fnName,
            llvm::FunctionType *fnType)
        {
            llvm::Function *fn = llvm::Function::Create(
                fnType,
                llvm::Function::ExternalLinkage,
                fnName,
                *module);

            verifyFunction(*fn);
            return fn;
        }

        /**
         * @brief Create the entry point of a LLVM function
         *
         * @param fn
         */
        void createFnBlock(llvm::Function *fn)
        {
            llvm::BasicBlock *entry = createBB("entry", fn);
            builder->SetInsertPoint(entry);
            if (fn->getName() == "main")
                // Call to `eliz.init.globals`
                builder->CreateCall(this->getInitGlobalsFn());
        }

        inline llvm::BasicBlock *createBB(std::string name, llvm::Function *fn = nullptr)
        {
            return llvm::BasicBlock::Create(*ctx, name, fn);
        }

        /**
         * Setup external functions
         * like printf, exit, etc. (libc)
         * and eliz utility functions
         */
        void setupExternFns()
        {
            llvm::PointerType *bytePtrTy = builder->getInt8Ty()->getPointerTo();

            // C printf function
            module->getOrInsertFunction("printf", llvm::FunctionType::get(
                                                      builder->getInt32Ty(),
                                                      bytePtrTy,
                                                      true));
            // C scanf function
            module->getOrInsertFunction("scanf", llvm::FunctionType::get(
                                                     builder->getInt32Ty(),
                                                     bytePtrTy,
                                                     true));

            // C exit function
            module->getOrInsertFunction("exit", llvm::FunctionType::get(
                                                    builder->getVoidTy(),
                                                    builder->getInt32Ty(),
                                                    false));

            // C malloc function
            module->getOrInsertFunction("malloc", llvm::FunctionType::get(
                                                      bytePtrTy,
                                                      builder->getInt32Ty(),
                                                      false));

            // Eliz function used to initialize global variables
            _initGlobalsFn = createFnProto("eliz.init.globals", llvm::FunctionType::get(
                                                                    builder->getVoidTy(),
                                                                    {},
                                                                    false));

            // Eliz function used to panic
            _panicFn = createFnProto("eliz.panic", llvm::FunctionType::get(
                                                       builder->getVoidTy(),
                                                       {builder->getInt32Ty(),
                                                        bytePtrTy,
                                                        bytePtrTy},
                                                       false));

            this->createFnBlock(_panicFn);
            if (this->builder->GetInsertBlock() == nullptr)
            {
                DEBUG << "Builder insert block NULL\n";
            }
            llvm::IRBuilder<> tmpB(&_panicFn->getEntryBlock());
            tmpB.CreateCall(
                this->module->getFunction("printf"),
                {this->builder->CreateGlobalStringPtr("[ELIZ] PANIC! The Program panicked at %s:\n  %s\n-- Exiting with code: %d\n", "__panic.base.text"),
                 _panicFn->arg_begin() + 2,
                 _panicFn->arg_begin() + 1,
                 _panicFn->arg_begin()});
            tmpB.CreateCall(
                this->module->getFunction("exit"),
                {_panicFn->arg_begin()});
            tmpB.CreateRetVoid();
            // -----------------------------------------
        }

        inline llvm::Function *getInitGlobalsFn()
        {
            return _initGlobalsFn;
        }

        inline llvm::Function *getPanicFn()
        {
            return _panicFn;
        }

        llvm::Function *createMethod(llvm::Type *ty, llvm::Function *fn, std::string name)
        {
            structsMethods[ty][name] = fn;
            return fn;
        }

        void compile(ast::Program *ast);
        void initGlobalValues();

        void errLog(std::string message, NodePos pos, std::optional<std::string> help = std::nullopt)
        {
            Exception(COMPILATION_ERROR, Exception::ERR, message, pos.file, pos.line, pos.start, pos.end, help).log();
        }

        void warnLog(std::string message, NodePos pos, std::optional<std::string> help = std::nullopt)
        {
            Exception(COMPILATION_ERROR, Exception::WARNING, message, pos.file, pos.line, pos.start, pos.end, help).log();
        }

        void notImplErr(std::string feature)
        {
            warnLog(feature + " has not been implemented yet", NodePos({0, 0, fileName.string()}));
        }

        void panicAbort(std::string Message, NodePos Position, int32_t ExitCode = 160)
        {
            this->builder->CreateCall(
                this->getPanicFn(),
                {this->builder->getInt32(ExitCode),
                 this->builder->CreateGlobalStringPtr(Message, "__panic.msg" + bsc::intToHex<void *>(&Message, "$")),
                 this->builder->CreateGlobalStringPtr(Position.file + ":" + std::to_string(Position.line) + ":" + std::to_string(Position.start), "__panic.pos" + bsc::intToHex<void *>(&Message, "$"))});
        }

        static std::string getSysTargetTriple()
        {
            return llvm::sys::getDefaultTargetTriple();
        }

    private:
        void saveModuleToFile(const std::string &fileName)
        {
            std::error_code errorCode;
            llvm::raw_fd_ostream outLL(fileName, errorCode);
            outLL << "; This was an Eliz Program (powered by LLVM)\n"
                  << "; Generated on " << bsc::getCurrentDateAsStr() << " at " << bsc::getCurrentTimeAsStr() << "\n";
            module->print(outLL, nullptr);
        }
        void moduleInit()
        {
            ctx = new llvm::LLVMContext();
            module = new llvm::Module(fileName.string(), *ctx);
            builder = new llvm::IRBuilder<>(*ctx);

#ifdef __ELIZ_WINDOWS__
            // Disable opaque pointers (not supported in Eliz yet)
            ctx->setOpaquePointers(false);
#endif // __ELIZ_WINDOWS__

            typeMap = std::map<std::string, llvm::Type *>({{"void", builder->getVoidTy()},
                                                           {"i64", builder->getInt64Ty()},
                                                           {"i32", builder->getInt32Ty()},
                                                           {"i16", builder->getInt16Ty()},
                                                           {"i8", builder->getInt8Ty()},
                                                           {"i1", builder->getInt1Ty()},
                                                           {"bool", builder->getInt1Ty()},
                                                           {"float", builder->getFloatTy()},
                                                           {"double", builder->getDoubleTy()}});

            // Target machine configuration
            llvm::InitializeAllTargetInfos();
            llvm::InitializeAllTargets();
            llvm::InitializeAllTargetMCs();
            llvm::InitializeAllAsmParsers();
            llvm::InitializeAllAsmPrinters();

            // cpu-vendor-kernel-os
            targetTriple = llvm::sys::getDefaultTargetTriple();

            module->setTargetTriple(targetTriple);
            std::string Error;
            auto Target = llvm::TargetRegistry::lookupTarget(targetTriple, Error);

            // Print an error and exit if we couldn't find the requested target.
            // This generally occurs if we've forgotten to initialise the
            // TargetRegistry or we have a bogus target triple.
            if (!Target)
            {
                errLog(Error, NodePos());
                exit(EXIT_FAILURE);
            }

            auto CPU = "generic";
            auto Features = "";

            llvm::TargetOptions opt;
            auto RM = llvm::Reloc::DynamicNoPIC;
            targetMachine =
                Target->createTargetMachine(targetTriple, CPU, Features, opt, RM);

            module->setDataLayout(targetMachine->createDataLayout());
            module->addModuleFlag(llvm::Module::ModFlagBehavior::Error,
                                  "wchar_size", 2);
            module->setPICLevel(llvm::PICLevel::Level::BigPIC);

#ifdef __ELIZ_WINDOWS__
            module->setUwtable(llvm::UWTableKind::Async);
#endif
        }
    };

    llvm::Value *castTo(llvm::Value *, llvm::Type *, NodePos = NodePos(), std::optional<std::string> = std::nullopt);
    ElizLLVM *ELLVM = nullptr;

    /**
     * @brief Produce the IR of each node inside the Program AST
     *
     * @param ast
     */
    void ElizLLVM::compile(ast::Program *ast)
    {
        ast->codegen(ast::CodegenContext());
    }

    /**
     * @brief Initialize global variables
     *
     */
    void ElizLLVM::initGlobalValues()
    {
        llvm::Function *initg = getInitGlobalsFn();

        if (initg->empty())
            createFnBlock(initg);

        DEBUG << "||->  " << initg->begin()->getName().str() << "\n";

        currFn = initg;
        builder->SetInsertPoint(&initg->getEntryBlock());

        for (auto &it : futureInit)
        {
            DEBUG << "||->  Iteration[1]: " << (void *)&it << "\n";
            ast::Expr *raw = it.second;
            if (!raw)
            {
                errLog("Invalid value", raw->position);
                continue;
            }

            llvm::Value *data = raw->codegen(ast::CodegenContext());
            if (!data)
            {
                errLog("Invalid value", raw->position);
                continue;
            }

            it.first->setValue(data);

            DEBUG << "||->  Iteration[1]: " << (void *)&it << "\n";

            // Remove the value to assign from the list
            // futureInit.erase(it.first);

            DEBUG << "||->  Iteration[End]: " << (void *)&it << "\n";
        }

        DEBUG << "||->  FutureInit Function [END]"
              << "\n";

        builder->CreateRetVoid();
        builder->ClearInsertionPoint();
        currFn = nullptr;
    }

    typedef enum GenericKeyType
    {
        FUNCTION_KEY,
        STRUCT_KEY
    } GenericKeyType;

    typedef struct GenericKey
    {
    private:
        std::string mStr;
        GenericKeyType mType;

    public:
        GenericKey(
            std::string str,
            GenericKeyType type = GenericKeyType::STRUCT_KEY) : mStr(str), mType(type) {}

        auto getStr() -> std::string
        {
            return mStr;
        }

        auto getType() -> GenericKeyType
        {
            return mType;
        }

        const bool operator==(const GenericKey &RHS) const
        {
            return this->mStr == RHS.mStr && this->mType == RHS.mType;
        }

        const bool operator<(const GenericKey &RHS) const
        {
            return mStr < RHS.mStr;
        }
    };

    class GenericObject
    {
    private:
        std::vector<std::string> mArgs;
        ast::Stmt *mNode;

    public:
        GenericObject(std::vector<std::string> args = {}, ast::Stmt *node = nullptr)
            : mArgs(args), mNode(node) {}

        auto getGenericArgs() -> std::vector<std::string>
        {
            return mArgs;
        }

        auto getGenericNode() -> ast::Stmt *
        {
            return mNode;
        }

        const bool operator==(const GenericObject &RHS) const
        {
            return mArgs == RHS.mArgs && mNode == RHS.mNode;
        }
    };

    std::map<GenericKey, GenericObject> generic_table;

    class GenericGenerator
    {
    public:
        GenericGenerator() {}

        // Add a generic to the generic table.
        // Returns `true` if an element with
        // the same Key exists, otherwise
        // it returns `false`.
        bool addGeneric(GenericKey key, std::vector<std::string> args, ast::Stmt *generic)
        {
            debug("[BEGIN] bool GenericGenerator::addGeneric");
            if (generic_table.find(key) != generic_table.end())
                return true;

            debug("[SECTION 1] bool GenericGenerator::addGeneric");

            generic_table[key] = GenericObject{args, generic};

            debug("[END] bool GenericGenerator::addGeneric");

            return false;
        }

        auto getGeneric(GenericKey key, NodePos pos = NodePos())
        {
            debug("[BEGIN] auto GenericGenerator::getGeneric");

            auto it = generic_table.find(key);

            // if (it == generic_table.end())
            // {
            //     ELLVM->errLog("No generic found: '" + key.getStr() + "'", pos);
            //     exit(EXIT_FAILURE);
            // }
            debug("[END] auto GenericGenerator::getGeneric");

            return it;
        }

        bool isInvalidGeneric(std::map<eliz::GenericKey, eliz::GenericObject>::iterator it)
        {
            return it == generic_table.end();
        }
    };

    GenericGenerator *GG = new GenericGenerator();

    uint64_t getTySizeInBytes(llvm::Type *ty)
    {
        llvm::DataLayout *dl = new llvm::DataLayout(ELLVM->module);
        uint64_t ret = 0;
        ret = dl->getTypeAllocSize(ty);
        delete dl;
        return ret;
    }

    uint64_t getTySizeInBits(llvm::Type *ty)
    {
        return getTySizeInBytes(ty) * 8;
    }

    std::string tyToStr(llvm::Type *);

    llvm::Value *castTo(llvm::Value *v, llvm::Type *ty, NodePos pos, std::optional<std::string> help)
    {
        llvm::Type *vTy = v->getType();
        llvm::Value *res = nullptr;
        debug("======== START: castTo() ========");

        if (vTy->isIntegerTy() && ty->isIntegerTy())
        {
            debug("======== int && int: castTo() ========");
            DEBUG << "[debug] Integer sizes: " << vTy->getIntegerBitWidth() << " | " << ty->getIntegerBitWidth() << "\n";
            res = ELLVM->builder->CreateIntCast(v, ty, true, "cast.int");

            if (vTy->getIntegerBitWidth() < ty->getIntegerBitWidth())
            {
                debug("======== SExt cast: castTo() ========");

                // ELLVM->builder->CreateSExt(v, ty);
            }
            else if (vTy->getIntegerBitWidth() > ty->getIntegerBitWidth())
            {
                debug("======== Trunc cast: castTo() ========");

                // ELLVM->builder->CreateTrunc(v, ty);
            }
        }
        else if (vTy->isFloatingPointTy() && ty->isFloatingPointTy())
        {
            debug("======== fp && fp: castTo() ========");
            res = ELLVM->builder->CreateFPCast(v, ty, "cast.fp");

            if (vTy->isFloatTy() && ty->isDoubleTy())
            {
                debug("======== FPExt cast: castTo() ========");

                // ELLVM->builder->CreateFPExt(v, ty);
            }
            else if (vTy->isDoubleTy() && ty->isFloatTy())
            {
                debug("======== FPTrunc cast: castTo() ========");

                // ELLVM->builder->CreateFPTrunc(v, ty);
            }
        }
        else if (vTy->isPointerTy() && ty->isPointerTy())
        {
            debug("======== ptr && ptr: castTo() ========");

            res = ELLVM->builder->CreateBitCast(v, ty, "cast.bitcast");
        }
        else if (vTy->isIntegerTy() && ty->isFloatingPointTy())
        {
            debug("======== int && fp: castTo() ========");

            res = ELLVM->builder->CreateSIToFP(v, ty, "cast.sitofp");
        }
        else if (vTy->isFloatingPointTy() && ty->isIntegerTy())
        {
            debug("======== fp && int: castTo() ========");

            res = ELLVM->builder->CreateFPToSI(v, ty, "cast.fptosi");
        }
        else if (vTy->isPointerTy() && ty->isIntegerTy())
        {
            debug("======== ptr && int: castTo() ========");

            res = ELLVM->builder->CreatePtrToInt(v, ty, "cast.ptrtoint");
        }
        else if (vTy->isIntegerTy() && ty->isPointerTy())
        {
            debug("======== int && ptr: castTo() ========");

            res = ELLVM->builder->CreateIntToPtr(v, ty, "cast.inttoptr");
        }
        else if (vTy->isStructTy() && ty->isStructTy())
        {
            debug("======== struct && struct: castTo() ========");

            res = v;
        }

        if (vTy == ty)
        {
            debug("======== ty == ty: castTo() ========");
            res = v;
        }

        if (!res)
        {
            ELLVM->errLog("No viable conversion from '" + tyToStr(vTy) + "' to '" + tyToStr(ty) + "'", pos, help);
            exit(EXIT_FAILURE);
        }

        debug("======== END: castTo() ========");

        return res;
    }

    std::string tyToStr(llvm::Type *Ty)
    {
        debug("======= START: tyToStr() =======");

        if (!Ty)
        {
            debug("======= END(2): tyToStr() =======");
            return "<unknown-type>";
        }

        std::string begin;

        while (Ty->isPointerTy() || Ty->isArrayTy())
        {
            if (Ty->isPointerTy())
            {
                Ty = Ty->getNonOpaquePointerElementType();
                begin += "*";
            }
            else if (Ty->isArrayTy())
            {
                auto arr = bsc::getDerivedFromBase<llvm::Type, llvm::ArrayType>(Ty);
                Ty = arr->getArrayElementType();
                begin += "[" + std::to_string(arr->getArrayNumElements()) + "]";
            }
        }

        if (reverseTypeMap.count(Ty) != 0)
        {
            debug("======= END(3): tyToStr() =======");
            return begin + typeToStr(reverseTypeMap.at(Ty));
        }

        std::string type_str;

        debug("======= SECTION 1: tyToStr() =======");
        llvm::raw_string_ostream rso(type_str);
        Ty->print(rso, false, true);
        type_str = rso.str();

        debug("======= END(1): tyToStr() =======");

        return begin + type_str;
    }

    llvm::Type *getTyFromName(std::string Name, NodePos ExceptionPos = NodePos())
    {
        if (Name.empty())
            return ELLVM->builder->getVoidTy();

        llvm::Type *ret = typeMap[Name];

        if (!ret)
        {
            // Did you mean ??
            std::string closest;
            auto it = typeMap.lower_bound(Name);

            // Try to find the type
            // in lowercase
            for (const auto &[key, val] : typeMap)
            {
                if (bsc::toLower(key) == bsc::toLower(Name))
                {
                    closest = key;
                    break;
                }
            }

            if (closest.empty() && (it != typeMap.end()))
                closest = it->first;

            ELLVM->errLog("Undeclared type usage: '" + Name + "'", ExceptionPos, (closest.empty() || closest == Name ? std::nullopt : std::optional<std::string>("Did you mean: '" + closest + "' ?")));
            exit(EXIT_FAILURE);
        }

        return ret;
    }

    llvm::Type *getTyFromEType(ast::EType *ty)
    {
        if (!ty)
        {
            ELLVM->errLog("Invalid type", ty->position);
            exit(EXIT_FAILURE);
        }

        switch (ty->tag)
        {
        case ast::EType::ETypeTag::BASE_TYPE:
            return getTyFromName(bsc::getDerivedFromBase<ast::EType, ast::BaseType>(ty)->id, ty->position);
        case ast::EType::ETypeTag::POINTER_TO:
        {
            const auto t = getTyFromEType(bsc::getDerivedFromBase<ast::EType, ast::PointerTo>(ty)->pointed);
            if (t->isVoidTy())
            {
                ELLVM->errLog("Pointers cannot be of 'void' type", ty->position, "`*i8` should be used instead if the size of the elements is unknown");
                exit(EXIT_FAILURE);
            }
            return t->getPointerTo();
        }
        case ast::EType::ETypeTag::ARRAY_OF:
        {
            const auto t = getTyFromEType(bsc::getDerivedFromBase<ast::EType, ast::ArrayOf>(ty)->elemType);

            if (t->isVoidTy())
            {
                ELLVM->errLog("Arrays cannot contain elements of 'void' type", bsc::getDerivedFromBase<ast::EType, ast::ArrayOf>(ty)->elemType->position, "`i8` should be used instead if the size of the elements is unknown");
                exit(EXIT_FAILURE);
            }

            if (bsc::getDerivedFromBase<ast::EType, ast::ArrayOf>(ty)->size >= 1)
            {
                if (bsc::getDerivedFromBase<ast::EType, ast::ArrayOf>(ty)->size == 1)
                {
                    ELLVM->warnLog("Useless array of only one element", ty->position, "Using a plain `" + tyToStr(t) + "` is recommended");
                }

                return llvm::ArrayType::get(
                    t, bsc::getDerivedFromBase<ast::EType, ast::ArrayOf>(ty)->size);
            }

            else
                return (t->getPointerTo());
        }
        case ast::EType::ETypeTag::TUPLE_TYPE:
        {
            std::vector<llvm::Type *> tys;
            for (ast::EType *t : bsc::getDerivedFromBase<ast::EType, ast::TupleTy>(ty)->elements)
            {
                tys.push_back(getTyFromEType(t));
            }
            return llvm::StructType::create(tys, "tuple(" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(tys, tyToStr), ", ") + ")");
        }
        case ast::EType::ETypeTag::GENERIC_TYPE:
        {
            auto t = bsc::getDerivedFromBase<ast::EType, ast::GenericTy>(ty);
            auto _tmp = GG->getGeneric(GenericKey(t->base->id, GenericKeyType::STRUCT_KEY), t->position);

            if (GG->isInvalidGeneric(_tmp))
            {
                ELLVM->errLog("No generic type named: '" + t->base->id + "'", t->position);
                exit(EXIT_FAILURE);
            }

            ast::StructDeclStmt *str = bsc::getDerivedFromBase<ast::Stmt, ast::StructDeclStmt>(_tmp->second.getGenericNode());

            if (t->parameters.size() < str->generic_params.size())
            {
                ELLVM->errLog("Expected " + std::to_string(str->generic_params.size()) + " type parameters for generic type, but only " + std::to_string(t->parameters.size()) + " " + (t->parameters.size() > 1 ? "were" : "was") + " given", t->position);
                exit(EXIT_FAILURE);
            }
            else if (t->parameters.size() > str->generic_params.size())
            {
                ELLVM->warnLog("Expected " + std::to_string(str->generic_params.size()) + " type parameters for generic type, but " + std::to_string(t->parameters.size()) + " were given (ignoring the rest)", t->position);
            }

            std::vector<llvm::Type *> tys = bsc::transformTo<ast::EType *, llvm::Type *>(t->parameters, getTyFromEType);
            str->codegen(ast::CodegenContext().setGeneric(tys));
            std::string generic_text = t->base->id + "<" + bsc::join(bsc::transformTo<llvm::Type *, std::string>(tys, tyToStr), ", ") + ">";

            if (typeMap.find(generic_text) == typeMap.end())
            {
                ELLVM->errLog("Failed to generate concrete type from generic type", t->position);
                exit(EXIT_FAILURE);
            }

            return typeMap[generic_text];
        }
        case ast::EType::ETypeTag::UNKNOWN_TYPE:
        default:
            ELLVM->errLog("Invalid type", ty->position);
            exit(EXIT_FAILURE);
        }
    }

    ast::EType *getETypeFromTy(llvm::Type *ty)
    {
        auto it = std::find_if(typeMap.begin(), typeMap.end(), [&](auto v)
                               { return v.second == ty; });

        if (it == typeMap.end())
        {
            if (reverseTypeMap.count(ty) != 0)
            {
                debug("[getETypeFromTy] Found in reverseTypeMap.count(ty) != 0");
                return reverseTypeMap.at(ty);
            }

            debug("[getETypeFromTy] Getting from LLVM");

            std::string _out;
            llvm::raw_string_ostream fd(_out);
            ty->print(fd, false, true);
            return new ast::BaseType(fd.str());
        }

        debug("[getETypeFromTy] Returning from typeMap");
        return new ast::BaseType(it->first);
    }

    std::string typeToStr_ETypeWithoutGeneric(ast::EType *g)
    {
        if (g->tag == ast::EType::GENERIC_TYPE)
        {
            return bsc::getDerivedFromBase<ast::EType, ast::GenericTy>(g)->base->id;
        }
        return typeToStr(g);
    }
}