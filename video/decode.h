/* H.264 pictures through the chip's decoder (Mesa's Vulkan video on BladeGPU). One thread at a time. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct blade_picture { uint32_t width, height, left, top, pitch; const uint8_t *luma, *chroma; };    /* NV12, valid until the next call; the visible part */
struct blade_decoder;
struct blade_decoder *blade_decoder_open(const char *library);
void blade_decoder_close(struct blade_decoder *);
bool blade_decoder_headers(struct blade_decoder *, const uint8_t *nal, size_t size);                 /* one parameter set, no start code */
bool blade_decoder_picture(struct blade_decoder *, const uint8_t *data, size_t size, int length_bytes, struct blade_picture *out);
bool blade_decoder_vp9(struct blade_decoder *, const uint8_t *data, size_t size, struct blade_picture *out, bool *shown);   /* one VP9 packet; not together with H.264 */
bool blade_decoder_broken(const struct blade_decoder *);      /* the chip did not answer: do not use it again in this program */
const char *blade_decoder_error(const struct blade_decoder *);
