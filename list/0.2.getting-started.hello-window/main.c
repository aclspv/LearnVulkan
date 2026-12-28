#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

GLFWwindow *window;
int sizeChanged = 0;

VkInstance instance;
VkSurfaceKHR surface;
VkPhysicalDevice gpu;
VkDevice device;
uint32_t queueFamilyIndex;
VkQueue queue;

VkSwapchainKHR swapchain;
VkImage *images;
uint32_t imageCount;
VkFormat imageFormat;

VkCommandPool commandPool;
VkCommandBuffer commandBuffer;
VkSemaphore imageReady;
VkSemaphore *colorReady;

void createInstance(void);
void findGPU(void);
void createDevice(void);
void createCommandBuffer(void);
void createSwapchain(int width, int height);
void drawFrame(VkClearColorValue color);
void processInput(GLFWwindow *window);
void framebuffer_size_callback(GLFWwindow *window, int width, int height);
void destroySwapchain(void);
void cleanup(void);

void check(VkResult result, const char *name)
{
    if (result != VK_SUCCESS)
    {
        printf("%s failed (%d)\n", name, (int)result);
        cleanup();
        exit(1);
    }
}

int main(void)
{

    if (!glfwInit())
    {
        printf("Failed to initialize GLFW\n");
        return 1;
    }

    if (!glfwVulkanSupported())
    {
        printf("Vulkan is unavailable.\n");
        glfwTerminate();
        return 1;
    }

    // Vulkan presents through a surface, so GLFW only needs to create the window.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window = glfwCreateWindow(800, 600, "LearnVulkan", NULL, NULL);
    if (window == NULL)
    {
        printf("Failed to create the window\n");
        glfwTerminate();
        return 1;
    }

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetInputMode(window, GLFW_STICKY_KEYS, GLFW_TRUE);

    createInstance();
    VkResult result = glfwCreateWindowSurface(instance, window, NULL, &surface);
    check(result, "glfwCreateWindowSurface");

    findGPU();
    createDevice();
    createCommandBuffer();

    // Use the same path for the first swapchain and later resizes.
    sizeChanged = 1;

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        processInput(window);
        if (glfwWindowShouldClose(window))
            break;

        if (sizeChanged)
        {
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            if (width == 0 || height == 0)
            {
                // A minimized window can have no pixels. Wait for a resize or close event.
                glfwWaitEvents();
                continue;
            }

            destroySwapchain();
            createSwapchain(width, height);
            sizeChanged = 0;
        }

        VkClearColorValue color;
        color.float32[0] = 0.2f;
        color.float32[1] = 0.3f;
        color.float32[2] = 0.3f;
        color.float32[3] = 1.0f;

        drawFrame(color);
    }

    cleanup();
    return 0;
}

void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GLFW_TRUE);
}

void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    (void)window;
    printf("Framebuffer: %d x %d\n", width, height);

    sizeChanged = 1;
}

void createInstance(void)
{

    uint32_t count = 0;
    const char **names = glfwGetRequiredInstanceExtensions(&count);
    if (names == NULL)
    {
        printf("Required Vulkan extensions not found.\n");
        cleanup();
        exit(1);
    }

    VkApplicationInfo app = {0};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "LearnVulkan";
    app.apiVersion = VK_API_VERSION_1_3;

    VkInstanceCreateInfo info = {0};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pApplicationInfo = &app;
    info.enabledExtensionCount = count;
    info.ppEnabledExtensionNames = names;

    VkResult result = vkCreateInstance(&info, NULL, &instance);
    check(result, "vkCreateInstance");
    printf("Vulkan instance created\n");
}

void findGPU(void)
{

    uint32_t count = 0;
    check(vkEnumeratePhysicalDevices(instance, &count, NULL), "Query GPU count");
    printf("GPU count: %u\n", (unsigned)count);

    if (count == 0)
    {
        printf("No GPU found.\n");
        cleanup();
        exit(1);
    }

    VkPhysicalDevice *list = malloc(sizeof(VkPhysicalDevice) * count);
    if (list == NULL)
    {
        printf("Failed to allocate the GPU list\n");
        cleanup();
        exit(1);
    }
    check(vkEnumeratePhysicalDevices(instance, &count, list), "Get GPU list");

    for (uint32_t i = 0; i < count; i++)
    {

        VkSurfaceCapabilitiesKHR caps;
        if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(list[i], surface, &caps) != VK_SUCCESS)
            continue;
        // vkCmdClearColorImage writes directly to each swapchain image.
        if ((caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0)
            continue;

        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(list[i], &familyCount, NULL);
        if (familyCount == 0)
            continue;

        VkQueueFamilyProperties *families = malloc(sizeof(VkQueueFamilyProperties) * familyCount);
        if (families == NULL)
            continue;
        vkGetPhysicalDeviceQueueFamilyProperties(list[i], &familyCount, families);

        // One queue handles both drawing and presentation to avoid ownership transfers.
        for (uint32_t j = 0; j < familyCount; j++)
        {

            if ((families[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0)
                continue;

            VkBool32 present = VK_FALSE;
            VkResult result = vkGetPhysicalDeviceSurfaceSupportKHR(list[i], j, surface, &present);
            if (result == VK_SUCCESS && present == VK_TRUE)
            {
                gpu = list[i];
                queueFamilyIndex = j;
                break;
            }
        }

        free(families);
        if (gpu != VK_NULL_HANDLE)
            break;
    }
    free(list);

    if (gpu == VK_NULL_HANDLE)
    {
        printf("No queue supports both graphics and presentation.\n");
        cleanup();
        exit(1);
    }

    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(gpu, &properties);
    printf("GPU: %s\n", properties.deviceName);
    printf("Queue family: %u\n", (unsigned)queueFamilyIndex);
}

void createDevice(void)
{

    float priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo = {0};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = queueFamilyIndex;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    const char *extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo info = {0};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queueInfo;
    info.enabledExtensionCount = 1;
    info.ppEnabledExtensionNames = &extension;

    check(vkCreateDevice(gpu, &info, NULL, &device), "vkCreateDevice");
    vkGetDeviceQueue(device, queueFamilyIndex, 0, &queue);
}

void createCommandBuffer(void)
{

    VkCommandPoolCreateInfo poolInfo = {0};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    check(vkCreateCommandPool(device, &poolInfo, NULL, &commandPool), "vkCreateCommandPool");

    VkCommandBufferAllocateInfo info = {0};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    info.commandPool = commandPool;
    info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    info.commandBufferCount = 1;
    check(vkAllocateCommandBuffers(device, &info, &commandBuffer), "vkAllocateCommandBuffers");

    VkSemaphoreCreateInfo semaphoreInfo = {0};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    check(vkCreateSemaphore(device, &semaphoreInfo, NULL, &imageReady), "vkCreateSemaphore");
}

VkFormat findFormat(void)
{
    uint32_t count = 0;
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &count, NULL), "Query surface format count");
    VkSurfaceFormatKHR *formats = malloc(sizeof(VkSurfaceFormatKHR) * count);
    if (count == 0 || formats == NULL)
    {
        free(formats);
        printf("Failed to create the surface format list.\n");
        cleanup();
        exit(1);
    }
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &count, formats), "Get surface formats");

    VkFormat selected = VK_FORMAT_UNDEFINED;
    for (uint32_t i = 0; i < count; i++)
    {
        if (formats[i].colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            continue;

        VkFormat format = formats[i].format;
        if (format == VK_FORMAT_B8G8R8A8_UNORM || format == VK_FORMAT_R8G8B8A8_UNORM)
        {
            selected = format;
            break;
        }

        if (format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_R8G8B8A8_SRGB)
            selected = format;
    }
    free(formats);

    if (selected == VK_FORMAT_UNDEFINED)
    {
        printf("No compatible 8-bit RGB surface format found.\n");
        cleanup();
        exit(1);
    }
    return selected;
}

void createSwapchain(int width, int height)
{

    VkSurfaceCapabilitiesKHR caps;
    check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps), "Get surface capabilities");

    VkExtent2D size = caps.currentExtent;

    // UINT32_MAX means the surface lets us choose the extent in framebuffer pixels.
    if (size.width == UINT32_MAX)
    {
        size.width = (uint32_t)width;
        size.height = (uint32_t)height;
        if (size.width < caps.minImageExtent.width) size.width = caps.minImageExtent.width;
        if (size.height < caps.minImageExtent.height) size.height = caps.minImageExtent.height;
        if (size.width > caps.maxImageExtent.width) size.width = caps.maxImageExtent.width;
        if (size.height > caps.maxImageExtent.height) size.height = caps.maxImageExtent.height;
    }

    imageFormat = findFormat();
    VkSwapchainCreateInfoKHR info = {0};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = surface;
    info.minImageCount = caps.minImageCount;
    info.imageFormat = imageFormat;
    info.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    info.imageExtent = size;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = caps.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR))
    {
        if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
            info.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
        else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR)
            info.compositeAlpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
        else
            info.compositeAlpha = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
    }
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    info.clipped = VK_TRUE;
    check(vkCreateSwapchainKHR(device, &info, NULL, &swapchain), "vkCreateSwapchainKHR");

    check(vkGetSwapchainImagesKHR(device, swapchain, &imageCount, NULL), "Query swapchain image count");
    images = malloc(sizeof(VkImage) * imageCount);
    // Reuse a present semaphore only after acquiring its image again.
    colorReady = calloc(imageCount, sizeof(VkSemaphore));
    if (images == NULL || colorReady == NULL)
    {
        printf("Failed to allocate the image list\n");
        cleanup();
        exit(1);
    }
    check(vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images), "Get swapchain images");

    VkSemaphoreCreateInfo semaphoreInfo = {0};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    for (uint32_t i = 0; i < imageCount; i++)
        check(vkCreateSemaphore(device, &semaphoreInfo, NULL, &colorReady[i]), "vkCreateSemaphore");

    printf("Swapchain: %u x %u, %u images\n", (unsigned)size.width,
           (unsigned)size.height, (unsigned)imageCount);
}

float toLinear(float value)
{
    if (value <= 0.04045f)
        return value / 12.92f;
    return powf((value + 0.055f) / 1.055f, 2.4f);
}

void drawFrame(VkClearColorValue color)
{

    uint32_t index = 0;
    VkResult result = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX,
                                            imageReady, VK_NULL_HANDLE, &index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {

        sizeChanged = 1;
        return;
    }
    // SUBOPTIMAL still gives us an image. Present it before rebuilding.
    if (result == VK_SUBOPTIMAL_KHR)
        sizeChanged = 1;
    else
        check(result, "vkAcquireNextImageKHR");

    check(vkResetCommandBuffer(commandBuffer, 0), "vkResetCommandBuffer");
    VkCommandBufferBeginInfo begin = {0};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    check(vkBeginCommandBuffer(commandBuffer, &begin), "vkBeginCommandBuffer");

    VkImageMemoryBarrier barrier = {0};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.image = images[index];
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;
    // The clear overwrites every pixel, so we can discard the previous contents.
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);

    // An sRGB image encodes the clear value on write, so supply linear RGB.
    if (imageFormat == VK_FORMAT_B8G8R8A8_SRGB || imageFormat == VK_FORMAT_R8G8B8A8_SRGB)
    {
        for (int i = 0; i < 3; i++)
            color.float32[i] = toLinear(color.float32[i]);
    }
    vkCmdClearColorImage(commandBuffer, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         &color, 1, &barrier.subresourceRange);

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = 0;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    check(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo submit = {0};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &imageReady;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commandBuffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &colorReady[index];
    check(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit");

    VkPresentInfoKHR present = {0};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &colorReady[index];
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain;
    present.pImageIndices = &index;
    result = vkQueuePresentKHR(queue, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
        sizeChanged = 1;
    else
        check(result, "vkQueuePresentKHR");

    // Keep one frame in flight so the next frame can reuse the command buffer.
    check(vkQueueWaitIdle(queue), "vkQueueWaitIdle");
}

void destroySwapchain(void)
{
    if (swapchain == VK_NULL_HANDLE)
        return;

    vkDeviceWaitIdle(device);
    if (colorReady != NULL)
    {
        for (uint32_t i = 0; i < imageCount; i++)
            vkDestroySemaphore(device, colorReady[i], NULL);
    }

    free(colorReady);
    free(images);
    colorReady = NULL;
    images = NULL;
    vkDestroySwapchainKHR(device, swapchain, NULL);
    swapchain = VK_NULL_HANDLE;
}

void cleanup(void)
{

    if (device)
    {
        destroySwapchain();
        vkDestroySemaphore(device, imageReady, NULL);
        vkDestroyCommandPool(device, commandPool, NULL);
        vkDestroyDevice(device, NULL);
    }
    if (surface) vkDestroySurfaceKHR(instance, surface, NULL);
    if (instance) vkDestroyInstance(instance, NULL);
    if (window) glfwDestroyWindow(window);
    glfwTerminate();
}
