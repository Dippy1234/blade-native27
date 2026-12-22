// The H.264 pictures of a film file, undecoded, in the form decode-check and plugin-check read. take-clip FILM OUT [most]   (without OUT: only says what it is)
#import <AVFoundation/AVFoundation.h>
int main(int c, char **v) { @autoreleasepool {
	if (c < 2) return 2;
	AVURLAsset *a = [AVURLAsset assetWithURL:[NSURL fileURLWithPath:@(v[1])]]; AVAssetTrack *t = [a tracksWithMediaType:AVMediaTypeVideo].firstObject; if (!t) { puts("no video"); return 1; }
	CMFormatDescriptionRef f = (__bridge CMFormatDescriptionRef)t.formatDescriptions.firstObject; FourCharCode k = CMFormatDescriptionGetMediaSubType(f); CMVideoDimensions d = CMVideoFormatDescriptionGetDimensions(f);
	printf("%c%c%c%c %dx%d, %.0f pictures a second, %.1f s\n", k >> 24, k >> 16 & 255, k >> 8 & 255, k & 255, d.width, d.height, t.nominalFrameRate, CMTimeGetSeconds(a.duration));
	if (c < 3 || (k != 'avc1' && k != 'avc3')) return c >= 3;
	size_t sets = 0; int len = 0; const uint8_t *p; size_t n; CMVideoFormatDescriptionGetH264ParameterSetAtIndex(f, 0, &p, &n, &sets, &len); if (sets != 2 || len != 4) { printf("%zu headers, length of %d: not in this simple form\n", sets, len); return 1; }
	FILE *o = fopen(v[2], "wb"); for (int i = 0; i < 2; i++) { CMVideoFormatDescriptionGetH264ParameterSetAtIndex(f, i, &p, &n, NULL, NULL); uint32_t s = (uint32_t)n; fwrite(&s, 4, 1, o); fwrite(p, 1, n, o); }
	AVAssetReader *r = [AVAssetReader assetReaderWithAsset:a error:nil]; AVAssetReaderTrackOutput *u = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:t outputSettings:nil]; [r addOutput:u]; [r startReading];
	int most = c > 3 ? atoi(v[3]) : 300, made = 0; CMSampleBufferRef b;
	while (made < most && (b = [u copyNextSampleBuffer])) { CMBlockBufferRef m = CMSampleBufferGetDataBuffer(b); uint32_t s = m ? (uint32_t)CMBlockBufferGetDataLength(m) : 0;
		if (s) { uint8_t *q = malloc(s); CMBlockBufferCopyDataBytes(m, 0, s, q); fwrite(&s, 4, 1, o); fwrite(q, 1, s, o); free(q); made++; } CFRelease(b); }
	fclose(o); printf("%d pictures taken\n", made); return 0; } }
