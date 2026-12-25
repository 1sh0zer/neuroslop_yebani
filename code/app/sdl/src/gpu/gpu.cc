// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/gpu/gpu.hh>

#include <window/window_queries.hh>

#include <wh/sdl/messages.hh>
#include <wh/sdl/window/video.hh>

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_properties.h>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace wh::sdl {

namespace {

// Every format SDL's GPU drivers take, so it can pick any of them.
constexpr SDL_GPUShaderFormat SHADER_FORMATS =
    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL;

}  // namespace

bool gpu_available() {
    const Video video;
    return video.held() && SDL_GPUSupportsShaderFormats(SHADER_FORMATS, nullptr);
}

std::vector<std::string> gpu_drivers() {
    std::vector<std::string> drivers;
    const int count = SDL_GetNumGPUDrivers();
    for (int index = 0; index < count; ++index) {
        const char* name = SDL_GetGPUDriver(index);
        if (name != nullptr && SDL_GPUSupportsShaderFormats(SHADER_FORMATS, name)) {
            drivers.emplace_back(name);
        }
    }

    return drivers;
}

std::expected<GpuDevice, std::string> create_gpu_device(std::string_view driver) {
    // SDL takes a null-terminated name.
    const std::string name(driver);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) {
        return std::unexpected(last_error());
    }

    if (!name.empty()) {
        SDL_SetStringProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, name.c_str());
    }

    SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, GPU_DEBUG_LAYER);
    SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);

#ifdef __ANDROID__
    // A device may only translate Vulkan over its GLES there (ANGLE), which
    // is no hardware Vulkan device to SDL: take it rather than run nothing.
    // This SDL has no OpenGL GPU driver; Vulkan by translation is the GLES
    // way in, and where even that is absent the caller says why it stops.
    SDL_SetBooleanProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_VULKAN_REQUIRE_HARDWARE_ACCELERATION_BOOLEAN, false);
#endif

    GpuDevice device(SDL_CreateGPUDeviceWithProperties(properties));
    SDL_DestroyProperties(properties);
    // The properties described the formats to support, as the name did.
    if (!device) {
        return std::unexpected(last_error());
    }

    return device;
}

std::string gpu_driver(const GpuDevice& device) {
    const char* driver = SDL_GetGPUDeviceDriver(device.get());
    return driver == nullptr ? std::string() : std::string(driver);
}

std::expected<Swapchain, std::string> create_swapchain(const GpuDevice& device, const Window& window) {
    // SDL makes the window's swapchain when the device claims the window.
    if (!SDL_ClaimWindowForGPUDevice(device.get(), window.get())) {
        return std::unexpected(last_error());
    }

    return Swapchain(window.get(), DestroySwapchain{.device = device.get()});
}

SDL_GPUTextureFormat swapchain_format(const Swapchain& swapchain) {
    return SDL_GetGPUSwapchainTextureFormat(swapchain.get_deleter().device, swapchain.get());
}

std::expected<PixelSize, std::string> pixel_size(const Swapchain& swapchain) {
    return window_pixel_size(swapchain.get());
}

std::expected<void, std::string> set_vsync(const Swapchain& swapchain, bool vsync) {
    SDL_GPUDevice* const device = swapchain.get_deleter().device;
    SDL_Window* const window = swapchain.get();
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!vsync) {
        if (SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_MAILBOX)) {
            mode = SDL_GPU_PRESENTMODE_MAILBOX;
        } else if (SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
            mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
        } else {
            return std::unexpected("the GPU shows a frame only on the screen's refresh");
        }
    }

    // The composition the window was claimed with, so the swapchain's
    // format, which the pipelines are made for, stays as it is.
    if (!SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
        return std::unexpected(last_error());
    }

    return {};
}

}  // namespace wh::sdl
