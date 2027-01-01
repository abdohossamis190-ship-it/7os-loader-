// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "except.h"
#include "gone.h"
#include "win_crt.h"
#include "win_undname.h"

namespace vp {
namespace pe {
namespace {

struct TypeInfo { char* shown; char name[1]; };
int compare_types(const TypeInfo* a, const TypeInfo* b) { return a == b ? 0 : strcmp(a->name + 1, b->name + 1); }
uint64_t hash_type(const TypeInfo* t) {
    uint64_t h = 14695981039346656037ull;
    for (const char* s = t->name + 1; *s; s++) h = (h ^ static_cast<uint8_t>(*s)) * 1099511628211ull;
    return h ^ h >> 32;
}
const char* type_name(TypeInfo* t, void*) {
    if (t->shown) return t->shown;
    char text[4096];
    const size_t n = undecorate(t->name, text, sizeof text, 0) + 1;
    char* const kept = static_cast<char*>(crt_alloc(n));
    return kept ? t->shown = static_cast<char*>(memcpy(kept, text, n)) : t->name;
}

struct OldType { void* table; TypeInfo info; };
const char* old_name(OldType* t) { return type_name(&t->info, nullptr); }
const char* old_raw_name(const OldType* t) { return t->info.name; }
int old_before(const OldType* a, const OldType* b) { return compare_types(&a->info, &b->info) < 0; }
int old_same(const OldType* a, const OldType* b) { return !compare_types(&a->info, &b->info); }
int old_other(const OldType* a, const OldType* b) { return compare_types(&a->info, &b->info) != 0; }

char* undecorate_to(char* out, const char* name, int cap, MsFn<void*, uint64_t> take, uint32_t how) {
    constexpr uint32_t kOnlyType = 0x2000;
    char text[4096];
    if (!name) return nullptr;
    size_t n = how & kOnlyType ? undecorate(name, text, sizeof text, kTypeOnly) : 0;
    if (!n || !strcmp(text, name)) n = undecorate(name, text, sizeof text, how & 0xffff);
    if (!out) cap = static_cast<int>(n) + 1, out = static_cast<char*>(take ? take(n + 1) : crt_alloc(n + 1));
    if (!out || cap <= 0) return nullptr;
    if (n >= static_cast<size_t>(cap)) n = static_cast<size_t>(cap) - 1;
    return memcpy(out, text, n), out[n] = 0, out;
}
char* undecorate_plain(char* out, const char* name, int cap, MsFn<void*, uint64_t> take, void*, uint16_t how) { return undecorate_to(out, name, cap, take, how); }
char* undecorate_more(char* out, const char* name, int cap, MsFn<void*, uint64_t> take, void*, void*, uint32_t how) { return undecorate_to(out, name, cap, take, how); }
template <class C> uint32_t UnDecorateSymbolName(const C* name, C* out, uint32_t cap, uint32_t how) {
    char in[2048], text[4096];
    if (!name || !out || !cap || recode(name, length(name), in, sizeof in) >= sizeof in) return set_error(kErrBadParameter), 0;
    const size_t n = undecorate(in, text, sizeof text, how), k = recode(text, n, out, cap);
    return static_cast<uint32_t>(k < cap ? k : cap - 1);
}

struct ExceptionText { const char* what; bool owned; };
void copy_exception(const ExceptionText* from, ExceptionText* to) {
    *to = {from->what, false};
    if (!from->owned || !from->what) return;
    const size_t n = strlen(from->what) + 1;
    char* const text = static_cast<char*>(crt_alloc(n));
    *to = {text ? static_cast<const char*>(memcpy(text, from->what, n)) : nullptr, text != nullptr};
}
void destroy_exception(ExceptionText* e) {
    if (e->owned) crt_free(const_cast<char*>(e->what));
    *e = {nullptr, false};
}

int zero() { return 0; }
int32_t* throwing() { return &exceptions_now().unwinding; }
int uncaught() { return exceptions_now().unwinding; }
bool any_uncaught() { return uncaught() > 0; }
void* set_translator(void* f) { void* const was = exceptions_now().translator; return exceptions_now().translator = f, was; }
void* set_unexpected(void* f) { void* const was = exceptions_now().unexpected; return exceptions_now().unexpected = f, was; }
void* get_unexpected() { return exceptions_now().unexpected; }
void unexpected() {
    if (void* const f = get_unexpected()) reinterpret_cast<MsFn<void>>(f)();
    end_program();
}
uint32_t thread_id() { return thread_now()->id; }
void* thread_handle() { return windows<void*>("GetCurrentThread")(); }
void stack_overwritten() {
    logf("[pe] the mod wrote over its own stack: the game will close");
    __builtin_trap();
}

const Row kRows[] = {
    VP_ROW_AS("__std_type_info_compare", compare_types), VP_ROW_AS("__std_type_info_hash", hash_type), VP_ROW_AS("__std_type_info_name", type_name), VP_ROW_AS("__std_type_info_destroy_list", zero),
    VP_ROW_AS("__std_exception_copy", copy_exception), VP_ROW_AS("__std_exception_destroy", destroy_exception), VP_ROW_AS("__uncaught_exception", any_uncaught), VP_ROW_AS("__uncaught_exceptions", uncaught), VP_ROW_AS("__processing_throw", throwing),
    VP_ROW_AS("_set_se_translator", set_translator), VP_ROW_AS("_get_unexpected", get_unexpected), VP_ROW(set_unexpected), VP_ROW(unexpected), VP_ROW_AS("__threadid", thread_id), VP_ROW_AS("__threadhandle", thread_handle),
    VP_ROW_AS("__unDName", undecorate_plain), VP_ROW_AS("__unDNameEx", undecorate_more), VP_ROW_AS("UnDecorateSymbolName", UnDecorateSymbolName<char>), VP_ROW_AS("UnDecorateSymbolNameW", UnDecorateSymbolName<wchar_t>),
    VP_ROW_AS("?name@type_info@@QEBAPEBDXZ", old_name), VP_ROW_AS("?raw_name@type_info@@QEBAPEBDXZ", old_raw_name), VP_ROW_AS("?before@type_info@@QEBAHAEBV1@@Z", old_before), VP_ROW_AS("??8type_info@@QEBAHAEBV0@@Z", old_same), VP_ROW_AS("??9type_info@@QEBAHAEBV0@@Z", old_other),
    VP_ROW_AS("??1type_info@@UEAA@XZ", zero),
    VP_ROW_AS("__telemetry_main_invoke_trigger", zero), VP_ROW_AS("__telemetry_main_return_trigger", zero), VP_ROW_AS("__report_gsfailure", stack_overwritten),
};
const Table kTable = table_of(kRows);

}

static ExceptionThread g_exceptions[kThreads];
ExceptionThread& exceptions_now() { return g_exceptions[(thread_now()->id - 0x1000) / 4 % kThreads]; }
void exceptions_forget(const Gone& g) {
    for (ExceptionThread& t : g_exceptions) {
        if (g.holds(t.translator)) t.translator = nullptr;
        if (g.holds(t.unexpected)) t.unexpected = nullptr;
    }
}
void end_program() {
    windows<void>("terminate")();
    __builtin_trap();
}
const Table* vcruntime_table() { return &kTable; }

}
}
