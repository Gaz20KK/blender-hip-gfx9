#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define hipDeviceGetAttribute hipew_fp_hipDeviceGetAttribute
#define hipGetDevicePropertiesR0600 hipew_fp_hipGetDevicePropertiesR0600
#define hipModuleLoadData hipew_fp_hipModuleLoadData
#define hipModuleLoad hipew_fp_hipModuleLoad
#include "../shim/hipew_ref.h"
#undef hipDeviceGetAttribute
#undef hipGetDevicePropertiesR0600
#undef hipModuleLoadData
#undef hipModuleLoad

typedef hipError_t (*pfn_hipDeviceGetAttribute)(int *, hipDeviceAttribute_t, hipDevice_t);
typedef hipError_t (*pfn_hipGetDevicePropertiesR0600)(hipDeviceProp_t *, int);
typedef hipError_t (*pfn_hipModuleLoadData)(hipModule_t *, const void *);
typedef hipError_t (*pfn_hipModuleLoad)(hipModule_t *, const char *);

static char g_detected_arch[64] = {0};

static void record_base_arch(const char *full_arch) {
  size_t i = 0;
  while (full_arch[i] && full_arch[i] != ':' && i + 1 < sizeof(g_detected_arch)) {
    g_detected_arch[i] = full_arch[i];
    i++;
  }
  g_detected_arch[i] = '\0';
}

hipError_t hipDeviceGetAttribute(int *pi, hipDeviceAttribute_t attr, hipDevice_t deviceId) {
  pfn_hipDeviceGetAttribute fn = (pfn_hipDeviceGetAttribute)dlsym(RTLD_NEXT, "hipDeviceGetAttribute");
  if (!fn || !pi) return hipErrorNotInitialized;
  hipError_t res = fn(pi, attr, deviceId);
  if (res == hipSuccess) {
    if (attr == hipDeviceAttributeComputeCapabilityMajor && *pi < 10) {
      *pi = 10;
    } else if (attr == hipDeviceAttributeComputeCapabilityMinor) {
      int real_major = 0;
      if (fn(&real_major, hipDeviceAttributeComputeCapabilityMajor, deviceId) == hipSuccess && real_major < 10) {
        *pi = 1;
      }
    }
  }
  return res;
}

hipError_t hipGetDevicePropertiesR0600(hipDeviceProp_t *prop, int deviceId) {
  pfn_hipGetDevicePropertiesR0600 fn = (pfn_hipGetDevicePropertiesR0600)dlsym(RTLD_NEXT, "hipGetDevicePropertiesR0600");
  if (!fn || !prop) return hipErrorNotInitialized;
  hipError_t res = fn(prop, deviceId);
  if (res == hipSuccess) {
    record_base_arch(prop->gcnArchName);
    if (strncmp(g_detected_arch, "gfx9", 4) == 0) {
      strcpy(prop->gcnArchName, "gfx1010");
      prop->major = 10;
      prop->minor = 1;
    }
  }
  return res;
}

hipError_t hipModuleLoadData(hipModule_t *module, const void *image) {
  pfn_hipModuleLoadData fn = (pfn_hipModuleLoadData)dlsym(RTLD_NEXT, "hipModuleLoadData");
  if (!fn) return hipErrorNotInitialized;
  hipError_t res = fn(module, image);
  if (res != hipSuccess && g_detected_arch[0]) {
    const char *dir = getenv("BLENDER_HIP_GFX9_DIR");
    if (dir) {
      char path[1024];
      snprintf(path, sizeof(path), "%s/kernel_%s.fatbin", dir, g_detected_arch);
      if (access(path, R_OK) == 0) {
        pfn_hipModuleLoad fn_load = (pfn_hipModuleLoad)dlsym(RTLD_NEXT, "hipModuleLoad");
        if (fn_load) {
          res = fn_load(module, path);
        }
      }
    }
  }
  return res;
}
