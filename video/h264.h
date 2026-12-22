/* H.264 headers, reference pictures and picture order (ITU-T H.264 7.3, 8.2.1, 8.2.5), for whole frames (no interlace).
 * The stream comes from anywhere, so every read is checked and every number that indexes something is limited. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <vk_video/vulkan_video_codec_h264std.h>

struct bits { const uint8_t *at; uint32_t size, bit; int zeros; bool bad; };       /* at: without the three start bytes */
struct h264_sps { bool there; StdVideoH264SequenceParameterSet s; StdVideoH264ScalingLists lists; int32_t cycle[255]; uint32_t width, height, left, right, top, bottom; };
struct h264_pps { bool there; StdVideoH264PictureParameterSet s; StdVideoH264ScalingLists lists; };
struct h264_ref { bool used, longer, missing; int32_t frame_num, wrap, long_idx, poc[2]; int slot; };
struct h264_slice {
	uint32_t first_mb, type, pps, frame_num, idr_id, lsb; int32_t delta_bottom, delta[2]; uint8_t ref_idc; bool idr, long_first, adaptive;
	struct { uint32_t op, a, b; } mmco[35]; uint32_t mmcos;
};
struct h264 {
	struct h264_sps sps[32]; struct h264_pps pps[256];
	struct h264_ref ref[17];                                       /* the pictures kept for prediction */
	int32_t prev_msb, prev_lsb, prev_frame_num, prev_ref_frame_num, prev_offset, poc[2]; bool prev_five;
};

static inline uint32_t bits_1(struct bits *b)
{
	for (;;) {
		const uint32_t i = b->bit >> 3;
		if (i >= b->size) { b->bad = true; return 0; }
		if (!(b->bit & 7) && b->zeros >= 2 && b->at[i] == 3) { b->bit += 8; b->zeros = 0; continue; }     /* 00 00 03: the 3 is padding */
		const uint32_t v = b->at[i] >> (7 - (b->bit & 7)) & 1;
		if ((++b->bit & 7) == 0) b->zeros = b->at[i] ? 0 : b->zeros + 1;
		return v;
	}
}
static inline uint32_t bits_n(struct bits *b, uint32_t n) { uint32_t v = 0; while (n--) v = v << 1 | bits_1(b); return v; }
static inline uint32_t bits_ue(struct bits *b) { uint32_t n = 0; while (!bits_1(b)) if (b->bad || ++n > 31) { b->bad = true; return 0; } return n ? (1u << n) - 1 + bits_n(b, n) : 0; }
static inline int32_t bits_se(struct bits *b) { uint32_t v = bits_ue(b); return v & 1 ? (int32_t)(v / 2 + 1) : -(int32_t)(v / 2); }

static inline void h264_lists(struct bits *b, StdVideoH264ScalingLists *l, int count)
{
	for (int i = 0; i < count; i++) {
		if (!bits_1(b)) continue;
		l->scaling_list_present_mask |= 1u << i;
		int last = 8, next = 8;
		for (int j = 0; j < (i < 6 ? 16 : 64); j++) {
			if (next) {
				next = (last + bits_se(b)) & 255;
				if (!j && !next) l->use_default_scaling_matrix_mask |= 1u << i;
			}
			last = next ? next : last;
			if (i < 6) l->ScalingList4x4[i][j] = (uint8_t)last; else l->ScalingList8x8[i - 6][j] = (uint8_t)last;
		}
	}
}

static inline StdVideoH264LevelIdc h264_level(uint32_t l)
{
	static const uint8_t all[] = {10, 11, 12, 13, 20, 21, 22, 30, 31, 32, 40, 41, 42, 50, 51, 52, 60, 61, 62};
	for (uint32_t i = 0; i < sizeof(all); i++) if (l <= all[i]) return (StdVideoH264LevelIdc)i;
	return STD_VIDEO_H264_LEVEL_IDC_6_2;
}

/* A parameter set or slice starts after the NAL byte. False: not a stream this can decode. */
static inline bool h264_sps_read(struct h264 *h, const uint8_t *nal, uint32_t size)
{
	struct bits b = {nal + 1, size ? size - 1 : 0, 0, 0, false};
	struct h264_sps n = {0};
	StdVideoH264SequenceParameterSet *s = &n.s;
	const uint32_t profile = bits_n(&b, 8), limits = bits_n(&b, 8), level = bits_n(&b, 8), id = bits_ue(&b);
	if (id > 31) return false;
	s->profile_idc = (StdVideoH264ProfileIdc)profile; s->level_idc = h264_level(level); s->seq_parameter_set_id = (uint8_t)id;
	s->flags.constraint_set0_flag = limits >> 7 & 1; s->flags.constraint_set1_flag = limits >> 6 & 1; s->flags.constraint_set2_flag = limits >> 5 & 1;
	s->flags.constraint_set3_flag = limits >> 4 & 1; s->flags.constraint_set4_flag = limits >> 3 & 1; s->flags.constraint_set5_flag = limits >> 2 & 1;
	s->chroma_format_idc = STD_VIDEO_H264_CHROMA_FORMAT_IDC_420;
	if (profile == 100) {
		if (bits_ue(&b) != 1 || bits_ue(&b) || bits_ue(&b)) return false;      /* 4:2:0, 8 bits */
		s->flags.qpprime_y_zero_transform_bypass_flag = bits_1(&b);
		if ((s->flags.seq_scaling_matrix_present_flag = bits_1(&b))) h264_lists(&b, &n.lists, 8);
	} else if (profile != 66 && profile != 77) return false;
	const uint32_t frame_num = bits_ue(&b), order = bits_ue(&b);
	if (frame_num > 12 || order > 2) return false;
	s->log2_max_frame_num_minus4 = (uint8_t)frame_num; s->pic_order_cnt_type = (StdVideoH264PocType)order;
	if (order == 0) {
		const uint32_t lsb = bits_ue(&b);
		if (lsb > 12) return false;
		s->log2_max_pic_order_cnt_lsb_minus4 = (uint8_t)lsb;
	} else if (order == 1) {
		s->flags.delta_pic_order_always_zero_flag = bits_1(&b);
		s->offset_for_non_ref_pic = bits_se(&b); s->offset_for_top_to_bottom_field = bits_se(&b);
		const uint32_t count = bits_ue(&b);
		if (count > 255) return false;
		s->num_ref_frames_in_pic_order_cnt_cycle = (uint8_t)count;
		for (uint32_t i = 0; i < count; i++) n.cycle[i] = bits_se(&b);
	}
	const uint32_t refs = bits_ue(&b);
	s->flags.gaps_in_frame_num_value_allowed_flag = bits_1(&b);
	const uint32_t w = bits_ue(&b), hh = bits_ue(&b);
	if (refs > 16 || w > 255 || hh > 255) return false;
	s->max_num_ref_frames = (uint8_t)refs; s->pic_width_in_mbs_minus1 = w; s->pic_height_in_map_units_minus1 = hh;
	if (!(s->flags.frame_mbs_only_flag = bits_1(&b))) return false;                /* interlaced */
	s->flags.direct_8x8_inference_flag = bits_1(&b);
	if ((s->flags.frame_cropping_flag = bits_1(&b))) {
		const uint32_t l = bits_ue(&b), r = bits_ue(&b), t = bits_ue(&b), o = bits_ue(&b);
		if (l > 4096 || r > 4096 || t > 4096 || o > 4096 || 2 * (l + r) >= 16 * (w + 1) || 2 * (t + o) >= 16 * (hh + 1)) return false;
		s->frame_crop_left_offset = l; s->frame_crop_right_offset = r; s->frame_crop_top_offset = t; s->frame_crop_bottom_offset = o;
		n.left = 2 * l; n.right = 2 * r; n.top = 2 * t; n.bottom = 2 * o;
	}
	if (b.bad) return false;
	n.width = 16 * (w + 1); n.height = 16 * (hh + 1); n.there = true;
	h->sps[id] = n;
	return true;
}

static inline bool h264_pps_read(struct h264 *h, const uint8_t *nal, uint32_t size)
{
	struct bits b = {nal + 1, size ? size - 1 : 0, 0, 0, false};
	struct h264_pps n = {0};
	StdVideoH264PictureParameterSet *p = &n.s;
	const uint32_t id = bits_ue(&b), sps = bits_ue(&b);
	if (id > 255 || sps > 31) return false;
	p->pic_parameter_set_id = (uint8_t)id; p->seq_parameter_set_id = (uint8_t)sps;
	p->flags.entropy_coding_mode_flag = bits_1(&b); p->flags.bottom_field_pic_order_in_frame_present_flag = bits_1(&b);
	if (bits_ue(&b)) return false;                                                  /* slice groups */
	const uint32_t l0 = bits_ue(&b), l1 = bits_ue(&b);
	if (l0 > 31 || l1 > 31) return false;
	p->num_ref_idx_l0_default_active_minus1 = (uint8_t)l0; p->num_ref_idx_l1_default_active_minus1 = (uint8_t)l1;
	p->flags.weighted_pred_flag = bits_1(&b); p->weighted_bipred_idc = (StdVideoH264WeightedBipredIdc)bits_n(&b, 2);
	p->pic_init_qp_minus26 = (int8_t)bits_se(&b); p->pic_init_qs_minus26 = (int8_t)bits_se(&b); p->chroma_qp_index_offset = (int8_t)bits_se(&b);
	p->flags.deblocking_filter_control_present_flag = bits_1(&b); p->flags.constrained_intra_pred_flag = bits_1(&b);
	p->flags.redundant_pic_cnt_present_flag = bits_1(&b); p->second_chroma_qp_index_offset = p->chroma_qp_index_offset;
	if (b.bad) return false;
	uint32_t end = size - 1;                                                         /* more after this? the last 1 bit is the end mark */
	while (end && !b.at[end - 1]) end--;
	if (end) {
		uint32_t last = end * 8 - 1;
		while (!(b.at[last >> 3] >> (7 - (last & 7)) & 1)) last--;
		if (b.bit < last) {
			p->flags.transform_8x8_mode_flag = bits_1(&b);
			if ((p->flags.pic_scaling_matrix_present_flag = bits_1(&b))) h264_lists(&b, &n.lists, 6 + (p->flags.transform_8x8_mode_flag ? 2 : 0));
			p->second_chroma_qp_index_offset = (int8_t)bits_se(&b);
		}
	}
	if (b.bad) return false;
	n.there = true;
	h->pps[id] = n;
	return true;
}

static inline bool h264_slice_read(const struct h264 *h, const uint8_t *nal, uint32_t size, struct h264_slice *s)
{
	if (size < 2) return false;
	struct bits b = {nal + 1, size - 1, 0, 0, false};
	memset(s, 0, sizeof(*s));
	s->ref_idc = nal[0] >> 5 & 3; s->idr = (nal[0] & 31) == 5;
	s->first_mb = bits_ue(&b); s->type = bits_ue(&b); s->pps = bits_ue(&b);
	if (s->type > 9 || s->pps > 255 || !h->pps[s->pps].there) return false;
	s->type %= 5;
	const StdVideoH264PictureParameterSet *p = &h->pps[s->pps].s;
	const struct h264_sps *q = &h->sps[p->seq_parameter_set_id];
	if (!q->there || s->type > 2) return false;                                     /* no switching slices */
	s->frame_num = bits_n(&b, q->s.log2_max_frame_num_minus4 + 4u);
	if (s->idr) s->idr_id = bits_ue(&b);
	if (q->s.pic_order_cnt_type == 0) {
		s->lsb = bits_n(&b, q->s.log2_max_pic_order_cnt_lsb_minus4 + 4u);
		if (p->flags.bottom_field_pic_order_in_frame_present_flag) s->delta_bottom = bits_se(&b);
	} else if (q->s.pic_order_cnt_type == 1 && !q->s.flags.delta_pic_order_always_zero_flag) {
		s->delta[0] = bits_se(&b);
		if (p->flags.bottom_field_pic_order_in_frame_present_flag) s->delta[1] = bits_se(&b);
	}
	if (p->flags.redundant_pic_cnt_present_flag && bits_ue(&b)) return false;
	uint32_t active[2] = {p->num_ref_idx_l0_default_active_minus1 + 1u, p->num_ref_idx_l1_default_active_minus1 + 1u};
	const uint32_t lists = s->type == 2 ? 0 : s->type == 1 ? 2 : 1;                 /* I, B, P */
	if (s->type == 1) (void)bits_1(&b);
	if (lists && bits_1(&b)) for (uint32_t l = 0; l < lists; l++) active[l] = bits_ue(&b) + 1;
	if (active[0] > 32 || active[1] > 32) return false;
	for (uint32_t l = 0; l < lists; l++) {                                          /* order changes: only to get past them */
		if (!bits_1(&b)) continue;
		for (int i = 0; ; i++) {
			const uint32_t op = bits_ue(&b);
			if (op == 3) break;
			if (op > 3 || i > 66 || b.bad) return false;
			(void)bits_ue(&b);
		}
	}
	if ((p->flags.weighted_pred_flag && s->type == 0) || (p->weighted_bipred_idc == 1 && s->type == 1)) {
		(void)bits_ue(&b); (void)bits_ue(&b);
		for (uint32_t l = 0; l < lists; l++) for (uint32_t i = 0; i < active[l]; i++) {
			if (bits_1(&b)) { (void)bits_se(&b); (void)bits_se(&b); }
			if (bits_1(&b)) for (int k = 0; k < 4; k++) (void)bits_se(&b);
		}
	}
	if (s->ref_idc && s->idr) { (void)bits_1(&b); s->long_first = bits_1(&b); }
	else if (s->ref_idc && (s->adaptive = bits_1(&b))) {
		for (;;) {
			const uint32_t op = bits_ue(&b);
			if (!op) break;
			if (op > 6 || s->mmcos == 35 || b.bad) return false;
			s->mmco[s->mmcos].op = op;
			if (op != 5) s->mmco[s->mmcos].a = bits_ue(&b);
			if (op == 3) s->mmco[s->mmcos].b = bits_ue(&b);
			s->mmcos++;
		}
	}
	return !b.bad;
}

static inline int h264_keeps(const struct h264_sps *q) { return q->s.max_num_ref_frames ? q->s.max_num_ref_frames : 1; }

/* Room for one more by the usual rule: the oldest short one goes. */
static inline void h264_slide(struct h264 *h, const struct h264_sps *q, int32_t frame_num)
{
	for (;;) {
		int n = 0; struct h264_ref *old = NULL;
		for (int i = 0; i < 17; i++) {
			struct h264_ref *r = &h->ref[i];
			if (!r->used) continue;
			n++;
			if (r->longer) continue;
			r->wrap = r->frame_num > frame_num ? r->frame_num - (16 << q->s.log2_max_frame_num_minus4) : r->frame_num;
			if (!old || r->wrap < old->wrap) old = r;
		}
		if (n < h264_keeps(q)) return;
		if (!old) for (int i = 0; i < 17 && !old; i++) if (h->ref[i].used) old = &h->ref[i];  /* a broken stream: all long */
		old->used = false;
	}
}
static inline struct h264_ref *h264_free(struct h264 *h) { for (int i = 0; i < 17; i++) if (!h->ref[i].used) return &h->ref[i]; return NULL; }

/* Before a picture is decoded: its order numbers in h->poc, and frames the stream left out. */
static inline void h264_begin(struct h264 *h, const struct h264_slice *s)
{
	const struct h264_sps *q = &h->sps[h->pps[s->pps].s.seq_parameter_set_id];
	const int32_t most = 16 << q->s.log2_max_frame_num_minus4;
	if (s->idr) {
		for (int i = 0; i < 17; i++) h->ref[i].used = false;
		h->prev_msb = h->prev_lsb = h->prev_frame_num = h->prev_ref_frame_num = h->prev_offset = 0; h->prev_five = false;
	} else if ((int32_t)s->frame_num != h->prev_ref_frame_num && (int32_t)s->frame_num != (h->prev_ref_frame_num + 1) % most) {
		int32_t gap = ((int32_t)s->frame_num - h->prev_ref_frame_num - 1 + most) % most, n = gap > 16 ? 16 : gap;
		for (int32_t k = n; k > 0; k--) {
			const int32_t f = ((int32_t)s->frame_num - k + most) % most;
			h264_slide(h, q, f);
			struct h264_ref *r = h264_free(h);
			*r = (struct h264_ref){.used = true, .missing = true, .frame_num = f, .slot = -1};
			if (f < h->prev_frame_num) h->prev_offset += most;
			h->prev_frame_num = h->prev_ref_frame_num = f;
		}
	}
	if (q->s.pic_order_cnt_type == 0) {
		const int32_t range = 16 << q->s.log2_max_pic_order_cnt_lsb_minus4, lsb = (int32_t)s->lsb;
		int32_t msb = h->prev_msb;
		if (lsb < h->prev_lsb && h->prev_lsb - lsb >= range / 2) msb += range;
		else if (lsb > h->prev_lsb && lsb - h->prev_lsb > range / 2) msb -= range;
		h->poc[0] = msb + lsb; h->poc[1] = h->poc[0] + s->delta_bottom;
		if (s->ref_idc) { h->prev_msb = msb; h->prev_lsb = lsb; }
		return;
	}
	const int32_t offset = s->idr ? 0 : h->prev_offset + (h->prev_frame_num > (int32_t)s->frame_num ? most : 0);
	if (q->s.pic_order_cnt_type == 2) {
		h->poc[0] = h->poc[1] = s->idr ? 0 : 2 * (offset + (int32_t)s->frame_num) - (s->ref_idc ? 0 : 1);
	} else {
		const int32_t count = q->s.num_ref_frames_in_pic_order_cnt_cycle;
		int32_t n = count ? offset + (int32_t)s->frame_num : 0, sum = 0, want = 0;
		if (!s->ref_idc && n > 0) n--;
		for (int32_t i = 0; i < count; i++) sum += q->cycle[i];
		if (n > 0) { want = (n - 1) / count * sum; for (int32_t i = 0; i <= (n - 1) % count; i++) want += q->cycle[i]; }
		if (!s->ref_idc) want += q->s.offset_for_non_ref_pic;
		h->poc[0] = want + s->delta[0]; h->poc[1] = h->poc[0] + q->s.offset_for_top_to_bottom_field + s->delta[1];
	}
	h->prev_offset = offset;
}

/* After it: which pictures are kept. `slot`: where this one is. */
static inline void h264_end(struct h264 *h, const struct h264_slice *s, int slot)
{
	const struct h264_sps *q = &h->sps[h->pps[s->pps].s.seq_parameter_set_id];
	struct h264_ref now = {.used = true, .frame_num = (int32_t)s->frame_num, .slot = slot, .poc = {h->poc[0], h->poc[1]}};
	bool five = false;
	h->prev_frame_num = (int32_t)s->frame_num;
	if (!s->ref_idc) return;
	h->prev_ref_frame_num = (int32_t)s->frame_num;
	if (s->idr) now.longer = s->long_first;
	else if (!s->adaptive) h264_slide(h, q, now.frame_num);
	else for (uint32_t k = 0; k < s->mmcos; k++) {
		const uint32_t op = s->mmco[k].op, a = s->mmco[k].a;
		for (int i = 0; i < 17; i++) {
			struct h264_ref *r = &h->ref[i];
			if (!r->used) continue;
			r->wrap = r->frame_num > now.frame_num ? r->frame_num - (16 << q->s.log2_max_frame_num_minus4) : r->frame_num;
			if (op == 1 && !r->longer && r->wrap == now.frame_num - (int32_t)a - 1) r->used = false;
			if (op == 2 && r->longer && r->long_idx == (int32_t)a) r->used = false;
			if (op == 3 && r->longer && r->long_idx == (int32_t)s->mmco[k].b) r->used = false;
			if (op == 4 && r->longer && r->long_idx >= (int32_t)a) r->used = false;
			if (op == 5) r->used = false;
			if (op == 6 && r->longer && r->long_idx == (int32_t)a) r->used = false;
		}
		if (op == 3) for (int i = 0; i < 17; i++) {
			struct h264_ref *r = &h->ref[i];
			if (r->used && !r->longer && r->wrap == now.frame_num - (int32_t)a - 1) { r->longer = true; r->long_idx = (int32_t)s->mmco[k].b; break; }
		}
		if (op == 6) { now.longer = true; now.long_idx = (int32_t)a; }
		five |= op == 5;
	}
	if (five) {
		const int32_t least = now.poc[0] < now.poc[1] ? now.poc[0] : now.poc[1];
		now.poc[0] -= least; now.poc[1] -= least; now.frame_num = 0;
		h->prev_msb = 0; h->prev_lsb = now.poc[0]; h->prev_frame_num = h->prev_ref_frame_num = h->prev_offset = 0;
	}
	struct h264_ref *to = h264_free(h);
	if (!to) { h264_slide(h, q, now.frame_num); to = h264_free(h); }
	*to = now;
}
