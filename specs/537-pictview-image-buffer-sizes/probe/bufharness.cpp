// Feature 537 harness: how PictView's image engine sizes its pixel buffers. wicengine.cpp is
// included whole (the plug-in's own source, no copy), so its static functions are driven directly
// with sources that report any size without holding the pixels.
//
// Usage: bufharness <TEMP folder>        prints one PASS / FAIL line per row, exit = number of FAILs
//        bufharness --file <image> ...   opens and decodes real files as the viewer and the
//                                        thumbnail loader do, prints the codes
//
// A row FAILs when a codec was handed a buffer size that is not the true size of the rows, or when
// the call did not end with the expected code.
#include "precomp.h"

#ifdef INT32
#undef INT32
#undef UINT32
#endif

#include <type_traits>
#include WICENGINE_CPP

CPVW32DLL PVW32DLL;

extern "C" LPSTR _sal_lstrcpynA(LPSTR lpString1, LPCSTR lpString2, int iMaxLength)
{
    if (iMaxLength <= 0)
        return lpString1;
    LPSTR ret = lpString1;
    LPSTR end = lpString1 + iMaxLength - 1;
    while (lpString1 < end && *lpString2 != 0)
        *lpString1++ = *lpString2++;
    *lpString1 = 0;
    return ret;
}

static int Fails = 0;

static void Row(const char* name, bool ok, const char* detail)
{
    printf("%s  %s  %s\n", ok ? "PASS" : "FAIL", name, detail);
    if (!ok)
        Fails++;
}

// a frame of any size and pixel format; it writes no pixels, it only records what it is asked for
class CFakeFrame : public IWICBitmapFrameDecode, public IWICBitmapSourceTransform
{
public:
    UINT W, H;
    WICPixelFormatGUID Pf;
    bool Called, SizeTrue;
    UINT GotStride, GotSize;

    CFakeFrame(UINT w, UINT h, REFGUID pf)
    {
        W = w;
        H = h;
        Pf = pf;
        Called = false;
        SizeTrue = true;
        GotStride = GotSize = 0;
    }
    HRESULT Asked(ULONGLONG w, ULONGLONG h, UINT stride, UINT size)
    {
        UINT bpp = IsEqualGUID(Pf, GUID_WICPixelFormat128bppRGBAFloat) ? 128 : 32;
        Called = true;
        GotStride = stride;
        GotSize = size;
        if (stride < (w * bpp + 7) / 8 || size < (ULONGLONG)stride * (h - 1) + (w * bpp + 7) / 8)
        {
            SizeTrue = false;
            return WINCODEC_ERR_INSUFFICIENTBUFFER; // what a careful codec does
        }
        return S_OK;
    }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv)
    {
        if (riid == IID_IWICBitmapSourceTransform)
            *ppv = static_cast<IWICBitmapSourceTransform*>(this);
        else if (riid == IID_IUnknown || riid == IID_IWICBitmapSource || riid == IID_IWICBitmapFrameDecode)
            *ppv = static_cast<IWICBitmapFrameDecode*>(this);
        else
        {
            *ppv = NULL;
            return E_NOINTERFACE;
        }
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() { return 2; }
    STDMETHODIMP_(ULONG) Release() { return 1; }
    STDMETHODIMP GetSize(UINT* w, UINT* h)
    {
        *w = W;
        *h = H;
        return S_OK;
    }
    STDMETHODIMP GetPixelFormat(WICPixelFormatGUID* pf)
    {
        *pf = Pf;
        return S_OK;
    }
    STDMETHODIMP GetResolution(double* x, double* y)
    {
        *x = *y = 96;
        return S_OK;
    }
    STDMETHODIMP CopyPalette(IWICPalette*) { return WINCODEC_ERR_PALETTEUNAVAILABLE; }
    STDMETHODIMP CopyPixels(const WICRect* prc, UINT stride, UINT size, BYTE*)
    {
        return Asked(prc != NULL ? prc->Width : W, prc != NULL ? prc->Height : H, stride, size);
    }
    STDMETHODIMP GetMetadataQueryReader(IWICMetadataQueryReader**) { return E_NOTIMPL; }
    STDMETHODIMP GetColorContexts(UINT, IWICColorContext**, UINT* n)
    {
        *n = 0;
        return S_OK;
    }
    STDMETHODIMP GetThumbnail(IWICBitmapSource**) { return WINCODEC_ERR_CODECNOTHUMBNAIL; }
    // IWICBitmapSourceTransform
    STDMETHODIMP CopyPixels(const WICRect*, UINT w, UINT h, WICPixelFormatGUID*, WICBitmapTransformOptions,
                            UINT stride, UINT size, BYTE*)
    {
        return Asked(w, h, stride, size);
    }
    STDMETHODIMP GetClosestSize(UINT*, UINT*) { return S_OK; }
    STDMETHODIMP GetClosestPixelFormat(WICPixelFormatGUID* pf)
    {
        *pf = Pf;
        return S_OK;
    }
    STDMETHODIMP DoesSupportTransform(WICBitmapTransformOptions, BOOL* s)
    {
        *s = TRUE;
        return S_OK;
    }
};

// AllocDib before 537: (img, int, int); since 537 it gives the sizes too
template <class F>
static BOOL CallAllocDib(F f, CWicImage* img, UINT w, UINT h)
{
    if constexpr (std::is_invocable_v<F, CWicImage*, int, int>)
        return f(img, (int)w, (int)h);
    else
    {
        UINT stride, size;
        return f(img, w, h, &stride, &size);
    }
}

static void DibRow(UINT w, UINT h)
{
    CWicImage img;
    memset(&img, 0, sizeof(img));
    BOOL ok = CallAllocDib(AllocDib, &img, w, h);
    printf("INFO  AllocDib %u x %u (%llu bytes, low 32 bits %u): %s\n", w, h, (ULONGLONG)w * h * 4,
           (UINT)(w * 4 * h), ok ? "allocated" : "refused");
    FreeDib(&img);
}

static void SourceRow(UINT w, UINT h, bool expectOk)
{
    CWicImage img;
    memset(&img, 0, sizeof(img));
    CFakeFrame fr(w, h, GUID_WICPixelFormat32bppPBGRA);
    // the composite over the background would touch every page: skipped by calling with a refused size
    // only, or with a small one
    PVCODE code = DecodeSourceToDib(&img, &fr);
    char d[300], n[80];
    sprintf(n, "source %u x %u", w, h);
    sprintf(d, "code %d, codec asked %d, stride %u, size %u (true %llu)", (int)code, fr.Called, fr.GotStride,
            fr.GotSize, (ULONGLONG)w * 4 * h);
    Row(n, fr.SizeTrue && (expectOk ? code == PVC_OK : code == PVC_OOM && !fr.Called && img.HDib == NULL), d);
    FreeDib(&img);
}

static void ReducedRow(UINT w, UINT h, REFGUID pf, const char* pfName, bool expectOk)
{
    CWicImage img;
    memset(&img, 0, sizeof(img));
    CFakeFrame fr(w, h, pf);
    UINT bpp = IsEqualGUID(pf, GUID_WICPixelFormat128bppRGBAFloat) ? 128 : 32;
    // a box that asks for the reduction by 2 only
    PVCODE code = TryReducedDecode(&img, &fr, (int)(w / 2), (int)(h / 2), w, h);
    char d[300], n[80];
    sprintf(n, "reduced %u x %u %s", w / 2, h / 2, pfName);
    sprintf(d, "code %d, codec asked %d, stride %u, size %u (true %llu)", (int)code, fr.Called, fr.GotStride,
            fr.GotSize, ((ULONGLONG)(w / 2) * bpp + 7) / 8 * (h / 2));
    Row(n, fr.SizeTrue && (expectOk ? code == PVC_OK : code == PVC_OOM && !fr.Called), d);
    FreeDib(&img);
}

static void DumpFile(const wchar_t* fileW)
{
    char u8[2048];
    WideCharToMultiByte(CP_UTF8, 0, fileW, -1, u8, sizeof(u8), NULL, NULL);
    PVOpenImageExInfo oi;
    memset(&oi, 0, sizeof(oi));
    oi.cbSize = sizeof(oi);
    oi.FileName = u8;
    PVImageInfo pvii;
    memset(&pvii, 0, sizeof(pvii));
    LPPVHandle h = NULL;
    PVCODE open = PVW32DLL.PVOpenImageEx(&h, &oi, &pvii, sizeof(pvii));
    printf("FILE  %ls  open %d", wcsrchr(fileW, L'\\') != NULL ? wcsrchr(fileW, L'\\') + 1 : fileW, (int)open);
    if (open == PVC_OK)
    {
        DWORD ew = 0, eh = 0;
        int prev = 0;
        printf("  %lu x %lu", pvii.Width, pvii.Height);
        printf("  thumbnail %d", (int)WicPrepareThumbnailSource(h, 96, 96, FALSE, &ew, &eh, &prev));
        PVCODE rd = PVW32DLL.PVReadImage2(h, NULL, NULL, NULL, NULL, 0);
        char text[300];
        lstrcpynA(text, PVW32DLL.PVGetErrorText(rd), 300);
        printf("  read %d (%s)", (int)rd, text);
        PVW32DLL.PVCloseImage(h);
    }
    printf("\n");
    fflush(stdout);
}

int wmain(int argc, wchar_t** argv)
{
    memset(&PVW32DLL, 0, sizeof(PVW32DLL));
    InitWicEngine(&PVW32DLL);
    if (argc > 1 && wcscmp(argv[1], L"--file") == 0)
    {
        for (int i = 2; i < argc; i++)
            DumpFile(argv[i]);
        return 0;
    }
    // what the system's DIB allocation refuses by itself
    DibRow(23170, 23170);   // just below 2^31 bytes
    DibRow(23171, 23171);   // just above
    DibRow(32768, 32767);   // just below 2^32
    DibRow(32768, 32768);   // 2^32: the low 32 bits are 0
    DibRow(40000, 30000);   // wraps to 505 MB
    DibRow(65536, 16385);   // wraps to 256 KB
    DibRow(0x40000010, 1);  // the row wraps to 64 bytes
    DibRow(0x40000001, 4);  // the row wraps to 4 bytes
    DibRow(0x80000001, 1);  // negative as an int
    DibRow(1, 0x80000001);  // the height turns positive: bottom-up

    SourceRow(64, 64, true);
    SourceRow(65536, 16385, false);
    SourceRow(40000, 30000, false);
    SourceRow(0x40000010, 1, false);
    SourceRow(0x80000001, 1, false);
    SourceRow(1, 0x80000001, false);

    ReducedRow(128, 128, GUID_WICPixelFormat32bppPBGRA, "32bpp", true);
    ReducedRow(131072, 32770, GUID_WICPixelFormat32bppPBGRA, "32bpp", false);
    ReducedRow(0x20000020, 16, GUID_WICPixelFormat128bppRGBAFloat, "128bpp", false);
    ReducedRow(65536, 32770, GUID_WICPixelFormat128bppRGBAFloat, "128bpp", false);
    printf("%d FAIL\n", Fails);
    return Fails;
}
