#include "decode.h"
#include "h264.h"
#include "vp9.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>
#include <vk_video/vulkan_video_codec_h264std_decode.h>
#include <vk_video/vulkan_video_codec_vp9std_decode.h>

#define CALLS(X) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceQueueFamilyProperties2) X(vkGetPhysicalDeviceMemoryProperties) X(vkCreateDevice) \
	X(vkGetPhysicalDeviceVideoCapabilitiesKHR) X(vkGetDeviceProcAddr) X(vkDestroyInstance)
#define DEVICE(X) X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) \
	X(vkEndCommandBuffer) X(vkQueueSubmit) X(vkCreateFence) X(vkDestroyFence) X(vkWaitForFences) X(vkResetFences) X(vkCreateImage) X(vkDestroyImage) \
	X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) X(vkDestroyImageView) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) \
	X(vkBindBufferMemory) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkCmdPipelineBarrier) X(vkCmdCopyImageToBuffer) X(vkCreateVideoSessionKHR) \
	X(vkDestroyVideoSessionKHR) X(vkGetVideoSessionMemoryRequirementsKHR) X(vkBindVideoSessionMemoryKHR) X(vkCreateVideoSessionParametersKHR) \
	X(vkDestroyVideoSessionParametersKHR) X(vkCmdBeginVideoCodingKHR) X(vkCmdEndVideoCodingKHR) X(vkCmdControlVideoCodingKHR) X(vkCmdDecodeVideoKHR) X(vkDeviceWaitIdle)

enum { SLOTS = 17, SLOTS9 = 9, SLICES = 512, MEMORIES = 32 };
struct buffer { VkBuffer it; VkDeviceMemory memory; uint8_t *at; size_t size; };
struct blade_decoder {
	void *library; char error[160]; bool broken;
	VkInstance instance; VkPhysicalDevice chip; VkDevice device; VkQueue queue[2]; uint32_t family; VkPhysicalDeviceMemoryProperties kinds;
	VkCommandPool pool[2]; VkCommandBuffer list[2]; VkFence fence;
#define X(n) PFN_##n n;
	CALLS(X) DEVICE(X)
#undef X
	VkVideoSessionKHR session; VkVideoSessionParametersKHR parameters; VkDeviceMemory session_memory[MEMORIES]; uint32_t session_memories;
	VkImage image[SLOTS]; VkDeviceMemory image_memory[SLOTS]; VkImageView view[SLOTS];
	uint32_t width, height, pps; bool fresh, seen[SLOTS]; struct h264_sps active_sps; struct h264_pps active_pps;
	struct buffer stream, picture;
	struct h264 h;
	bool vp9; struct vp9 v;                            /* one kind of video for each decoder, settled by its first picture */
};

static const VkVideoDecodeUsageInfoKHR use = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR, .videoUsageHints = VK_VIDEO_DECODE_USAGE_STREAMING_BIT_KHR};
static const VkVideoDecodeH264ProfileInfoKHR kind = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR, .pNext = &use,
	.stdProfileIdc = STD_VIDEO_H264_PROFILE_IDC_HIGH, .pictureLayout = VK_VIDEO_DECODE_H264_PICTURE_LAYOUT_PROGRESSIVE_KHR};
static const VkVideoProfileInfoKHR profile = {.sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR, .pNext = &kind, .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR,
	.chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR, .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR, .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR};
static const VkVideoProfileListInfoKHR profiles = {.sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_LIST_INFO_KHR, .profileCount = 1, .pProfiles = &profile};

static const VkVideoDecodeVP9ProfileInfoKHR kind9 = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_VP9_PROFILE_INFO_KHR, .pNext = &use, .stdProfile = STD_VIDEO_VP9_PROFILE_0};
static const VkVideoProfileInfoKHR profile9 = {.sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR, .pNext = &kind9, .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_VP9_BIT_KHR,
	.chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR, .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR, .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR};
static const VkVideoProfileListInfoKHR profiles9 = {.sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_LIST_INFO_KHR, .profileCount = 1, .pProfiles = &profile9};

static bool fail(struct blade_decoder *d, const char *what, int code) { snprintf(d->error, sizeof(d->error), "%s (%d)", what, code); return false; }
#define TRY(what, call) do { const VkResult r_ = (call); if (r_ != VK_SUCCESS) return fail(d, what, r_); } while (0)
const char *blade_decoder_error(const struct blade_decoder *d) { return d->error; }
bool blade_decoder_broken(const struct blade_decoder *d) { return d->broken; }

static bool memory(struct blade_decoder *d, const VkMemoryRequirements *need, bool seen, VkDeviceMemory *out)
{
	const VkMemoryPropertyFlags want = seen ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : 0, best = want | (seen ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0);
	int type = -1;
	for (uint32_t i = 0; i < d->kinds.memoryTypeCount; i++) {
		const VkMemoryPropertyFlags f = d->kinds.memoryTypes[i].propertyFlags;
		if (!(need->memoryTypeBits >> i & 1) || (f & want) != want || (f & VK_MEMORY_PROPERTY_PROTECTED_BIT)) continue;
		if (type < 0 || ((f & best) == best && (d->kinds.memoryTypes[type].propertyFlags & best) != best)) type = (int)i;
	}
	if (type < 0) return fail(d, "no fitting memory", 0);
	const VkMemoryAllocateInfo a = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = need->size, .memoryTypeIndex = (uint32_t)type};
	TRY("memory", d->vkAllocateMemory(d->device, &a, NULL, out));
	return true;
}

static void buffer_free(struct blade_decoder *d, struct buffer *b)
{
	if (b->it) d->vkDestroyBuffer(d->device, b->it, NULL);
	if (b->memory) d->vkFreeMemory(d->device, b->memory, NULL);
	memset(b, 0, sizeof(*b));
}
static bool buffer_make(struct blade_decoder *d, struct buffer *b, size_t size, VkBufferUsageFlags usage, bool video)
{
	if (b->size >= size) return true;
	buffer_free(d, b);
	const VkBufferCreateInfo c = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = video ? d->vp9 ? &profiles9 : &profiles : NULL, .size = size, .usage = usage};
	TRY("buffer", d->vkCreateBuffer(d->device, &c, NULL, &b->it));
	VkMemoryRequirements need;
	d->vkGetBufferMemoryRequirements(d->device, b->it, &need);
	if (!memory(d, &need, true, &b->memory)) return false;
	TRY("buffer memory", d->vkBindBufferMemory(d->device, b->it, b->memory, 0));
	TRY("map", d->vkMapMemory(d->device, b->memory, 0, VK_WHOLE_SIZE, 0, (void **)&b->at));
	b->size = size;
	return true;
}

static void session_free(struct blade_decoder *d)
{
	d->vkDeviceWaitIdle(d->device);
	for (int i = 0; i < SLOTS; i++) {
		if (d->view[i]) d->vkDestroyImageView(d->device, d->view[i], NULL);
		if (d->image[i]) d->vkDestroyImage(d->device, d->image[i], NULL);
		if (d->image_memory[i]) d->vkFreeMemory(d->device, d->image_memory[i], NULL);
		d->view[i] = VK_NULL_HANDLE; d->image[i] = VK_NULL_HANDLE; d->image_memory[i] = VK_NULL_HANDLE; d->seen[i] = false;
	}
	if (d->parameters) d->vkDestroyVideoSessionParametersKHR(d->device, d->parameters, NULL);
	if (d->session) d->vkDestroyVideoSessionKHR(d->device, d->session, NULL);
	for (uint32_t i = 0; i < d->session_memories; i++) if (d->session_memory[i]) d->vkFreeMemory(d->device, d->session_memory[i], NULL);
	memset(d->session_memory, 0, sizeof(d->session_memory));
	d->parameters = VK_NULL_HANDLE; d->session = VK_NULL_HANDLE; d->session_memories = 0; d->width = d->height = 0;
}

static bool session_make(struct blade_decoder *d, uint32_t width, uint32_t height)
{
	static const VkExtensionProperties header = {VK_STD_VULKAN_VIDEO_CODEC_H264_DECODE_EXTENSION_NAME, VK_STD_VULKAN_VIDEO_CODEC_H264_DECODE_SPEC_VERSION};
	static const VkExtensionProperties header9 = {VK_STD_VULKAN_VIDEO_CODEC_VP9_DECODE_EXTENSION_NAME, VK_STD_VULKAN_VIDEO_CODEC_VP9_DECODE_SPEC_VERSION};
	const VkFormat nv12 = VK_FORMAT_G8_B8R8_2PLANE_420_UNORM;
	session_free(d);
	const VkVideoSessionCreateInfoKHR c = {.sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_CREATE_INFO_KHR, .queueFamilyIndex = d->family, .pVideoProfile = d->vp9 ? &profile9 : &profile, .pictureFormat = nv12,
		.maxCodedExtent = {width, height}, .referencePictureFormat = nv12, .maxDpbSlots = d->vp9 ? SLOTS9 : SLOTS, .maxActiveReferencePictures = d->vp9 ? 3 : 16, .pStdHeaderVersion = d->vp9 ? &header9 : &header};
	TRY("session", d->vkCreateVideoSessionKHR(d->device, &c, NULL, &d->session));
	VkVideoSessionMemoryRequirementsKHR need[MEMORIES] = {0};                 /* H.264 takes 4, VP9 19 */
	VkBindVideoSessionMemoryInfoKHR bind[MEMORIES] = {0};
	uint32_t n = MEMORIES;
	for (int i = 0; i < MEMORIES; i++) need[i].sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_MEMORY_REQUIREMENTS_KHR;
	TRY("session memory", d->vkGetVideoSessionMemoryRequirementsKHR(d->device, d->session, &n, need));
	d->session_memories = n;
	for (uint32_t i = 0; i < n; i++) {
		if (!memory(d, &need[i].memoryRequirements, false, &d->session_memory[i])) return false;
		bind[i] = (VkBindVideoSessionMemoryInfoKHR){.sType = VK_STRUCTURE_TYPE_BIND_VIDEO_SESSION_MEMORY_INFO_KHR, .memoryBindIndex = need[i].memoryBindIndex,
			.memory = d->session_memory[i], .memorySize = need[i].memoryRequirements.size};
	}
	TRY("session bind", d->vkBindVideoSessionMemoryKHR(d->device, d->session, n, bind));
	const uint32_t both[2] = {0, d->family};
	for (int i = 0; i < (d->vp9 ? SLOTS9 : SLOTS); i++) {
		const VkImageCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = d->vp9 ? &profiles9 : &profiles, .imageType = VK_IMAGE_TYPE_2D, .format = nv12, .extent = {width, height, 1},
			.mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .sharingMode = VK_SHARING_MODE_CONCURRENT, .queueFamilyIndexCount = 2,
			.pQueueFamilyIndices = both, .usage = VK_IMAGE_USAGE_VIDEO_DECODE_DST_BIT_KHR | VK_IMAGE_USAGE_VIDEO_DECODE_DPB_BIT_KHR | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
		VkMemoryRequirements m;
		TRY("picture", d->vkCreateImage(d->device, &ic, NULL, &d->image[i]));
		d->vkGetImageMemoryRequirements(d->device, d->image[i], &m);
		if (!memory(d, &m, false, &d->image_memory[i])) return false;
		TRY("picture memory", d->vkBindImageMemory(d->device, d->image[i], d->image_memory[i], 0));
		const VkImageViewCreateInfo vc = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = d->image[i], .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = nv12,
			.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
		TRY("picture view", d->vkCreateImageView(d->device, &vc, NULL, &d->view[i]));
	}
	if (!buffer_make(d, &d->picture, (size_t)width * height * 3 / 2, VK_BUFFER_USAGE_TRANSFER_DST_BIT, false)) return false;
	d->width = width; d->height = height; d->fresh = true;
	return true;
}

/* The two sets this picture uses; made again only when they changed. */
static bool parameters_make(struct blade_decoder *d, uint32_t pps)
{
	const struct h264_pps *p = &d->h.pps[pps];
	const struct h264_sps *s = &d->h.sps[p->s.seq_parameter_set_id];
	if (d->parameters && !memcmp(&d->active_sps, s, sizeof(*s)) && !memcmp(&d->active_pps, p, sizeof(*p))) return true;
	d->active_sps = *s; d->active_pps = *p;
	StdVideoH264SequenceParameterSet ss = d->active_sps.s;
	StdVideoH264PictureParameterSet ps = d->active_pps.s;
	ss.pOffsetForRefFrame = d->active_sps.cycle;
	ss.pScalingLists = ss.flags.seq_scaling_matrix_present_flag ? &d->active_sps.lists : NULL;
	ps.pScalingLists = ps.flags.pic_scaling_matrix_present_flag ? &d->active_pps.lists : NULL;
	const VkVideoDecodeH264SessionParametersAddInfoKHR add = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_SESSION_PARAMETERS_ADD_INFO_KHR, .stdSPSCount = 1, .pStdSPSs = &ss, .stdPPSCount = 1, .pStdPPSs = &ps};
	const VkVideoDecodeH264SessionParametersCreateInfoKHR h = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_SESSION_PARAMETERS_CREATE_INFO_KHR, .maxStdSPSCount = 1, .maxStdPPSCount = 1, .pParametersAddInfo = &add};
	const VkVideoSessionParametersCreateInfoKHR c = {.sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_PARAMETERS_CREATE_INFO_KHR, .pNext = &h, .videoSession = d->session};
	if (d->parameters) d->vkDestroyVideoSessionParametersKHR(d->device, d->parameters, NULL);
	d->parameters = VK_NULL_HANDLE;
	TRY("parameters", d->vkCreateVideoSessionParametersKHR(d->device, &c, NULL, &d->parameters));
	return true;
}

static bool run(struct blade_decoder *d, int which)
{
	const VkSubmitInfo s = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &d->list[which]};
	TRY("list", d->vkEndCommandBuffer(d->list[which]));
	TRY("fence", d->vkResetFences(d->device, 1, &d->fence));
	d->broken = true;
	TRY("send", d->vkQueueSubmit(d->queue[which], 1, &s, d->fence));
	TRY("wait", d->vkWaitForFences(d->device, 1, &d->fence, VK_TRUE, 10000000000ull));
	d->broken = false;
	return true;
}
static void barrier(struct blade_decoder *d, int which, int slot, VkImageLayout from, VkImageLayout to)
{
	const VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
		.oldLayout = from, .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = d->image[slot],
		.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
	d->vkCmdPipelineBarrier(d->list[which], VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
}

/* The decoded picture into memory the processor reads. */
static bool fetch(struct blade_decoder *d, int slot)
{
	const VkCommandBufferBeginInfo once = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
	TRY("list", d->vkBeginCommandBuffer(d->list[0], &once));
	barrier(d, 0, slot, VK_IMAGE_LAYOUT_VIDEO_DECODE_DPB_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	const VkBufferImageCopy part[2] = {{.imageSubresource = {VK_IMAGE_ASPECT_PLANE_0_BIT, 0, 0, 1}, .imageExtent = {d->width, d->height, 1}},
		{.bufferOffset = (VkDeviceSize)d->width * d->height, .imageSubresource = {VK_IMAGE_ASPECT_PLANE_1_BIT, 0, 0, 1}, .imageExtent = {d->width / 2, d->height / 2, 1}}};
	d->vkCmdCopyImageToBuffer(d->list[0], d->image[slot], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, d->picture.it, 2, part);
	barrier(d, 0, slot, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_VIDEO_DECODE_DPB_KHR);
	if (!run(d, 0)) return false;
	return true;
}

bool blade_decoder_headers(struct blade_decoder *d, const uint8_t *nal, size_t size)
{
	if (!size || size > 65536) return fail(d, "header size", 0);
	const int type = nal[0] & 31;
	const bool good = type == 7 ? h264_sps_read(&d->h, nal, (uint32_t)size) : type == 8 ? h264_pps_read(&d->h, nal, (uint32_t)size) : true;
	return good || fail(d, type == 7 ? "this kind of H.264 is not supported" : "picture settings not supported", type);
}

bool blade_decoder_picture(struct blade_decoder *d, const uint8_t *data, size_t size, int length_bytes, struct blade_picture *out)
{
	struct h264_slice first, other;
	uint32_t offset[SLICES], slices = 0;
	size_t at = 0, used = 0;
	bool intra = true;

	if (d->broken) return fail(d, "the chip did not answer before", 0);
	if (d->vp9) return fail(d, "this decoder is used for VP9", 0);
	if (length_bytes < 1 || length_bytes > 4 || size > 64u << 20) return fail(d, "sample", 0);
	if (!buffer_make(d, &d->stream, ((size * 4 + 65536) | 65535) + 1, VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR, true)) return false;
	while (at + (size_t)length_bytes <= size) {
		size_t n = 0;
		for (int i = 0; i < length_bytes; i++) n = n << 8 | data[at++];
		if (n > size - at) return fail(d, "sample cut off", 0);
		const uint8_t *nal = data + at;
		at += n;
		if (!n) continue;
		const int type = nal[0] & 31;
		if ((type == 7 || type == 8) && !blade_decoder_headers(d, nal, n)) return false;
		if (type != 1 && type != 5) continue;
		if (slices == SLICES || !h264_slice_read(&d->h, nal, (uint32_t)n, slices ? &other : &first)) return fail(d, "slice", (int)slices);
		if (slices && other.pps != first.pps) return fail(d, "two picture settings in one picture", 0);
		intra &= (slices ? other.type : first.type) == 2;
		if (used + n + 3 > d->stream.size) return fail(d, "too many slices", 0);
		offset[slices++] = (uint32_t)used;
		memcpy(d->stream.at + used, "\0\0\1", 3);
		memcpy(d->stream.at + used + 3, nal, n);
		used += n + 3;
	}
	if (!slices) return fail(d, "no picture in the sample", 0);
	const struct h264_pps *p = &d->h.pps[first.pps];
	const struct h264_sps *q = &d->h.sps[p->s.seq_parameter_set_id];
	if (q->width != d->width || q->height != d->height) {
		if (!first.idr) return fail(d, "a new size without a new start", 0);
		if (!session_make(d, q->width, q->height)) return false;
	}
	if (!parameters_make(d, first.pps)) return false;
	h264_begin(&d->h, &first);

	/* A place that holds nothing any more. The references in use fill at most 16 of 17. */
	bool busy[SLOTS] = {false};
	for (int i = 0; i < 17; i++) if (d->h.ref[i].used && !d->h.ref[i].missing) busy[d->h.ref[i].slot] = true;
	int slot = 0;
	while (slot < SLOTS && busy[slot]) slot++;
	if (slot == SLOTS) return fail(d, "no free picture", 0);

	VkVideoPictureResourceInfoKHR place[SLOTS];
	VkVideoReferenceSlotInfoKHR ref[SLOTS];
	StdVideoDecodeH264ReferenceInfo std[SLOTS] = {0};
	VkVideoDecodeH264DpbSlotInfoKHR info[SLOTS];
	uint32_t n = 0;
	for (int i = 0; i <= 17; i++) {
		const struct h264_ref *r = i < 17 ? &d->h.ref[i] : NULL;
		if (r && (!r->used || r->missing)) continue;
		if (n == SLOTS) return fail(d, "references", (int)n);
		if (r) {
			std[n].flags.used_for_long_term_reference = r->longer; std[n].FrameNum = (uint16_t)(r->longer ? r->long_idx : r->frame_num);
			std[n].PicOrderCnt[0] = r->poc[0]; std[n].PicOrderCnt[1] = r->poc[1];
		} else {
			std[n].FrameNum = (uint16_t)first.frame_num; std[n].PicOrderCnt[0] = d->h.poc[0]; std[n].PicOrderCnt[1] = d->h.poc[1];
		}
		place[n] = (VkVideoPictureResourceInfoKHR){.sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR, .codedExtent = {d->width, d->height}, .imageViewBinding = d->view[r ? r->slot : slot]};
		info[n] = (VkVideoDecodeH264DpbSlotInfoKHR){.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_DPB_SLOT_INFO_KHR, .pStdReferenceInfo = &std[n]};
		ref[n] = (VkVideoReferenceSlotInfoKHR){.sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR, .pNext = &info[n], .slotIndex = r ? r->slot : -1, .pPictureResource = &place[n]};
		n++;
	}
	VkVideoReferenceSlotInfoKHR setup = ref[n - 1];
	setup.slotIndex = slot;

	StdVideoDecodeH264PictureInfo pic = {.seq_parameter_set_id = p->s.seq_parameter_set_id, .pic_parameter_set_id = (uint8_t)first.pps, .frame_num = (uint16_t)first.frame_num,
		.idr_pic_id = (uint16_t)first.idr_id, .PicOrderCnt = {d->h.poc[0], d->h.poc[1]}};
	pic.flags.is_intra = intra; pic.flags.IdrPicFlag = first.idr; pic.flags.is_reference = first.ref_idc != 0;
	const VkVideoDecodeH264PictureInfoKHR hp = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PICTURE_INFO_KHR, .pStdPictureInfo = &pic, .sliceCount = slices, .pSliceOffsets = offset};
	size_t padded = (used + 63) & ~(size_t)63;
	memset(d->stream.at + used, 0, padded - used);
	const VkVideoDecodeInfoKHR dec = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR, .pNext = &hp, .srcBuffer = d->stream.it, .srcBufferRange = padded, .dstPictureResource = place[n - 1],
		.pSetupReferenceSlot = &setup, .referenceSlotCount = n - 1, .pReferenceSlots = ref};
	const VkVideoBeginCodingInfoKHR begin = {.sType = VK_STRUCTURE_TYPE_VIDEO_BEGIN_CODING_INFO_KHR, .videoSession = d->session, .videoSessionParameters = d->parameters, .referenceSlotCount = n, .pReferenceSlots = ref};
	const VkVideoEndCodingInfoKHR end = {.sType = VK_STRUCTURE_TYPE_VIDEO_END_CODING_INFO_KHR};
	const VkVideoCodingControlInfoKHR reset = {.sType = VK_STRUCTURE_TYPE_VIDEO_CODING_CONTROL_INFO_KHR, .flags = VK_VIDEO_CODING_CONTROL_RESET_BIT_KHR};
	const VkCommandBufferBeginInfo once = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};

	TRY("list", d->vkBeginCommandBuffer(d->list[1], &once));
	for (int i = 0; i < SLOTS; i++) if (!d->seen[i]) { barrier(d, 1, i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_VIDEO_DECODE_DPB_KHR); d->seen[i] = true; }
	d->vkCmdBeginVideoCodingKHR(d->list[1], &begin);
	if (d->fresh) d->vkCmdControlVideoCodingKHR(d->list[1], &reset);
	d->fresh = false;
	d->vkCmdDecodeVideoKHR(d->list[1], &dec);
	d->vkCmdEndVideoCodingKHR(d->list[1], &end);
	if (!run(d, 1)) return false;
	h264_end(&d->h, &first, slot);

	if (!fetch(d, slot)) return false;
	*out = (struct blade_picture){.width = q->width - q->left - q->right, .height = q->height - q->top - q->bottom, .left = q->left, .top = q->top, .pitch = d->width,
		.luma = d->picture.at + (size_t)q->top * d->width + q->left, .chroma = d->picture.at + (size_t)d->width * d->height + (size_t)q->top / 2 * d->width + q->left};
	return true;
}

/* One VP9 packet: every picture in it, of which at most one is shown. shown = false: decoded, nothing to show. */
static bool vp9_one(struct blade_decoder *d, const uint8_t *data, uint32_t size, struct blade_picture *out, bool *shown)
{
	struct vp9_frame f;
	int slot;
	if (!vp9_read(&d->v, data, size, &f)) return fail(d, "this kind of VP9 is not supported", (int)size);
	if (f.existing) {
		slot = d->v.ref[f.existing_ref].slot; f.width = d->v.ref[f.existing_ref].width; f.height = d->v.ref[f.existing_ref].height;
	} else {
		const uint32_t width = (f.width + 63) & ~63u, height = (f.height + 63) & ~63u;
		if (f.width > 4096 || f.height > 4096) return fail(d, "too large", (int)f.width);
		if (width != d->width || height != d->height) {
			if (!f.key) return fail(d, "a new size without a new start", 0);
			if (!session_make(d, width, height)) return false;
			memset(d->v.ref, 0, sizeof(d->v.ref));
		}
		if (!f.key && !f.intra_only) for (int i = 0; i < 3; i++)                /* a reference of another size would have to be scaled: not tried on this chip */
			if (d->v.ref[f.ref[i]].width != f.width || d->v.ref[f.ref[i]].height != f.height) return fail(d, "a reference of another size", 0);
		bool busy[SLOTS9] = {false};
		for (int i = 0; i < 8; i++) if (d->v.ref[i].used) busy[d->v.ref[i].slot] = true;
		for (slot = 0; slot < SLOTS9 && busy[slot];) slot++;
		if (slot == SLOTS9) return fail(d, "no free picture", 0);

		/* the three references by name, each place named once, and last the new picture */
		VkVideoPictureResourceInfoKHR place[4];
		VkVideoReferenceSlotInfoKHR ref[4];
		int32_t names[VK_MAX_VIDEO_VP9_REFERENCES_PER_FRAME_KHR] = {-1, -1, -1};
		uint32_t n = 0;
		for (int i = 0; i <= 3; i++) {
			if (i < 3 && (f.key || f.intra_only)) continue;
			const int s = i < 3 ? d->v.ref[f.ref[i]].slot : slot;
			bool there = false;
			if (i < 3) { names[i] = s; for (uint32_t k = 0; k < n; k++) there |= ref[k].slotIndex == s; }
			if (there) continue;
			place[n] = (VkVideoPictureResourceInfoKHR){.sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR, .codedExtent = {f.width, f.height}, .imageViewBinding = d->view[s]};
			ref[n] = (VkVideoReferenceSlotInfoKHR){.sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR, .slotIndex = i < 3 ? s : -1, .pPictureResource = &place[n]};
			n++;
		}
		VkVideoReferenceSlotInfoKHR setup = ref[n - 1];
		setup.slotIndex = slot;
		if (!buffer_make(d, &d->stream, ((size * (size_t)2 + 65536) | 65535) + 1, VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR, true)) return false;
		const size_t padded = ((size_t)size + 63) & ~(size_t)63;
		memcpy(d->stream.at, data, size); memset(d->stream.at + size, 0, padded - size);
		/* The library adds a segment's difference to the picture's value without keeping it in range: hand it finished values. */
		StdVideoVP9Segmentation seg = f.seg;
		if (f.pic.flags.segmentation_enabled && !seg.flags.segmentation_abs_or_delta_update) {
			for (int i = 0; i < 8; i++) for (int k = 0; k < 2; k++) if (seg.FeatureEnabled[i] >> k & 1) {
				const int most = k ? 63 : 255, value = (k ? f.filter.loop_filter_level : f.pic.base_q_idx) + seg.FeatureData[i][k];
				seg.FeatureData[i][k] = (int16_t)(value < 0 ? 0 : value > most ? most : value);
			}
			seg.flags.segmentation_abs_or_delta_update = 1;
		}
		f.pic.pColorConfig = &f.colour; f.pic.pLoopFilter = &f.filter; f.pic.pSegmentation = f.pic.flags.segmentation_enabled ? &seg : NULL;
		VkVideoDecodeVP9PictureInfoKHR p9 = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_VP9_PICTURE_INFO_KHR, .pStdPictureInfo = &f.pic, .uncompressedHeaderOffset = 0,
			.compressedHeaderOffset = f.header, .tilesOffset = f.header + f.first};
		memcpy(p9.referenceNameSlotIndices, names, sizeof(names));
		const VkVideoDecodeInfoKHR dec = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR, .pNext = &p9, .srcBuffer = d->stream.it, .srcBufferRange = padded, .dstPictureResource = place[n - 1],
			.pSetupReferenceSlot = &setup, .referenceSlotCount = n - 1, .pReferenceSlots = ref};
		const VkVideoBeginCodingInfoKHR begin = {.sType = VK_STRUCTURE_TYPE_VIDEO_BEGIN_CODING_INFO_KHR, .videoSession = d->session, .referenceSlotCount = n, .pReferenceSlots = ref};
		const VkVideoEndCodingInfoKHR end = {.sType = VK_STRUCTURE_TYPE_VIDEO_END_CODING_INFO_KHR};
		const VkVideoCodingControlInfoKHR reset = {.sType = VK_STRUCTURE_TYPE_VIDEO_CODING_CONTROL_INFO_KHR, .flags = VK_VIDEO_CODING_CONTROL_RESET_BIT_KHR};
		const VkCommandBufferBeginInfo once = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
		TRY("list", d->vkBeginCommandBuffer(d->list[1], &once));
		for (int i = 0; i < SLOTS9; i++) if (!d->seen[i]) { barrier(d, 1, i, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_VIDEO_DECODE_DPB_KHR); d->seen[i] = true; }
		d->vkCmdBeginVideoCodingKHR(d->list[1], &begin);
		if (d->fresh) d->vkCmdControlVideoCodingKHR(d->list[1], &reset);
		d->fresh = false;
		d->vkCmdDecodeVideoKHR(d->list[1], &dec);
		d->vkCmdEndVideoCodingKHR(d->list[1], &end);
		if (!run(d, 1)) return false;
		vp9_done(&d->v, &f, slot);
	}
	if (!f.show) return true;
	if (!fetch(d, slot)) return false;
	*shown = true;
	*out = (struct blade_picture){.width = f.width, .height = f.height, .pitch = d->width, .luma = d->picture.at, .chroma = d->picture.at + (size_t)d->width * d->height};
	return true;
}
bool blade_decoder_vp9(struct blade_decoder *d, const uint8_t *data, size_t size, struct blade_picture *out, bool *shown)
{
	uint32_t part[8], at = 0;
	*shown = false;
	if (d->broken) return fail(d, "the chip did not answer before", 0);
	if (d->session && !d->vp9) return fail(d, "this decoder is used for H.264", 0);
	d->vp9 = true;
	const int n = size > 64u << 20 ? 0 : vp9_split(data, (uint32_t)size, part);
	if (!n) return fail(d, "sample", 0);
	for (int i = 0; i < n; at += part[i++]) if (part[i] && !vp9_one(d, data + at, part[i], out, shown)) return false;
	return true;
}

static bool open_device(struct blade_decoder *d, const char *library)
{
	const char *names[] = {VK_KHR_VIDEO_QUEUE_EXTENSION_NAME, VK_KHR_VIDEO_DECODE_QUEUE_EXTENSION_NAME};
	/* Mesa keeps this chip's decoder behind a switch, ANV_DEBUG=video-decode: the caller's business (plugin/system.c, or the test's environment) */
	if (!(d->library = dlopen(library, RTLD_NOW | RTLD_LOCAL))) return fail(d, "the graphics library does not load", 0);
	PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)dlsym(d->library, "vk_icdGetInstanceProcAddr");
	if (!get) return fail(d, "not the graphics library", 0);
	const VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "BladeVideo", .apiVersion = VK_API_VERSION_1_3};
	const VkInstanceCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
	const VkResult made = ((PFN_vkCreateInstance)get(NULL, "vkCreateInstance"))(&ic, NULL, &d->instance);
	TRY("instance", made);
#define X(n) if (!(d->n = (PFN_##n)get(d->instance, #n))) return fail(d, "missing " #n, 0);
	CALLS(X)
#undef X
	uint32_t n = 1;
	if (d->vkEnumeratePhysicalDevices(d->instance, &n, &d->chip) < 0 || !n) return fail(d, "no graphics", 0);
	d->vkGetPhysicalDeviceMemoryProperties(d->chip, &d->kinds);
	VkQueueFamilyProperties2 f[8] = {0};
	for (int i = 0; i < 8; i++) f[i].sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;
	n = 8;
	d->vkGetPhysicalDeviceQueueFamilyProperties2(d->chip, &n, f);
	for (uint32_t i = 1; i < n; i++) if (f[i].queueFamilyProperties.queueFlags & VK_QUEUE_VIDEO_DECODE_BIT_KHR) d->family = i;
	if (!d->family) return fail(d, "no video engine offered", 0);
	if (getenv("BLADE_VIDEO_LOOK")) return fail(d, "only looked: the video engine is offered, nothing was sent", (int)d->family);
	const float one = 1;
	const VkDeviceQueueCreateInfo qc[2] = {{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = 0, .queueCount = 1, .pQueuePriorities = &one},
		{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = d->family, .queueCount = 1, .pQueuePriorities = &one}};
	const VkPhysicalDeviceVulkan13Features f13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .synchronization2 = VK_TRUE};
	const VkPhysicalDeviceVulkan11Features f11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = (void *)(uintptr_t)&f13, .samplerYcbcrConversion = VK_TRUE};
	const VkDeviceCreateInfo dc = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f11, .queueCreateInfoCount = 2, .pQueueCreateInfos = qc, .enabledExtensionCount = 2, .ppEnabledExtensionNames = names};
	TRY("device", d->vkCreateDevice(d->chip, &dc, NULL, &d->device));
#define X(n) if (!(d->n = (PFN_##n)d->vkGetDeviceProcAddr(d->device, #n))) return fail(d, "missing " #n, 0);
	DEVICE(X)
#undef X
	for (uint32_t i = 0; i < 2; i++) {
		const uint32_t family = i ? d->family : 0;
		d->vkGetDeviceQueue(d->device, family, 0, &d->queue[i]);
		const VkCommandPoolCreateInfo pc = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family};
		TRY("pool", d->vkCreateCommandPool(d->device, &pc, NULL, &d->pool[i]));
		const VkCommandBufferAllocateInfo ac = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = d->pool[i], .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
		TRY("list", d->vkAllocateCommandBuffers(d->device, &ac, &d->list[i]));
	}
	const VkFenceCreateInfo fc = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
	TRY("fence", d->vkCreateFence(d->device, &fc, NULL, &d->fence));
	return true;
}

struct blade_decoder *blade_decoder_open(const char *library)
{
	struct blade_decoder *d = calloc(1, sizeof(*d));
	if (d) (void)open_device(d, library);                   /* blade_decoder_error says what went wrong */
	return d;
}
void blade_decoder_close(struct blade_decoder *d)
{
	if (!d) return;
	if (d->fence) {
		session_free(d);
		buffer_free(d, &d->stream); buffer_free(d, &d->picture);
		d->vkDestroyFence(d->device, d->fence, NULL);
		for (int i = 0; i < 2; i++) d->vkDestroyCommandPool(d->device, d->pool[i], NULL);
	}
	if (d->device && d->vkDestroyDevice) d->vkDestroyDevice(d->device, NULL);
	if (d->instance && d->vkDestroyInstance) d->vkDestroyInstance(d->instance, NULL);
	free(d);                                                 /* the library stays loaded: unloading Mesa is not safe */
}
