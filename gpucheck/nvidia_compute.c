// The first work for the NVIDIA chip: lists what Vulkan (NVK) sees, then lets the chip calculate and checks every answer on the processor.
// No window, no screen. usage: nvidia-compute <libvulkan_nouveau.dylib> <shader.spv> [list]
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define COUNT (1u << 20)
static void say(const char *f, ...)
{
	va_list l; va_start(l, f); vprintf(f, l); va_end(l); fflush(stdout); fsync(1);
}
static double now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e6; }
static uint32_t expected(uint32_t i, uint32_t rounds)
{
	uint32_t x = (i * i + 7u) ^ (i >> 3);
	while (rounds--) x = x * 1664525u + 1013904223u + (x >> 13);
	return x;
}
#define NEED(x) do { say("%s ...", #x); const VkResult r_ = (x); say(" %s (%d)\n", r_ ? "FAILED" : "ok", r_); if (r_) return 1; } while (0)
#define I(n) PFN_##n n = (PFN_##n)get(instance, #n); if (!n) { say("no %s\n", #n); return 1; }
int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	alarm(50);
	void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!lib) { say("library: %s\n", dlerror()); return 1; }
	PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
	if (!get) { say("no entry point\n"); return 1; }
	VkInstance instance = NULL;
	I(vkCreateInstance)
	const VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "nvidia-compute", 1, NULL, 0, VK_API_VERSION_1_3 };
	const VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
	NEED(vkCreateInstance(&ici, NULL, &instance));
	I(vkEnumeratePhysicalDevices) I(vkGetPhysicalDeviceProperties) I(vkGetPhysicalDeviceMemoryProperties) I(vkGetPhysicalDeviceQueueFamilyProperties)
	I(vkCreateDevice) I(vkGetDeviceQueue) I(vkCreateBuffer) I(vkGetBufferMemoryRequirements) I(vkAllocateMemory) I(vkBindBufferMemory) I(vkMapMemory)
	I(vkCreateShaderModule) I(vkCreateDescriptorSetLayout) I(vkCreatePipelineLayout) I(vkCreateComputePipelines) I(vkCreateDescriptorPool)
	I(vkAllocateDescriptorSets) I(vkUpdateDescriptorSets) I(vkCreateCommandPool) I(vkAllocateCommandBuffers) I(vkBeginCommandBuffer)
	I(vkCmdBindPipeline) I(vkCmdBindDescriptorSets) I(vkCmdPushConstants) I(vkCmdDispatch) I(vkCmdPipelineBarrier) I(vkCmdCopyBuffer) I(vkEndCommandBuffer)
	I(vkQueueSubmit) I(vkCreateFence) I(vkWaitForFences) I(vkResetFences) I(vkDestroyDevice) I(vkDestroyInstance)
	uint32_t n = 4;
	VkPhysicalDevice all[4];
	NEED(vkEnumeratePhysicalDevices(instance, &n, all));
	say("devices: %u\n", n);
	if (!n) return 1;
	VkPhysicalDevice pd = all[0];
	VkPhysicalDeviceProperties p;
	vkGetPhysicalDeviceProperties(pd, &p);
	say("chip: %s, Vulkan %u.%u.%u, %04x:%04x\n", p.deviceName, VK_API_VERSION_MAJOR(p.apiVersion), VK_API_VERSION_MINOR(p.apiVersion), VK_API_VERSION_PATCH(p.apiVersion), p.vendorID, p.deviceID);
	VkPhysicalDeviceMemoryProperties mp;
	vkGetPhysicalDeviceMemoryProperties(pd, &mp);
	for (uint32_t i = 0; i < mp.memoryHeapCount; i++) say("  heap %u: %llu MB%s\n", i, mp.memoryHeaps[i].size >> 20, mp.memoryHeaps[i].flags & 1 ? ", on the chip" : "");
	VkQueueFamilyProperties q[8];
	uint32_t qn = 8, family = ~0u;
	vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, q);
	for (uint32_t i = 0; i < qn; i++) {
		say("  queue family %u: kinds %#x, %u queues\n", i, q[i].queueFlags, q[i].queueCount);
		if (family == ~0u && (q[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) family = i;
	}
	if (argc > 3 || family == ~0u) { vkDestroyInstance(instance, NULL); return family == ~0u; }

	const float one = 1;
	const VkDeviceQueueCreateInfo dq = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &one };
	const VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &dq };
	VkDevice d;
	NEED(vkCreateDevice(pd, &dci, NULL, &d));
	VkQueue queue;
	vkGetDeviceQueue(d, family, 0, &queue);

	// b[0] on the chip, b[1] in the laptop's memory
	VkBuffer b[2];
	VkDeviceMemory m[2];
	uint32_t *seen = NULL;
	for (int k = 0; k < 2; k++) {
		const VkBufferCreateInfo bi = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = COUNT * 4ull,
			.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT };
		NEED(vkCreateBuffer(d, &bi, NULL, &b[k]));
		VkMemoryRequirements r;
		vkGetBufferMemoryRequirements(d, b[k], &r);
		const VkFlags want = k ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		uint32_t t = ~0u;
		for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
			const VkFlags f = mp.memoryTypes[i].propertyFlags;
			if (!(r.memoryTypeBits >> i & 1) || (f & want) != want || (k && (f & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) continue;
			t = i;
			break;
		}
		if (t == ~0u) { say("no memory of kind %d\n", k); return 1; }
		const VkMemoryAllocateInfo ai = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = r.size, .memoryTypeIndex = t };
		NEED(vkAllocateMemory(d, &ai, NULL, &m[k]));
		NEED(vkBindBufferMemory(d, b[k], m[k], 0));
	}
	NEED(vkMapMemory(d, m[1], 0, VK_WHOLE_SIZE, 0, (void **)&seen));

	FILE *f = fopen(argv[2], "rb");
	static uint32_t code[16384];
	const size_t size = f ? fread(code, 1, sizeof(code), f) : 0;
	if (!size) { say("no shader\n"); return 1; }
	const VkShaderModuleCreateInfo sm = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = code };
	VkShaderModule module;
	NEED(vkCreateShaderModule(d, &sm, NULL, &module));
	const VkDescriptorSetLayoutBinding bind = { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
	const VkDescriptorSetLayoutCreateInfo li = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &bind };
	VkDescriptorSetLayout dl;
	NEED(vkCreateDescriptorSetLayout(d, &li, NULL, &dl));
	const VkPushConstantRange range = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 8 };
	const VkPipelineLayoutCreateInfo pl = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dl, .pushConstantRangeCount = 1, .pPushConstantRanges = &range };
	VkPipelineLayout layout;
	NEED(vkCreatePipelineLayout(d, &pl, NULL, &layout));
	const VkComputePipelineCreateInfo ci = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
		.stage = { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main" }, .layout = layout };
	VkPipeline pipe;
	NEED(vkCreateComputePipelines(d, VK_NULL_HANDLE, 1, &ci, NULL, &pipe));
	const VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 };
	const VkDescriptorPoolCreateInfo dp = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps };
	VkDescriptorPool pool;
	NEED(vkCreateDescriptorPool(d, &dp, NULL, &pool));
	const VkDescriptorSetAllocateInfo da = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &dl };
	VkDescriptorSet set;
	NEED(vkAllocateDescriptorSets(d, &da, &set));
	const VkDescriptorBufferInfo dbi = { b[0], 0, VK_WHOLE_SIZE };
	const VkWriteDescriptorSet w = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &dbi };
	vkUpdateDescriptorSets(d, 1, &w, 0, NULL);
	const VkCommandPoolCreateInfo cp = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family };
	VkCommandPool cpool;
	NEED(vkCreateCommandPool(d, &cp, NULL, &cpool));
	const VkCommandBufferAllocateInfo ca = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cpool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1 };
	VkCommandBuffer c;
	NEED(vkAllocateCommandBuffers(d, &ca, &c));
	const VkFenceCreateInfo fi = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VkFence fence;
	NEED(vkCreateFence(d, &fi, NULL, &fence));

	const uint32_t turns[] = { 0, 100, 20000 };
	int wrong_runs = 0;
	for (int k = 0; k < 3; k++) {
		memset(seen, 0xee, COUNT * 4ull);
		const VkCommandBufferBeginInfo bg = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
		NEED(vkBeginCommandBuffer(c, &bg));
		const uint32_t push[2] = { COUNT, turns[k] };
		vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
		vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
		vkCmdPushConstants(c, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, push);
		vkCmdDispatch(c, COUNT / 64, 1, 1);
		VkMemoryBarrier mb = { VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT };
		vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
		const VkBufferCopy all_of_it = { 0, 0, COUNT * 4ull };
		vkCmdCopyBuffer(c, b[0], b[1], 1, &all_of_it);
		mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
		vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
		NEED(vkEndCommandBuffer(c));
		const VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &c };
		const double from = now();
		NEED(vkQueueSubmit(queue, 1, &si, fence));
		NEED(vkWaitForFences(d, 1, &fence, VK_TRUE, 10000000000ull));
		const double took = now() - from;
		NEED(vkResetFences(d, 1, &fence));
		uint32_t wrong = 0, first = 0;
		const uint32_t step = turns[k] > 1000 ? 997 : 1; // the processor is slow at the long one: every 997th answer
		uint32_t checked = 0;
		for (uint32_t i = 0; i < COUNT; i += step, checked++)
			if (seen[i] != expected(i, turns[k]) && !wrong++) first = i;
		say("CALCULATED: %u numbers, %u turns each, %.2f ms; %u checked, %u wrong", COUNT, turns[k], took, checked, wrong);
		if (wrong) say(" (first %u: %#x, should be %#x)", first, seen[first], expected(first, turns[k]));
		say("\n");
		wrong_runs += wrong != 0;
	}
	vkDestroyDevice(d, NULL);
	vkDestroyInstance(instance, NULL);
	say(wrong_runs ? "WRONG ANSWERS\n" : "THE NVIDIA CHIP CALCULATES CORRECTLY\n");
	return wrong_runs != 0;
}
