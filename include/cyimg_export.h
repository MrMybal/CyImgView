#pragma once
// Export the same C ABI from a native Windows DLL or a native Linux shared object.
#ifdef __cplusplus
#define CYIMG_EXTERN_C extern "C"
#else
#define CYIMG_EXTERN_C extern
#endif
#ifdef _WIN32
#define CYIMG_PLUGIN_EXPORT CYIMG_EXTERN_C __declspec(dllexport)
#else
#define CYIMG_PLUGIN_EXPORT CYIMG_EXTERN_C __attribute__((visibility("default")))
#endif
