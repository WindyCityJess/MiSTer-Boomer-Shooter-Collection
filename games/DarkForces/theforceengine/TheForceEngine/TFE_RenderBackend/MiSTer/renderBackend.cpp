//////////////////////////////////////////////////////////////////////
// MiSTer hybrid core render backend.
//
// The classic software renderer draws 8-bit pixels; the window is the
// picture the FPGA core scans out (hybrid/sdl2, "mister" video driver),
// paletted (SDL_MISTER_VIDEO_FORMAT=INDEX8), so the core does the
// palette lookup and palette effects cost nothing. The size of the
// virtual display is the size of the window, which picks the core's
// video mode (320x200, 320x240). There is no GPU: the GPU objects are
// stubs (gpuStubs.cpp) and the system UI (ImGui) draws nothing.
//////////////////////////////////////////////////////////////////////
#include <TFE_RenderBackend/renderBackend.h>
#include <TFE_RenderBackend/textureGpu.h>
#include <TFE_Settings/settings.h>
#include <TFE_System/system.h>
#include <TFE_Ui/ui.h>
#include <TFE_MiSTer/misterTfe.h>
#include <SDL.h>
#include <cstring>
#include <cassert>

namespace TFE_RenderBackend
{
	static WindowState s_windowState;
	static SDL_Window* s_window = nullptr;
	static SDL_Surface* s_surface = nullptr;

	static u32 s_paletteCpu[256];
	static bool s_paletteDirty = true;

	static u32 s_virtualWidth = 320, s_virtualHeight = 200;
	static u32 s_virtualWidthUi = 320, s_virtualWidth3d = 320;
	static bool s_widescreen = false;
	static bool s_skipDisplayAndClear = false;

	// The last frame, for the save game picture.
	static u8* s_lastFrame = nullptr;
	static size_t s_lastFrameSize = 0;

	static TextureGpu s_dummyTexture;

	static void applyPalette()
	{
		if (!s_surface || !s_surface->format->palette) { return; }
		SDL_Color colors[256];
		for (s32 i = 0; i < 256; i++)
		{
			const u32 c = s_paletteCpu[i];
			colors[i].r = c & 0xff;
			colors[i].g = (c >> 8) & 0xff;
			colors[i].b = (c >> 16) & 0xff;
			colors[i].a = 0xff;
		}
		SDL_SetPaletteColors(s_surface->format->palette, colors, 0, 256);
		s_paletteDirty = false;
	}

	static void getSurface()
	{
		s_surface = SDL_GetWindowSurface(s_window);
		if (!s_surface)
		{
			TFE_System::logWrite(LOG_ERROR, "RenderBackend", "No window surface: %s", SDL_GetError());
			return;
		}
		SDL_FillRect(s_surface, nullptr, 0);
		s_paletteDirty = true;
	}

	bool init(const WindowState& state)
	{
		s_windowState = state;
		// The core looks up the palette.
		SDL_SetHint("SDL_MISTER_VIDEO_FORMAT", "INDEX8");
		s_window = SDL_CreateWindow(state.name, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
			s_virtualWidth, s_virtualHeight, SDL_WINDOW_SHOWN);
		if (!s_window)
		{
			TFE_System::logWrite(LOG_ERROR, "RenderBackend", "Cannot create the window: %s", SDL_GetError());
			return false;
		}
		s_windowState.width = s_virtualWidth;
		s_windowState.height = s_virtualHeight;
		getSurface();

		// The system UI keeps working (it is TFE's console and menus), but
		// what it draws is not shown.
		TFE_Ui::init(s_window, nullptr, 0);
		return true;
	}

	void destroy()
	{
		TFE_Ui::shutdown();
		free(s_lastFrame);
		s_lastFrame = nullptr;
		if (s_window) { SDL_DestroyWindow(s_window); }
		s_window = nullptr;
		s_surface = nullptr;
	}

	bool getVsyncEnabled() { return true; }
	void enableVsync(bool enable) {}
	bool isWindowMinimized() { return false; }
	void setClearColor(const f32* color) {}
	void setSkipDisplayAndClear(bool skip) { s_skipDisplayAndClear = skip; }
	bool getSkipDisplayAndClear() { return s_skipDisplayAndClear; }

	void swap(bool blitVirtualDisplay)
	{
		s_skipDisplayAndClear = false;

		// The system UI's frame has to end, though nothing of it is drawn.
		TFE_Ui::render();

		if (s_surface)
		{
			if (s_paletteDirty) { applyPalette(); }
			if (!blitVirtualDisplay) { SDL_FillRect(s_surface, nullptr, 0); }
			SDL_UpdateWindowSurface(s_window);
		}
		// One frame per field of the core.
		TFE_MiSTer::endFrame();
	}

	void captureScreenToMemory(u32* mem)
	{
		const u32 count = s_virtualWidth * s_virtualHeight;
		if (!s_lastFrame || s_lastFrameSize < count)
		{
			memset(mem, 0, count * 4);
			return;
		}
		for (u32 i = 0; i < count; i++)
		{
			mem[i] = s_paletteCpu[s_lastFrame[i]] | 0xff000000u;
		}
	}

	void queueScreenshot(const char* screenshotPath) {}
	void startGifRecording(const char* path, bool skipCountdown) {}
	void stopGifRecording() {}
	void updateSettings() {}
	void resize(s32 width, s32 height) {}
	s32  getDisplayCount() { return 1; }
	s32  getDisplayIndex(s32 x, s32 y) { return 0; }

	bool getDisplayMonitorInfo(s32 displayIndex, MonitorInfo* monitorInfo)
	{
		if (displayIndex != 0) { return false; }
		monitorInfo->x = 0;
		monitorInfo->y = 0;
		monitorInfo->w = 320;
		monitorInfo->h = 200;
		return true;
	}

	f32 getDisplayRefreshRate() { return 59.64f; }

	void getCurrentMonitorInfo(MonitorInfo* monitorInfo)
	{
		getDisplayMonitorInfo(0, monitorInfo);
	}

	void enableFullscreen(bool enable) {}

	void clearWindow()
	{
		if (s_surface) { SDL_FillRect(s_surface, nullptr, 0); }
	}

	void getDisplayInfo(DisplayInfo* displayInfo)
	{
		assert(displayInfo);
		displayInfo->width = s_virtualWidth;
		displayInfo->height = s_virtualHeight;
		displayInfo->refreshRate = 59.64f;
	}

	// Virtual display: the window
	bool createVirtualDisplay(const VirtualDisplayInfo& vdispInfo)
	{
		s_virtualWidth = vdispInfo.width;
		s_virtualHeight = vdispInfo.height;
		s_virtualWidthUi = vdispInfo.widthUi;
		s_virtualWidth3d = vdispInfo.width3d;
		s_widescreen = (vdispInfo.flags & VDISP_WIDESCREEN) != 0;

		s32 w, h;
		SDL_GetWindowSize(s_window, &w, &h);
		if (w != (s32)s_virtualWidth || h != (s32)s_virtualHeight)
		{
			SDL_SetWindowSize(s_window, s_virtualWidth, s_virtualHeight);
			getSurface();
		}
		s_windowState.width = s_virtualWidth;
		s_windowState.height = s_virtualHeight;
		return s_surface != nullptr;
	}

	void updateVirtualDisplay(const void* buffer, size_t size)
	{
		if (!s_surface || !buffer) { return; }
		const u32 w = std::min((u32)s_surface->w, s_virtualWidth);
		const u32 h = std::min((u32)s_surface->h, s_virtualHeight);
		if (size < (size_t)s_virtualWidth * s_virtualHeight) { return; }

		const u8* src = (const u8*)buffer;
		u8* dst = (u8*)s_surface->pixels;
		if ((u32)s_surface->pitch == s_virtualWidth && w == s_virtualWidth)
		{
			memcpy(dst, src, (size_t)w * h);
		}
		else
		{
			for (u32 y = 0; y < h; y++)
			{
				memcpy(dst + y * s_surface->pitch, src + y * s_virtualWidth, w);
			}
		}

		if (s_lastFrameSize < size)
		{
			free(s_lastFrame);
			s_lastFrame = (u8*)malloc(size);
			s_lastFrameSize = s_lastFrame ? size : 0;
		}
		if (s_lastFrame) { memcpy(s_lastFrame, buffer, size); }
	}

	void bindVirtualDisplay() {}
	void copyToVirtualDisplay(RenderTargetHandle src) {}
	void copyBackbufferToRenderTarget(RenderTargetHandle dst) {}
	void clearVirtualDisplay(f32* color, bool clearColor) {}

	void setPalette(const u32* palette)
	{
		if (!palette) { return; }
		if (memcmp(s_paletteCpu, palette, sizeof(s_paletteCpu)) != 0)
		{
			memcpy(s_paletteCpu, palette, sizeof(s_paletteCpu));
			s_paletteDirty = true;
		}
	}

	const u32* getPalette() { return s_paletteCpu; }
	const TextureGpu* getPaletteTexture() { return &s_dummyTexture; }
	void setColorCorrection(bool enabled, const ColorCorrection* color, bool bloomChanged) {}
	bool getWidescreen() { return s_widescreen; }
	bool getFrameBufferAsync() { return false; }
	bool getGPUColorConvert() { return false; }
	void* getVirtualDisplayGpuPtr() { return nullptr; }

	u32 getVirtualDisplayWidth2D() { return s_virtualWidthUi; }
	u32 getVirtualDisplayWidth3D() { return s_virtualWidth3d; }
	u32 getVirtualDisplayHeight() { return s_virtualHeight; }

	u32 getVirtualDisplayOffset2D()
	{
		if (s_virtualWidth <= s_virtualWidthUi) { return 0; }
		return (s_virtualWidth - s_virtualWidthUi) >> 1;
	}

	u32 getVirtualDisplayOffset3D()
	{
		if (s_virtualWidth <= s_virtualWidth3d) { return 0; }
		return (s_virtualWidth - s_virtualWidth3d) >> 1;
	}

	// Render targets, textures and drawing: nothing to draw with.
	RenderTargetHandle createRenderTarget(u32 width, u32 height, bool hasDepthBuffer)
	{
		TextureGpu* texture = new TextureGpu();
		texture->create(width, height);
		return (RenderTargetHandle)texture;
	}

	void freeRenderTarget(RenderTargetHandle handle)
	{
		delete (TextureGpu*)handle;
	}

	void bindRenderTarget(RenderTargetHandle handle) {}
	void clearRenderTarget(RenderTargetHandle handle, const f32* clearColor, f32 clearDepth) {}
	void clearRenderTargetDepth(RenderTargetHandle handle, f32 clearDepth) {}
	void copyRenderTarget(RenderTargetHandle dst, RenderTargetHandle src) {}
	void unbindRenderTarget() {}

	const TextureGpu* getRenderTargetTexture(RenderTargetHandle rtHandle)
	{
		return (const TextureGpu*)rtHandle;
	}

	void getRenderTargetDim(RenderTargetHandle rtHandle, u32* width, u32* height)
	{
		const TextureGpu* texture = (const TextureGpu*)rtHandle;
		*width = texture ? texture->getWidth() : 0;
		*height = texture ? texture->getHeight() : 0;
	}

	void setViewport(s32 x, s32 y, s32 w, s32 h) {}
	void setScissorRect(bool enable, s32 x, s32 y, s32 w, s32 h) {}

	TextureGpu* createTexture(u32 width, u32 height, TexFormat format)
	{
		TextureGpu* texture = new TextureGpu();
		texture->create(width, height, format);
		return texture;
	}

	TextureGpu* createTextureArray(u32 width, u32 height, u32 layers, u32 channels, u32 mipCount)
	{
		TextureGpu* texture = new TextureGpu();
		texture->createArray(width, height, layers, channels, mipCount);
		return texture;
	}

	TextureGpu* createTexture(u32 width, u32 height, const u32* data, MagFilter magFilter)
	{
		TextureGpu* texture = new TextureGpu();
		texture->createWithData(width, height, data, magFilter);
		return texture;
	}

	void freeTexture(TextureGpu* texture)
	{
		delete texture;
	}

	void getTextureDim(TextureGpu* texture, u32* width, u32* height)
	{
		*width = texture->getWidth();
		*height = texture->getHeight();
	}

	void* getGpuPtr(const TextureGpu* texture) { return (void*)texture; }
	void bloomPostEnable(bool enable) {}
	void drawIndexedTriangles(u32 triCount, u32 indexStride, u32 indexStart) {}
	void drawLines(u32 lineCount) {}
	void bindGlobalVAO() {}
};
