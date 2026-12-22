/* What Mesa offers for video. Sends no work to the chip. */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <vulkan/vulkan.h>
int main(int c, char **v){
	void *l=dlopen(v[1],RTLD_NOW);if(!l){puts(dlerror());return 1;}
	PFN_vkGetInstanceProcAddr g=(PFN_vkGetInstanceProcAddr)dlsym(l,"vk_icdGetInstanceProcAddr");if(!g){puts("no entry");return 1;}
	VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.apiVersion=VK_API_VERSION_1_3};
	VkInstanceCreateInfo ic={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};VkInstance in;
	VkResult r=((PFN_vkCreateInstance)g(0,"vkCreateInstance"))(&ic,0,&in);if(r){printf("instance %d\n",r);return 1;}
#define F(n) PFN_##n n=(PFN_##n)g(in,#n)
	F(vkEnumeratePhysicalDevices);F(vkGetPhysicalDeviceQueueFamilyProperties2);F(vkEnumerateDeviceExtensionProperties);F(vkGetPhysicalDeviceVideoCapabilitiesKHR);F(vkGetPhysicalDeviceVideoFormatPropertiesKHR);F(vkGetPhysicalDeviceProperties);
	uint32_t n=1;VkPhysicalDevice d;r=vkEnumeratePhysicalDevices(in,&n,&d);printf("devices %u (%d)\n",n,r);if(!n)return 1;
	VkPhysicalDeviceProperties p;vkGetPhysicalDeviceProperties(d,&p);printf("%s, driver %#x\n",p.deviceName,p.driverVersion);
	VkQueueFamilyVideoPropertiesKHR vp[8]={0};VkQueueFamilyProperties2 q[8]={0};n=8;for(int i=0;i<8;i++){vp[i].sType=VK_STRUCTURE_TYPE_QUEUE_FAMILY_VIDEO_PROPERTIES_KHR;q[i].sType=VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;q[i].pNext=&vp[i];}
	vkGetPhysicalDeviceQueueFamilyProperties2(d,&n,q);for(uint32_t i=0;i<n;i++)printf("queue family %u: flags %#x, %u queues, video %#x\n",i,q[i].queueFamilyProperties.queueFlags,q[i].queueFamilyProperties.queueCount,vp[i].videoCodecOperations);
	static VkExtensionProperties x[512];n=512;vkEnumerateDeviceExtensionProperties(d,0,&n,x);for(uint32_t i=0;i<n;i++)if(strstr(x[i].extensionName,"video"))printf("  %s\n",x[i].extensionName);
	if(!vkGetPhysicalDeviceVideoCapabilitiesKHR){puts("no video capabilities call");return 0;}
	VkVideoDecodeH264ProfileInfoKHR h={.sType=VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR,.stdProfileIdc=STD_VIDEO_H264_PROFILE_IDC_HIGH,.pictureLayout=VK_VIDEO_DECODE_H264_PICTURE_LAYOUT_PROGRESSIVE_KHR};
	VkVideoProfileInfoKHR pi={.sType=VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,.pNext=&h,.videoCodecOperation=VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR,.chromaSubsampling=VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,.lumaBitDepth=1,.chromaBitDepth=1};
	VkVideoDecodeH264CapabilitiesKHR hc={.sType=VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_CAPABILITIES_KHR};VkVideoDecodeCapabilitiesKHR dc={.sType=VK_STRUCTURE_TYPE_VIDEO_DECODE_CAPABILITIES_KHR,.pNext=&hc};VkVideoCapabilitiesKHR vc={.sType=VK_STRUCTURE_TYPE_VIDEO_CAPABILITIES_KHR,.pNext=&dc};
	r=vkGetPhysicalDeviceVideoCapabilitiesKHR(d,&pi,&vc);printf("H.264: %d, up to %ux%u, %u slots, %u references, level %d, decode flags %#x, align %llu/%llu\n",r,vc.maxCodedExtent.width,vc.maxCodedExtent.height,vc.maxDpbSlots,vc.maxActiveReferencePictures,hc.maxLevelIdc,dc.flags,vc.minBitstreamBufferOffsetAlignment,vc.minBitstreamBufferSizeAlignment);
	VkVideoProfileListInfoKHR pl={.sType=VK_STRUCTURE_TYPE_VIDEO_PROFILE_LIST_INFO_KHR,.profileCount=1,.pProfiles=&pi};VkPhysicalDeviceVideoFormatInfoKHR fi={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VIDEO_FORMAT_INFO_KHR,.pNext=&pl,.imageUsage=VK_IMAGE_USAGE_VIDEO_DECODE_DST_BIT_KHR|VK_IMAGE_USAGE_VIDEO_DECODE_DPB_BIT_KHR|VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
	VkVideoFormatPropertiesKHR fp[8]={0};for(int i=0;i<8;i++)fp[i].sType=VK_STRUCTURE_TYPE_VIDEO_FORMAT_PROPERTIES_KHR;n=8;r=vkGetPhysicalDeviceVideoFormatPropertiesKHR(d,&fi,&n,fp);for(uint32_t i=0;i<n&&!r;i++)printf("  picture format %d tiling %d usage %#x\n",fp[i].format,fp[i].imageTiling,fp[i].imageUsageFlags);
	return 0;}
