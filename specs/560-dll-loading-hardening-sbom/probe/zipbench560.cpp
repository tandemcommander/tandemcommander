// Feature 560: speed of the ZIP plug-in's decoder (src/plugins/zip/inflate.cpp, memapi.cpp) with and without /Qspectre.
// Built with an own precomp.h (empty TRACE_* / CALL_STACK_* macros, uch ush ulg) and zlib's deflate as the packer.
#include "precomp.h"
#include "inflate.h"
#include "memapi.h"
#include "zlib.h"
static size_t total; static unsigned long sum;
static void Refill(CDecompressionObject* o) { static uch pad[64]; o->Input->NextByte = pad; o->Input->BytesLeft = 64; }
static int Flush(unsigned n, CDecompressionObject* o) { total += n; sum += o->Output->SlideWin[n / 2]; return 0; }
int main(int, char** v)
{
    FILE* f; fopen_s(&f, v[1], "rb"); std::vector<uch> d(60 << 20), z(70 << 20), win(65536 * 2); size_t n = fread(d.data(), 1, d.size(), f); fclose(f);
    z_stream s = {}; deflateInit2(&s, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY); s.next_in = d.data(); s.avail_in = (uInt)n; s.next_out = z.data(); s.avail_out = (uInt)z.size(); deflate(&s, Z_FINISH); size_t zl = s.total_out; deflateEnd(&s);
    double b = 99; LARGE_INTEGER a, e, q; QueryPerformanceFrequency(&q);
    for (int i = 0; i < 12; i++)
    {
        CInputManager in = {}; COutputManager out = {}; CDecompressionObject o = {}; total = 0;
        in.NextByte = z.data(); in.BytesLeft = (unsigned)zl; in.Refill = Refill; out.SlideWin = win.data(); out.WinSize = 65536; out.Flush = Flush;
        o.Input = &in; o.Output = &out; o.HeapInfo = GetProcessHeap();
        QueryPerformanceCounter(&a); int r = Inflate(&o, 0); QueryPerformanceCounter(&e);
        if (r || total != n) { printf("bad %d %zu\n", r, total); return 1; }
        b = min(b, (double)(e.QuadPart - a.QuadPart) / q.QuadPart);
    }
    printf("zip-inflate %.4f (%zu MB -> %zu MB)\n", b, zl >> 20, n >> 20);
}
