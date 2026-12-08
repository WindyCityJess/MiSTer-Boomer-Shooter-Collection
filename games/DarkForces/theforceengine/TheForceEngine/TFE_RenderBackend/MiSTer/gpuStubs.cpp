//////////////////////////////////////////////////////////////////////
// MiSTer hybrid core: there is no GPU. The game is drawn by the
// classic software renderer into an 8-bit framebuffer, which the
// core shows with its palette (renderBackend.cpp). The GPU objects
// the rest of TFE creates (the system UI, the GPU renderer, the
// post effects) exist, but draw nothing.
//////////////////////////////////////////////////////////////////////
#include <TFE_RenderBackend/textureGpu.h>
#include <TFE_RenderBackend/dynamicTexture.h>
#include <TFE_RenderBackend/indexBuffer.h>
#include <TFE_RenderBackend/vertexBuffer.h>
#include <TFE_RenderBackend/shaderBuffer.h>
#include <TFE_RenderBackend/shader.h>
#include <TFE_RenderBackend/renderState.h>
#include <cstring>

// Textures
TextureGpu::~TextureGpu() {}

bool TextureGpu::create(u32 width, u32 height, TexFormat format, bool hasMipmaps, MagFilter magFilter)
{
	m_width = width;
	m_height = height;
	m_channels = (format == TEX_R8 || format == TEX_R16F) ? 1 : 4;
	m_gpuHandle = 1;
	return true;
}

bool TextureGpu::createArray(u32 width, u32 height, u32 layers, u32 channels, u32 mipCount)
{
	m_width = width;
	m_height = height;
	m_layers = layers;
	m_channels = channels;
	m_mipCount = mipCount;
	m_gpuHandle = 1;
	return true;
}

bool TextureGpu::createWithData(u32 width, u32 height, const void* buffer, MagFilter magFilter)
{
	return create(width, height, TEX_RGBA8, false, magFilter);
}

bool TextureGpu::update(const void* buffer, size_t size, s32 layer, s32 mipLevel) { return true; }
void TextureGpu::setFilter(MagFilter magFilter, MinFilter minFilter, bool isArray) const {}
void TextureGpu::bind(u32 slot) const {}
void TextureGpu::clear(u32 slot) {}
void TextureGpu::clearSlots(u32 count, u32 start) {}

void TextureGpu::readCpu(u8* image)
{
	memset(image, 0, m_width * m_height * m_channels * m_bytesPerChannel);
}

// Dynamic textures
std::vector<u8> DynamicTexture::s_tempBuffer;
u32 DynamicTexture::s_alignment = 1;

DynamicTexture::~DynamicTexture()
{
	freeBuffers();
}

bool DynamicTexture::create(u32 width, u32 height, u32 bufferCount, DynamicTexFormat format)
{
	freeBuffers();
	m_width = width;
	m_height = height;
	m_format = format;
	m_bufferCount = 1;
	m_readBuffer = 0;
	m_writeBuffer = 0;
	m_textures = new TextureGpu*[1];
	m_textures[0] = new TextureGpu();
	m_textures[0]->create(width, height, format == DTEX_R8 ? TEX_R8 : TEX_RGBA8);
	return true;
}

void DynamicTexture::resize(u32 newWidth, u32 newHeight)
{
	create(newWidth, newHeight, m_bufferCount, m_format);
}

bool DynamicTexture::changeBufferCount(u32 newBufferCount, bool forceRealloc) { return true; }
void DynamicTexture::update(const void* imageData, size_t size) {}
void DynamicTexture::bind(u32 slot) const {}

void DynamicTexture::freeBuffers()
{
	if (m_textures)
	{
		delete m_textures[0];
		delete[] m_textures;
		m_textures = nullptr;
	}
	m_bufferCount = 0;
}

// Buffers
IndexBuffer::~IndexBuffer() {}
bool IndexBuffer::create(u32 count, u32 stride, bool dynamic, void* initData)
{
	m_count = count;
	m_stride = stride;
	m_dynamic = dynamic;
	return true;
}
void IndexBuffer::destroy() {}
void IndexBuffer::update(const void* buffer, size_t size) {}
u32 IndexBuffer::bind() const { return m_stride; }
void IndexBuffer::unbind() const {}

VertexBuffer::~VertexBuffer() {}
bool VertexBuffer::create(u32 count, u32 stride, u32 attrCount, const AttributeMapping* attrMapping, bool dynamic, void* initData)
{
	m_count = count;
	m_stride = stride;
	m_dynamic = dynamic;
	return true;
}
void VertexBuffer::destroy() {}
void VertexBuffer::update(const void* buffer, size_t size) {}
void VertexBuffer::bind() const {}
void VertexBuffer::unbind() const {}

ShaderBuffer::~ShaderBuffer() {}
bool ShaderBuffer::create(u32 count, const ShaderBufferDef& bufferDef, bool dynamic, void* initData)
{
	m_bufferDef = bufferDef;
	m_count = count;
	m_dynamic = dynamic;
	m_initialized = true;
	return true;
}
void ShaderBuffer::destroy() {}
void ShaderBuffer::update(const void* buffer, size_t size) {}
void ShaderBuffer::bind(s32 bindPoint) const {}
void ShaderBuffer::unbind(s32 bindPoint) const {}
s32 ShaderBuffer::getMaxSize() { return 65536; }

// Shaders
bool Shader::create(const char* vertexShaderCode, const char* fragmentShaderCode, const char* defineString, ShaderVersion version)
{
	m_gpuHandle = 1;
	return true;
}
bool Shader::load(const char* vertexShader, const char* fragmentShader, u32 defineCount, ShaderDefine* defines, ShaderVersion version)
{
	m_gpuHandle = 1;
	return true;
}
void Shader::enableClipPlanes(s32 count) {}
void Shader::destroy() {}
void Shader::bind() {}
void Shader::unbind() {}
void Shader::bindTextureNameToSlot(const char* texName, s32 slot) {}
s32 Shader::getVariableId(const char* name) { return -1; }
void Shader::setVariable(s32 id, ShaderVariableType type, const f32* data) {}
void Shader::setVariable(s32 id, ShaderVariableType type, const s32* data) {}
void Shader::setVariable(s32 id, ShaderVariableType type, const u32* data) {}
void Shader::setVariableArray(s32 id, ShaderVariableType type, const f32* data, u32 count) {}
s32 Shader::getVariables() { return 0; }

// Render state
namespace TFE_RenderState
{
	void clear() {}
	void setStateEnable(bool enable, u32 stateFlags) {}
	void setBlendMode(StateBlendFactor srcFactor, StateBlendFactor dstFactor, StateBlendFunc func) {}
	void setDepthFunction(ComparisonFunction func) {}
	void setStencilFunction(ComparisonFunction func, s32 ref, u32 mask) {}
	void setStencilOp(StencilOp stencilFail, StencilOp depthFail, StencilOp depthStencilPass) {}
	void setColorMask(u32 colorMask) {}
	void setDepthBias(f32 factor, f32 bias) {}
	void enableClipPlanes(s32 count) {}
};
