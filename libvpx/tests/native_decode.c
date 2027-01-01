/* Decode ordinary synthetic VP8/VP9 frames and compare every visible sample
 * against the independently decoded FFmpeg fixture. No external media. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vpx/vp8dx.h>
#include <vpx/vpx_decoder.h>

enum { WIDTH = 128, HEIGHT = 96, FRAMES = 8, MAX_PACKET = 131072 };

static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static int read_exact(FILE *f, void *p, size_t n) {
    return fread(p, 1, n, f) == n;
}
static int eof_clean(FILE *f) {
    return fgetc(f) == EOF && feof(f) && !ferror(f);
}
static int same_pixels(vpx_image_t *img, FILE *expected, uint64_t *samples) {
    unsigned char row[WIDTH];
    if (!img || img->fmt != VPX_IMG_FMT_I420 || img->d_w != WIDTH || img->d_h != HEIGHT ||
            img->x_chroma_shift != 1 || img->y_chroma_shift != 1 || img->bit_depth != 8)
        return 0;
    for (unsigned plane = 0; plane < 3; ++plane) {
        unsigned width = plane ? WIDTH / 2 : WIDTH;
        unsigned height = plane ? HEIGHT / 2 : HEIGHT;
        int stride = img->stride[plane];
        if (!img->planes[plane] || stride < (int)width)
            return 0;
        for (unsigned y = 0; y < height; ++y) {
            if (!read_exact(expected, row, width) ||
                    memcmp(row, img->planes[plane] + (size_t)y * (size_t)stride, width))
                return 0;
            *samples += width;
        }
    }
    return 1;
}
static FILE *open_fixture(const char *folder, const char *codec, const char *suffix) {
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s.%s", folder, codec, suffix);
    if (n < 0 || (size_t)n >= sizeof(path))
        return NULL;
    return fopen(path, "rb");
}
static int exercise(const char *folder, const char *codec, const char fourcc[4],
                    vpx_codec_iface_t *iface, unsigned threads) {
    unsigned char header[32], frame_header[12];
    unsigned char *packet = malloc(MAX_PACKET);
    FILE *ivf = open_fixture(folder, codec, "ivf");
    FILE *expected = open_fixture(folder, codec, "yuv");
    vpx_codec_ctx_t ctx;
    vpx_codec_dec_cfg_t config = { .threads = threads, .w = WIDTH, .h = HEIGHT };
    uint64_t samples = 0, packet_bytes = 0;
    unsigned frames = 0;
    int initialized = 0, ok = 0;
    const char *failure = "open or parse input identity";
    if (!packet || !ivf || !expected || !read_exact(ivf, header, sizeof(header)) ||
            memcmp(header, "DKIF", 4) || le32(header + 4) != (32u << 16) ||
            memcmp(header + 8, fourcc, 4) || le32(header + 12) != (WIDTH | (HEIGHT << 16)) ||
            le32(header + 16) != 8 || le32(header + 20) != 1 || le32(header + 24) != FRAMES)
        goto done;
    failure = "initialize decoder";
    if (!iface || vpx_codec_dec_init(&ctx, iface, &config, 0) != VPX_CODEC_OK)
        goto done;
    initialized = 1;
    for (unsigned i = 0; i < FRAMES; ++i) {
        failure = "read bounded IVF frame";
        if (!read_exact(ivf, frame_header, sizeof(frame_header)))
            goto done;
        uint32_t size = le32(frame_header);
        if (!size || size > MAX_PACKET || le32(frame_header + 4) != i ||
                le32(frame_header + 8) != 0 || !read_exact(ivf, packet, size))
            goto done;
        packet_bytes += size;
        failure = "decode ordinary frame";
        if (vpx_codec_decode(&ctx, packet, size, NULL, 0) != VPX_CODEC_OK)
            goto done;
        vpx_codec_iter_t iter = NULL;
        vpx_image_t *img;
        while ((img = vpx_codec_get_frame(&ctx, &iter)) != NULL) {
            failure = "decoded visible pixel or geometry mismatch";
            if (frames >= FRAMES || !same_pixels(img, expected, &samples))
                goto done;
            ++frames;
        }
    }
    failure = "drain decoder";
    if (vpx_codec_decode(&ctx, NULL, 0, NULL, 0) != VPX_CODEC_OK)
        goto done;
    vpx_codec_iter_t iter = NULL;
    vpx_image_t *img;
    while ((img = vpx_codec_get_frame(&ctx, &iter)) != NULL) {
        failure = "drained pixel mismatch";
        if (frames >= FRAMES || !same_pixels(img, expected, &samples))
            goto done;
        ++frames;
    }
    failure = "frame count or exact EOF";
    if (frames != FRAMES || samples != (uint64_t)WIDTH * HEIGHT * 3 / 2 * FRAMES ||
            !eof_clean(ivf) || !eof_clean(expected))
        goto done;
    ok = 1;
done:
    if (initialized && vpx_codec_destroy(&ctx) != VPX_CODEC_OK) {
        failure = "destroy decoder";
        ok = 0;
    }
    if (ivf && fclose(ivf)) { failure = "close IVF"; ok = 0; }
    if (expected && fclose(expected)) { failure = "close reference"; ok = 0; }
    free(packet);
    if (!ok) {
        fprintf(stderr, "[VPX-NATIVE] FAIL %s threads=%u frames=%u: %s\n", codec, threads, frames, failure);
        return 0;
    }
    printf("[VPX-NATIVE] %s threads=%u frames=%u samples=%" PRIu64 " packets=%" PRIu64 " exact PASS\n",
           codec, threads, frames, samples, packet_bytes);
    return 1;
}
int main(int argc, char **argv) {
    const char *folder = argc == 2 ? argv[1] : "/tmp/libvpx-fixture";
    const char *version = vpx_codec_version_str();
    if (argc > 2 || !version || strcmp(version, "v1.17.0")) {
        fprintf(stderr, "[VPX-NATIVE] FAIL identity or arguments\n");
        return 1;
    }
    printf("[VPX-NATIVE] version=%s\n", version);
    if (!exercise(folder, "vp8", "VP80", vpx_codec_vp8_dx(), 1) ||
            !exercise(folder, "vp9", "VP90", vpx_codec_vp9_dx(), 1) ||
            !exercise(folder, "vp8", "VP80", vpx_codec_vp8_dx(), 2) ||
            !exercise(folder, "vp9", "VP90", vpx_codec_vp9_dx(), 2))
        return 1;
    printf("[VPX-NATIVE] synthetic VP8/VP9 pixel oracle PASS\n");
    return 0;
}
