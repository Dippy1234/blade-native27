// SPDX-License-Identifier: GPL-3.0-only
// Put into NullMoth's NVMTLLibraryLoad.m by edit.py. The compiler of macOS 27 marks a list of buffers (array_ref<void>, all of Apple's machine learning) with the
// generic address space, 8, where it had none before; the translator knows the old form. A device or threadgroup pointer made generic stays refused.
static NSString *blade_plain_lists(NSString *t) {
    if (![t containsString:@"addrspace(8)"]) return t;
    static NSRegularExpression *cast, *made; static dispatch_once_t once;
    dispatch_once(&once, ^{
        cast = [NSRegularExpression regularExpressionWithPattern:@"= addrspacecast (?:(ptr %[A-Za-z0-9_.$-]+) to ptr addrspace\\(8\\)|(ptr) addrspace\\(8\\)( %[A-Za-z0-9_.$-]+) to ptr(?! addrspace))" options:0 error:nil];
        made = [NSRegularExpression regularExpressionWithPattern:@"^ *(%[A-Za-z0-9_.$-]+) = bitcast ptr (%[A-Za-z0-9_.$-]+) to ptr ;list;" options:NSRegularExpressionAnchorsMatchLines error:nil];
    });
    NSMutableString *m = [[cast stringByReplacingMatchesInString:t options:0 range:NSMakeRange(0, t.length) withTemplate:@"= bitcast $1$2$3 to ptr ;list;"] mutableCopy];
    [m replaceOccurrencesOfString:@" addrspace(8)" withString:@"" options:0 range:NSMakeRange(0, m.length)];
    // What follows takes the list itself: behind a cast the translator lost its address, and the shader used address 0
    for (NSTextCheckingResult *one in [made matchesInString:m options:0 range:NSMakeRange(0, m.length)].reverseObjectEnumerator) {
        NSString *name = [m substringWithRange:[one rangeAtIndex:1]], *list = [m substringWithRange:[one rangeAtIndex:2]];
        const NSUInteger from = NSMaxRange(one.range), end = [m rangeOfString:@"\n}" options:0 range:NSMakeRange(from, m.length - from)].location;
        if (end == NSNotFound) continue;
        NSRegularExpression *use = [NSRegularExpression regularExpressionWithPattern:[[NSRegularExpression escapedPatternForString:name] stringByAppendingString:@"(?![A-Za-z0-9_.$-])"] options:0 error:nil];
        [use replaceMatchesInString:m options:0 range:NSMakeRange(from, end - from) withTemplate:[NSRegularExpression escapedTemplateForString:list]];
    }
    [m replaceOccurrencesOfString:@" ;list;" withString:@"" options:0 range:NSMakeRange(0, m.length)];
    return m;
}
