#include "image.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <stdexcept>

namespace wp {
using Microsoft::WRL::ComPtr;

void writeImage(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgba, float q) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) throw std::runtime_error("WIC factory");
    bool jpg = path.size() > 4 && (path.substr(path.size() - 4) == L".jpg" || path.substr(path.size() - 4) == L".JPG");
    ComPtr<IWICStream> s; f->CreateStream(&s);
    if (FAILED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) throw std::runtime_error("Cannot open output image");
    ComPtr<IWICBitmapEncoder> e; f->CreateEncoder(jpg ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, nullptr, &e);
    e->Initialize(s.Get(), WICBitmapEncoderNoCache);
    ComPtr<IWICBitmapFrameEncode> fr; ComPtr<IPropertyBag2> props; e->CreateNewFrame(&fr, &props);
    if (jpg && props) {
        PROPBAG2 opt{}; opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality"); VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = q;
        props->Write(1, &opt, &v);
    }
    fr->Initialize(props.Get());
    fr->SetSize(UINT(w), UINT(h));
    // Convert RGBA -> BGR (24 bit) which both encoders accept.
    std::vector<uint8_t> bgr(size_t(w) * h * 3);
    for (size_t i = 0; i < size_t(w) * h; i++) { bgr[i * 3] = rgba[i * 4 + 2]; bgr[i * 3 + 1] = rgba[i * 4 + 1]; bgr[i * 3 + 2] = rgba[i * 4]; }
    WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR; fr->SetPixelFormat(&fmt);
    if (FAILED(fr->WritePixels(UINT(h), UINT(w * 3), UINT(bgr.size()), bgr.data()))) throw std::runtime_error("WritePixels");
    fr->Commit(); e->Commit();
}

bool readImage(const std::wstring& path, int& w, int& h, std::vector<uint8_t>& rgba) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> f;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return false;
    ComPtr<IWICBitmapDecoder> d;
    if (FAILED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d))) return false;
    ComPtr<IWICBitmapFrameDecode> fr; if (FAILED(d->GetFrame(0, &fr))) return false;
    ComPtr<IWICFormatConverter> c; f->CreateFormatConverter(&c);
    if (FAILED(c->Initialize(fr.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    UINT uw = 0, uh = 0; c->GetSize(&uw, &uh); w = int(uw); h = int(uh);
    rgba.resize(size_t(w) * h * 4);
    return SUCCEEDED(c->CopyPixels(nullptr, UINT(w * 4), UINT(rgba.size()), rgba.data()));
}
}
