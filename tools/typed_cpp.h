// Probe only. Reviewed x86_64 Clang record layouts for IOService.cpp.
// Pointer granules include vtables, function pointers and queue links.
namespace blade {
struct Layout { unsigned mask; const char *sig; };
template<class T> constexpr Layout describe(const char *name) {
    if constexpr (sizeof(T)<=8 && (__is_arithmetic(T) || __is_enum(T))) return {4,"2"};
    if constexpr (__is_pointer(T)) return {2,"1"};
#define SITE(ty,s) if (!__builtin_strcmp(name,#ty) && sizeof(T)==8*(sizeof(s)-1)) return {__builtin_strchr(s,'2')?6u:2u,s}
    SITE(IONotifier,"12");
    SITE(_IOServiceNullNotifier,"12");
    SITE(_IOConfigThread,"12");
    SITE(IOService,"12111112122212121");
    SITE(IOResources,"12111112122212121");
    SITE(IOUserResources,"12111112122212121");
    SITE(IOServiceCompatibility,"12111112122212121");
    SITE(IOExclaveProxy,"121111121222121211");
    SITE(_IOServiceStateNotification,"1211111212221212111");
    SITE(_IOOpenServiceIterator,"121111");
    SITE(_IOServiceInterestNotifier,"1211111112");
    SITE(_IOServiceJob,"1212");
    SITE(_IOServiceNotifier,"1211111112112");
    SITE(ArbitrationLockQueueElement,"11112");
    SITE(ExpansionData,"22212111");
    SITE(IOInterruptSource,"11");
    SITE(IOInterruptSourcePrivate,"1");
    SITE(IOInterruptAccountingReporter,"11");
    SITE(BladeGPU,"12111112122212121");
    SITE(AGXDeviceUserClient,"1211111212221212111211222211");
#undef SITE
    __builtin_trap();
}
}
#define BLADE_LAYOUT(T) ([]() constexpr { constexpr auto l=blade::describe<T>(#T);return l; }())
#define __builtin_xnu_type_summary(T) BLADE_LAYOUT(T).mask
#define __builtin_xnu_type_signature(T) BLADE_LAYOUT(T).sig
#define __builtin_xnu_types_compatible(A,B) __is_same(A,B)
