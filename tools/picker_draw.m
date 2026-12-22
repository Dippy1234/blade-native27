// Draws one picture for tools/picker_art.py on a Mac, where rsvg-convert is missing. picker_draw svg FILE | picker_draw text SIZE COLOUR WORDS
// Output: width, height (32 bits each), then RGBA pixels, not premultiplied.
#import <AppKit/AppKit.h>
int main(int n, char **v) {
	@autoreleasepool {
		NSImage *svg = nil;
		NSAttributedString *words = nil;
		int w, h;
		if (n == 3 && !strcmp(v[1], "svg")) {
			svg = [[NSImage alloc] initWithContentsOfFile:@(v[2])];
			if (!svg) return 1;
			w = (int)svg.size.width; h = (int)svg.size.height;
		} else if (n == 5 && !strcmp(v[1], "text")) {
			unsigned c = (unsigned)strtoul(v[3] + 1, NULL, 16);
			NSColor *ink = [NSColor colorWithDeviceRed:(c >> 16) / 255.0 green:(c >> 8 & 255) / 255.0 blue:(c & 255) / 255.0 alpha:1];
			words = [[NSAttributedString alloc] initWithString:@(v[4]) attributes:@{
				NSFontAttributeName: [NSFont fontWithName:@"HelveticaNeue" size:atof(v[2])], NSForegroundColorAttributeName: ink}];
			w = (int)words.size.width + 20; h = (int)words.size.height + 10;
		} else return 2;
		unsigned char *px = calloc((size_t)w * h, 4);
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef at = CGBitmapContextCreate(px, w, h, 8, (size_t)w * 4, space, kCGImageAlphaPremultipliedLast);
		[NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:at flipped:NO]];
		if (svg) [svg drawInRect:NSMakeRect(0, 0, w, h)];
		else [words drawAtPoint:NSMakePoint(10, 5)];
		CGContextFlush(at);
		for (size_t i = 0; i < (size_t)w * h * 4; i += 4)
			for (int c = 0; c < 3 && px[i + 3]; c++) { unsigned x = px[i + c] * 255u / px[i + 3]; px[i + c] = x > 255 ? 255 : (unsigned char)x; }
		fwrite(&w, 4, 1, stdout); fwrite(&h, 4, 1, stdout); fwrite(px, 4, (size_t)w * h, stdout);
	}
	return 0;
}
