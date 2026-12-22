/* Reads VP9's picture headers (the VP9 bitstream specification, section 6.2). Profile 0: 8 bits, 4:2:0. Nothing here touches the chip. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <vk_video/vulkan_video_codec_vp9std_decode.h>

struct vp9_frame {
	bool existing, key, intra_only, show; uint8_t existing_ref, ref[3], sign[3], refresh; uint32_t width, height, header, first;     /* header: bytes, first: of the compressed header */
	StdVideoDecodeVP9PictureInfo pic; StdVideoVP9ColorConfig colour; StdVideoVP9LoopFilter filter; StdVideoVP9Segmentation seg;
};
struct vp9 {
	struct { bool used; int slot; uint32_t width, height; } ref[8];
	int8_t ref_delta[4], mode_delta[2]; bool absolute; uint8_t feature_on[8]; int16_t feature[8][4]; bool range; uint8_t space;
	bool any, last_key, last_show, last_intra_only; uint32_t last_width, last_height;
};
struct vp9_bits { const uint8_t *at; uint32_t size, bit; bool over; };

static inline uint32_t vp9_f(struct vp9_bits *b, int n)
{
	uint32_t v = 0;
	while (n--) {
		if (b->bit >= b->size * 8) { b->over = true; return 0; }
		v = v << 1 | (b->at[b->bit >> 3] >> (7 - (b->bit & 7)) & 1);
		b->bit++;
	}
	return v;
}
static inline int vp9_s(struct vp9_bits *b, int n) { const int v = (int)vp9_f(b, n); return vp9_f(b, 1) ? -v : v; }
static inline void vp9_size(struct vp9_bits *b, struct vp9_frame *f) { f->width = vp9_f(b, 16) + 1; f->height = vp9_f(b, 16) + 1; }
static inline void vp9_render(struct vp9_bits *b) { if (vp9_f(b, 1)) (void)vp9_f(b, 32); }

/* A packet can hold several pictures, with a table at its end. Returns their number, 0 when the table is wrong. */
static inline int vp9_split(const uint8_t *p, uint32_t size, uint32_t part[8])
{
	if (!size) return 0;
	const uint8_t mark = p[size - 1];
	if ((mark & 0xe0) == 0xc0) {
		const uint32_t n = (mark & 7) + 1, bytes = (mark >> 3 & 3) + 1, table = 2 + n * bytes;
		if (size >= table && p[size - table] == mark) {
			const uint8_t *t = p + size - table + 1;
			uint32_t all = 0;
			for (uint32_t i = 0; i < n; i++) {
				part[i] = 0;
				for (uint32_t k = 0; k < bytes; k++) part[i] |= (uint32_t)*t++ << 8 * k;
				if (part[i] > size - table - all) return 0;
				all += part[i];
			}
			return (int)n;
		}
	}
	part[0] = size;
	return 1;
}

/* v is changed only by vp9_done(), so a picture that is refused leaves no trace. */
static inline bool vp9_read(const struct vp9 *v, const uint8_t *data, uint32_t size, struct vp9_frame *f)
{
	static const uint8_t bits[4] = {8, 6, 2, 0}, filters[4] = {1, 0, 2, 3};
	struct vp9_bits b = {data, size, 0, false};
	memset(f, 0, sizeof(*f));
	if (vp9_f(&b, 2) != 2 || vp9_f(&b, 2)) return false;                                   /* the marker; profile 0 */
	if ((f->existing = vp9_f(&b, 1))) { f->existing_ref = (uint8_t)vp9_f(&b, 3); f->show = true; return !b.over && v->ref[f->existing_ref].used; }
	f->key = !vp9_f(&b, 1);
	f->show = vp9_f(&b, 1);
	const bool resilient = vp9_f(&b, 1);
	uint32_t reset = 0;
	f->colour = (StdVideoVP9ColorConfig){.flags.color_range = v->range, .BitDepth = 8, .subsampling_x = 1, .subsampling_y = 1, .color_space = (StdVideoVP9ColorSpace)v->space};
	if (f->key) {
		if (vp9_f(&b, 24) != 0x498342) return false;
		f->colour.color_space = (StdVideoVP9ColorSpace)vp9_f(&b, 3);
		if (f->colour.color_space == STD_VIDEO_VP9_COLOR_SPACE_RGB) return false;
		f->colour.flags.color_range = vp9_f(&b, 1);
		vp9_size(&b, f); vp9_render(&b);
		f->refresh = 0xff;
	} else {
		f->intra_only = f->show ? 0 : vp9_f(&b, 1);
		reset = resilient ? 0 : vp9_f(&b, 2);
		if (f->intra_only) {
			if (vp9_f(&b, 24) != 0x498342) return false;
			f->refresh = (uint8_t)vp9_f(&b, 8);
			vp9_size(&b, f); vp9_render(&b);
		} else {
			f->refresh = (uint8_t)vp9_f(&b, 8);
			for (int i = 0; i < 3; i++) { f->ref[i] = (uint8_t)vp9_f(&b, 3); f->sign[i] = (uint8_t)vp9_f(&b, 1); if (!v->ref[f->ref[i]].used) return false; }
			bool found = false;
			for (int i = 0; i < 3 && !found; i++) if ((found = vp9_f(&b, 1))) { f->width = v->ref[f->ref[i]].width; f->height = v->ref[f->ref[i]].height; }
			if (!found) vp9_size(&b, f);
			vp9_render(&b);
			f->pic.flags.allow_high_precision_mv = vp9_f(&b, 1);
			f->pic.interpolation_filter = vp9_f(&b, 1) ? STD_VIDEO_VP9_INTERPOLATION_FILTER_SWITCHABLE : (StdVideoVP9InterpolationFilter)filters[vp9_f(&b, 2)];
		}
	}
	const bool intra = f->key || f->intra_only, afresh = intra || resilient;
	f->pic.flags.refresh_frame_context = resilient ? 0 : vp9_f(&b, 1);
	f->pic.flags.frame_parallel_decoding_mode = resilient ? 1 : vp9_f(&b, 1);
	f->pic.frame_context_idx = (uint8_t)vp9_f(&b, 2);
	if (intra) f->pic.frame_context_idx = 0;

	StdVideoVP9LoopFilter *l = &f->filter;
	static const int8_t start[4] = {1, 0, -1, -1};
	memcpy(l->loop_filter_ref_deltas, afresh ? start : v->ref_delta, 4);
	if (!afresh) memcpy(l->loop_filter_mode_deltas, v->mode_delta, 2);
	l->loop_filter_level = (uint8_t)vp9_f(&b, 6);
	l->loop_filter_sharpness = (uint8_t)vp9_f(&b, 3);
	if ((l->flags.loop_filter_delta_enabled = vp9_f(&b, 1)) && (l->flags.loop_filter_delta_update = vp9_f(&b, 1))) {
		for (int i = 0; i < 4; i++) if (vp9_f(&b, 1)) { l->update_ref_delta |= 1 << i; l->loop_filter_ref_deltas[i] = (int8_t)vp9_s(&b, 6); }
		for (int i = 0; i < 2; i++) if (vp9_f(&b, 1)) { l->update_mode_delta |= 1 << i; l->loop_filter_mode_deltas[i] = (int8_t)vp9_s(&b, 6); }
	}
	f->pic.base_q_idx = (uint8_t)vp9_f(&b, 8);
	f->pic.delta_q_y_dc = (int8_t)(vp9_f(&b, 1) ? vp9_s(&b, 4) : 0);
	f->pic.delta_q_uv_dc = (int8_t)(vp9_f(&b, 1) ? vp9_s(&b, 4) : 0);
	f->pic.delta_q_uv_ac = (int8_t)(vp9_f(&b, 1) ? vp9_s(&b, 4) : 0);

	StdVideoVP9Segmentation *s = &f->seg;
	if (!afresh) { memcpy(s->FeatureEnabled, v->feature_on, 8); memcpy(s->FeatureData, v->feature, sizeof(v->feature)); s->flags.segmentation_abs_or_delta_update = v->absolute; }
	memset(s->segmentation_tree_probs, 255, 7); memset(s->segmentation_pred_prob, 255, 3);
	if ((f->pic.flags.segmentation_enabled = vp9_f(&b, 1))) {
		if ((s->flags.segmentation_update_map = vp9_f(&b, 1))) {
			for (int i = 0; i < 7; i++) if (vp9_f(&b, 1)) s->segmentation_tree_probs[i] = (uint8_t)vp9_f(&b, 8);
			if ((s->flags.segmentation_temporal_update = vp9_f(&b, 1))) for (int i = 0; i < 3; i++) if (vp9_f(&b, 1)) s->segmentation_pred_prob[i] = (uint8_t)vp9_f(&b, 8);
		}
		if ((s->flags.segmentation_update_data = vp9_f(&b, 1))) {
			s->flags.segmentation_abs_or_delta_update = vp9_f(&b, 1);
			memset(s->FeatureEnabled, 0, 8); memset(s->FeatureData, 0, sizeof(s->FeatureData));
			for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) if (vp9_f(&b, 1)) {
				s->FeatureEnabled[i] |= 1 << k;
				s->FeatureData[i][k] = (int16_t)(k < 2 ? vp9_s(&b, bits[k]) : (int)vp9_f(&b, bits[k]));
			}
		}
	}
	const uint32_t blocks = (((f->width + 7) >> 3) + 7) >> 3;
	uint32_t least = 0, most = 1;
	while ((64u << least) < blocks) least++;
	while ((blocks >> most) >= 4) most++;
	most--;
	f->pic.tile_cols_log2 = (uint8_t)least;
	while (f->pic.tile_cols_log2 < most && vp9_f(&b, 1)) f->pic.tile_cols_log2++;
	if ((f->pic.tile_rows_log2 = (uint8_t)vp9_f(&b, 1))) f->pic.tile_rows_log2 += (uint8_t)vp9_f(&b, 1);
	f->first = vp9_f(&b, 16);
	f->header = (b.bit + 7) >> 3;
	if (b.over || !f->first || f->first >= size - f->header) return false;

	f->pic.flags.error_resilient_mode = resilient; f->pic.flags.intra_only = f->intra_only; f->pic.flags.show_frame = f->show;
	f->pic.flags.UsePrevFrameMvs = v->any && !resilient && !intra && v->last_show && !v->last_key && !v->last_intra_only && v->last_width == f->width && v->last_height == f->height;
	f->pic.profile = STD_VIDEO_VP9_PROFILE_0;
	f->pic.frame_type = f->key ? STD_VIDEO_VP9_FRAME_TYPE_KEY : STD_VIDEO_VP9_FRAME_TYPE_NON_KEY;
	f->pic.reset_frame_context = (uint8_t)reset; f->pic.refresh_frame_flags = f->refresh;
	for (int i = 0; i < 3; i++) f->pic.ref_frame_sign_bias_mask |= (uint8_t)(f->sign[i] << (i + 1));     /* bit 0 is the picture itself */
	return true;                                                                            /* the three pointers are the caller's to set */
}

static inline void vp9_done(struct vp9 *v, const struct vp9_frame *f, int slot)
{
	if (f->existing) return;
	for (int i = 0; i < 8; i++) if (f->refresh >> i & 1) { v->ref[i].used = true; v->ref[i].slot = slot; v->ref[i].width = f->width; v->ref[i].height = f->height; }
	memcpy(v->ref_delta, f->filter.loop_filter_ref_deltas, 4); memcpy(v->mode_delta, f->filter.loop_filter_mode_deltas, 2);
	memcpy(v->feature_on, f->seg.FeatureEnabled, 8); memcpy(v->feature, f->seg.FeatureData, sizeof(v->feature)); v->absolute = f->seg.flags.segmentation_abs_or_delta_update;
	v->range = f->colour.flags.color_range; v->space = (uint8_t)f->colour.color_space;
	v->any = true; v->last_key = f->key; v->last_show = f->show; v->last_intra_only = f->intra_only; v->last_width = f->width; v->last_height = f->height;
}
