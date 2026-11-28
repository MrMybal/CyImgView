#include "cyimg_export.h"
#include "cyimg_metadata_plugin.h"
#include "cyimg_plugin.h"
#include <csignal>
#include <cstdlib>
#include <cwchar>
namespace {
int decode(const CyImgHost *host, CyImgContext *ctx, const wchar_t *) {
    if (std::getenv("CYIMG_TEST_CRASH"))
        std::raise(SIGSEGV);
    uint32_t stride = 0;
    auto *data = host->alloc_bgra(ctx, 32, 24, 0, &stride);
    if (!data)
        return CYIMG_E_OUTOFMEMORY;
    for (unsigned y = 0; y < 24; y++)
        for (unsigned x = 0; x < 32; x++) {
            auto *pixel = data + y * stride + x * 4;
            pixel[0] = 25;
            pixel[1] = 170;
            pixel[2] = 220;
            pixel[3] = 255;
        }
    host->set_format(ctx, L"Native fixture");
    return CYIMG_OK;
}
int read(const CyImgMetadataHost *host, void *ctx, const wchar_t *path) {
    if (!std::wcsstr(path, L".cytest"))
        return CYMETA_UNSUPPORTED;
    if (std::getenv("CYIMG_TEST_CRASH"))
        std::raise(SIGSEGV);
    CyImgMetadataField field{
        sizeof(field),         L"Fixture.Title",           L"Title", L"Fixture", L"String",
        L"Native reader 日本", L"Read-only test provider", 0,        0};
    return host->field(ctx, &field) ? CYMETA_OK : CYMETA_CANCELLED;
}
const CyImgPlugin image{1, L"Portable test decoder", L"1.0", L"cytest", nullptr, decode};
const CyImgMetadataPlugin metadata{
    1, sizeof(metadata), L"fixture", L"Portable metadata test provider", L"1.0", read, nullptr};
} // namespace
CYIMG_PLUGIN_EXPORT const CyImgPlugin *CyImg_GetPlugin() { return &image; }
CYIMG_PLUGIN_EXPORT const CyImgMetadataPlugin *CyImg_GetMetadataPlugin() { return &metadata; }
