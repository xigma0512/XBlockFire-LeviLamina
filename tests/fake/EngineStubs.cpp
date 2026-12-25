#include "EngineStubs.h"

#include "FakeApi.h"

#include "ll/api/io/Logger.h"

#include <cstdlib>
#include <cstring>
#include <iostream>

// The few functions of the game and of LeviLamina that game/ calls directly. They are imported from a DLL, so the linker
// looks for a pointer named __imp_<mangled name>. An "undefined symbol: __declspec(dllimport) ..." when linking the tests
// means that game/ uses something new of the engine: better move that to xbf/api.

namespace {

[[noreturn]] void virtualCall() {
    std::cout << "game/ called a virtual function of the engine: that belongs into xbf/api\n";
    std::_Exit(3);
}

struct Vtable {
    void const* entries[512];
    Vtable() {
        for (auto& entry : entries) entry = (void const*)&virtualCall;
    }
};
Vtable const& vtable() {
    static Vtable const instance;
    return instance;
}

// An ItemStack is its vtable pointer and then, here, a pointer to the ItemData; the rest stays zero.
struct RawItem {
    void const*     vtable;
    fake::ItemData* data;
};
static_assert(sizeof(RawItem) <= sizeof(ItemStack));

void* construct(void* self) {
    std::memset(self, 0, sizeof(ItemStack));
    *static_cast<RawItem*>(self) = {&vtable(), new fake::ItemData};
    return self;
}
void* copyConstruct(void* self, ItemStack const& other) {
    construct(self);
    fake::dataOf(*static_cast<ItemStack*>(self)) = fake::dataOf(other);
    return self;
}
void* assign(void* self, ItemStack const& other) {
    if (self != &other) fake::dataOf(*static_cast<ItemStack*>(self)) = fake::dataOf(other);
    return self;
}

bool shouldLog(void const*, ll::io::LogLevel) { return true; }
void printStr(void const*, ll::io::LogLevel level, std::string&& text) {
    using enum ll::io::LogLevel;
    char const* prefix = level <= Error ? "E " : level == Warn ? "W " : "I ";
    fake::world().log.push_back(prefix + text);
}

bool isSimulatedPlayer(fake::Actor const* actor) { return actor->simulated; }

} // namespace

namespace fake {
ItemData&   dataOf(ItemStack const& item) { return *reinterpret_cast<RawItem const*>(&item)->data; }
void const* actorVtable() { return &vtable(); }
} // namespace fake

extern "C" {
void destroyItem(void* self) __asm__("??1ItemStack@@UEAA@XZ");
void destroyItem(void* self) {
    delete static_cast<RawItem*>(self)->data;
    static_cast<RawItem*>(self)->data = nullptr;
}

#define IMPORTED(variable, symbol, function)                                                                           \
    extern void* const variable __asm__("__imp_" symbol);                                                              \
    void* const        variable = (void*)&function;

IMPORTED(impConstruct, "??0ItemStack@@QEAA@XZ", construct)
IMPORTED(impCopyConstruct, "??0ItemStack@@QEAA@AEBV0@@Z", copyConstruct)
IMPORTED(impAssign, "??4ItemStack@@QEAAAEAV0@AEBV0@@Z", assign)
IMPORTED(impShouldLog, "?shouldLog@Logger@io@ll@@QEBA_NW4LogLevel@23@@Z", shouldLog)
IMPORTED(
    impPrintStr,
    "?printStr@Logger@io@ll@@AEBAXW4LogLevel@23@$$QEAV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z",
    printStr
)
IMPORTED(impIsSimulatedPlayer, "?isSimulatedPlayer@Actor@@QEBA_NXZ", isSimulatedPlayer)
}
