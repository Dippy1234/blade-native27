/* Safari on a laptop with a battery offers YouTube's format above 1080p (VP9) only when macOS says that the chip decodes it, and it asks before our decoder is
 * there. WebKit has a switch for this, "Always enable VPx software decoders" (SWVPDecodersAlwaysEnabled), not in Safari's window. This turns it on before
 * Safari's first page. The decoding itself stays with the best decoder there is: BladeVideo on the chip. Changes no file and no setting; without this: as before. */
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <os/log.h>

static id (*first)(id, SEL, NSRect, id);

static void allow(id prefs)
{
	static id feature;
	static dispatch_once_t once;
	const SEL is = sel_getUid("_isEnabledForFeature:"), set = sel_getUid("_setEnabled:forFeature:"), all = sel_getUid("_features");
	if (![prefs respondsToSelector:is] || ![prefs respondsToSelector:set] || ![WKPreferences respondsToSelector:all]) return;      /* another WebKit: leave it */
	dispatch_once(&once, ^{
		for (id f in ((NSArray *(*)(id, SEL))objc_msgSend)(WKPreferences.class, all))
			if ([f respondsToSelector:sel_getUid("key")] && [[f valueForKey:@"key"] isEqual:@"SWVPDecodersAlwaysEnabled"]) feature = f;
		os_log(os_log_create("local.blade.video", "safari"), "VP9 on battery: %{public}s", feature ? "allowed" : "this WebKit has no such switch");
	});
	if (feature && !((BOOL (*)(id, SEL, id))objc_msgSend)(prefs, is, feature)) ((void (*)(id, SEL, BOOL, id))objc_msgSend)(prefs, set, YES, feature);
}

static id opened(id me, SEL s, NSRect r, id configuration)       /* every page of Safari begins here */
{
	@try { if ([configuration isKindOfClass:WKWebViewConfiguration.class]) allow([configuration preferences]); } @catch (NSException *e) { }
	return first(me, s, r, configuration);
}

__attribute__((constructor)) static void begin(void)
{
	const char *me = getprogname(), *test = getenv("BLADE_SAFARI_TEST");
	if (!me || (strcmp(me, "Safari") && !(test && !strcmp(test, me)))) return;
	Method m = class_getInstanceMethod(WKWebView.class, @selector(initWithFrame:configuration:));
	if (m) first = (id (*)(id, SEL, NSRect, id))method_setImplementation(m, (IMP)opened);
}
