# Building the Vulkan project

## What is CMake?

CMake is a cross-platform build system generator. We describe our source files, dependencies, and build requirements in `CMakeLists.txt`. CMake reads this file and generates build files for a tool such as Make or Ninja.

## Building the project

Install the [build prerequisites](../../README.adoc#building), then run these commands from the repository root.

```sh
cmake -S . -B build
cmake --build build
```

The first command reads `CMakeLists.txt` from the repository root (`-S .`), checks for dependencies, and writes the generated build files to `build/` (`-B build`). The second command runs the selected build tool, which invokes the compiler and linker as needed.

After adding, renaming, or removing source files, rerun both commands so CMake updates the source list.

## What does GLFW do?

Vulkan can render an image, but how do we open a window to display it? Each operating system has its own way of creating windows and handling events such as key presses and window resizes. GLFW gives us one interface for these tasks across platforms.

If you've used GLFW with OpenGL, one detail changes. Before calling `glfwCreateWindow`, we set `glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API)`. This tells GLFW to create the window without an OpenGL context.

To display images in that window, Vulkan needs a **surface** (`VkSurfaceKHR`) representing the window. GLFW helps us create it in two steps.

1. Before creating the Vulkan instance, call `glfwGetRequiredInstanceExtensions` to find out which platform-specific extensions to enable.
2. Once we have the instance and window, call `glfwCreateWindowSurface` to create the surface.

## Why don't we use GLAD?

In LearnOpenGL, GLFW creates an OpenGL context and GLAD loads the addresses of OpenGL functions so we can call them. We still need a way to reach the graphics driver with Vulkan.

This project links to the **Vulkan loader** through CMake's `Vulkan::Vulkan` target. The loader provides core functions such as `vkCreateInstance` and routes calls to Vulkan drivers. When we need to look up an extension function, Vulkan provides `vkGetInstanceProcAddr` and `vkGetDeviceProcAddr`.

GLAD can generate Vulkan bindings too, but the loader and these lookup functions already cover what we need.

## Finding dependencies

```cmake
find_package(Vulkan REQUIRED)

if(NOT glfw3_FOUND)
    ae2f_CoreLibFetch_DNS(glfw glfw glfw master https://github.com/)
endif()
```

CMake stops configuration if it cannot find Vulkan. The project currently leaves `find_package(glfw3)` commented out, so it normally fetches GLFW from GitHub. It also fetches `ae2f/CoreScript` and `aclspv::essential` through Git.

The `Vulkan::Vulkan` and `glfw` targets tell the build tool where to find the headers and which libraries to link.

## Linking libraries

CMake builds `LearnVulkan` from the source files in `lib/`.

```cmake
file(GLOB_RECURSE s ${PROJECT_SOURCE_DIR}/lib/*.c*)
add_library(LearnVulkan ${s})
target_link_libraries(LearnVulkan
    PUBLIC Vulkan::Vulkan
    PUBLIC aclspv::essential
    PUBLIC glfw
)
target_include_directories(LearnVulkan
    PUBLIC ${PROJECT_SOURCE_DIR}/inc
)
```

`PUBLIC` makes the library’s dependencies and include path available to every executable that links to `LearnVulkan`.

CMake creates one executable for each subdirectory of `list/` that contains source files.

```cmake
add_executable(${dir} ${s})
target_link_libraries(${dir} PRIVATE LearnVulkan)
```
