// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdthumb.cpp
	Feature 562: thumbnails of the files of a device (see wpdthumb.h).
*/

#include "precomp.h"
#include "fxfs.h"
#include "wpdfs.h"
#include "wpdthumb.h"
#include "../../common/salwpdrules.h"
#include <wincodec.h>

#pragma comment(lib, "windowscodecs.lib")

using namespace ATL;

// a request for a preview that runs longer is taken for a hanging one
#define WPD_PREVIEW_LIMIT 10000

struct CWpdPreviewPicture
{
    UINT Width = 0, Height = 0;
    std::vector<BYTE> Pixels; // 32 bits per pixel, rows from the top, no padding
    bool Unusable = false; // the listing cannot be asked about at all
};

// 'data' comes from the device: nothing in it is trusted, the size of the picture is limited before it is decoded
static HRESULT DecodePreview(std::vector<BYTE>& data, CWpdPreviewPicture& picture)
{
    CComPtr<IWICImagingFactory> factory;
    CComPtr<IWICStream> stream;
    CComPtr<IWICBitmapDecoder> decoder;
    CComPtr<IWICBitmapFrameDecode> frame;
    CComPtr<IWICBitmapSource> bitmap;
    UINT w = 0, h = 0;
    HRESULT hr = factory.CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER);
    if (SUCCEEDED(hr))
        hr = factory->CreateStream(&stream);
    if (SUCCEEDED(hr))
        hr = stream->InitializeFromMemory(data.data(), (DWORD)data.size());
    if (SUCCEEDED(hr))
        hr = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder);
    if (SUCCEEDED(hr))
        hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr))
        hr = frame->GetSize(&w, &h);
    if (SUCCEEDED(hr) && !SalWpdPreviewSizeOk(w, h))
        hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    if (SUCCEEDED(hr))
        hr = WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, frame, &bitmap);
    if (SUCCEEDED(hr))
    {
        picture.Pixels.resize((size_t)w * h * 4);
        hr = bitmap->CopyPixels(nullptr, w * 4, (UINT)picture.Pixels.size(), picture.Pixels.data());
    }
    if (FAILED(hr))
        return hr;
    // a transparent picture lies on white
    for (size_t i = 0; i < picture.Pixels.size(); i += 4)
    {
        BYTE* p = &picture.Pixels[i];
        BYTE white = 255 - p[3];
        for (int c = 0; c < 3; c++)
            p[c] = (BYTE)min(255, p[c] + white);
        p[3] = 0;
    }
    picture.Width = w;
    picture.Height = h;
    return S_OK;
}

BOOL CWpdPreviews::Load(CWpdBaseContentItem* item, CSalamanderThumbnailMakerAbstract* thumbMaker)
{
    try
    {
        return LoadOne(item, thumbMaker);
    }
    catch (std::bad_alloc&) // (the thread of the program has no handler)
    {
        return FALSE;
    }
}

BOOL CWpdPreviews::LoadOne(CWpdBaseContentItem* item, CSalamanderThumbnailMakerAbstract* thumbMaker)
{
    if (m_off)
        return FALSE;
    if (!WpdLaneUsable(m_lane)) // the first preview, or the lane ended after a while without work
        m_lane = WpdGetLane(item->GetDeviceNoAddRef()->GetPnpId(), wlPreview);

    // the job can outlive this call, so it owns all it needs
    auto picture = std::make_shared<CWpdPreviewPicture>();
    std::wstring id = item->GetInfo().Id;
    CWpdObjectInfo listed = item->GetInfo();
    auto job = std::make_shared<CWpdJob>([picture, id, listed](CWpdLink& link) -> HRESULT
                                         {
        HRESULT hr = link.Open(GENERIC_READ);
        if (FAILED(hr))
        {
            picture->Unusable = !link.Stopped();
            return hr;
        }
        // The ids were read in another connection. Devices give the same ones again, but nothing promises it, and a
        // picture at the wrong file could make the user delete the wrong one: each file is asked what it is. One that
        // is not the same any more has no picture until the folder is read again; the other ones go on.
        CWpdObjectInfo now;
        hr = link.GetInfo(id, now);
        if (FAILED(hr))
            return hr;
        if (now.Name != listed.Name || now.IsFolder != listed.IsFolder ||
            now.HasSize && listed.HasSize && now.Size != listed.Size ||
            now.HasTime && listed.HasTime && CompareFileTime(&now.LastWrite, &listed.LastWrite) != 0)
            return WPD_E_RECONNECTED;
        if (link.Stopped())
            return E_ABORT;
        std::vector<BYTE> data;
        hr = link.Preview(id, data);
        return SUCCEEDED(hr) ? DecodePreview(data, *picture) : hr; });
    HRESULT hr = WpdRunJobPolled(
        m_lane, job, [thumbMaker]()
        { return thumbMaker->GetCancelProcessing() != FALSE; },
        WPD_PREVIEW_LIMIT);
    if (hr == E_ABORT) // (the job may still be running: 'picture' is not ours)
        return FALSE;
    if (hr == WPD_E_NOANSWER)
    {
        m_off = true;
        return FALSE;
    }
    if (picture->Unusable)
        m_off = true;
    if (FAILED(hr) || !thumbMaker->SetParameters((int)picture->Width, (int)picture->Height, 0))
        return FALSE;
    // in parts: a change of the path waits for this call
    const int height = (int)picture->Height;
    const int part = 64;
    for (int row = 0; row < height; row += part)
    {
        if (thumbMaker->GetCancelProcessing())
            return FALSE;
        thumbMaker->ProcessBuffer(picture->Pixels.data() + (size_t)row * picture->Width * 4, min(part, height - row));
    }
    return TRUE;
}
