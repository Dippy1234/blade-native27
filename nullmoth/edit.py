# SPDX-License-Identifier: GPL-3.0-only
"""The changes to a private copy of NullMoth's plugin. usage: edit.py <plugin folder> <this folder>"""
import sys
from pathlib import Path
P, HERE = Path(sys.argv[1]), Path(sys.argv[2])
def edit(name, *changes):
    s = (P / name).read_text()
    for old, new, count in changes:
        if s.count(old) != count: raise SystemExit(f'{name}: {old[:70]!r} is there {s.count(old)} times, not {count}: another version of NullMoth')
        s = s.replace(old, new)
    (P / name).write_text(s)
edit('NVMTLDevice.m',
    ('major < 15 || major > 26', 'major < 15 || major > 27', 1),
    ('sparseTileSizeInBytes, supportsPlacementSparse;', 'sparseTileSizeInBytes;', 1),                       # not in our SDK
    ('@interface MTLIOAccelDevice : NSObject\n- (instancetype)initWithAcceleratorPort:(mach_port_t)port;\n@end',
     '@interface _MTLDevice : NSObject\n@end\nstatic void blade_keep_port(id dev, mach_port_t port);', 1),
    ('@interface NVMTLDevice : MTLIOAccelDevice <', '@interface NVMTLDevice : _MTLDevice <', 1),
    ('class_getSuperclass(object_getClass(self))', 'class_getSuperclass([NVMTLDevice class])', 6),               # the object is of our subclass: it would find itself
    # Our plug-in opens this one only for the programs the owner lists
    ('    if (getenv("NVMTL_ENABLE")) return true;\n', '    if (NVMTL_RELEASE || getenv("NVMTL_ENABLE")) return true;\n', 1),
    ('[NSString stringWithFormat:@"%@ (NVMTL over %@)", marketing, full]', 'NVMTL_RELEASE ? marketing : [NSString stringWithFormat:@"%@ (NVMTL over %@)", marketing, full]', 1),
    ('const char *e = getenv("NVMTL_TILE_SHADING"); on = e && e[0] == \'1\';', 'const char *e = getenv("NVMTL_TILE_SHADING"); on = !e || e[0] == \'1\';', 1),
    ('self = [super initWithAcceleratorPort:port];', 'self = [super init]; if (self) blade_keep_port(self, port);', 1))
edit('NVMTLObjects.h', ('@interface MTLIOAccelDevice (NVMTLApps1)', '@interface _MTLDevice (NVMTLApps1)', 1))
# macOS 27 keeps the handlers of a commit in an object that calls them itself; taken for a block, it ended the program
edit('NVMTLMetal4.m', ('    if (!o) return nil;\n    static Ivar iv;', '''    if (!o) return nil;
    if ([o respondsToSelector:sel_registerName("commitFeedbackDispatch")]) {
        id all = ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName("commitFeedbackDispatch")); SEL run = sel_registerName("executeBlocksWithCommitFeedback:");
        if (!all) return nil;
        if ([all respondsToSelector:run]) return @[[^(id<MTL4CommitFeedback> f) { ((void (*)(id, SEL, id))objc_msgSend)(all, run, f); } copy]];
    }
    static Ivar iv;''', 1))
# A tile function before any draw read a picture that was not cleared yet, when the pass had one plain colour attachment (kind 0)
edit('NVMTLObjects.m', ('} else if (nvmtl_vk_pass_kind(&_pass) == 2) {   // no draw yet', '} else if (nvmtl_vk_pass_kind(&_pass) != 1) {   // no draw yet', 1))
edit('NVMTLVendorCompiler.m', ('class_getSuperclass(object_getClass(self))', 'class_getSuperclass([NVMTLDevice class])', 1),
    ('class_getSuperclass(object_getClass(device))', 'class_getSuperclass([NVMTLDevice class])', 1))
edit('NVMTLForward.m', ('    {"NVMTLCommandQueue",           "MTLIOAccelCommandQueue"},', '    {"XnuCpuMetalDevice",           "MTLIOAccelDevice"},\n    {"NVMTLCommandQueue",           "MTLIOAccelCommandQueue"},', 1))
# Lists of buffers as the compiler of macOS 27 writes them (lists.m)
edit('NVMTLLibraryLoad.m',
    ('static NSString *nvmtl_air_to_text(NSData *air) {\n', (HERE / 'lists.m').read_text() + 'static NSString *nvmtl_air_to_text(NSData *air) {\n', 1),
    ('gAirHit++; return nvmtl_air_text_made(hit);', 'gAirHit++; return nvmtl_air_text_made(blade_plain_lists(hit));', 1),
    ('return nvmtl_air_text_made(memoryIR);', 'return nvmtl_air_text_made(blade_plain_lists(memoryIR));', 1))
# NVK beside the plugin, and tile functions without a switch
edit('nvmtl_vk.c', ('        if (ts && ts[0] == \'1\') {', '        if (!ts || ts[0] == \'1\') {', 1),
    ('static inline const char *nvmtl_icd_lib_path(void) {\n', '''#include <dlfcn.h>
static const char *nvmtl_nvk_beside(void) {
    static char p[1024]; Dl_info i; char *end;
    if (!p[0] && dladdr((const void *)&nvmtl_nvk_beside, &i) && i.dli_fname && strlen(i.dli_fname) < sizeof p - 40) {
        strcpy(p, i.dli_fname); end = strrchr(p, '/'); if (end) strcpy(end, "/libvulkan_nouveau.dylib"); else p[0] = 0;
    }
    return p;
}
static inline const char *nvmtl_icd_lib_path(void) {
''', 1),
    ('    const char *e = getenv("NVMTL_ICD_LIB"); if (e && access(', '''#if !NVMTL_RELEASE
    { const char *only = getenv("NVMTL_ICD_LIB"); if (only && *only) return only; }     // "/nowhere": no chip, and no other driver instead
#endif
    const char *e = getenv("NVMTL_ICD_LIB"); if (e && access(''', 1),
    ('    default:     return "/Library/GPUBundles/nvmtl/libvulkan_nouveau.dylib";', '    default:     return nvmtl_nvk_beside();', 1),
    ('nvmtl_code_path_allowed(path) ? path : "/Library/GPUBundles/nvmtl/libvulkan_nouveau.dylib"', 'nvmtl_code_path_allowed(path) ? path : nvmtl_nvk_beside()', 1))
with open(P / 'NVMTLDevice.m', 'a') as f: f.write('\n' + (HERE / 'blade_base.m').read_text())
