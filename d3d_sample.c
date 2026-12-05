/*
 * d3d_sample.c: device and buffer globals (InitDeviceIfNeeded + CreateBackbuffers)
 *
 * These are from my OpenGL to D3D11 port which the full source is not
 * being released, this sample is provided as a reference for anyone doing a
 * port. If you use it, please credit me.
 *
 * Build cl d3d_sample.c /link user32.lib d3d11.lib dxgi.lib d3dcompiler.lib dxguid.lib
 *
 *
 * BSD 2-Clause License
 *
 * Copyright (c) 2026, 4c0v
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <string.h>

#define SAFE_RELEASE(p) do { if (p) { IUnknown_Release((IUnknown*)(p)); (p) = NULL; } } while (0)

/* device context swap chain and everything that talks to the GPU goes here*/
static ID3D11Device*           gDev;
static ID3D11DeviceContext*    gCtx;
static IDXGISwapChain*         gSC;

/* main colour buffer (R16G16B16A16_FLOAT) game draws here thus post reads it.*/
static ID3D11Texture2D*          gColor;
static ID3D11RenderTargetView*   gRTV;
static ID3D11ShaderResourceView* gColorSRV;

/* depth buffer (R24G8 typeless) SSAO, SSR, TAA glow read it*/
static ID3D11Texture2D*          gDepth;
static ID3D11DepthStencilView*   gDSV;
static ID3D11ShaderResourceView* gDepthSRV;

/* the real back buffer PresentFrame() copies gColor into it thus flipped*/
static ID3D11RenderTargetView*   gBackRTV;

static HWND gHwnd;
static int  gW = 800, gH = 600, gSwapInterval = 1;
static int  gFL11 = 1;

/* frame flags 3D frame seen post pass done frame counter*/
static int gHad3D, gPostDone, gFrameNo;

/* projection of the 3D scene (column-major 4x4) and light gain*/
static float gScenProj[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static float gLightGain = 1.0f;

/* post settings constant buffer gCbPost = MakeCB(496)*/
static ID3D11Buffer* gCbPost;

/* currently bound Cg vertex and or fragment programs opaque here*/
typedef struct CgProg CgProg;
static CgProg* gBoundVP;
static CgProg* gBoundFP;

/* blit pipeline used by PresentFrame()*/
static ID3D11VertexShader* gBlitVS;
static ID3D11PixelShader*  gBlitPS;
static ID3D11SamplerState* gBlitSamp;

/* colour = float16 RGBA depth = R24G8 typeless so it can be both
 * D24_UNORM_S8_UINT depth-stencil view and an R24_UNORM_X8_TYPELESS SRV*/
static void CreateBackbuffers(int w, int h)
{
    D3D11_TEXTURE2D_DESC d;
    D3D11_DEPTH_STENCIL_VIEW_DESC dv;
    D3D11_SHADER_RESOURCE_VIEW_DESC sv;
    float z[4] = {0, 0, 0, 1};

    SAFE_RELEASE(gRTV);
    SAFE_RELEASE(gDSV);
    SAFE_RELEASE(gDepthSRV);
    SAFE_RELEASE(gColorSRV);
    SAFE_RELEASE(gColor);
    SAFE_RELEASE(gDepth);

    memset(&d, 0, sizeof d);
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Device_CreateTexture2D(gDev, &d, NULL, &gColor);
    ID3D11Device_CreateRenderTargetView(gDev, (ID3D11Resource*)gColor, NULL, &gRTV);
    ID3D11Device_CreateShaderResourceView(gDev, (ID3D11Resource*)gColor, NULL, &gColorSRV);

    d.Format = DXGI_FORMAT_R24G8_TYPELESS;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Device_CreateTexture2D(gDev, &d, NULL, &gDepth);

    memset(&dv, 0, sizeof dv);
    dv.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    ID3D11Device_CreateDepthStencilView(gDev, (ID3D11Resource*)gDepth, &dv, &gDSV);

    memset(&sv, 0, sizeof sv);
    sv.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MipLevels = 1;
    ID3D11Device_CreateShaderResourceView(gDev, (ID3D11Resource*)gDepth, &sv, &gDepthSRV);

    ID3D11DeviceContext_OMSetRenderTargets(gCtx, 1, &gRTV, gDSV);
    ID3D11DeviceContext_ClearRenderTargetView(gCtx, gRTV, z);
    ID3D11DeviceContext_ClearDepthStencilView(gCtx, gDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

static int InitDevice(void)
{
    DXGI_SWAP_CHAIN_DESC sd;
    D3D_FEATURE_LEVEL fls[3] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got;
    HRESULT hr;
    ID3D11Texture2D* bb = NULL;
    RECT rc;

    if (gDev)
        return 1;

    GetClientRect(gHwnd, &rc);
    gW = (rc.right - rc.left) > 1 ? (rc.right - rc.left) : 1;
    gH = (rc.bottom - rc.top) > 1 ? (rc.bottom - rc.top) : 1;

    memset(&sd, 0, sizeof sd);
    sd.BufferCount = 1;
    sd.BufferDesc.Width = gW;
    sd.BufferDesc.Height = gH;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = gHwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, fls, 3,
                                       D3D11_SDK_VERSION, &sd, &gSC, &gDev, &got, &gCtx);
    if (FAILED(hr))
        return 0;
    gFL11 = got >= D3D_FEATURE_LEVEL_11_0;

    /* real back buffer to gBackRTV*/
    IDXGISwapChain_GetBuffer(gSC, 0, &IID_ID3D11Texture2D, (void**)&bb);
    ID3D11Device_CreateRenderTargetView(gDev, (ID3D11Resource*)bb, NULL, &gBackRTV);
    SAFE_RELEASE(bb);

    CreateBackbuffers(gW, gH);
    return 1;
}

/* sample constant buffer like gCbPost (size must be a multiple of 16)*/
static ID3D11Buffer* MakeCB(UINT bytes)
{
    D3D11_BUFFER_DESC bd;
    ID3D11Buffer* b = NULL;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = (bytes + 15u) & ~15u;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Device_CreateBuffer(gDev, &bd, NULL, &b);
    return b;
}

/* fullscreen triangle blit and V is flipped (GL bottom-left to D3D top-left)*/
static const char kBlitHLSL[] =
    "Texture2D t : register(t0); SamplerState s : register(s0);\n"
    "struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };\n"
    "V vs(uint id : SV_VertexID) {\n"
    "  float2 c = float2((id << 1) & 2, id & 2); V o;\n"
    "  o.p = float4(c * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "  o.uv = float2(c.x, 1.0 - c.y); return o; }\n"
    "float4 ps(V i) : SV_Target { return float4(saturate(t.Sample(s, i.uv).rgb), 1); }\n";

static int InitBlit(void)
{
    ID3DBlob *vb = NULL, *pb = NULL, *err = NULL;
    D3D11_SAMPLER_DESC sd;
    if (FAILED(D3DCompile(kBlitHLSL, sizeof kBlitHLSL - 1, NULL, NULL, NULL, "vs", "vs_4_0", 0, 0, &vb, &err)))
        return 0;
    SAFE_RELEASE(err);
    if (FAILED(D3DCompile(kBlitHLSL, sizeof kBlitHLSL - 1, NULL, NULL, NULL, "ps", "ps_4_0", 0, 0, &pb, &err)))
        return 0;
    ID3D11Device_CreateVertexShader(gDev, ID3D10Blob_GetBufferPointer(vb), ID3D10Blob_GetBufferSize(vb), NULL, &gBlitVS);
    ID3D11Device_CreatePixelShader(gDev, ID3D10Blob_GetBufferPointer(pb), ID3D10Blob_GetBufferSize(pb), NULL, &gBlitPS);
    SAFE_RELEASE(vb);
    SAFE_RELEASE(pb);

    memset(&sd, 0, sizeof sd);
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11Device_CreateSamplerState(gDev, &sd, &gBlitSamp);
    return gBlitVS && gBlitPS && gBlitSamp;
}

/* copy the finished colour buffer into the real back buffer and present*/
static void PresentFrame(void)
{
    D3D11_VIEWPORT vp;
    ID3D11ShaderResourceView* nullsrv = NULL;

    vp.TopLeftX = vp.TopLeftY = 0;
    vp.Width = (float)gW;
    vp.Height = (float)gH;
    vp.MinDepth = 0;
    vp.MaxDepth = 1;

    ID3D11DeviceContext_OMSetRenderTargets(gCtx, 1, &gBackRTV, NULL);
    ID3D11DeviceContext_RSSetViewports(gCtx, 1, &vp);
    ID3D11DeviceContext_IASetPrimitiveTopology(gCtx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_IASetInputLayout(gCtx, NULL);
    ID3D11DeviceContext_VSSetShader(gCtx, gBlitVS, NULL, 0);
    ID3D11DeviceContext_PSSetShader(gCtx, gBlitPS, NULL, 0);
    ID3D11DeviceContext_PSSetShaderResources(gCtx, 0, 1, &gColorSRV);
    ID3D11DeviceContext_PSSetSamplers(gCtx, 0, 1, &gBlitSamp);
    ID3D11DeviceContext_Draw(gCtx, 3, 0);
    ID3D11DeviceContext_PSSetShaderResources(gCtx, 0, 1, &nullsrv);

    IDXGISwapChain_Present(gSC, gSwapInterval, 0);

    /* back to the main colour and or depth targets for the next frame*/
    ID3D11DeviceContext_OMSetRenderTargets(gCtx, 1, &gRTV, gDSV);
    gHad3D = 0;
    gPostDone = 0;
    gFrameNo++;
}

static void Shutdown(void)
{
    SAFE_RELEASE(gCbPost);
    SAFE_RELEASE(gBlitSamp);
    SAFE_RELEASE(gBlitPS);
    SAFE_RELEASE(gBlitVS);
    SAFE_RELEASE(gBackRTV);
    SAFE_RELEASE(gRTV);
    SAFE_RELEASE(gDSV);
    SAFE_RELEASE(gDepthSRV);
    SAFE_RELEASE(gColorSRV);
    SAFE_RELEASE(gColor);
    SAFE_RELEASE(gDepth);
    SAFE_RELEASE(gSC);
    SAFE_RELEASE(gCtx);
    SAFE_RELEASE(gDev);
}
/*  demo here*/
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show)
{
    WNDCLASSA wc;
    MSG msg;
    int running = 1;
    (void)hp; (void)cmd;

    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "D3DSample";
    RegisterClassA(&wc);
    gHwnd = CreateWindowA("D3DSample", "D3D11 sample", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                          CW_USEDEFAULT, CW_USEDEFAULT, gW, gH, NULL, NULL, hi, NULL);
    (void)show;

    if (!InitDevice() || !InitBlit())
        return 1;
    gCbPost = MakeCB(496);

    while (running)
    {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT) running = 0;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        {   /* stand in or by for the game 3D draws animated clear colour plus depth*/
            float t = (float)(gFrameNo % 240) / 240.0f;
            float c[4] = {t, 0.2f, 1.0f - t, 1.0f};
            ID3D11DeviceContext_ClearRenderTargetView(gCtx, gRTV, c);
            ID3D11DeviceContext_ClearDepthStencilView(gCtx, gDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);
            gHad3D = 1;
        }
        PresentFrame();
    }
    Shutdown();
    return 0;
}