/* S4 PPC host build: one RAVE engine (Platform/rave-host/RAVE.h) for the
 * GfxEngine's hardware landscape, so the hardware path runs and can be
 * compared on Linux. A plain software rasterizer on a memory device that
 * follows what the PowerBook's ATI engine does: samples at the pixel
 * centres (+0.5), texture origin at the bottom left (v = 0 is the image's
 * last row unless kQATexture_FlipOrigin), point-sampled wrapping
 * textures, kQATextureOp_Modulate and _Highlight as RAVE.h describes
 * them, no Z, no blending. Correct, not fast (the ATI engine also snaps
 * vertices to whole pixels; the GfxEngine only sends whole pixels). */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "s4_rave.h"

struct TQAEngine {
    int unused;
};
struct TQATexture {
    int width, height;
    TQAImagePixelType type;
    unsigned short *pixels;
};
struct TQADrawPrivate {
    TQADeviceMemory buffer;
    const TQATexture *texture;
    unsigned long textureOp;
    float background[3];
    const TQAVTexture *vertices;
    unsigned long vertexCount;
};

/* ddraw.cpp: the screen's 16-bit format, which the draw buffer has. */
int S4DDrawIsRGB555(void);

static TQAEngine gEngine;
static unsigned short *gMemory;
static long gMemoryBytes;

int S4RaveDevice(TQADevice *device, int width, int height)
{
    long bytes = (long)width * height * 2;

    if (bytes > gMemoryBytes) {
        free(gMemory);
        gMemory = (unsigned short *)calloc(1, (size_t)bytes);
        gMemoryBytes = gMemory ? bytes : 0;
        if (gMemory == NULL)
            return 0;
    }
    device->deviceType = kQADeviceMemory;
    device->device.memoryDevice.rowBytes = width * 2;
    device->device.memoryDevice.pixelType = S4DDrawIsRGB555() ? kQAPixel_RGB16 : kQAPixel_RGB16_565;
    device->device.memoryDevice.width = width;
    device->device.memoryDevice.height = height;
    device->device.memoryDevice.baseAddr = gMemory;
    return 1;
}

TQAEngine *QADeviceGetFirstEngine(const TQADevice *device)
{
    return device != NULL && device->deviceType == kQADeviceMemory ? &gEngine : NULL;
}

TQAEngine *QADeviceGetNextEngine(const TQADevice *device, const TQAEngine *currentEngine)
{
    return NULL;
}

TQAError QAEngineGestalt(const TQAEngine *engine, TQAGestaltSelector selector, void *response)
{
    static const char name[] = "S4 host software";

    switch (selector) {
    case kQAGestalt_OptionalFeatures:
        *(unsigned long *)response = kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_AccessDrawBuffer;
        return kQANoErr;
    case kQAGestalt_FastFeatures:
        *(unsigned long *)response = kQAFast_Texture;
        return kQANoErr;
    case kQAGestalt_VendorID:
        *(long *)response = 0x5334;    /* not Apple: the GfxEngine skips Apple's software engine */
        return kQANoErr;
    case kQAGestalt_EngineID:
    case kQAGestalt_Revision:
        *(long *)response = 1;
        return kQANoErr;
    case kQAGestalt_ASCIINameLength:
        *(long *)response = (long)strlen(name);
        return kQANoErr;
    case kQAGestalt_ASCIIName:
        strcpy((char *)response, name);
        return kQANoErr;
    case kQAGestalt_TextureMemory:
        *(long *)response = 64L << 20;
        return kQANoErr;
    }
    return kQANotSupported;
}

TQAError QATextureNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
                      const TQAImage images[], TQATexture **newTexture)
{
    TQATexture *texture;
    int y;

    if (images[0].width & (images[0].width - 1) || images[0].height & (images[0].height - 1))
        return kQAParamErr;
    texture = (TQATexture *)calloc(1, sizeof(*texture));
    if (texture == NULL)
        return kQAOutOfMemory;
    texture->width = (int)images[0].width;
    texture->height = (int)images[0].height;
    texture->type = pixelType;
    texture->pixels = (unsigned short *)malloc((size_t)texture->width * texture->height * 2);
    if (texture->pixels == NULL) {
        free(texture);
        return kQAOutOfMemory;
    }
    /* stored bottom row first: row 0 is v = 0 */
    for (y = 0; y < texture->height; ++y)
        memcpy(texture->pixels + y * texture->width,
               (const char *)images[0].pixmap +
                   ((flags & kQATexture_FlipOrigin) ? y : texture->height - 1 - y) * images[0].rowBytes,
               (size_t)texture->width * 2);
    *newTexture = texture;
    return kQANoErr;
}

/* The image was copied already. */
TQAError QATextureDetach(const TQAEngine *engine, TQATexture *texture)
{
    return kQANoErr;
}

void QATextureDelete(const TQAEngine *engine, TQATexture *texture)
{
    if (texture != NULL)
        free(texture->pixels);
    free(texture);
}

static void SetFloat(TQADrawContext *dc, TQATagFloat tag, float value)
{
    if (tag >= kQATag_ColorBG_r && tag <= kQATag_ColorBG_b)
        dc->drawPrivate->background[tag - kQATag_ColorBG_r] = value;
}

static void SetInt(TQADrawContext *dc, TQATagInt tag, unsigned long value)
{
    if (tag == kQATag_TextureOp)
        dc->drawPrivate->textureOp = value;
}

static void SetPtr(TQADrawContext *dc, TQATagPtr tag, const void *value)
{
    if (tag == kQATag_Texture)
        dc->drawPrivate->texture = (const TQATexture *)value;
}

static void Unpack(unsigned int pixel, TQAImagePixelType type, int *rgb)
{
    if (type == kQAPixel_RGB16_565) {
        rgb[0] = (pixel >> 11 & 31) << 3 | (pixel >> 13 & 7);
        rgb[1] = (pixel >> 5 & 63) << 2 | (pixel >> 9 & 3);
    } else {
        rgb[0] = (pixel >> 10 & 31) << 3 | (pixel >> 12 & 7);
        rgb[1] = (pixel >> 5 & 31) << 3 | (pixel >> 7 & 7);
    }
    rgb[2] = (pixel & 31) << 3 | (pixel >> 2 & 7);
}

static unsigned short Pack(const int *rgb, TQAImagePixelType type)
{
    if (type == kQAPixel_RGB16_565)
        return (unsigned short)((rgb[0] >> 3) << 11 | (rgb[1] >> 2) << 5 | rgb[2] >> 3);
    return (unsigned short)((rgb[0] >> 3) << 10 | (rgb[1] >> 3) << 5 | rgb[2] >> 3);
}

enum { kU, kV, kDR, kDG, kDB, kSR, kSG, kSB, kCount };

static void Attributes(const TQAVTexture *v, float *a)
{
    a[kU] = v->uOverW;
    a[kV] = v->vOverW;
    a[kDR] = v->kd_r;
    a[kDG] = v->kd_g;
    a[kDB] = v->kd_b;
    a[kSR] = v->ks_r;
    a[kSG] = v->ks_g;
    a[kSB] = v->ks_b;
}

/* Edge functions at the pixel centres with a top-left fill rule. */
static void DrawTriTexture(const TQADrawContext *dc, const TQAVTexture *v0, const TQAVTexture *v1,
                           const TQAVTexture *v2, unsigned long flags)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    const TQATexture *texture = p->texture;
    float a0[kCount], a1[kCount], a2[kCount];
    float area = (v1->x - v0->x) * (v2->y - v0->y) - (v2->x - v0->x) * (v1->y - v0->y);
    int x, y, k, left, right, top, bottom;

    if (area == 0.0f || texture == NULL)
        return;
    if (area < 0.0f) {
        const TQAVTexture *t = v1;
        v1 = v2;
        v2 = t;
        area = -area;
    }
    Attributes(v0, a0);
    Attributes(v1, a1);
    Attributes(v2, a2);
    left = (int)floorf(fminf(v0->x, fminf(v1->x, v2->x)));
    right = (int)ceilf(fmaxf(v0->x, fmaxf(v1->x, v2->x)));
    top = (int)floorf(fminf(v0->y, fminf(v1->y, v2->y)));
    bottom = (int)ceilf(fmaxf(v0->y, fmaxf(v1->y, v2->y)));
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > p->buffer.width) right = (int)p->buffer.width;
    if (bottom > p->buffer.height) bottom = (int)p->buffer.height;
    for (y = top; y < bottom; ++y) {
        unsigned short *line = (unsigned short *)((char *)p->buffer.baseAddr + y * p->buffer.rowBytes);
        float py = (float)y + 0.5f;

        for (x = left; x < right; ++x) {
            float px = (float)x + 0.5f;
            /* weights of v0, v1, v2 (edges v1-v2, v2-v0, v0-v1) */
            float w0 = (v2->x - v1->x) * (py - v1->y) - (v2->y - v1->y) * (px - v1->x);
            float w1 = (v0->x - v2->x) * (py - v2->y) - (v0->y - v2->y) * (px - v2->x);
            float w2 = (v1->x - v0->x) * (py - v0->y) - (v1->y - v0->y) * (px - v0->x);
            float value[kCount];
            int rgb[3], texel[3];

            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
                continue;
            /* top-left rule: no pixel on a right or bottom edge */
            if ((w0 == 0.0f && !(v2->y < v1->y || (v2->y == v1->y && v2->x > v1->x))) ||
                (w1 == 0.0f && !(v0->y < v2->y || (v0->y == v2->y && v0->x > v2->x))) ||
                (w2 == 0.0f && !(v1->y < v0->y || (v1->y == v0->y && v1->x > v0->x))))
                continue;
            for (k = 0; k < kCount; ++k)
                value[k] = (a0[k] * w0 + a1[k] * w1 + a2[k] * w2) / area;
            Unpack(texture->pixels[((int)floorf(value[kV] * texture->height) & (texture->height - 1)) *
                                       texture->width +
                                   ((int)floorf(value[kU] * texture->width) & (texture->width - 1))],
                   texture->type, texel);
            for (k = 0; k < 3; ++k) {
                float c = (float)texel[k];

                if (p->textureOp & kQATextureOp_Modulate)
                    c *= value[kDR + k];
                if (p->textureOp & kQATextureOp_Highlight)
                    c += value[kSR + k] * 255.0f;
                rgb[k] = c > 255.0f ? 255 : c < 0.0f ? 0 : (int)c;
            }
            line[x] = Pack(rgb, p->buffer.pixelType);
        }
    }
}

static void RenderStart(const TQADrawContext *dc, const TQARect *dirtyRect, const TQADrawContext *initial)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    int rgb[3], y, x;
    unsigned short colour;

    for (x = 0; x < 3; ++x)
        rgb[x] = (int)(p->background[x] * 255.0f + 0.5f);
    colour = Pack(rgb, p->buffer.pixelType);
    for (y = 0; y < p->buffer.height; ++y) {
        unsigned short *line = (unsigned short *)((char *)p->buffer.baseAddr + y * p->buffer.rowBytes);
        for (x = 0; x < p->buffer.width; ++x)
            line[x] = colour;
    }
}

static TQAError RenderEnd(const TQADrawContext *dc, const TQARect *modifiedRect)
{
    return kQANoErr;
}

static TQAError Sync(const TQADrawContext *dc)
{
    return kQANoErr;
}

static void SubmitVerticesTexture(const TQADrawContext *dc, unsigned long count, const TQAVTexture *vertices)
{
    dc->drawPrivate->vertices = vertices;
    dc->drawPrivate->vertexCount = count;
}

static void DrawTriMeshTexture(const TQADrawContext *dc, unsigned long count, const TQAIndexedTriangle *triangles)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    unsigned long i;

    for (i = 0; i < count; ++i) {
        const unsigned long *v = triangles[i].vertices;

        if (v[0] < p->vertexCount && v[1] < p->vertexCount && v[2] < p->vertexCount)
            DrawTriTexture(dc, &p->vertices[v[0]], &p->vertices[v[1]], &p->vertices[v[2]],
                           triangles[i].triangleFlags);
    }
}

static TQAError AccessDrawBuffer(const TQADrawContext *dc, TQAPixelBuffer *buffer)
{
    *buffer = dc->drawPrivate->buffer;
    return kQANoErr;
}

static TQAError AccessDrawBufferEnd(const TQADrawContext *dc, const TQARect *dirtyRect)
{
    return kQANoErr;
}

TQAError QADrawContextNew(const TQADevice *device, const TQARect *rect, const TQAClip *clip,
                          const TQAEngine *engine, unsigned long flags, TQADrawContext **newDrawContext)
{
    TQADrawContext *dc;
    TQADrawPrivate *p;

    if (device == NULL || device->deviceType != kQADeviceMemory || engine != &gEngine)
        return kQAParamErr;
    dc = (TQADrawContext *)calloc(1, sizeof(*dc));
    p = (TQADrawPrivate *)calloc(1, sizeof(*p));
    if (dc == NULL || p == NULL) {
        free(dc);
        free(p);
        return kQAOutOfMemory;
    }
    p->buffer = device->device.memoryDevice;
    p->buffer.baseAddr = (char *)p->buffer.baseAddr + rect->top * p->buffer.rowBytes + rect->left * 2;
    p->buffer.width = rect->right - rect->left;
    p->buffer.height = rect->bottom - rect->top;
    dc->drawPrivate = p;
    dc->version = kQAVersion_1_6;
    dc->setFloat = SetFloat;
    dc->setInt = SetInt;
    dc->setPtr = SetPtr;
    dc->drawTriTexture = DrawTriTexture;
    dc->renderStart = RenderStart;
    dc->renderEnd = RenderEnd;
    dc->sync = Sync;
    dc->submitVerticesTexture = SubmitVerticesTexture;
    dc->drawTriMeshTexture = DrawTriMeshTexture;
    dc->accessDrawBuffer = AccessDrawBuffer;
    dc->accessDrawBufferEnd = AccessDrawBufferEnd;
    *newDrawContext = dc;
    return kQANoErr;
}

void QADrawContextDelete(TQADrawContext *drawContext)
{
    if (drawContext != NULL)
        free(drawContext->drawPrivate);
    free(drawContext);
}
