#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define hipDeviceGetAttribute hipew_fp_hipDeviceGetAttribute
#define hipGetDevicePropertiesR0600 hipew_fp_hipGetDevicePropertiesR0600
#define hipDriverGetVersion hipew_fp_hipDriverGetVersion
#define hipModuleLoadData hipew_fp_hipModuleLoadData
#define hipModuleLoad hipew_fp_hipModuleLoad
#define hipDrvMemcpy2DUnaligned hipew_fp_hipDrvMemcpy2DUnaligned
#define hipMemcpyParam2D hipew_fp_hipMemcpyParam2D
#define hipMemcpyParam2DAsync hipew_fp_hipMemcpyParam2DAsync
#define hipDrvMemcpy3D hipew_fp_hipDrvMemcpy3D
#define hipDrvMemcpy3DAsync hipew_fp_hipDrvMemcpy3DAsync
#include "../shim/hipew_ref.h"
#undef hipDeviceGetAttribute
#undef hipGetDevicePropertiesR0600
#undef hipDriverGetVersion
#undef hipModuleLoadData
#undef hipModuleLoad
#undef hipDrvMemcpy2DUnaligned
#undef hipMemcpyParam2D
#undef hipMemcpyParam2DAsync
#undef hipDrvMemcpy3D
#undef hipDrvMemcpy3DAsync

typedef void *(*pfn_dlsym)(void *, const char *);
typedef hipError_t (*pfn_hipDeviceGetAttribute)(int *, hipDeviceAttribute_t, hipDevice_t);
typedef hipError_t (*pfn_hipGetDevicePropertiesR0600)(hipDeviceProp_t *, int);
typedef hipError_t (*pfn_hipDriverGetVersion)(int *);
typedef hipError_t (*pfn_hipModuleLoadData)(hipModule_t *, const void *);
typedef hipError_t (*pfn_hipModuleLoad)(hipModule_t *, const char *);
typedef hipError_t (*pfn_hipDrvMemcpy2DUnaligned)(const hip_Memcpy2D *);
typedef hipError_t (*pfn_hipMemcpy2D)(void *, size_t, const void *, size_t, size_t, size_t, int);
typedef hipError_t (*pfn_hipMemcpyParam2D)(const hip_Memcpy2D *);
typedef hipError_t (*pfn_hipMemcpyParam2DAsync)(const hip_Memcpy2D *, hipStream_t);
typedef hipError_t (*pfn_hipDrvMemcpy3D)(const HIP_MEMCPY3D *);
typedef hipError_t (*pfn_hipDrvMemcpy3DAsync)(const HIP_MEMCPY3D *, hipStream_t);
typedef hipError_t (*pfn_hipPointerGetAttributes)(hipPointerAttribute_t *, const void *);

/* rocm 5.7 hipDeviceProp_t layout for bridging R0600 on ubuntu 24.04 */
typedef struct hipDeviceProp_rocm5_t {
  char name[256];
  size_t totalGlobalMem;
  size_t sharedMemPerBlock;
  int regsPerBlock;
  int warpSize;
  int maxThreadsPerBlock;
  int maxThreadsDim[3];
  int maxGridSize[3];
  int clockRate;
  int memoryClockRate;
  int memoryBusWidth;
  size_t totalConstMem;
  int major;
  int minor;
  int multiProcessorCount;
  int l2CacheSize;
  int maxThreadsPerMultiProcessor;
  int computeMode;
  int clockInstructionRate;
  hipDeviceArch_t arch;
  int concurrentKernels;
  int pciDomainID;
  int pciBusID;
  int pciDeviceID;
  size_t maxSharedMemoryPerMultiProcessor;
  int isMultiGpuBoard;
  int canMapHostMemory;
  int gcnArch;
  char gcnArchName[256];
  int integrated;
  int cooperativeLaunch;
  int cooperativeMultiDeviceLaunch;
  int maxTexture1DLinear;
  int maxTexture1D;
  int maxTexture2D[2];
  int maxTexture3D[3];
  unsigned int *hdpMemFlushCntl;
  unsigned int *hdpRegFlushCntl;
  size_t memPitch;
  size_t textureAlignment;
  size_t texturePitchAlignment;
  int kernelExecTimeoutEnabled;
  int ECCEnabled;
  int tccDriver;
  int cooperativeMultiDeviceUnmatchedFunc;
  int cooperativeMultiDeviceUnmatchedGridDim;
  int cooperativeMultiDeviceUnmatchedBlockDim;
  int cooperativeMultiDeviceUnmatchedSharedMem;
  int isLargeBar;
  int asicRevision;
  int managedMemory;
  int directManagedMemAccessFromHost;
  int concurrentManagedAccess;
  int pageableMemoryAccess;
  int pageableMemoryAccessUsesHostPageTables;
} hipDeviceProp_rocm5_t;

typedef hipError_t (*pfn_hipGetDeviceProperties5)(hipDeviceProp_rocm5_t *, int);

static pfn_dlsym g_real_dlsym = NULL;
static void *g_hip_handle = NULL;
static char g_detected_arch[64] = {0};
static int g_is_rocm5 = -1;

static pfn_dlsym get_real_dlsym(void) {
  if (!g_real_dlsym) {
    g_real_dlsym = (pfn_dlsym)dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.2.5");
  }
  return g_real_dlsym;
}

static void *resolve_hip_sym(const char *name) {
  pfn_dlsym rd = get_real_dlsym();
  if (!rd) return NULL;
  void *sym = NULL;
  if (g_hip_handle) {
    sym = rd(g_hip_handle, name);
  }
  if (!sym) {
    sym = rd(RTLD_NEXT, name);
  }
  return sym;
}

static int is_rocm5_runtime(void) {
  if (g_is_rocm5 < 0) {
    g_is_rocm5 = (resolve_hip_sym("hipGetDevicePropertiesR0600") == NULL) ? 1 : 0;
  }
  return g_is_rocm5;
}

/* hip 6 changed hipMemoryType enum values compared to hip 5.7 */
static hipMemoryType memtype_hip6_to_hip5(hipMemoryType t) {
  if (!is_rocm5_runtime()) return t;
  switch ((int)t) {
    case 1: return (hipMemoryType)0;
    case 2: return (hipMemoryType)1;
    case 10: return (hipMemoryType)2;
    case 11: return (hipMemoryType)3;
    case 3: return (hipMemoryType)4;
    default: return t;
  }
}

static hipMemoryType memtype_hip5_to_hip6(hipMemoryType t) {
  if (!is_rocm5_runtime()) return t;
  switch ((int)t) {
    case 0: return (hipMemoryType)1;
    case 1: return (hipMemoryType)2;
    case 2: return (hipMemoryType)10;
    case 3: return (hipMemoryType)11;
    case 4: return (hipMemoryType)3;
    default: return t;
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

hipError_t hipDriverGetVersion(int *driverVersion) {
  pfn_hipDriverGetVersion fn = (pfn_hipDriverGetVersion)resolve_hip_sym("hipDriverGetVersion");
  if (!fn || !driverVersion) return hipErrorNotInitialized;
  hipError_t res = fn(driverVersion);
  if (res == hipSuccess && *driverVersion < 60241512) {
    *driverVersion = 60241512;
  }
  return res;
}

hipError_t hipDeviceGetAttribute(int *pi, hipDeviceAttribute_t attr, hipDevice_t deviceId) {
  pfn_hipDeviceGetAttribute fn = (pfn_hipDeviceGetAttribute)resolve_hip_sym("hipDeviceGetAttribute");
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
  if (!prop) return hipErrorNotInitialized;
  pfn_hipGetDevicePropertiesR0600 fn6 =
      (pfn_hipGetDevicePropertiesR0600)resolve_hip_sym("hipGetDevicePropertiesR0600");
  hipError_t res = hipErrorNotInitialized;

  if (fn6) {
    g_is_rocm5 = 0;
    res = fn6(prop, deviceId);
  } else {
    g_is_rocm5 = 1;
    pfn_hipGetDeviceProperties5 fn5 =
        (pfn_hipGetDeviceProperties5)resolve_hip_sym("hipGetDeviceProperties");
    if (!fn5) return hipErrorNotInitialized;
    hipDeviceProp_rocm5_t p5;
    memset(&p5, 0, sizeof(p5));
    res = fn5(&p5, deviceId);
    if (res == hipSuccess) {
      memset(prop, 0, sizeof(*prop));
      memcpy(prop->name, p5.name, sizeof(prop->name));
      prop->totalGlobalMem = p5.totalGlobalMem;
      prop->sharedMemPerBlock = p5.sharedMemPerBlock;
      prop->regsPerBlock = p5.regsPerBlock;
      prop->warpSize = p5.warpSize;
      prop->maxThreadsPerBlock = p5.maxThreadsPerBlock;
      memcpy(prop->maxThreadsDim, p5.maxThreadsDim, sizeof(prop->maxThreadsDim));
      memcpy(prop->maxGridSize, p5.maxGridSize, sizeof(prop->maxGridSize));
      prop->clockRate = p5.clockRate;
      prop->memoryClockRate = p5.memoryClockRate;
      prop->memoryBusWidth = p5.memoryBusWidth;
      prop->totalConstMem = p5.totalConstMem;
      prop->major = p5.major;
      prop->minor = p5.minor;
      prop->multiProcessorCount = p5.multiProcessorCount;
      prop->l2CacheSize = p5.l2CacheSize;
      prop->maxThreadsPerMultiProcessor = p5.maxThreadsPerMultiProcessor;
      prop->computeMode = p5.computeMode;
      prop->clockInstructionRate = p5.clockInstructionRate;
      prop->arch = p5.arch;
      prop->concurrentKernels = p5.concurrentKernels;
      prop->pciDomainID = p5.pciDomainID;
      prop->pciBusID = p5.pciBusID;
      prop->pciDeviceID = p5.pciDeviceID;
      prop->maxSharedMemoryPerMultiProcessor = p5.maxSharedMemoryPerMultiProcessor;
      prop->isMultiGpuBoard = p5.isMultiGpuBoard;
      prop->canMapHostMemory = p5.canMapHostMemory;
      memcpy(prop->gcnArchName, p5.gcnArchName, sizeof(prop->gcnArchName));
      prop->integrated = p5.integrated;
      prop->cooperativeLaunch = p5.cooperativeLaunch;
      prop->cooperativeMultiDeviceLaunch = p5.cooperativeMultiDeviceLaunch;
      prop->maxTexture1DLinear = p5.maxTexture1DLinear;
      prop->maxTexture1D = p5.maxTexture1D;
      memcpy(prop->maxTexture2D, p5.maxTexture2D, sizeof(prop->maxTexture2D));
      memcpy(prop->maxTexture3D, p5.maxTexture3D, sizeof(prop->maxTexture3D));
      prop->hdpMemFlushCntl = p5.hdpMemFlushCntl;
      prop->hdpRegFlushCntl = p5.hdpRegFlushCntl;
      prop->memPitch = p5.memPitch;
      prop->textureAlignment = p5.textureAlignment;
      prop->texturePitchAlignment = p5.texturePitchAlignment;
      prop->kernelExecTimeoutEnabled = p5.kernelExecTimeoutEnabled;
      prop->ECCEnabled = p5.ECCEnabled;
      prop->tccDriver = p5.tccDriver;
      prop->isLargeBar = p5.isLargeBar;
      prop->asicRevision = p5.asicRevision;
      prop->managedMemory = p5.managedMemory;
      prop->directManagedMemAccessFromHost = p5.directManagedMemAccessFromHost;
      prop->concurrentManagedAccess = p5.concurrentManagedAccess;
      prop->pageableMemoryAccess = p5.pageableMemoryAccess;
      prop->pageableMemoryAccessUsesHostPageTables = p5.pageableMemoryAccessUsesHostPageTables;
    }
  }

  if (res == hipSuccess) {
    record_base_arch(prop->gcnArchName);
    if (strncmp(g_detected_arch, "gfx9", 4) == 0) {
      strcpy(prop->gcnArchName, "gfx1030");
      prop->major = 10;
      prop->minor = 1;
    }
  }
  return res;
}

static int resolve_local_kernel(char *out_path, size_t out_cap) {
  if (!g_detected_arch[0]) return 0;
  const char *dir = getenv("BLENDER_HIP_GFX9_DIR");
  if (!dir) return 0;
  snprintf(out_path, out_cap, "%s/kernel_%s.fatbin", dir, g_detected_arch);
  return access(out_path, R_OK) == 0;
}

hipError_t hipModuleLoad(hipModule_t *module, const char *fname) {
  pfn_hipModuleLoad fn = (pfn_hipModuleLoad)resolve_hip_sym("hipModuleLoad");
  if (!fn) return hipErrorNotInitialized;
  hipError_t res = fn(module, fname);
  if (res != hipSuccess) {
    char path[1024];
    if (resolve_local_kernel(path, sizeof(path))) {
      res = fn(module, path);
    }
  }
  return res;
}

hipError_t hipModuleLoadData(hipModule_t *module, const void *image) {
  pfn_hipModuleLoadData fn = (pfn_hipModuleLoadData)resolve_hip_sym("hipModuleLoadData");
  if (!fn) return hipErrorNotInitialized;
  hipError_t res = fn(module, image);
  if (res != hipSuccess) {
    char path[1024];
    pfn_hipModuleLoad fn_load = (pfn_hipModuleLoad)resolve_hip_sym("hipModuleLoad");
    if (fn_load && resolve_local_kernel(path, sizeof(path))) {
      res = fn_load(module, path);
    }
  }
  return res;
}

hipError_t hipDrvMemcpy2DUnaligned(const hip_Memcpy2D *pCopy) {
  if (!pCopy) return hipErrorInvalidValue;
  if (is_rocm5_runtime() && (int)pCopy->srcMemoryType == 1 && (int)pCopy->dstMemoryType == 2 &&
      pCopy->srcHost && pCopy->dstDevice) {
    pfn_hipMemcpy2D fn2d = (pfn_hipMemcpy2D)resolve_hip_sym("hipMemcpy2D");
    if (fn2d) {
      const char *src = (const char *)pCopy->srcHost + pCopy->srcY * pCopy->srcPitch + pCopy->srcXInBytes;
      char *dst = (char *)pCopy->dstDevice + pCopy->dstY * pCopy->dstPitch + pCopy->dstXInBytes;
      return fn2d(dst, pCopy->dstPitch, src, pCopy->srcPitch, pCopy->WidthInBytes, pCopy->Height, 1);
    }
  }
  pfn_hipDrvMemcpy2DUnaligned fn = (pfn_hipDrvMemcpy2DUnaligned)resolve_hip_sym("hipDrvMemcpy2DUnaligned");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

hipError_t hipMemcpyParam2D(const hip_Memcpy2D *pCopy) {
  if (!pCopy) return hipErrorInvalidValue;
  pfn_hipMemcpyParam2D fn = (pfn_hipMemcpyParam2D)resolve_hip_sym("hipMemcpyParam2D");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

hipError_t hipMemcpyParam2DAsync(const hip_Memcpy2D *pCopy, hipStream_t stream) {
  if (!pCopy) return hipErrorInvalidValue;
  pfn_hipMemcpyParam2DAsync fn = (pfn_hipMemcpyParam2DAsync)resolve_hip_sym("hipMemcpyParam2DAsync");
  if (!fn) return hipErrorNotInitialized;
  hip_Memcpy2D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy, stream);
}

hipError_t hipDrvMemcpy3D(const HIP_MEMCPY3D *pCopy) {
  if (!pCopy) return hipErrorInvalidValue;
  pfn_hipDrvMemcpy3D fn = (pfn_hipDrvMemcpy3D)resolve_hip_sym("hipDrvMemcpy3D");
  if (!fn) return hipErrorNotInitialized;
  HIP_MEMCPY3D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy);
}

hipError_t hipDrvMemcpy3DAsync(const HIP_MEMCPY3D *pCopy, hipStream_t stream) {
  if (!pCopy) return hipErrorInvalidValue;
  pfn_hipDrvMemcpy3DAsync fn = (pfn_hipDrvMemcpy3DAsync)resolve_hip_sym("hipDrvMemcpy3DAsync");
  if (!fn) return hipErrorNotInitialized;
  HIP_MEMCPY3D copy = *pCopy;
  copy.srcMemoryType = memtype_hip6_to_hip5(copy.srcMemoryType);
  copy.dstMemoryType = memtype_hip6_to_hip5(copy.dstMemoryType);
  return fn(&copy, stream);
}

static hipError_t shim_hipPointerGetAttributes(hipPointerAttribute_t *attributes, const void *ptr) {
  if (!attributes) return hipErrorInvalidValue;
  pfn_hipPointerGetAttributes fn = (pfn_hipPointerGetAttributes)resolve_hip_sym("hipPointerGetAttributes");
  if (!fn) return hipErrorNotInitialized;
  hipError_t res = fn(attributes, ptr);
  if (res == hipSuccess) {
    attributes->memoryType = memtype_hip5_to_hip6(attributes->memoryType);
  }
  return res;
}

static int disable_graphics_interop(void) {
  const char *v = getenv("BLENDER_HIP_GFX9_INTEROP");
  if (v && strcmp(v, "1") == 0) return 0;
  return strncmp(g_detected_arch, "gfx9", 4) == 0;
}

static hipError_t shim_hipGraphicsGLRegisterBuffer(void *resource, unsigned int buffer, unsigned int flags) {
  if (disable_graphics_interop()) {
    return hipErrorNotSupported;
  }
  typedef hipError_t (*pfn_reg)(void *, unsigned int, unsigned int);
  pfn_reg fn = (pfn_reg)resolve_hip_sym("hipGraphicsGLRegisterBuffer");
  return fn ? fn(resource, buffer, flags) : hipErrorNotSupported;
}

static hipError_t shim_hipImportExternalMemory(void *extMem_out, const void *memHandleDesc) {
  if (disable_graphics_interop()) {
    return hipErrorNotSupported;
  }
  typedef hipError_t (*pfn_imp)(void *, const void *);
  pfn_imp fn = (pfn_imp)resolve_hip_sym("hipImportExternalMemory");
  return fn ? fn(extMem_out, memHandleDesc) : hipErrorNotSupported;
}

void *dlsym(void *handle, const char *symbol) {
  pfn_dlsym rd = get_real_dlsym();
  if (!rd) return NULL;
  if (symbol && handle != RTLD_NEXT) {
    if (strcmp(symbol, "hipDriverGetVersion") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipDriverGetVersion;
    }
    if (strcmp(symbol, "hipDeviceGetAttribute") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipDeviceGetAttribute;
    }
    if (strcmp(symbol, "hipGetDevicePropertiesR0600") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipGetDevicePropertiesR0600;
    }
    if (strcmp(symbol, "hipModuleLoad") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipModuleLoad;
    }
    if (strcmp(symbol, "hipModuleLoadData") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipModuleLoadData;
    }
    if (strcmp(symbol, "hipDrvMemcpy2DUnaligned") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipDrvMemcpy2DUnaligned;
    }
    if (strcmp(symbol, "hipMemcpyParam2D") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipMemcpyParam2D;
    }
    if (strcmp(symbol, "hipMemcpyParam2DAsync") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipMemcpyParam2DAsync;
    }
    if (strcmp(symbol, "hipDrvMemcpy3D") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipDrvMemcpy3D;
    }
    if (strcmp(symbol, "hipDrvMemcpy3DAsync") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)hipDrvMemcpy3DAsync;
    }
    if (strcmp(symbol, "hipPointerGetAttributes") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)shim_hipPointerGetAttributes;
    }
    if (strcmp(symbol, "hipGraphicsGLRegisterBuffer") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)shim_hipGraphicsGLRegisterBuffer;
    }
    if (strcmp(symbol, "hipImportExternalMemory") == 0) {
      if (handle && handle != RTLD_DEFAULT) g_hip_handle = handle;
      return (void *)shim_hipImportExternalMemory;
    }
  }
  return rd(handle, symbol);
}
