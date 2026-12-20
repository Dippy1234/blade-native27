/*
 * Does the graphics processor do real work through Vulkan? Fills memory, runs a compute shader, draws a triangle and looks
 * at every result. usage: gpu-check DRIVER-LIBRARY [WAIT-SECONDS [METAL-CHECK]]. Runs on Arch and on the Blade's macOS, without a Vulkan loader.
 */
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "shaders.h"
#ifdef __APPLE__
#include <IOKit/IOKitLib.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
static io_connect_t c;
#endif

static void
say(const char *format, ...)
{
	char line[400];
	va_list list;
	va_start(list, format);
	vsnprintf(line, sizeof(line), format, list);
	va_end(list);
	printf("gpu-check: %s\n", line);
	fflush(stdout);
#ifdef __APPLE__
	io_service_t s = c ? 0 : IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("BladeGPU"));
	if (s) {
		IOServiceOpen(s, mach_task_self(), 0, &c);
		IOObjectRelease(s);
	}
	if (c) {
		IOConnectCallStructMethod(c, 1, line, strlen(line) + 1, NULL, NULL);
	}
#endif
}

static double
now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

#define NEED(call) do { VkResult r_ = (call); if (r_ != VK_SUCCESS) { say("FAIL %s: %d", #call, r_); return 1; } } while (0)
#define DEVICE_CALLS(X) X(GetDeviceQueue) X(CreateBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(BindBufferMemory) X(MapMemory) \
	X(CreateCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) X(QueueSubmit) X(CreateFence) X(WaitForFences) \
	X(ResetFences) X(CmdFillBuffer) X(CmdPipelineBarrier) X(CreateShaderModule) X(CreateDescriptorSetLayout) X(CreatePipelineLayout) \
	X(CreateComputePipelines) X(CreateDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) X(CmdBindPipeline) \
	X(CmdBindDescriptorSets) X(CmdDispatch) X(CreateImage) X(GetImageMemoryRequirements) X(BindImageMemory) X(CreateImageView) \
	X(CreateGraphicsPipelines) X(CmdBeginRendering) X(CmdEndRendering) X(CmdDraw) X(CmdCopyImageToBuffer) X(DeviceWaitIdle) X(DestroyDevice) X(FreeMemory) X(GetMemoryHostPointerPropertiesEXT)
#define X(n) static PFN_vk##n vk##n;
DEVICE_CALLS(X)
#undef X
static VkDevice device;
static VkQueue queue;
static VkCommandBuffer cmd;
static VkFence fence;
static VkPhysicalDeviceMemoryProperties memory;

static VkDeviceMemory taken[16];
static int takens;

static uint32_t
memory_type(uint32_t bits, VkMemoryPropertyFlags want)
{
	for (uint32_t i = 0; i < memory.memoryTypeCount; i++) {
		if ((bits >> i & 1) && (memory.memoryTypes[i].propertyFlags & want) == want) {
			return i;
		}
	}
	return 0;
}

static int
buffer(VkDeviceSize size, VkBuffer *b, void **map)
{
	VkMemoryRequirements need;
	VkDeviceMemory m;
	NEED(vkCreateBuffer(device, &(VkBufferCreateInfo) {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
	    .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT}, NULL, b));
	vkGetBufferMemoryRequirements(device, *b, &need);
	NEED(vkAllocateMemory(device, &(VkMemoryAllocateInfo) {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = need.size,
	    .memoryTypeIndex = memory_type(need.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)}, NULL, &m));
	taken[takens++] = m;
	NEED(vkBindBufferMemory(device, *b, m, 0));
	NEED(vkMapMemory(device, m, 0, size, 0, map));
	memset(*map, 0x55, size);
	return 0;
}

static int begin(void)
{
	NEED(vkBeginCommandBuffer(cmd, &(VkCommandBufferBeginInfo) {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}));
	return 0;
}

static int submit(void)
{
	NEED(vkQueueSubmit(queue, 1, &(VkSubmitInfo) {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd}, fence));
	NEED(vkWaitForFences(device, 1, &fence, VK_TRUE, 15000000000ull));
	NEED(vkResetFences(device, 1, &fence));
	return 0;
}

static int run(void)
{
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &(VkMemoryBarrier) {
	    .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT}, 0, NULL, 0, NULL);
	NEED(vkEndCommandBuffer(cmd));
	return submit();
}

static VkShaderModule
module(const uint32_t *code, size_t size)
{
	VkShaderModule m = VK_NULL_HANDLE;
	vkCreateShaderModule(device, &(VkShaderModuleCreateInfo) {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = code}, NULL, &m);
	return m;
}

static int
fill(void)
{
	enum { WORDS = 1 << 18 };
	VkBuffer b;
	uint32_t *map, right = 0;
	double start = now();
	if (buffer(WORDS * 4, &b, (void **)&map) || begin()) return 1;
	vkCmdFillBuffer(cmd, b, 0, VK_WHOLE_SIZE, 0x27272727);
	if (run()) return 1;
	for (uint32_t i = 0; i < WORDS; i++) right += map[i] == 0x27272727;
	say("%s fill: %u of %u words right, first %#x, %.1f ms", right == WORDS ? "PASS" : "FAIL", right, WORDS, map[0], now() - start);
	return right != WORDS;
}

/* The GPU writes into the program's own memory: how Metal shares windows. */
static int
shared(void)
{
	enum { WORDS = 1 << 18 };
	const VkExternalMemoryHandleTypeFlagBits type = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT;
	VkMemoryHostPointerPropertiesEXT can = {.sType = VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
	VkDeviceMemory m;
	VkBuffer b;
	uint32_t *own, right = 0;
	double start = now();
	if (posix_memalign((void **)&own, 65536, WORDS * 4)) return 1;
	memset(own, 0x55, WORDS * 4);
	NEED(vkGetMemoryHostPointerPropertiesEXT(device, type, own, &can));
	NEED(vkCreateBuffer(device, &(VkBufferCreateInfo) {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = WORDS * 4, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
	    .pNext = &(VkExternalMemoryBufferCreateInfo) {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO, .handleTypes = type}}, NULL, &b));
	NEED(vkAllocateMemory(device, &(VkMemoryAllocateInfo) {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = WORDS * 4,
	    .memoryTypeIndex = memory_type(can.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT),
	    .pNext = &(VkImportMemoryHostPointerInfoEXT) {.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT, .handleType = type, .pHostPointer = own}}, NULL, &m));
	taken[takens++] = m;            /* freed at the end; the program's memory stays until it exits */
	NEED(vkBindBufferMemory(device, b, m, 0));
	if (begin()) return 1;
	vkCmdFillBuffer(cmd, b, 0, VK_WHOLE_SIZE, 0x39393939);
	if (run()) return 1;
	for (uint32_t i = 0; i < WORDS; i++) right += own[i] == 0x39393939;
	say("%s shared memory: %u of %u words right, first %#x, %.1f ms", right == WORDS ? "PASS" : "FAIL", right, WORDS, own[0], now() - start);
	return right != WORDS;
}

static int
compute(void)
{
	enum { WORDS = 1 << 16 };
	VkBuffer b;
	VkDescriptorSetLayout set_layout;
	VkPipelineLayout layout;
	VkPipeline pipeline;
	VkDescriptorPool pool;
	VkDescriptorSet set;
	uint32_t *map, right = 0;
	double start = now();
	if (buffer(WORDS * 4, &b, (void **)&map)) return 1;
	NEED(vkCreateDescriptorSetLayout(device, &(VkDescriptorSetLayoutCreateInfo) {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
	    .bindingCount = 1, .pBindings = &(VkDescriptorSetLayoutBinding) {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}}, NULL, &set_layout));
	NEED(vkCreatePipelineLayout(device, &(VkPipelineLayoutCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
	    .setLayoutCount = 1, .pSetLayouts = &set_layout}, NULL, &layout));
	NEED(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &(VkComputePipelineCreateInfo) {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
	    .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module(fill_comp, sizeof(fill_comp)), .pName = "main"},
	    .layout = layout}, NULL, &pipeline));
	NEED(vkCreateDescriptorPool(device, &(VkDescriptorPoolCreateInfo) {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
	    .poolSizeCount = 1, .pPoolSizes = &(VkDescriptorPoolSize) {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}}, NULL, &pool));
	NEED(vkAllocateDescriptorSets(device, &(VkDescriptorSetAllocateInfo) {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
	    .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout}, &set));
	vkUpdateDescriptorSets(device, 1, &(VkWriteDescriptorSet) {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .descriptorCount = 1,
	    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &(VkDescriptorBufferInfo) {b, 0, VK_WHOLE_SIZE}}, 0, NULL);
	if (begin()) return 1;
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
	vkCmdDispatch(cmd, WORDS / 64, 1, 1);
	if (run()) return 1;
	for (uint32_t i = 0; i < WORDS; i++) right += map[i] == i * 3 + 1;
	say("%s compute shader: %u of %u words right, second %#x, %.1f ms", right == WORDS ? "PASS" : "FAIL", right, WORDS, map[1], now() - start);
	return right != WORDS;
}

static int
draw(uint32_t width, uint32_t height, int frames)
{
	const VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
	VkBuffer b;
	VkImage image;
	VkImageView view;
	VkMemoryRequirements need;
	VkDeviceMemory m;
	VkPipelineLayout layout;
	VkPipeline pipeline;
	uint32_t *map, green = 0, blue = 0;
	double start = now(), drawn;
	if (buffer(width * height * 4, &b, (void **)&map)) return 1;
	NEED(vkCreateImage(device, &(VkImageCreateInfo) {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = format,
	    .extent = {width, height, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = 1, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, NULL, &image));
	vkGetImageMemoryRequirements(device, image, &need);
	NEED(vkAllocateMemory(device, &(VkMemoryAllocateInfo) {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = need.size,
	    .memoryTypeIndex = memory_type(need.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)}, NULL, &m));
	taken[takens++] = m;
	NEED(vkBindImageMemory(device, image, m, 0));
	const VkImageSubresourceRange whole = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
	NEED(vkCreateImageView(device, &(VkImageViewCreateInfo) {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = image,
	    .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format, .subresourceRange = whole}, NULL, &view));
	NEED(vkCreatePipelineLayout(device, &(VkPipelineLayoutCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}, NULL, &layout));
	const VkPipelineShaderStageCreateInfo stages[2] = {
	    {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = module(tri_vert, sizeof(tri_vert)), .pName = "main"},
	    {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = module(tri_frag, sizeof(tri_frag)), .pName = "main"}};
	const VkViewport port = {0, 0, (float)width, (float)height, 0, 1};
	const VkRect2D area = {{0, 0}, {width, height}};
	NEED(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &(VkGraphicsPipelineCreateInfo) {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
	    .pNext = &(VkPipelineRenderingCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &format},
	    .stageCount = 2, .pStages = stages,
	    .pVertexInputState = &(VkPipelineVertexInputStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO},
	    .pInputAssemblyState = &(VkPipelineInputAssemblyStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST},
	    .pViewportState = &(VkPipelineViewportStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .pViewports = &port, .scissorCount = 1, .pScissors = &area},
	    .pRasterizationState = &(VkPipelineRasterizationStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1},
	    .pMultisampleState = &(VkPipelineMultisampleStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = 1},
	    .pColorBlendState = &(VkPipelineColorBlendStateCreateInfo) {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1,
	        .pAttachments = &(VkPipelineColorBlendAttachmentState) {.colorWriteMask = 15}},
	    .layout = layout}, NULL, &pipeline));
	if (begin()) return 1;
	VkImageMemoryBarrier turn = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
	    .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image, .subresourceRange = whole};
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, NULL, 0, NULL, 1, &turn);
	vkCmdBeginRendering(cmd, &(VkRenderingInfo) {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = area, .layerCount = 1, .colorAttachmentCount = 1,
	    .pColorAttachments = &(VkRenderingAttachmentInfo) {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = view, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
	        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue = {.color = {.float32 = {0, 0, 1, 1}}}}});
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	vkCmdEndRendering(cmd);
	turn.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	turn.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
	turn.oldLayout = turn.newLayout;
	turn.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &turn);
	vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b, 1, &(VkBufferImageCopy) {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {width, height, 1}});
	drawn = now();
	if (run()) return 1;
	for (int i = 1; i < frames; i++) if (submit()) return 1;
	drawn = (now() - drawn) / frames;
	for (uint32_t i = 0; i < width * height; i++) {
		green += map[i] == 0xff00ff00;
		blue += map[i] == 0xffff0000;
	}
	/* The triangle covers an eighth of the picture. */
	const uint32_t all = width * height, off = green > all / 8 ? green - all / 8 : all / 8 - green;
	const int right = green + blue == all && off < all / 200 + 2;
	say("%s triangle %ux%u: %u green, %u blue, %u other; %.2f ms a frame, %.1f ms in all", right ? "PASS" : "FAIL", width, height,
	    green, blue, all - green - blue, drawn, now() - start);
	return !right;
}

int
main(int argc, char **argv)
{
	if (argc > 2) {                 /* at the start of macOS: let the home screen come up first */
		sleep((unsigned)atoi(argv[2]));
	}
	void *driver = argc > 1 ? dlopen(argv[1], RTLD_NOW | RTLD_LOCAL) : NULL;
	if (!driver) {
		say("FAIL no driver library: %s", argc > 1 ? dlerror() : "name it");
		return 2;
	}
	PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)dlsym(driver, "vk_icdGetInstanceProcAddr");
	VkResult (*negotiate)(uint32_t *) = (VkResult (*)(uint32_t *))dlsym(driver, "vk_icdNegotiateLoaderICDInterfaceVersion");
	uint32_t version = 7, n = 1;
	if (!get) {
		say("FAIL not a Vulkan driver");
		return 2;
	}
	if (negotiate) negotiate(&version);
	VkInstance instance;
	NEED(((PFN_vkCreateInstance)get(NULL, "vkCreateInstance"))(&(VkInstanceCreateInfo) {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
	    .pApplicationInfo = &(VkApplicationInfo) {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3}}, NULL, &instance));
	VkPhysicalDevice card = VK_NULL_HANDLE;
	VkResult r = ((PFN_vkEnumeratePhysicalDevices)get(instance, "vkEnumeratePhysicalDevices"))(instance, &n, &card);
	if (r < 0 || !n) {
		say("FAIL no graphics processor found (%d)", r);
		return 1;
	}
	VkPhysicalDeviceProperties about;
	((PFN_vkGetPhysicalDeviceProperties)get(instance, "vkGetPhysicalDeviceProperties"))(card, &about);
	((PFN_vkGetPhysicalDeviceMemoryProperties)get(instance, "vkGetPhysicalDeviceMemoryProperties"))(card, &memory);
	say("%s, Vulkan %u.%u.%u", about.deviceName, VK_API_VERSION_MAJOR(about.apiVersion), VK_API_VERSION_MINOR(about.apiVersion), VK_API_VERSION_PATCH(about.apiVersion));
	const float one = 1;
	NEED(((PFN_vkCreateDevice)get(instance, "vkCreateDevice"))(card, &(VkDeviceCreateInfo) {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
	    .pNext = &(VkPhysicalDeviceVulkan13Features) {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .dynamicRendering = VK_TRUE},
	    .enabledExtensionCount = 1, .ppEnabledExtensionNames = (const char *const[]) {"VK_EXT_external_memory_host"},
	    .queueCreateInfoCount = 1, .pQueueCreateInfos = &(VkDeviceQueueCreateInfo) {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &one}}, NULL, &device));
	PFN_vkGetDeviceProcAddr dget = (PFN_vkGetDeviceProcAddr)get(instance, "vkGetDeviceProcAddr");
#define X(n) if (!(vk##n = (PFN_vk##n)dget(device, "vk" #n))) { say("FAIL no vk" #n); return 1; }
	DEVICE_CALLS(X)
#undef X
	VkCommandPool pool;
	vkGetDeviceQueue(device, 0, 0, &queue);
	NEED(vkCreateCommandPool(device, &(VkCommandPoolCreateInfo) {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT}, NULL, &pool));
	NEED(vkAllocateCommandBuffers(device, &(VkCommandBufferAllocateInfo) {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .commandBufferCount = 1}, &cmd));
	NEED(vkCreateFence(device, &(VkFenceCreateInfo) {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}, NULL, &fence));
	say("device made, work starts");
	int bad = fill();
	bad |= compute() << 1;
	bad |= draw(256, 256, 1) << 2;
	bad |= draw(2560, 1440, 60) << 3;
	bad |= shared() << 4;
	vkDeviceWaitIdle(device);
	while (takens) vkFreeMemory(device, taken[--takens], NULL);
	vkDestroyDevice(device, NULL);
	say("%s (%d)", bad ? "RESULT: something FAILED" : "RESULT: ALL PASS", bad);
#ifdef __APPLE__
	if (!bad && argc > 3) {         /* the GPU is good: offer Metal, and check that too */
		uint32_t none = 0;
		kern_return_t kr = IOConnectCallScalarMethod(c, 2, NULL, 0, NULL, &none);
		pid_t child;
		int how = 0;
		char *args[] = {argv[3], NULL};
		if (kr != KERN_SUCCESS || posix_spawn(&child, argv[3], NULL, NULL, args, environ) != 0) {
			say("FAIL Metal not offered, or its check not started (%#x)", kr);
			return 1;
		}
		waitpid(child, &how, 0);
		say("metal-check ended: %s %d", WIFSIGNALED(how) ? "signal" : "status", WIFSIGNALED(how) ? WTERMSIG(how) : WEXITSTATUS(how));
	}
#endif
	return bad ? 1 : 0;
}
