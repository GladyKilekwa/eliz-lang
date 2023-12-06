#pragma once
#ifndef ElizLLVM_h
#define ElizLLVM_h

#include "ast.h"
#include <variant>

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
        {"DOUBLE_EQ", "__eq__"},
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
    static std::map<llvm::Type *, EType *> reverseTypeMap;
    std::map<llvm::Type *, std::map<std::string, uint64_t>> structsFields;
    std::map<llvm::Type *, std::map<std::string, llvm::Function *>> structsMethods;

    class ElizLLVM
    {
    public:
        llvm::LLVMContext *ctx;
        llvm::Module *module;
        llvm::IRBuilder<> *builder;
        llvm::Function *currFn = nullptr;
        Scope *currScope = nullptr;
        llvm::Target *target;
        std::string fileName;
        std::string outputFile;
        std::string targetTriple;
        llvm::TargetMachine *targetMachine;

        typedef enum OutputFileType
        {
            OBJECT_CODE,
            ASM_FILE,
            LLVM_IR,
            EXECUTABLE_FILE
        } OutputFileType;

        ElizLLVM(std::string fileName)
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

        void produceIR(program *prog, std::string file)
        {
            saveModuleToFile(file);
        }

        /**
         * Produce an output using an Eliz program AST
         *
         * @param prog
         * @param outputFilename
         * @param outputFileType
         * @param links
         * @return int
         */
        int produceOutput(program *prog, std::string outputFilename, OutputFileType outputFileType = OutputFileType::OBJECT_CODE, std::vector<std::string> links = {})
        {
            DEBUG << "Start: ELLVM::produceOutput()\n";
            compile(prog);
            llvm::verifyModule(*module);

            std::string stroutll;
            llvm::raw_string_ostream logll{stroutll};
            module->print(logll, nullptr);
            DEBUG << logll.str();

            llvm::CodeGenFileType FileType = llvm::CodeGenFileType::CGFT_Null;
            std::string Filename = outputFilename;
            if (Filename.empty())
                Filename = wstr_to_str(FS::path(fileName).stem());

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
                if (FS::path(Filename).has_parent_path())
                {
                    if (!FS::is_directory(FS::path(Filename).parent_path()))
                    {
                        FS::create_directory(FS::path(Filename).parent_path());
                    }
                }
            }
            catch (FS::filesystem_error &e)
            {
                errLog(e.what(), node_pos());
            }

            llvm::raw_fd_ostream dest(Filename, EC, llvm::sys::fs::OF_None);

            if (EC)
            {
                errLog("Could not open file: " + EC.message(), node_pos({0, 0, this->fileName}));
                return (EXIT_FAILURE);
            }

            llvm::legacy::PassManager pass;

            if (targetMachine->addPassesToEmitFile(pass, dest, nullptr, FileType))
            {
                errLog("The target machine can't emit a file of this type", node_pos({0, 0, this->fileName}));
                return (EXIT_FAILURE);
            }

            pass.run(*module);
            dest.flush();

            if (!module->getFunction("main"))
            {
                eliz::Exception(eliz::COMPILATION_ERROR, 1, "The main function of the program was not found", fileName).log();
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
                        if (!FS::is_regular_file(l))
                        {
                            errLog("Not found library '" + l + "'", node_pos({0, 0, this->fileName}));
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

                system(("gcc -no-pie -lm -o " + wstr_to_str(FS::path(Filename).stem().c_str()) + " " + Filename + " " + eliz_io_obj + " " + linkStr).c_str());
                FS::remove(Filename);
                Filename = wstr_to_str(FS::path(Filename).stem());
            }

            outputFile = Filename;
            DEBUG << "Output file created: '" << Filename << "'\n";
            return 0;
        }

        llvm::AllocaInst *createEntryBBAlloca(llvm::Function *fn, const std::string &varName, llvm::Type *ty)
        {
            llvm::IRBuilder<> TmpB(&fn->getEntryBlock(), fn->getEntryBlock().begin());
            return TmpB.CreateAlloca(ty, nullptr, varName);
        }

        llvm::Function *createFn(
            std::string fnName,
            llvm::FunctionType *fnType,
            node_pos position = node_pos())
        {
            llvm::Function *fn = nullptr;
            fn = module->getFunction(fnName);

            if (fn != nullptr)
                warnLog("Function '" + fnName + "' has already been defined in this module", position);

            else
                fn = createFnProto(fnName, fnType);

            if (!fn)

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

        void createFnBlock(llvm::Function *fn)
        {
            llvm::BasicBlock *entry = createBB("entry", fn);
            builder->SetInsertPoint(entry);
        }

        llvm::BasicBlock *createBB(std::string name, llvm::Function *fn = nullptr)
        {
            return llvm::BasicBlock::Create(*ctx, name, fn);
        }

        /**
         * Setup external functions
         * like printf, exit, etc. (libc)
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
        }

        llvm::Function *createMethod(llvm::Type *ty, llvm::Function *fn, std::string name)
        {
            eliz::structsMethods[ty][name] = fn;
            return fn;
        }

        /**
         * @brief Produce the IR of each node inside the program AST
         *
         * @param ast
         */
        void compile(program *ast)
        {
            ast->codegen(CodegenConfig());
        }

        void errLog(std::string message, node_pos pos, std::optional<std::string> help = std::nullopt)
        {
            Exception(COMPILATION_ERROR, 0, message, pos.file, pos.line, pos.start, pos.end, help).log();
        }

        void warnLog(std::string message, node_pos pos, std::optional<std::string> help = std::nullopt)
        {
            Exception(COMPILATION_ERROR, 1, message, pos.file, pos.line, pos.start, pos.end, help).log();
        }

        void notImplErr(std::string feature)
        {
            warnLog(feature + " has not been implemented yet", node_pos({0, 0, this->fileName}));
        }

        void panicAbort(std::string Message, node_pos Position)
        {
            this->builder->CreateCall(this->module->getOrInsertFunction("printf", llvm::FunctionType::get(
                                                                                      this->builder->getInt32Ty(),
                                                                                      this->builder->getInt8Ty()->getPointerTo(),
                                                                                      true)),
                                      {this->builder->CreateGlobalStringPtr("[ELIZ] PANIC! The program panicked at " + (Position.file + ":" + std::to_string(Position.line) + ":" + std::to_string(Position.start)) + "\n  " + Message + "\n", "__panic.error.msg")});
            this->builder->CreateCall(this->module->getOrInsertFunction("exit", llvm::FunctionType::get(
                                                                                    this->builder->getVoidTy(),
                                                                                    this->builder->getInt32Ty(),
                                                                                    false)),
                                      {this->builder->getInt32(1)});
        }

    private:
        void saveModuleToFile(const std::string &fileName)
        {
            std::error_code errorCode;
            llvm::raw_fd_ostream outLL(fileName, errorCode);
            outLL << ("; This was an Eliz program (powered by LLVM)\n");
            module->print(outLL, nullptr);
        }
        void moduleInit()
        {
            ctx = new llvm::LLVMContext();
            module = new llvm::Module(fileName, *ctx);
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

            targetTriple = llvm::sys::getDefaultTargetTriple();
            module->setTargetTriple(targetTriple);
            std::string Error;
            auto Target = llvm::TargetRegistry::lookupTarget(targetTriple, Error);

            // Print an error and exit if we couldn't find the requested target.
            // This generally occurs if we've forgotten to initialise the
            // TargetRegistry or we have a bogus target triple.
            if (!Target)
            {
                errLog(Error, node_pos());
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

    ElizLLVM *ELLVM = nullptr;
    class Variable
    {
    protected:
        llvm::Value *pointer;
        std::string name;
        node_pos pos;

        bool is_const = false;
        bool is_global = false;
        uint64_t uses = 0;

    public:
        Variable(llvm::Value *Pointer, std::string Name, bool IsGlobal = false, llvm::Value *DefaultValue = nullptr, bool IsConst = false, node_pos Position = node_pos())
            : pointer(Pointer), name(Name), is_const(IsConst), is_global(IsGlobal), pos(Position)
        {
            eliz::debug("START: eliz::Variable CTOR");
            if (DefaultValue != nullptr && Pointer != nullptr)
            {
                if (is_global)
                {
                    static_cast<llvm::GlobalVariable *>(Pointer)->setInitializer(
                        static_cast<llvm::Constant *>(DefaultValue) != nullptr ? static_cast<llvm::Constant *>(DefaultValue) : llvm::Constant::getNullValue(pointer->getType()->getNonOpaquePointerElementType()));
                }
                else
                    ELLVM->builder->CreateStore(DefaultValue, pointer);
            }
            eliz::debug("END: eliz::Variable CTOR");
        }

        Variable() = default;
        ~Variable() = default;

        bool isConst()
        {
            return this->is_const;
        }

        std::string getName()
        {
            return this->name;
        }

        llvm::Value *getValue()
        {
            this->uses++;
            return ELLVM->builder->CreateLoad(this->pointer->getType()->getNonOpaquePointerElementType(), this->pointer, "var.load");
        }

        llvm::Value *getPointer()
        {
            this->uses++;
            return this->pointer;
        }

        llvm::Type *getType()
        {
            return this->pointer->getType()->getNonOpaquePointerElementType();
        }

        uint64_t getUses()
        {
            return this->uses;
        }

        void setName(std::string newName)
        {
            this->name = newName;
        }

        void setValue(llvm::Value *newValue)
        {
            if (is_const)
            {
                ELLVM->errLog("Cannot change the value of an immutable variable", this->getPos());
                return;
            }
            ELLVM->builder->CreateStore(newValue, this->pointer);
        }

        void setPointer(llvm::Value *newPointer)
        {
            this->pointer = newPointer;
        }

        node_pos getPos()
        {
            return this->pos;
        }

        void setPos(node_pos position)
        {
            this->pos = position;
        }
    };

    class Scope
    {
    protected:
        Scope *mParent = nullptr;
        std::vector<Scope *> mChildren;
        std::map<std::string, Variable *> mVars;

    public:
        Scope(Scope *ParentScope = nullptr) : mParent(ParentScope) {}

        void addVar(Variable *Var)
        {
            if (Var != nullptr)
                this->mVars[Var->getName()] = Var;
        }

        void addVar(std::string VarName, Variable *Var)
        {
            if (Var != nullptr)
                this->mVars[VarName] = Var;
        }

        void freeVars()
        {
            for (auto it = this->mVars.begin(); it != this->mVars.end(); it++)
            {
                if (it->second->getType()->isStructTy() && (structsMethods.find(it->second->getType()) != structsMethods.end()))
                {
                    auto stm = structsMethods.at(it->second->getType());
                    if (stm.find(OVERLOADED_OP["DESTROY"]) != stm.end())
                    {
                        auto fn = stm.at(OVERLOADED_OP["DESTROY"]);
                        ELLVM->builder->CreateCall(fn, {fn->getArg(0)->hasAttribute(llvm::Attribute::ByRef) ? it->second->getPointer() : it->second->getValue()});
                    }
                }

                if (it->second->getUses() == 0 && it->first.front() != '_')
                    ELLVM->warnLog("'" + it->first + "' has never been used in this scope", it->second->getPos(), "Prefix it with an underscore if it is on purpose: '_"+it->first+"'");
            }

            this->mVars.clear();
        }

        Variable *findLocalVar(std::string VarName)
        {
            return this->mVars.find(VarName) == this->mVars.end() ? nullptr : this->mVars.at(VarName);
        }

        bool hasLocalVariable(std::string VarName)
        {
            return this->mVars.find(VarName) != this->mVars.end();
        }

        bool hasVar(std::string VarName)
        {
            return findVar(VarName) != nullptr;
        }

        Variable *findVar(std::string VarName)
        {
            if (hasLocalVariable(VarName))
                return findLocalVar(VarName);

            if (hasParent())
                return this->mParent->findVar(VarName);

            return nullptr;
        }

        auto getVars() -> std::map<std::string, eliz::Variable *>
        {
            return this->mVars;
        }

        void setParent(Scope *Parent)
        {
            this->mParent = Parent;
        }

        Scope *getParent()
        {
            return this->mParent;
        }

        bool hasParent()
        {
            return this->mParent != nullptr;
        }

        void addChildScope(Scope *Child)
        {
            this->mChildren.push_back(Child);
        }

        Scope *getLastChildScope()
        {
            return this->mChildren.back();
        }
    };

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

        const bool operator==(const GenericKey &RHS) const {
            return this->mStr == RHS.mStr && this->mType == RHS.mType;
        }

        const bool operator<(const GenericKey &RHS) const {
            return mStr < RHS.mStr;
        }
    };

    class GenericObject {
    private:
        std::vector<std::string> mArgs;
        stmt *mNode;

    public:
        GenericObject(std::vector<std::string> args = {}, stmt *node = nullptr)
        : mArgs(args), mNode(node) {}

        auto getGenericArgs() -> std::vector<std::string> {
            return mArgs;
        }

        auto getGenericNode() -> stmt* {
            return mNode;
        }

        const bool operator==(const GenericObject &RHS) const {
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
        bool addGeneric(GenericKey key, std::vector<std::string> args, stmt *generic)
        {
            eliz::debug("[BEGIN] bool GenericGenerator::addGeneric");
            if (generic_table.find(key) != generic_table.end())
                return true;

            eliz::debug("[SECTION 1] bool GenericGenerator::addGeneric");
            
            generic_table[key] = GenericObject {args, generic};

            eliz::debug("[END] bool GenericGenerator::addGeneric");
            
            return false;
        }

        auto getGeneric(GenericKey key, node_pos pos = node_pos())
        {
            eliz::debug("[BEGIN] auto GenericGenerator::getGeneric");

            auto it = generic_table.find(key);

            // if (it == generic_table.end())
            // {
            //     ELLVM->errLog("No generic found: '" + key.getStr() + "'", pos);
            //     exit(EXIT_FAILURE);
            // }
            eliz::debug("[END] auto GenericGenerator::getGeneric");

            return it;
        }

        bool isInvalidGeneric(std::map<eliz::GenericKey, eliz::GenericObject>::iterator it) {
            return it == generic_table.end();
        }
    };

    GenericGenerator *GG = new GenericGenerator();
}

#endif