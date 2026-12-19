// Draw-based copies: presenting the TV/DRC image to the swap chain and depth <-> color surface copies.
// Both reuse the GLSL shaders written for the Vulkan backend.

#include "Cafe/HW/Latte/Renderer/D3D12/D3D12Renderer.h"
#include "Cafe/HW/Latte/Renderer/D3D12/D3D12InternalPipelines.h"
#include "Cafe/HW/Latte/Renderer/D3D12/D3D12PipelineCache.h"
#include "Cafe/HW/Latte/Renderer/D3D12/D3D12SwapChain.h"
#include "Cafe/HW/Latte/Renderer/D3D12/RendererShaderD3D12.h"
#include "Cafe/HW/Latte/Renderer/D3D12/LatteTextureD3D12.h"
#include "Cafe/HW/Latte/Renderer/D3D12/LatteTextureViewD3D12.h"
#include "Cafe/HW/Latte/Renderer/RendererOuputShader.h"
#include "Cafe/HW/Latte/Core/LatteTexture.h"


// Same GLSL as _vkGenSurfaceCopyShader_vs / _ps_depthToColor / _ps_colorToDepth in VulkanSurfaceCopy.cpp, except that
// the four vec2 corners are packed into two vec4: a vec2 array has a 8 byte stride in Vulkan push constants (std430)
// but HLSL constant buffer arrays always have a 16 byte stride. The memory layout is unchanged (8 floats, then ivec2)
static const char* s_copySurfaceVS =
	"#version 450\r\n"
	"layout(location = 0) out flat ivec2 passSrcTexelOffset;\r\n"
	"layout(push_constant) uniform pushConstants {\r\n"
	"vec4 vertexOffsets[2];\r\n"
	"ivec2 srcTexelOffset;\r\n"
	"}uf_pushConstants;\r\n"
	"\r\n"
	"void main(){\r\n"
	"vec2 tPOS;\r\n"
	"switch(gl_VertexIndex)"
	"{\r\n"
	"case 0: tPOS = uf_pushConstants.vertexOffsets[0].xy; break;\r\n"
	"case 1: tPOS = uf_pushConstants.vertexOffsets[0].zw; break;\r\n"
	"case 2: tPOS = uf_pushConstants.vertexOffsets[1].zw; break;\r\n"
	"case 3: tPOS = uf_pushConstants.vertexOffsets[0].xy; break;\r\n"
	"case 4: tPOS = uf_pushConstants.vertexOffsets[1].xy; break;\r\n"
	"case 5: tPOS = uf_pushConstants.vertexOffsets[1].zw; break;\r\n"
	"}"
	"passSrcTexelOffset = uf_pushConstants.srcTexelOffset;\r\n"
	"gl_Position = vec4(tPOS, 0, 1.0);\r\n"
	"}\r\n";

static const char* s_copySurfacePSColorToDepth =
	"#version 450\r\n"
	"layout(location = 0) in flat ivec2 passSrcTexelOffset;\r\n"
	"layout(binding = 0) uniform sampler2D textureSrc;\r\n"
	"in vec4 gl_FragCoord;\r\n"
	"\r\n"
	"void main(){\r\n"
	"gl_FragDepth = texelFetch(textureSrc, passSrcTexelOffset + ivec2(gl_FragCoord.xy), 0).r;\r\n"
	"}\r\n";

static const char* s_copySurfacePSDepthToColor =
	"#version 450\r\n"
	"layout(location = 0) in flat ivec2 passSrcTexelOffset;\r\n"
	"layout(binding = 0) uniform sampler2D textureSrc;\r\n"
	"layout(location = 0) out vec4 colorOut0;\r\n"
	"in vec4 gl_FragCoord;\r\n"
	"\r\n"
	"void main(){\r\n"
	"colorOut0.r = texelFetch(textureSrc, passSrcTexelOffset + ivec2(gl_FragCoord.xy), 0).r;\r\n"
	"}\r\n";

// copies between differently scaled textures of the same format (graphic pack resolution rules): every target pixel
// reads the source texel at the same relative position. Same push constants as the copy VS, plus the target origin and
// the size ratio
static const char* s_copySurfacePSDepthScaled =
	"#version 450\r\n"
	"layout(location = 0) in flat ivec2 passSrcTexelOffset;\r\n"
	"layout(binding = 0) uniform sampler2D textureSrc;\r\n"
	"layout(push_constant) uniform pushConstants {\r\n"
	"vec4 vertexOffsets[2];\r\n"
	"ivec2 srcTexelOffset;\r\n"
	"vec2 dstOrigin;\r\n"
	"vec2 srcScale;\r\n"
	"}uf_pushConstants;\r\n"
	"in vec4 gl_FragCoord;\r\n"
	"\r\n"
	"void main(){\r\n"
	"ivec2 p = uf_pushConstants.srcTexelOffset + ivec2((gl_FragCoord.xy - uf_pushConstants.dstOrigin) * uf_pushConstants.srcScale);\r\n"
	"gl_FragDepth = texelFetch(textureSrc, p, 0).r;\r\n"
	"}\r\n";

static const char* s_copySurfacePSColorScaled =
	"#version 450\r\n"
	"layout(location = 0) in flat ivec2 passSrcTexelOffset;\r\n"
	"layout(binding = 0) uniform sampler2D textureSrc;\r\n"
	"layout(push_constant) uniform pushConstants {\r\n"
	"vec4 vertexOffsets[2];\r\n"
	"ivec2 srcTexelOffset;\r\n"
	"vec2 dstOrigin;\r\n"
	"vec2 srcScale;\r\n"
	"}uf_pushConstants;\r\n"
	"layout(location = 0) out vec4 colorOut0;\r\n"
	"in vec4 gl_FragCoord;\r\n"
	"\r\n"
	"void main(){\r\n"
	"ivec2 p = uf_pushConstants.srcTexelOffset + ivec2((gl_FragCoord.xy - uf_pushConstants.dstOrigin) * uf_pushConstants.srcScale);\r\n"
	"colorOut0 = texelFetch(textureSrc, p, 0);\r\n"
	"}\r\n";

void D3D12Renderer::surfaceCopy_init()
{
	m_internal = std::make_unique<InternalPipelines>();
	m_internal->copyVS.reset(CreateInternalShader(RendererShader::ShaderType::kVertex, s_copySurfaceVS));
	m_internal->copyPSDepthToColor.reset(CreateInternalShader(RendererShader::ShaderType::kFragment, s_copySurfacePSDepthToColor));
	m_internal->copyPSColorToDepth.reset(CreateInternalShader(RendererShader::ShaderType::kFragment, s_copySurfacePSColorToDepth));
	m_internal->copyPSDepthScaled.reset(CreateInternalShader(RendererShader::ShaderType::kFragment, s_copySurfacePSDepthScaled));
	m_internal->copyPSColorScaled.reset(CreateInternalShader(RendererShader::ShaderType::kFragment, s_copySurfacePSColorScaled));
}

void D3D12Renderer::surfaceCopy_shutdown()
{
	m_internal.reset();
}

void D3D12Renderer::surfaceCopy_notifyViewRelease(LatteTextureViewD3D12* view)
{
	// surface copies use temporary descriptors, nothing is cached per view
}

static D3D12_SAMPLER_DESC _MakeSampler(bool linear)
{
	D3D12_SAMPLER_DESC s{};
	s.Filter = linear ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_MIN_MAG_MIP_POINT;
	s.AddressU = s.AddressV = s.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	s.MaxAnisotropy = 1;
	s.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
	s.MaxLOD = D3D12_FLOAT32_MAX;
	return s;
}

void D3D12Renderer::DrawBackbufferQuad(LatteTextureView* texView, RendererOutputShader* shader, bool useLinearTexFilter,
	sint32 imageX, sint32 imageY, sint32 imageWidth, sint32 imageHeight, bool padView, bool clearBackground)
{
	if (!AcquireBackbuffer(!padView))
		return;
	D3D12SwapChain* swapChain = GetSwapChainObj(!padView);
	auto* view = static_cast<LatteTextureViewD3D12*>(texView);
	auto* vs = static_cast<RendererShaderD3D12*>(shader->GetVertexShader());
	auto* ps = static_cast<RendererShaderD3D12*>(shader->GetFragmentShader());
	const bool blend = m_backbufferQuadOpacity < 1.0f;
	ID3D12PipelineState* pso = m_pipelineCache->GetInternalPipeline(vs, ps, D3D12SwapChain::kFormat, DXGI_FORMAT_UNKNOWN, false, false, blend);
	if (!pso)
		return;
	// acquire the sampler table before recording any state (see GetSamplerTable)
	D3D12_SAMPLER_DESC sampler = _MakeSampler(useLinearTexFilter);
	const D3D12_GPU_DESCRIPTOR_HANDLE samplerTable = GetSamplerTable(&sampler, 1);

	TransitionTexture(view->GetBaseTexture(), view->firstMip, view->numMip, view->firstSlice, view->numSlice, LatteTextureD3D12::kShaderReadState);
	FlushBarriers();

	if (!m_state.rootSignatureBound)
		BindRootSignatureAndHeaps();
	D3D12_CPU_DESCRIPTOR_HANDLE rtv = swapChain->GetCurrentRTV();
	m_cmdList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
	if (clearBackground)
	{
		const float clearColor[4] = { 0, 0, 0, 0 };
		m_cmdList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
	}
	D3D12_VIEWPORT vp{ (float)imageX, (float)imageY, (float)imageWidth, (float)imageHeight, 0.0f, 1.0f };
	D3D12_RECT scissor{ 0, 0, (LONG)swapChain->GetWidth(), (LONG)swapChain->GetHeight() };
	m_cmdList->RSSetViewports(1, &vp);
	m_cmdList->RSSetScissorRects(1, &scissor);
	m_cmdList->SetPipelineState(pso);
	if (blend)
	{
		const float factor[4] = { m_backbufferQuadOpacity, m_backbufferQuadOpacity, m_backbufferQuadOpacity, m_backbufferQuadOpacity };
		m_cmdList->OMSetBlendFactor(factor);
	}
	m_cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	auto outputUniforms = shader->FillUniformBlockBuffer(*texView, { imageWidth, imageHeight }, padView);
	D3D12UploadAllocation ub = AllocateUpload(AlignUp<uint64>(sizeof(outputUniforms), D3D12Const::kCBVAlignment), D3D12Const::kCBVAlignment);
	memcpy(ub.cpuPtr, &outputUniforms, sizeof(outputUniforms));

	const D3D12BindingRemap& remap = ps->GetBindingRemap();
	D3D12StageTableDesc table;
	if (sint32 reg = remap.GetCBV(1); reg >= 0) // "parameters" block, binding 1 in the Vulkan variant
	{
		table.cbvAddress[reg] = ub.gpuAddress;
		table.cbvSize[reg] = (uint32)sizeof(outputUniforms);
	}
	if (sint32 reg = remap.GetSRV(0); reg >= 0)
		table.srv[reg] = view->GetSRVRGBA();
	m_cmdList->SetGraphicsRootDescriptorTable(D3D12Const::RootParamStageTable(D3D12Const::Stage::Pixel), WriteStageTable(table));
	m_cmdList->SetGraphicsRootDescriptorTable(D3D12Const::RootParamStageSamplers(D3D12Const::Stage::Pixel), samplerTable);
	uint32 runtimeData[D3D12Const::kRuntimeDataDwords]{};
	m_cmdList->SetGraphicsRoot32BitConstants(D3D12Const::kRootParamRuntimeData, D3D12Const::kRuntimeDataDwords, runtimeData, 0);

	m_cmdList->DrawInstanced(6, 1, 0, 0);

	swapChain->SetDefinedContent();
	InvalidateDrawState();
	m_hasRecordedWork = true;
}

void D3D12Renderer::surfaceCopy_copySurfaceWithFormatConversion(LatteTexture* sourceTexture, sint32 srcMip, sint32 srcSlice, LatteTexture* destinationTexture, sint32 dstMip, sint32 dstSlice, sint32 width, sint32 height)
{
	sint32 effectiveCopyWidth = width;
	sint32 effectiveCopyHeight = height;
	LatteTexture_scaleToEffectiveSize(sourceTexture, &effectiveCopyWidth, &effectiveCopyHeight, 0);

	auto* srcTex = static_cast<LatteTextureD3D12*>(sourceTexture);
	auto* dstTex = static_cast<LatteTextureD3D12*>(destinationTexture);
	if (!LatteTexture_doesEffectiveRescaleRatioMatch(srcTex, srcMip, dstTex, dstMip))
	{
		cemuLog_logDebug(LogType::Force, "surfaceCopy_copySurfaceWithFormatConversion(): Mismatching dimensions");
		return;
	}
	if (Latte::GetFormatBits(srcTex->format) != Latte::GetFormatBits(dstTex->format))
	{
		cemuLog_logDebug(LogType::Force, "surfaceCopy_copySurfaceWithFormatConversion(): Mismatching BPP");
		return;
	}
	cemu_assert_debug(srcTex != dstTex);
	if (RecordSurfaceCopyDraw(srcTex, srcMip, srcSlice, 0, 0, dstTex, dstMip, dstSlice, 0, 0, effectiveCopyWidth, effectiveCopyHeight))
		LatteTexture_TrackTextureGPUWrite(dstTex, dstSlice, dstMip, LatteTexture_getNextUpdateEventCounter());
}

bool D3D12Renderer::texture_copySliceScaled(LatteTexture* src, sint32 srcMip, sint32 srcSlice, sint32 srcX, sint32 srcY, sint32 srcWidth, sint32 srcHeight, LatteTexture* dst, sint32 dstMip, sint32 dstSlice, sint32 dstX, sint32 dstY, sint32 dstWidth, sint32 dstHeight)
{
	auto* srcTex = static_cast<LatteTextureD3D12*>(src);
	auto* dstTex = static_cast<LatteTextureD3D12*>(dst);
	// same format only: the shader copies texel values without conversion (depth through the depth SRV/DSV formats)
	if (srcTex->isDepth != dstTex->isDepth || srcTex->format != dstTex->format || srcTex == dstTex || srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0)
		return false;
	if (!dstTex->isDepth && ((uint32)dstTex->format & (uint32)Latte::E_GX2SURFFMT::FMT_BIT_INT) != 0)
		return false; // the color shader reads and writes floats
	if (!RecordSurfaceCopyDraw(srcTex, srcMip, srcSlice, srcX, srcY, dstTex, dstMip, dstSlice, dstX, dstY, dstWidth, dstHeight, srcWidth, srcHeight))
		return false;
	LatteTexture_TrackTextureGPUWrite(dstTex, dstSlice, dstMip, LatteTexture_getNextUpdateEventCounter());
	return true;
}

// Draws a width x height region of srcTex at (srcX, srcY) to (dstX, dstY) of dstTex: a depth target gets the source's
// first channel as depth (depth <-> color conversions, and depth copies D3D12 can't do with CopyTextureRegion: those
// must cover whole subresources), a color target gets it in red. With srcWidth/srcHeight set, the source region is scaled
// to the target's and all channels are copied (same format)
bool D3D12Renderer::RecordSurfaceCopyDraw(LatteTextureD3D12* srcTex, sint32 srcMip, sint32 srcSlice, sint32 srcX, sint32 srcY, LatteTextureD3D12* dstTex, sint32 dstMip, sint32 dstSlice, sint32 dstX, sint32 dstY, sint32 width, sint32 height, sint32 srcWidth, sint32 srcHeight, ID3D12Resource* stagingSrc)
{
	// stagingSrc: a plain 2D texture of the target's format, already readable by shaders, instead of srcTex
	const bool scaled = stagingSrc || (srcWidth > 0 && srcHeight > 0 && (srcWidth != width || srcHeight != height));
	RendererShaderD3D12* ps;
	if (scaled)
		ps = dstTex->isDepth ? m_internal->copyPSDepthScaled.get() : m_internal->copyPSColorScaled.get();
	else
		ps = dstTex->isDepth ? m_internal->copyPSColorToDepth.get() : m_internal->copyPSDepthToColor.get();
	if (!ps)
		return false;
	DXGI_FORMAT rtvFormat = dstTex->isDepth ? DXGI_FORMAT_UNKNOWN : dstTex->GetFormatInfo().rtvFormat;
	if (stagingSrc && rtvFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)
		rtvFormat = DXGI_FORMAT_R8G8B8A8_UNORM; // the bits as they are, no conversion on either side
	const DXGI_FORMAT dsvFormat = dstTex->isDepth ? dstTex->GetFormatInfo().dsvFormat : DXGI_FORMAT_UNKNOWN;
	if (!dstTex->isDepth && rtvFormat == DXGI_FORMAT_UNKNOWN)
	{
		cemuLog_logDebugOnce(LogType::Force, "D3D12: Surface copy into non-renderable format {:04x}", (uint32)dstTex->format);
		return false;
	}
	ID3D12PipelineState* pso = m_pipelineCache->GetInternalPipeline(m_internal->copyVS.get(), ps, rtvFormat, dsvFormat, dstTex->isDepth, false);
	ID3D12Resource* srcResource = stagingSrc ? stagingSrc : srcTex->GetResource();
	if (!pso || !srcResource || !dstTex->GetResource())
		return false;
	// acquire the sampler table before recording any state (see GetSamplerTable)
	D3D12_SAMPLER_DESC sampler = _MakeSampler(false);
	const D3D12_GPU_DESCRIPTOR_HANDLE samplerTable = GetSamplerTable(&sampler, 1);

	// source SRV of a single mip/slice. Depth textures are read through their depth SRV format
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = stagingSrc ? rtvFormat : srcTex->GetFormatInfo().srvFormat;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
	srvDesc.Texture2DArray.MostDetailedMip = srcMip;
	srvDesc.Texture2DArray.MipLevels = 1;
	srvDesc.Texture2DArray.FirstArraySlice = srcSlice;
	srvDesc.Texture2DArray.ArraySize = 1;
	if (srcSlice == 0)
	{
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Texture2D.MostDetailedMip = srcMip;
		srvDesc.Texture2D.MipLevels = 1;
		srvDesc.Texture2D.PlaneSlice = 0;
	}
	D3D12_CPU_DESCRIPTOR_HANDLE srv = m_stagingViewHeap->Allocate();
	m_device->CreateShaderResourceView(srcResource, &srvDesc, srv);

	if (!stagingSrc)
		TransitionTexture(srcTex, srcMip, 1, srcSlice, 1, LatteTextureD3D12::kShaderReadState);
	TransitionTexture(dstTex, dstMip, 1, dstSlice, 1, dstTex->isDepth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_RENDER_TARGET);
	FlushBarriers();

	D3D12_CPU_DESCRIPTOR_HANDLE target{};
	if (dstTex->isDepth)
	{
		D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
		dsvDesc.Format = dsvFormat;
		dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2DARRAY;
		dsvDesc.Texture2DArray.MipSlice = dstMip;
		dsvDesc.Texture2DArray.FirstArraySlice = dstSlice;
		dsvDesc.Texture2DArray.ArraySize = 1;
		target = m_stagingDSVHeap->Allocate();
		m_device->CreateDepthStencilView(dstTex->GetResource(), &dsvDesc, target);
		m_cmdList->OMSetRenderTargets(0, nullptr, FALSE, &target);
	}
	else
	{
		D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
		rtvDesc.Format = rtvFormat;
		rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
		rtvDesc.Texture2DArray.MipSlice = dstMip;
		rtvDesc.Texture2DArray.FirstArraySlice = dstSlice;
		rtvDesc.Texture2DArray.ArraySize = 1;
		target = m_stagingRTVHeap->Allocate();
		m_device->CreateRenderTargetView(dstTex->GetResource(), &rtvDesc, target);
		m_cmdList->OMSetRenderTargets(1, &target, FALSE, nullptr);
	}

	if (!m_state.rootSignatureBound)
		BindRootSignatureAndHeaps();
	D3D12_VIEWPORT vp{ (float)dstX, (float)dstY, (float)width, (float)height, 0.0f, 1.0f };
	D3D12_RECT scissor{ dstX, dstY, dstX + width, dstY + height };
	m_cmdList->RSSetViewports(1, &vp);
	m_cmdList->RSSetScissorRects(1, &scissor);
	m_cmdList->SetPipelineState(pso);
	m_cmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	struct
	{
		float vertexOffsets[4 * 2];
		sint32 srcTexelOffset[2];
		float dstOrigin[2]; // scaled copy only
		float srcScale[2];
	} pushConstants = { { -1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f }, { srcX - dstX, srcY - dstY } }; // the shader adds the target pixel position
	if (scaled)
	{
		pushConstants.srcTexelOffset[0] = srcX;
		pushConstants.srcTexelOffset[1] = srcY;
		pushConstants.dstOrigin[0] = (float)dstX;
		pushConstants.dstOrigin[1] = (float)dstY;
		pushConstants.srcScale[0] = (float)srcWidth / (float)width;
		pushConstants.srcScale[1] = (float)srcHeight / (float)height;
	}
	SetPushConstants(&pushConstants, scaled ? sizeof(pushConstants) : offsetof(decltype(pushConstants), dstOrigin));

	const D3D12BindingRemap& remap = ps->GetBindingRemap();
	D3D12StageTableDesc table;
	if (sint32 reg = remap.GetSRV(0); reg >= 0)
		table.srv[reg] = srv;
	m_cmdList->SetGraphicsRootDescriptorTable(D3D12Const::RootParamStageTable(D3D12Const::Stage::Pixel), WriteStageTable(table));
	m_cmdList->SetGraphicsRootDescriptorTable(D3D12Const::RootParamStageSamplers(D3D12Const::Stage::Pixel), samplerTable);
	uint32 runtimeData[D3D12Const::kRuntimeDataDwords]{};
	m_cmdList->SetGraphicsRoot32BitConstants(D3D12Const::kRootParamRuntimeData, D3D12Const::kRuntimeDataDwords, runtimeData, 0);

	m_cmdList->DrawInstanced(6, 1, 0, 0);

	// descriptors were consumed when recording (RTV/DSV) or copied into the shader visible heap (SRV)
	m_stagingViewHeap->Free(srv);
	if (dstTex->isDepth)
		m_stagingDSVHeap->Free(target);
	else
		m_stagingRTVHeap->Free(target);

	InvalidateDrawState();
	m_hasRecordedWork = true;
	return true;
}

D3D12Renderer::DrawUploadStaging* D3D12Renderer::FillUploadStaging(LatteTextureD3D12* tex, uint32 w, uint32 h, uint32 rows, const uint8* data, uint32 srcRowBytes)
{
	// a level load uploads thousands of subresources without a draw in between, so draw_endSequence never submits. Each drawn
	// upload takes a descriptor table: one command list used up the whole heap (Mario Kart 8, loading a course)
	if ((m_stagingUploadsInCommandList >= 256 || m_uploadRing->GetRecordingOverflowBytes() >= 16 * 1024 * 1024) && !D3D12_AbToggle("xbox_one_upload_noflush"))
	{
		cemuLog_logOnce(LogType::Force, "D3D12: Xbox One: long run of uploads, submitted in parts");
		SubmitCommandList(false);
	}
	m_stagingUploadsInCommandList++;
	const D3D12_RESOURCE_DESC& texDesc = tex->GetDesc();
	auto it = std::find_if(m_drawUploadStaging.begin(), m_drawUploadStaging.end(), [&](const DrawUploadStaging& s) { return s.format == texDesc.Format && s.width == w && s.height == h; });
	if (it == m_drawUploadStaging.end())
	{
		DrawUploadStaging s{};
		s.format = texDesc.Format;
		s.width = w;
		s.height = h;
		s.state = D3D12_RESOURCE_STATE_COPY_DEST;
		D3D12_RESOURCE_DESC desc = texDesc;
		desc.Width = w;
		desc.Height = h;
		desc.DepthOrArraySize = 1;
		desc.MipLevels = 1;
		desc.Flags = D3D12_RESOURCE_FLAG_NONE;
		D3D12_HEAP_PROPERTIES heap = D3D12_HeapProps(D3D12_HEAP_TYPE_DEFAULT);
		if (FAILED(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, s.state, nullptr, IID_PPV_ARGS(&s.resource))))
		{
			cemuLog_logOnce(LogType::Force, "D3D12: Xbox One: no staging texture for an upload, using a copy");
			return nullptr;
		}
		if (m_drawUploadStaging.size() >= 32)
		{
			ReleaseResourceDeferred(std::move(m_drawUploadStaging.front().resource));
			m_drawUploadStaging.erase(m_drawUploadStaging.begin());
		}
		m_drawUploadStaging.emplace_back(std::move(s));
	}
	else
	{
		std::rotate(it, it + 1, m_drawUploadStaging.end());
	}
	DrawUploadStaging& staging = m_drawUploadStaging.back();

	D3D12_RESOURCE_DESC desc = staging.resource->GetDesc();
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout;
	UINT numRows;
	UINT64 rowSize, totalBytes;
	m_device->GetCopyableFootprints(&desc, 0, 1, 0, &layout, &numRows, &rowSize, &totalBytes);
	D3D12UploadAllocation upload = AllocateUpload(totalBytes, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
	const uint32 copyRows = std::min<uint32>(rows, numRows);
	for (uint32 row = 0; row < copyRows; row++)
		memcpy(upload.cpuPtr + (size_t)row * layout.Footprint.RowPitch, data + (size_t)row * srcRowBytes, std::min<size_t>(srcRowBytes, (size_t)rowSize));
	TransitionResource(staging.resource.Get(), staging.state, D3D12_RESOURCE_STATE_COPY_DEST);
	FlushBarriers();
	D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
	dst.pResource = staging.resource.Get();
	dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	src.pResource = upload.resource;
	src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	src.PlacedFootprint = layout;
	src.PlacedFootprint.Offset = upload.offset;
	D3D12_NoteCopy("staging upload", dst.pResource, 0, src.pResource, 0, &src.PlacedFootprint.Footprint);
	m_cmdList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
	D3D12_NoteCopyDone();
	m_hasRecordedWork = true;
	return &staging;
}

bool D3D12Renderer::UploadCompressedSlice(LatteTextureD3D12* tex, sint32 mip, sint32 slice, uint32 heightInBlocks, const uint8* data, uint32 srcRowBytes)
{
	const D3D12_RESOURCE_DESC& texDesc = tex->GetDesc();
	// whole blocks: the copy below covers the subresource, whose smallest mips are stored as one 4x4 block too
	const uint32 w = AlignUp<uint32>(std::max<uint32>(1, (uint32)(texDesc.Width >> mip)), 4);
	const uint32 h = AlignUp<uint32>(std::max<uint32>(1, texDesc.Height >> mip), 4);
	DrawUploadStaging* staging = FillUploadStaging(tex, w, h, heightInBlocks, data, srcRowBytes);
	if (!staging)
		return false;
	TransitionResource(staging->resource.Get(), staging->state, D3D12_RESOURCE_STATE_COPY_SOURCE);
	TransitionTexture(tex, mip, 1, slice, 1, D3D12_RESOURCE_STATE_COPY_DEST);
	FlushBarriers();
	D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
	dst.pResource = tex->GetResource();
	dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	dst.SubresourceIndex = tex->GetSubresourceIndex(mip, slice);
	src.pResource = staging->resource.Get();
	src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	D3D12_NoteCopy("compressed slice", dst.pResource, dst.SubresourceIndex, src.pResource, 0, nullptr);
	m_cmdList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
	D3D12_NoteCopyDone();
	static uint32 s_logged = 0;
	if (s_logged++ < 24)
		cemuLog_log(LogType::Force, "D3D12: Xbox One: compressed upload copied, {:08x} {}x{}x{} fmt {:04x} mip {} slice {}", tex->physAddress, texDesc.Width, texDesc.Height,
			texDesc.DepthOrArraySize, (uint32)tex->format, mip, slice);
	return true;
}

bool D3D12Renderer::UploadSliceWithDraw(LatteTextureD3D12* tex, sint32 mip, sint32 slice, uint32 width, uint32 height, const uint8* data, uint32 srcRowBytes)
{
	const D3D12_RESOURCE_DESC& texDesc = tex->GetDesc();
	const uint32 w = std::min<uint32>(width, std::max<uint32>(1, (uint32)(texDesc.Width >> mip)));
	const uint32 h = std::min<uint32>(height, std::max<uint32>(1, texDesc.Height >> mip));
	if (w == 0 || h == 0)
		return false;
	DrawUploadStaging* stagingPtr = FillUploadStaging(tex, w, h, h, data, srcRowBytes);
	if (!stagingPtr)
		return false;
	DrawUploadStaging& staging = *stagingPtr;
	TransitionResource(staging.resource.Get(), staging.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	FlushBarriers();
	const bool drawn = RecordSurfaceCopyDraw(nullptr, 0, 0, 0, 0, tex, mip, slice, 0, 0, (sint32)w, (sint32)h, (sint32)w, (sint32)h, staging.resource.Get());
	static uint32 s_logged = 0;
	if (s_logged++ < 24)
		cemuLog_log(LogType::Force, "D3D12: Xbox One: upload drawn ({}), {:08x} {}x{}x{} fmt {:04x} mip {} slice {}", drawn ? "ok" : "failed", tex->physAddress, texDesc.Width, texDesc.Height,
			texDesc.DepthOrArraySize, (uint32)tex->format, mip, slice);
	return drawn;
}
