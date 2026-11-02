/* S4 PPC host build: the part of Apple's RAVE interface (QuickDraw 3D 1.6,
 * Universal Interfaces 3.4 RAVE.h) the GfxEngine's hardware landscape
 * uses, with the same names, values and macros, so Landscape.cpp compiles
 * unchanged on Linux (the draw context holds only the methods used). Platform/rave_host.c is the
 * one engine behind it (a software rasterizer on a memory device). The Mac
 * build uses the real header and the system's engines. */
#ifndef S4_RAVE_HOST_H
#define S4_RAVE_HOST_H

#ifdef __cplusplus
extern "C" {
#endif

typedef long TQAError;
enum { kQANoErr = 0, kQAError = 1, kQAOutOfMemory = 2, kQANotSupported = 3, kQAParamErr = 6 };

typedef enum TQAImagePixelType {
    kQAPixel_RGB16 = 1,      /* R 14:10, G 9:5, B 4:0 */
    kQAPixel_ARGB16 = 2,
    kQAPixel_RGB16_565 = 7
} TQAImagePixelType;

typedef enum TQADeviceType { kQADeviceMemory = 0, kQADeviceGDevice = 1 } TQADeviceType;

typedef struct TQADeviceMemory {
    long rowBytes;
    TQAImagePixelType pixelType;
    long width;
    long height;
    void *baseAddr;
} TQADeviceMemory;
typedef TQADeviceMemory TQAPixelBuffer;

typedef struct TQARect {
    long left, right, top, bottom;
} TQARect;

typedef union TQAPlatformDevice {
    TQADeviceMemory memoryDevice;
} TQAPlatformDevice;

typedef struct TQADevice {
    TQADeviceType deviceType;
    TQAPlatformDevice device;
} TQADevice;

typedef struct TQAClip TQAClip;
typedef struct TQAEngine TQAEngine;
typedef struct TQATexture TQATexture;
typedef struct TQADrawPrivate TQADrawPrivate;

typedef struct TQAIndexedTriangle {
    unsigned long triangleFlags;
    unsigned long vertices[3];
} TQAIndexedTriangle;

typedef struct TQAImage {
    long width, height, rowBytes;
    void *pixmap;
} TQAImage;

typedef struct TQAVTexture {
    float x, y, z, invW;
    float r, g, b, a;
    float uOverW, vOverW;
    float kd_r, kd_g, kd_b;
    float ks_r, ks_g, ks_b;
} TQAVTexture;

typedef enum TQATagInt {
    kQATag_ZFunction = 0,
    kQATag_PerspectiveZ = 10,
    kQATag_TextureFilter = 11,
    kQATag_TextureOp = 12,
    kQATag_DontSwap = 32
} TQATagInt;
typedef enum TQATagPtr { kQATag_Texture = 13 } TQATagPtr;
typedef enum TQATagFloat {
    kQATag_ColorBG_a = 1,
    kQATag_ColorBG_r = 2,
    kQATag_ColorBG_g = 3,
    kQATag_ColorBG_b = 4
} TQATagFloat;

enum { kQAZFunction_None = 0 };
enum { kQAPerspectiveZ_Off = 0 };
enum { kQATextureFilter_Fast = 0 };
enum { kQATextureOp_None = 0, kQATextureOp_Modulate = 1 << 0, kQATextureOp_Highlight = 1 << 1 };
enum { kQATriFlags_None = 0 };
enum {
    kQATexture_None = 0,
    kQATexture_Lock = 1 << 0,
    kQATexture_NoCompression = 1 << 2,
    kQATexture_FlipOrigin = 1 << 6
};
enum { kQAContext_NoZBuffer = 1 << 0, kQAContext_DoubleBuffer = 1 << 2, kQAContext_NoDither = 1 << 4 };
enum { kQAVersion_1_6 = 4 };

typedef enum TQAGestaltSelector {
    kQAGestalt_OptionalFeatures = 0,
    kQAGestalt_FastFeatures = 1,
    kQAGestalt_VendorID = 2,
    kQAGestalt_EngineID = 3,
    kQAGestalt_Revision = 4,
    kQAGestalt_ASCIINameLength = 5,
    kQAGestalt_ASCIIName = 6,
    kQAGestalt_TextureMemory = 7
} TQAGestaltSelector;
enum {
    kQAOptional_Texture = 1 << 1,
    kQAOptional_TextureColor = 1 << 3,
    kQAOptional_AccessDrawBuffer = 1 << 26
};
enum { kQAFast_Texture = 1 << 2 };
/* QD3DAcceleration.h */
enum { kQAVendor_Apple = 0 };
enum { kQAEngine_AppleSW = 0 };

typedef struct TQADrawContext TQADrawContext;
struct TQADrawContext {
    TQADrawPrivate *drawPrivate;
    long version;
    void (*setFloat)(TQADrawContext *, TQATagFloat, float);
    void (*setInt)(TQADrawContext *, TQATagInt, unsigned long);
    void (*setPtr)(TQADrawContext *, TQATagPtr, const void *);
    void (*drawTriTexture)(const TQADrawContext *, const TQAVTexture *, const TQAVTexture *,
                           const TQAVTexture *, unsigned long);
    void (*renderStart)(const TQADrawContext *, const TQARect *, const TQADrawContext *);
    TQAError (*renderEnd)(const TQADrawContext *, const TQARect *);
    TQAError (*sync)(const TQADrawContext *);
    void (*submitVerticesTexture)(const TQADrawContext *, unsigned long, const TQAVTexture *);
    void (*drawTriMeshTexture)(const TQADrawContext *, unsigned long, const TQAIndexedTriangle *);
    TQAError (*accessDrawBuffer)(const TQADrawContext *, TQAPixelBuffer *);
    TQAError (*accessDrawBufferEnd)(const TQADrawContext *, const TQARect *);
};

#define QASetFloat(dc, tag, v) (dc)->setFloat(dc, tag, v)
#define QASetInt(dc, tag, v) (dc)->setInt(dc, tag, v)
#define QASetPtr(dc, tag, v) (dc)->setPtr(dc, tag, v)
#define QADrawTriTexture(dc, v0, v1, v2, f) (dc)->drawTriTexture(dc, v0, v1, v2, f)
#define QARenderStart(dc, dirty, initial) (dc)->renderStart(dc, dirty, initial)
#define QARenderEnd(dc, modified) (dc)->renderEnd(dc, modified)
#define QASync(dc) (dc)->sync(dc)
#define QASubmitVerticesTexture(dc, n, v) (dc)->submitVerticesTexture(dc, n, v)
#define QADrawTriMeshTexture(dc, n, t) (dc)->drawTriMeshTexture(dc, n, t)
#define QAAccessDrawBuffer(dc, buffer) (dc)->accessDrawBuffer(dc, buffer)
#define QAAccessDrawBufferEnd(dc, dirty) (dc)->accessDrawBufferEnd(dc, dirty)

TQAError QADrawContextNew(const TQADevice *device, const TQARect *rect, const TQAClip *clip,
                          const TQAEngine *engine, unsigned long flags, TQADrawContext **newDrawContext);
void QADrawContextDelete(TQADrawContext *drawContext);
TQAError QATextureNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
                      const TQAImage images[], TQATexture **newTexture);
TQAError QATextureDetach(const TQAEngine *engine, TQATexture *texture);
void QATextureDelete(const TQAEngine *engine, TQATexture *texture);
TQAEngine *QADeviceGetFirstEngine(const TQADevice *device);
TQAEngine *QADeviceGetNextEngine(const TQADevice *device, const TQAEngine *currentEngine);
TQAError QAEngineGestalt(const TQAEngine *engine, TQAGestaltSelector selector, void *response);

#ifdef __cplusplus
}
#endif

#endif
