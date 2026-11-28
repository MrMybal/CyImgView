#include "cyimg_plugin.h"
#include <codecvt>
#include <cstring>
#include <libraw/libraw.h>
#include <locale>
#include <memory>
namespace {
int decode(const CyImgHost *host, CyImgContext *ctx, const wchar_t *path) {
    try {
        auto raw = std::make_unique<LibRaw>();
        auto name = std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(path);
        if (raw->open_file(name.c_str()) != LIBRAW_SUCCESS)
            return CYIMG_E_UNSUPPORTED;
        raw->imgdata.params.use_camera_wb = 1;
        raw->imgdata.params.output_bps = 8;
        raw->imgdata.params.user_qual = 3;
        struct Cancel {
            const CyImgHost *h;
            CyImgContext *c;
        } cancel{host, ctx};
        raw->set_progress_handler(
            [](void *data, LibRaw_progress, int, int) {
                auto *c = static_cast<Cancel *>(data);
                return c->h->is_cancelled(c->c);
            },
            &cancel);
        if (raw->unpack() != LIBRAW_SUCCESS || raw->dcraw_process() != LIBRAW_SUCCESS)
            return CYIMG_E_FAIL;
        int error = 0;
        auto *image = raw->dcraw_make_mem_image(&error);
        if (!image)
            return CYIMG_E_FAIL;
        struct Release {
            libraw_processed_image_t *p;
            ~Release() { LibRaw::dcraw_clear_mem(p); }
        } release{image};
        if (image->type != LIBRAW_IMAGE_BITMAP || image->bits != 8 || image->colors < 3)
            return CYIMG_E_UNSUPPORTED;
        uint32_t stride = 0;
        auto *pixels = host->alloc_bgra(ctx, image->width, image->height, 0, &stride);
        if (!pixels)
            return CYIMG_E_OUTOFMEMORY;
        for (unsigned y = 0; y < image->height; y++)
            for (unsigned x = 0; x < image->width; x++) {
                auto *s = image->data + (size_t(y) * image->width + x) * image->colors;
                auto *d = pixels + size_t(y) * stride + x * 4;
                d[0] = s[2];
                d[1] = s[1];
                d[2] = s[0];
                d[3] = 255;
            }
        host->set_format(ctx, L"RAW / LibRaw");
        return CYIMG_OK;
    } catch (...) {
        return CYIMG_E_FAIL;
    }
}
const CyImgPlugin plugin{
    1,       L"LibRaw",
    L"0.21", L"cr2;cr3;nef;nrw;arw;dng;orf;raf;rw2;pef;srw;raw;3fr;erf;mos;mrw;mef;kdc;dcr;sr2;srf",
    nullptr, decode};
} // namespace
extern "C" __attribute__((visibility("default"))) const CyImgPlugin *CyImg_GetPlugin() { return &plugin; }
