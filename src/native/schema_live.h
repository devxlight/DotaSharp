#pragma once
#include "schema_reader.h"
#include <schemasystem/ischemasystem.h>

namespace schema_reader
{
static_assert(sizeof(SchemaMetaInfoHandle_t<CSchemaClassInfo>) == sizeof(Address));
static_assert(SCHEMA_BUILTIN_TYPE_INT32 == 7 && SCHEMA_BUILTIN_TYPE_UINT32 == 8);

// Keep SEH in leaf functions. A fault looking up a name must be distinct
// from a successful negative probe. Only call after Runtime checks targets.
inline Address Create(Address factory)
{
    __try
    {
        return reinterpret_cast<Address>(reinterpret_cast<CreateInterfaceFn>(factory)(
            SCHEMASYSTEM_INTERFACE_VERSION, nullptr));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

inline Address ServerScope(Address object)
{
    __try
    {
        auto system = reinterpret_cast<ISchemaSystem *>(object);
        if (!system->SchemaSystemIsReady()) return 0;
        return reinterpret_cast<Address>(system->FindTypeScopeForModule("server.dll", nullptr));
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

inline bool Find(Address scope, const char *name, Address &result)
{
    __try
    {
        auto api = reinterpret_cast<ISchemaSystemTypeScope *>(scope);
        result = reinterpret_cast<Address>(api->FindDeclaredClass(name).Get());
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool Size(Address type, int &size, unsigned char &alignment)
{
    __try
    {
        using GetSize = bool (*)(CSchemaType *, int &, unsigned char &);
        auto table = *reinterpret_cast<Address **>(type);
        return reinterpret_cast<GetSize>(table[3])(reinterpret_cast<CSchemaType *>(type), size, alignment);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

template<class Action>
const char *WithSchema(const gamedata::Result &data, Action action)
{
    if (!data.schemaError.empty()) return data.schemaError.c_str();
    auto module = GetModuleHandleW(L"schemasystem.dll");
    Module image;
    const Reader read = gamedata::ReadMemory;
    if (!module || !gamedata::Inspect(reinterpret_cast<Address>(module), read, image))
        return "schemasystem.dll unavailable";
    Runtime runtime(data.schema, image, read, {Create, ServerScope, Find, Size});
    auto factory = reinterpret_cast<Address>(GetProcAddress(module, "CreateInterface"));
    if (auto error = runtime.Open(factory)) return error;
    return action(runtime);
}
}
