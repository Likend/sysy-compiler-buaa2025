#pragma once

#include "ir/BasicBlock.hpp"
#include "ir/GlobalValue.hpp"
#include "ir/Type.hpp"
#include "ir/Value.hpp"
#include "ir/ValueSymbolTable.hpp"
#include "util/IntrusiveList.hpp"
#include "util/iterator_range.hpp"

namespace ir {
class Module;
class LLVMContext;

class Argument final : public Value, public ValueNode<Argument, Function> {
    std::size_t argNo;

    friend class Function;

   public:
    explicit Argument(Type* ty, unsigned argNo = 0, std::string name = "")
        : Value(ty), argNo(argNo) {
        setName(std::move(name));
    };

    unsigned getArgNo() const { return argNo; }
};

class Function : public GlobalObject,
                 public ValueNode<Function, Module>,
                 public IntrusiveList<BasicBlock> {
    friend BasicBlock;
    friend Value;

    ValueSymbolTable symbolTable;

   private:
    Function(FunctionType* ty, LinkageTypes linkage, std::string name = "",
             unsigned addrSpace = 0);

    IntrusiveList<Argument> argsLs;

   public:
    ~Function() override;
    Function(const Function&)       = delete;
    void operator=(const Function&) = delete;

    static Function* Create(FunctionType* ty, LinkageTypes linkage,
                            unsigned addrSpace, std::string name,
                            Module& module);
    static Function* Create(FunctionType* ty, LinkageTypes linkage,
                            std::string name, Module& module) {
        return Create(ty, linkage, 0, std::move(name), module);
    }

    FunctionType* getFunctionType() const {
        return static_cast<FunctionType*>(getValueType());
    }

    Type* getReturnType() const { return getFunctionType()->getReturnType(); }

    LLVMContext& getContext() const { return getType()->getContext(); }

    const BasicBlock& getEntryBlock() const { return front(); }
    BasicBlock&       getEntryBlock() { return front(); }

    const ValueSymbolTable& getValueSymbolTable() const { return symbolTable; }
    ValueSymbolTable&       getValueSymbolTable() { return symbolTable; }

    // Functions are definitions if they have a body.
    bool isDeclaration() const override { return empty(); }

    using arg_iterator       = decltype(argsLs)::iterator;
    using const_arg_iterator = decltype(argsLs)::const_iterator;
    using arg_range          = iterator_range<arg_iterator>;
    using const_arg_range    = iterator_range<const_arg_iterator>;

    // clang-format off
    arg_iterator       arg_begin()       { return argsLs.begin(); }
    const_arg_iterator arg_begin() const { return argsLs.begin(); }
    arg_iterator       arg_end()         { return argsLs.end(); }
    const_arg_iterator arg_end()   const { return argsLs.end(); }
    arg_range          args()            { return {arg_begin(), arg_end()}; }
    const_arg_range    args()      const { return {arg_begin(), arg_end()}; }
    // clang-format on

   private:
    void buildArguments();
};
}  // namespace ir
