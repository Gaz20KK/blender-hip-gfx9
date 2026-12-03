#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hipew_ref.h"

typedef hipError_t (*pfn_hipDeviceGetName)(char *, int, hipDevice_t);
typedef hipError_t (*pfn_hipDeviceGetAttribute)(int *, hipDeviceAttribute_t, hipDevice_t);
typedef hipError_t (*pfn_hipGetDeviceProperties)(void *, int);
typedef hipError_t (*pfn_hipDeviceTotalMem)(size_t *, hipDevice_t);
typedef hipError_t (*pfn_hipModuleLoadData)(hipModule_t *, const void *);
typedef hipError_t (*pfn_hipModuleLoad)(hipModule_t *, const char *);
typedef hipError_t (*pfn_hipDrvMemcpy2DUnaligned)(const hip_Memcpy2D *);
typedef hipError_t (*pfn_hipMemcpy2D)(void *, size_t, const void *, size_t, size_t, size_t, int);
typedef hipError_t (*pfn_hipMemcpyParam2D)(const hip_Memcpy2D *);
typedef hipError_t (*pfn_hipMemcpyParam2DAsync)(const hip_Memcpy2D *, hipStream_t);
typedef hipError_t (*pfn_hipDrvMemcpy3D)(const HIP_MEMCPY3D *);
typedef hipError_t (*pfn_hipDrvMemcpy3DAsync)(const HIP_MEMCPY3D *, hipStream_t);
typedef hipError_t (*pfn_hipPointerGetAttributes)(hipPointerAttribute_t *, const void *);

static HMODULE g_real_hip = NULL;
static HMODULE g_self_module = NULL;
static char g_detected_arch[64] = {0};

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
  (void)lpvReserved;
  if (fdwReason == DLL_PROCESS_ATTACH) {
    g_self_module = hinstDLL;
    DisableThreadLibraryCalls(hinstDLL);
  }
  return TRUE;
}

static HMODULE get_real_hip(void) {
  if (!g_real_hip) {
#ifdef SHIM_BACKEND_HIP6
    g_real_hip = LoadLibraryA("C:\\Windows\\System32\\amdhip64_6.dll");
#else
    g_real_hip = LoadLibraryA("C:\\Windows\\System32\\amdhip64.dll");
#endif
  }
  return g_real_hip;
}

/* hip 6 changed hipMemoryType enum values compared to hip 5.7 */
static hipMemoryType memtype_hip6_to_hip5(hipMemoryType t) {
#ifdef SHIM_BACKEND_HIP6
  return t;
#else
  switch ((int)t) {
    case 1: return (hipMemoryType)0;
    case 2: return (hipMemoryType)1;
    case 10: return (hipMemoryType)2;
    case 11: return (hipMemoryType)3;
    case 3: return (hipMemoryType)4;
    default: return t;
  }
#endif
}

static hipMemoryType memtype_hip5_to_hip6(hipMemoryType t) {
#ifdef SHIM_BACKEND_HIP6
  return t;
#else
  switch ((int)t) {
    case 0: return (hipMemoryType)1;
    case 1: return (hipMemoryType)2;
    case 2: return (hipMemoryType)10;
    case 3: return (hipMemoryType)11;
    case 4: return (hipMemoryType)3;
    default: return t;
  }
#endif
}

static void extract_gfx_arch(const char *buf, size_t len, char *out, size_t out_len) {
  out[0] = '\0';
  for (size_t i = 0; i + 4 < len; i++) {
    if (buf[i] == 'g' && buf[i + 1] == 'f' && buf[i + 2] == 'x' &&
        ((buf[i + 3] >= '0' && buf[i + 3] <= '9') || (buf[i + 3] >= 'a' && buf[i + 3] <= 'f'))) {
      size_t j = 0;
      while (i + j < len && j + 1 < out_len && buf[i + j] >= 0x20 && buf[i + j] <= 0x7e) {
        out[j] = buf[i + j];
        j++;
      }
      out[j] = '\0';
      return;
    }
  }
}

static void record_base_arch(const char *full_arch) {
  size_t i = 0;
  while (full_arch[i] && full_arch[i] != ':' && i + 1 < sizeof(g_detected_arch)) {
    g_detected_arch[i] = full_arch[i];
    i++;
  }
  g_detected_arch[i] = '\0';
}

__declspec(dllexport) hipError_t shim_hipDriverGetVersion(int *driverVersion) {
  if (!driverVersion) {
    return hipErrorInvalidValue;
  }
  /* blender 5.1 requires windows hip driver >= 60241512 */
  *driverVersion = 60241512;
  return hipSuccess;
}

__declspec(dllexport) hipError_t shim_hipDeviceGetAttribute(int *pi, hipDeviceAttribute_t attr, hipDevice_t deviceId) {
  HMODULE mod = get_real_hip();
  if (!mod || !pi) {
    return hipErrorInvalidValue;
  }
  pfn_hipDeviceGetAttribute fn = (pfn_hipDeviceGetAttribute)GetProcAddress(mod, "hipDeviceGetAttribute");
  if (!fn) {
    return hipErrorNotInitialized;
  }
  hipError_t res = fn(pi, attr, deviceId);
  if (res == hipSuccess) {
    /* report major=10 minor=1 so hipSupportsDevice passes while hipIsRDNA2OrNewer stays false */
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

__declspec(dllexport) hipError_t shim_hipGetDevicePropertiesR0600(hipDeviceProp_t *prop, int deviceId) {
  HMODULE mod = get_real_hip();
  if (!mod || !prop) {
    return hipErrorInvalidValue;
  }
#ifdef SHIM_BACKEND_HIP6
  typedef hipError_t (*pfn_hipGetDevicePropertiesR0600)(hipDeviceProp_t *, int);
  pfn_hipGetDevicePropertiesR0600 fn_r06 = (pfn_hipGetDevicePropertiesR0600)GetProcAddress(mod, "hipGetDevicePropertiesR0600");
  if (!fn_r06) {
    return hipErrorNotInitialized;
  }
  hipError_t res = fn_r06(prop, deviceId);
  if (res == hipSuccess) {
    record_base_arch(prop->gcnArchName);
    if (strncmp(g_detected_arch, "gfx9", 4) == 0) {
      strcpy(prop->gcnArchName, "gfx1010");
      prop->major = 10;
      prop->minor = 1;
    }
  }
  return res;
#else
  memset(prop, 0, sizeof(*prop));

  pfn_hipDeviceGetName fn_name = (pfn_hipDeviceGetName)GetProcAddress(mod, "hipDeviceGetName");
  pfn_hipDeviceGetAttribute fn_attr = (pfn_hipDeviceGetAttribute)GetProcAddress(mod, "hipDeviceGetAttribute");
  pfn_hipGetDeviceProperties fn_props = (pfn_hipGetDeviceProperties)GetProcAddress(mod, "hipGetDeviceProperties");
  pfn_hipDeviceTotalMem fn_mem = (pfn_hipDeviceTotalMem)GetProcAddress(mod, "hipDeviceTotalMem");

  if (fn_name) {
    fn_name(prop->name, sizeof(prop->name), deviceId);
  }
  if (fn_mem) {
    fn_mem(&prop->totalGlobalMem, deviceId);
  }
  if (fn_props) {
    char raw_buf[4096];
    memset(raw_buf, 0, sizeof(raw_buf));
    if (fn_props(raw_buf, deviceId) == hipSuccess) {
      extract_gfx_arch(raw_buf, sizeof(raw_buf), prop->gcnArchName, sizeof(prop->gcnArchName));
      record_base_arch(prop->gcnArchName);
      /* report gfx1010 so blender finds a precompiled fatbin and invokes hipModuleLoadData,
         which our shim redirects to local kernel_<real_arch>.fatbin while keeping oidn/hiprt off */
      if (strncmp(g_detected_arch, "gfx9", 4) == 0) {
        strcpy(prop->gcnArchName, "gfx1010");
      }
    }
  }
  if (fn_attr) {
    int val = 0;
    if (fn_attr(&val, hipDeviceAttributeWarpSize, deviceId) == hipSuccess) prop->warpSize = val;
    if (fn_attr(&val, hipDeviceAttributeMultiprocessorCount, deviceId) == hipSuccess) prop->multiProcessorCount = val;
    if (fn_attr(&val, hipDeviceAttributeMaxThreadsPerBlock, deviceId) == hipSuccess) prop->maxThreadsPerBlock = val;
    if (fn_attr(&val, hipDeviceAttributeMaxThreadsPerMultiProcessor, deviceId) == hipSuccess) prop->maxThreadsPerMultiProcessor = val;
    if (fn_attr(&val, hipDeviceAttributeClockRate, deviceId) == hipSuccess) prop->clockRate = val;
    if (fn_attr(&val, hipDeviceAttributeMemoryClockRate, deviceId) == hipSuccess) prop->memoryClockRate = val;
    if (fn_attr(&val, hipDeviceAttributeMemoryBusWidth, deviceId) == hipSuccess) prop->memoryBusWidth = val;
    if (fn_attr(&val, hipDeviceAttributeL2CacheSize, deviceId) == hipSuccess) prop->l2CacheSize = val;
    if (fn_attr(&val, hipDeviceAttributeIntegrated, deviceId) == hipSuccess) prop->integrated = val;
    if (fn_attr(&val, hipDeviceAttributeCanMapHostMemory, deviceId) == hipSuccess) prop->canMapHostMemory = val;
    if (fn_attr(&val, hipDeviceAttributeConcurrentKernels, deviceId) == hipSuccess) prop->concurrentKernels = val;
    if (fn_attr(&val, hipDeviceAttributePciBusId, deviceId) == hipSuccess) prop->pciBusID = val;
    if (fn_attr(&val, hipDeviceAttributePciDeviceId, deviceId) == hipSuccess) prop->pciDeviceID = val;
    if (fn_attr(&val, hipDeviceAttributePciDomainID, deviceId) == hipSuccess) prop->pciDomainID = val;
    if (fn_attr(&val, hipDeviceAttributeMaxSharedMemoryPerBlock, deviceId) == hipSuccess) prop->sharedMemPerBlock = (size_t)val;
    if (fn_attr(&val, hipDeviceAttributeMaxSharedMemoryPerMultiprocessor, deviceId) == hipSuccess) prop->maxSharedMemoryPerMultiProcessor = (size_t)val;
    if (fn_attr(&val, hipDeviceAttributeTotalConstantMemory, deviceId) == hipSuccess) prop->totalConstMem = (size_t)val;
  }

  prop->major = 10;
  prop->minor = 1;
  return hipSuccess;
#endif
}

static int resolve_local_kernel(char *out_path, size_t out_cap) {
  if (!g_detected_arch[0]) {
    return 0;
  }
  char dll_dir[MAX_PATH];
  if (g_self_module && GetModuleFileNameA(g_self_module, dll_dir, MAX_PATH) > 0) {
    char *slash = strrchr(dll_dir, '\\');
    if (slash) {
      *slash = '\0';
      snprintf(out_path, out_cap, "%s\\kernel_%s.fatbin", dll_dir, g_detected_arch);
      if (GetFileAttributesA(out_path) != INVALID_FILE_ATTRIBUTES) {
        return 1;
      }
      snprintf(out_path, out_cap, "%s\\kernels\\kernel_%s.fatbin", dll_dir, g_detected_arch);
      if (GetFileAttributesA(out_path) != INVALID_FILE_ATTRIBUTES) {
        return 1;
      }
    }
  }
  return 0;
}

__declspec(dllexport) hipError_t shim_hipModuleLoad(hipModule_t *module, const char *fname) {
  HMODULE mod = get_real_hip();
  if (!mod) {
    return hipErrorNotInitialized;
  }
  pfn_hipModuleLoad fn = (pfn_hipModuleLoad)GetProcAddress(mod, "hipModuleLoad");
  if (!fn) {
    return hipErrorNotInitialized;
  }
  hipError_t res = fn(module, fname);
  if (res != hipSuccess) {
    char local_kernel[MAX_PATH];
    if (resolve_local_kernel(local_kernel, sizeof(local_kernel))) {
      res = fn(module, local_kernel);
    }
  }
  return res;
}

__declspec(dllexport) hipError_t shim_hipModuleLoadData(hipModule_t *module, const void *image) {
  HMODULE mod = get_real_hip();
  if (!mod) {
    return hipErrorNotInitialized;
  }
  pfn_hipModuleLoadData fn = (pfn_hipModuleLoadData)GetProcAddress(mod, "hipModuleLoadData");
  if (!fn) {
    return hipErrorNotInitialized;
  }
  hipError_t res = fn(module, image);
  if (res != hipSuccess) {
    char local_kernel[MAX_PATH];
    pfn_hipModuleLoad fn_load = (pfn_hipModuleLoad)GetProcAddress(mod, "hipModuleLoad");
    if (fn_load && resolve_local_kernel(local_kernel, sizeof(local_kernel))) {
      res = fn_load(module, local_kernel);
    }
  }
  return res;
}

__declspec(dllexport) hipError_t shim_hipDrvMemcpy2DUnaligned(const hip_Memcpy2D *pCopy) {
  HMODULE mod = get_real_hip();
  if (!mod || !pCopy) return hipErrorInvalidValue;
  /* use hipMemcpy2D directly for host->device 2d textures to avoid hip 5.7 hipDrvMemcpy2DUnaligned abi quirks */
  if ((int)pCopy->srcMemoryType == 1 && (int)pCopy->dstMemoryType == 2 && pCopy->srcHost && pCopy->dstDevice) {
    pfn_hipMemcpy2D fn2d = (pfn_hipMemcpy2D)GetProcAddress(mod, "hipMemcpy2D");
    if (fn2d) {
      const char *src = (const char *)pCopy->srcHost + pCopy->srcY * pCopy->srcPitch + pCopy->srcXInBytes;
      char *dst = (char *)pCopy->dstDevice + pCopy->dstY * pCopy->dstPitch + pCopy->dstXInBytes;
      return fn2d(dst, pCopy->dstPitch, src, pCopy->srcPitch, pCopy->WidthInBytes, pCopy->Height, 1 /* hipMemcpyHostToDevice */);
    }
  }
  pfn_hipDrvMemcpy2DUnaligned fn = (pfn_hipDrvMemcpy2DUnaligned)GetProcAddress(mod, "hipDrvMemcpy2DUnaligned");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

__declspec(dllexport) hipError_t shim_hipMemcpyParam2D(const hip_Memcpy2D *pCopy) {
  HMODULE mod = get_real_hip();
  if (!mod || !pCopy) return hipErrorInvalidValue;
  pfn_hipMemcpyParam2D fn = (pfn_hipMemcpyParam2D)GetProcAddress(mod, "hipMemcpyParam2D");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

__declspec(dllexport) hipError_t shim_hipMemcpyParam2DAsync(const hip_Memcpy2D *pCopy, hipStream_t stream) {
  HMODULE mod = get_real_hip();
  if (!mod || !pCopy) return hipErrorInvalidValue;
  pfn_hipMemcpyParam2DAsync fn = (pfn_hipMemcpyParam2DAsync)GetProcAddress(mod, "hipMemcpyParam2DAsync");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy, stream);
}

__declspec(dllexport) hipError_t shim_hipDrvMemcpy3D(const HIP_MEMCPY3D *pCopy) {
  HMODULE mod = get_real_hip();
  if (!mod || !pCopy) return hipErrorInvalidValue;
  pfn_hipDrvMemcpy3D fn = (pfn_hipDrvMemcpy3D)GetProcAddress(mod, "hipDrvMemcpy3D");
  if (!fn) return hipErrorNotInitialized;
  HIP_MEMCPY3D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

__declspec(dllexport) hipError_t shim_hipDrvMemcpy3DAsync(const HIP_MEMCPY3D *pCopy, hipStream_t stream) {
  HMODULE mod = get_real_hip();
  if (!mod || !pCopy) return hipErrorInvalidValue;
  pfn_hipDrvMemcpy3DAsync fn = (pfn_hipDrvMemcpy3DAsync)GetProcAddress(mod, "hipDrvMemcpy3DAsync");
  if (!fn) return hipErrorNotInitialized;
  HIP_MEMCPY3D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy, stream);
}

__declspec(dllexport) hipError_t shim_hipPointerGetAttributes(hipPointerAttribute_t *attributes, const void *ptr) {
  HMODULE mod = get_real_hip();
  if (!mod || !attributes) return hipErrorInvalidValue;
  pfn_hipPointerGetAttributes fn = (pfn_hipPointerGetAttributes)GetProcAddress(mod, "hipPointerGetAttributes");
  if (!fn) return hipErrorNotInitialized;
  hipError_t res = fn(attributes, ptr);
  if (res == hipSuccess) {
    attributes->memoryType = memtype_hip5_to_hip6(attributes->memoryType);
  }
  return res;
}
