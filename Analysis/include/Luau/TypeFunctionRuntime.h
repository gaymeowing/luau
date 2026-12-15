// This file is part of the Luau programming language and is licensed under MIT License; see LICENSE.txt for details
#pragma once

#include "Luau/Common.h"
#include "Luau/DenseHash.h"
#include "Luau/HashUtil.h"
#include "Luau/Scope.h"
#include "Luau/TypeFunctionError.h"
#include "Luau/TypeFunctionRuntimeBuilder.h"
#include "Luau/Type.h"
#include "Luau/Variant.h"

#include <optional>
#include <string>
#include <map>
#include <memory>
#include <vector>

using lua_State = struct lua_State;

namespace Luau
{

struct InternalErrorReporter;
struct TypeArena;
struct TypeFunctionContext;
struct TypeCheckLimits;
struct TypeFunctionRuntimeBuilderState;

struct LuauTempThreadPopper
{
    explicit LuauTempThreadPopper(lua_State* L);
    ~LuauTempThreadPopper();

    lua_State* L = nullptr;
};

using StateRef = std::unique_ptr<lua_State, void (*)(lua_State*)>;

void* typeFunctionAlloc(void* ud, void* ptr, size_t osize, size_t nsize);
void* typeFunctionAllocWithLimit(void* ud, void* ptr, size_t osize, size_t nsize);

struct TypeFunctionPrimitiveType
{
    enum Type
    {
        NilType,
        Boolean,
        Number,
        String,
        Thread,
        Buffer,
    };

    Type type;

    TypeFunctionPrimitiveType(Type type)
        : type(type)
    {
    }
};

struct TypeFunctionBooleanSingleton
{
    bool value = false;
};

struct TypeFunctionStringSingleton
{
    std::string value;
};

using TypeFunctionSingletonVariant = Variant<TypeFunctionBooleanSingleton, TypeFunctionStringSingleton>;

struct TypeFunctionSingletonType
{
    TypeFunctionSingletonVariant variant;

    explicit TypeFunctionSingletonType(TypeFunctionSingletonVariant variant)
        : variant(std::move(variant))
    {
    }
};

template<typename T>
const T* get(const TypeFunctionSingletonType* tv)
{
    LUAU_ASSERT(tv);

    return tv ? get_if<T>(&tv->variant) : nullptr;
}

template<typename T>
T* getMutable(const TypeFunctionSingletonType* tv)
{
    LUAU_ASSERT(tv);

    return tv ? get_if<T>(&const_cast<TypeFunctionSingletonType*>(tv)->variant) : nullptr;
}

struct TypeFunctionUnionType
{
    std::vector<TypeFunctionTypeId> components;
};

struct TypeFunctionIntersectionType
{
    std::vector<TypeFunctionTypeId> components;
};

struct TypeFunctionAnyType
{
};

struct TypeFunctionUnknownType
{
};

struct TypeFunctionNeverType
{
};

struct TypeFunctionNegationType
{
    TypeFunctionTypeId type;
};

struct TypeFunctionTypePack
{
    std::vector<TypeFunctionTypeId> head;
    std::optional<TypeFunctionTypePackId> tail;
};

struct TypeFunctionVariadicTypePack
{
    TypeFunctionTypeId type;
};

struct TypeFunctionGenericTypePack
{
    bool isNamed = false;

    std::string name;
};

using TypeFunctionTypePackVariant = Variant<TypeFunctionTypePack, TypeFunctionVariadicTypePack, TypeFunctionGenericTypePack>;

struct TypeFunctionTypePackVar
{
    TypeFunctionTypePackVariant type;

    TypeFunctionTypePackVar(TypeFunctionTypePackVariant type)
        : type(std::move(type))
    {
    }

    bool operator==(const TypeFunctionTypePackVar& rhs) const;
};

struct TypeFunctionFunctionType
{
    std::vector<TypeFunctionTypeId> generics;
    std::vector<TypeFunctionTypePackId> genericPacks;

    TypeFunctionTypePackId argTypes;
    TypeFunctionTypePackId retTypes;

    // Parallel to argTypes.head; nullopt entries mean the parameter has no name.
    std::vector<std::optional<std::string>> argNames;
};

template<typename T>
const T* get(TypeFunctionTypePackId tv)
{
    LUAU_ASSERT(tv);

    return tv ? get_if<T>(&tv->type) : nullptr;
}

template<typename T>
T* getMutable(TypeFunctionTypePackId tv)
{
    LUAU_ASSERT(tv);

    return tv ? get_if<T>(&const_cast<TypeFunctionTypePackVar*>(tv)->type) : nullptr;
}

struct TypeFunctionTableIndexer
{
    TypeFunctionTableIndexer(TypeFunctionTypeId keyType, TypeFunctionTypeId valueType, bool isReadOnly = false)
        : keyType(keyType)
        , valueType(valueType)
        , isReadOnly(isReadOnly)
    {
    }

    TypeFunctionTypeId keyType;
    TypeFunctionTypeId valueType;
    bool isReadOnly = false;
};

struct TypeFunctionProperty
{
    static TypeFunctionProperty readonly(TypeFunctionTypeId ty);
    static TypeFunctionProperty writeonly(TypeFunctionTypeId ty);
    static TypeFunctionProperty rw(TypeFunctionTypeId ty);                             // Shared read-write type.
    static TypeFunctionProperty rw(TypeFunctionTypeId read, TypeFunctionTypeId write); // Separate read-write type.

    bool isShared() const;
    bool isReadOnly() const;
    bool isWriteOnly() const;

    std::optional<TypeFunctionTypeId> readTy;
    std::optional<TypeFunctionTypeId> writeTy;
};

struct TypeFunctionTableType
{
    using Name = std::string;
    using Props = std::map<Name, TypeFunctionProperty>;

    Props props;

    std::optional<TypeFunctionTableIndexer> indexer;

    // Should always be a TypeFunctionTableType
    std::optional<TypeFunctionTypeId> metatable;
};

struct TypeFunctionExternType
{
    using Name = std::string;
    using Props = std::map<Name, TypeFunctionProperty>;

    Props props;

    std::optional<TypeFunctionTableIndexer> indexer;

    std::optional<TypeFunctionTypeId> metatable; // metaclass?

    std::optional<TypeFunctionTypeId> readParent;
    std::optional<TypeFunctionTypeId> writeParent;

    TypeId externTy;
};

struct TypeFunctionGenericType
{
    bool isNamed = false;
    bool isPack = false;

    std::string name;
};

using TypeFunctionTypeVariant = Luau::Variant<
    TypeFunctionPrimitiveType,
    TypeFunctionAnyType,
    TypeFunctionUnknownType,
    TypeFunctionNeverType,
    TypeFunctionSingletonType,
    TypeFunctionUnionType,
    TypeFunctionIntersectionType,
    TypeFunctionNegationType,
    TypeFunctionFunctionType,
    TypeFunctionTableType,
    TypeFunctionExternType,
    TypeFunctionGenericType>;

struct TypeFunctionType
{
    TypeFunctionTypeVariant type;
    bool frozen = false;

    explicit TypeFunctionType(TypeFunctionTypeVariant type)
        : type(std::move(type))
    {
    }

    bool operator==(const TypeFunctionType& rhs) const;
};

template<typename T>
const T* get(TypeFunctionTypeId tv)
{
    LUAU_ASSERT(tv);

    return tv ? Luau::get_if<T>(&tv->type) : nullptr;
}

template<typename T>
T* getMutable(TypeFunctionTypeId tv)
{
    LUAU_ASSERT(tv);

    return tv ? Luau::get_if<T>(&const_cast<TypeFunctionType*>(tv)->type) : nullptr;
}

// The types of a view copied once they or a type they refer to are mutated, which are the only types of the view private to the call
// The rest of the view's types are shared with the solver, so mutating an argument only copies the types that change
struct ViewCopies
{
    struct Parent
    {
        TypeId ty = nullptr;
        // Index + 1 of the next parent of the same type, or 0
        uint32_t next = 0;
    };

    // Where each shared type of the view is referred to from, as an index + 1 into parents
    DenseHashMap<TypeId, uint32_t> firstParents;
    std::vector<Parent> parents;

    // The version of each type the call can mutate: copied types map to their copies, and private types map to themselves
    DenseHashMap<TypeId, TypeId> privateVersions;

    // The copy setters are storing types into, so shared types stored in it are recorded as its children
    TypeId storingInto = nullptr;
};

// A view is one independent copy of a type graph as type functions see it, without the types being copied
struct TypeView
{
    bool frozen = false;
    // Types made by the type function, which are mutated in place
    bool created = false;
    // The type the view was made for, which is where its types are found from when they're first mutated
    TypeId root = nullptr;
    // Copies made by types.copy are views of their own, which share the handles of types that can't be mutated with the view copied from
    std::optional<uint32_t> copiedFrom;
    std::unique_ptr<ViewCopies> copies;
};

struct TypeHandle
{
    TypeId ty = nullptr;
    uint32_t view = 0;
    // Index of this handle's userdata in the weak userdata table
    uint32_t slot = 0;
};

using TypeHandleKey = std::pair<TypeId, uint32_t>;
using TypeHandleKeyHash = PairHash<TypeId, uint32_t, DenseHashPointer>;

// State that only lasts for one type function call, as calls can be nested through type alias calls
struct TypeFunctionCall
{
    NotNull<TypeFunctionContext> ctx;
    uint32_t createdView = 0;

    // Types from other views stored in created types are stored as a bound type to them, so they keep their view
    DenseHashMap<TypeHandleKey, TypeId, TypeHandleKeyHash> proxies;
    DenseHashMap<TypeId, TypeHandleKey> proxyTargets;

    DenseHashMap<std::string, TypeId> generics;
    DenseHashMap<std::string, TypePackId> genericPacks;

    // Generic packs are types in type functions, so each one is seen through a generic type standing in for it
    DenseHashMap<TypePackId, TypeId> packPlaceholders;
    DenseHashMap<TypeId, TypePackId> placeholderPacks;

    // Set once generics are created or reached, as returned types then have their generics rebound by name like deserializing did
    bool touchedGenerics = false;

    // Views with copies, which are freed when the call ends
    std::vector<uint32_t> copiedViews;

    explicit TypeFunctionCall(NotNull<TypeFunctionContext> ctx)
        : ctx(ctx)
    {
    }

    ~TypeFunctionCall();
};

struct TypeIdVectorHash
{
    size_t operator()(const std::vector<TypeId>& types) const;
};

struct TypeHandleState
{
    BuiltinTypes* builtins = nullptr;

    std::vector<TypeView> views;

    // Userdatas live in a weak table indexed by slot, so a handle dies with its userdata
    DenseHashMap<TypeHandleKey, uint32_t, TypeHandleKeyHash> handleSlots;
    std::vector<uint32_t> freeSlots;
    uint32_t slotCount = 0;
    int userdataTableRef = 0;

    // Types that equal types share, which live in the arena of the first call
    TypeArena* cacheArena = nullptr;
    DenseHashMap<std::string, TypeId> stringSingletons;
    DenseHashMap<std::vector<TypeId>, TypeId, TypeIdVectorHash> optionals;

    // Registry references to the strings of type tags and fields, which are pushed often, so they're only interned once
    std::vector<int> tagStrings;
    std::vector<int> fieldStrings;
    DenseHashMap<TypeId, int> singletonStrings;

    // Type aliases known to not be blocked, which don't have to be checked again before each call
    DenseHashSet<TypeId> readyAliases;

    // Frozen views of type aliases, which are shared by every environment the alias is in
    DenseHashMap<TypeId, uint32_t> aliasViews;

    // Reused by the walks over created types
    DenseHashMap<TypeId, TypeId> walkSeen;
    std::vector<TypeHandleKey> walkStack;

    TypeFunctionCall* call = nullptr;
};

struct TypeFunctionRuntime
{
    TypeFunctionRuntime(NotNull<BuiltinTypes> builtinTypes, NotNull<InternalErrorReporter> ice, NotNull<TypeCheckLimits> limits);
    ~TypeFunctionRuntime();

    // Return value is an error message string if registration failed.
    std::optional<std::string> registerFunction_DEPRECATED(AstStatTypeFunction* function);

    // Return value is a structured error if registration failed.
    std::optional<TypeFunctionError> registerFunction(AstStatTypeFunction* function);

    // For user-defined type functions, we store all generated types and packs for the duration of the typecheck
    TypedAllocator<TypeFunctionType> typeArena;
    TypedAllocator<TypeFunctionTypePackVar> typePackArena;

    NotNull<BuiltinTypes> builtinTypes;
    NotNull<InternalErrorReporter> ice;
    NotNull<TypeCheckLimits> limits;

    // Declared before the state, as closing the state runs the destructors of type userdatas
    TypeHandleState handleState;

    StateRef state;

    // Set of functions which have their environment table initialized
    DenseHashSet<AstStatTypeFunction*> initialized;

    // Evaluation of type functions should only be performed in the absence of parse errors in the source module
    bool allowEvaluation = true;

    // Root scope in which the type function operates in, set up by ConstraintGenerator
    ScopePtr rootScope;

    // Output created by 'print' function
    std::vector<std::string> messages;

    // Type builder, valid for the duration of a single evaluation
    TypeFunctionRuntimeBuilderState* runtimeBuilder = nullptr;

    std::unique_ptr<size_t> heapSize = nullptr;

private:
    void prepareState();
};

std::optional<std::string> checkResultForError_DEPRECATED(lua_State* L, const char* typeFunctionName, int luaResult);
std::optional<TypeFunctionError> checkResultForError(lua_State* L, const char* typeFunctionName, int luaResult);

TypeFunctionRuntime* getTypeFunctionRuntime(lua_State* L);

TypeFunctionType* allocateTypeFunctionType(lua_State* L, TypeFunctionTypeVariant type);
TypeFunctionTypePackVar* allocateTypeFunctionTypePack(lua_State* L, TypeFunctionTypePackVariant type);

void pushType(lua_State* L, TypeFunctionTypeId type);
void pushTypePack(lua_State* L, TypeFunctionTypePackId tp);

void allocTypeUserData(lua_State* L, TypeFunctionTypeVariant type, bool frozen = false);

bool isTypeUserData(lua_State* L, int idx);
TypeFunctionTypeId getTypeUserData(lua_State* L, int idx);
std::optional<TypeFunctionTypeId> optionalTypeUserData(lua_State* L, int idx);

void registerTypesLibrary(lua_State* L);
void registerTypeUserData(lua_State* L);

void setTypeFunctionEnvironment(lua_State* L);

void beginTypeFunctionCall(lua_State* L, TypeFunctionCall& call);

// Pushes a type function argument, which is private to the argument
void pushArgumentType(lua_State* L, TypeId ty);
// Pushes the frozen type of a type alias, or returns why type functions can't use it
std::optional<TypeFunctionError> pushAliasType(lua_State* L, TypeId ty);
// Pushes the frozen result of calling a type alias, raising a Lua error if type functions can't use it
void pushAliasCallResult(lua_State* L, TypeId ty);

// Returns the type of a type userdata to pass to the solver
TypeId getTypeFromUserData(lua_State* L, int idx);
// Returns the type returned by a type function, without any of the bound types made for views
// Returns nullptr after pushing an error to the runtime builder if its generics can't be bound
TypeId finishTypeFunctionCall(lua_State* L, int idx);

// Returns whether serialization would've supported the type, for keeping the same errors as before
bool isSupportedByTypeFunctions(TypeId ty);
bool isSupportedByTypeFunctions(TypePackId tp);

void resetTypeFunctionState(lua_State* L);

} // namespace Luau
