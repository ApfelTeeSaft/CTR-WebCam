#include "camera_stream.h"
#include <malloc.h>
#include <string.h>
#include <arpa/inet.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb_image_write.h"

// Global buffers
static uint16_t* cam_buffer_left = NULL;
static uint16_t* cam_buffer_right = NULL;
static uint8_t* rgb_buffer = NULL;

// Camera handles
static u32 cam_left = 0;
static u32 cam_right = 0;
static bool cameras_active = false;

// STB callback for JPEG encoding
static void stb_write_callback(void* context, void* data, int size) {
    JpegBuffer* buf = (JpegBuffer*)context;

    // Resize if needed
    if (buf->size + size > buf->capacity) {
        size_t new_capacity = buf->capacity * 2;
        if (new_capacity < buf->size + size) {
            new_capacity = buf->size + size;
        }
        uint8_t* new_data = realloc(buf->data, new_capacity);
        if (!new_data) return;
        buf->data = new_data;
        buf->capacity = new_capacity;
    }

    memcpy(buf->data + buf->size, data, size);
    buf->size += size;
}

JpegBuffer* jpeg_buffer_create(size_t initial_capacity) {
    JpegBuffer* buf = malloc(sizeof(JpegBuffer));
    if (!buf) return NULL;

    buf->data = malloc(initial_capacity);
    if (!buf->data) {
        free(buf);
        return NULL;
    }

    buf->size = 0;
    buf->capacity = initial_capacity;
    return buf;
}

void jpeg_buffer_free(JpegBuffer* buf) {
    if (buf) {
        if (buf->data) free(buf->data);
        free(buf);
    }
}

Result camera_init(void) {
    Result ret = camInit();
    if (R_FAILED(ret)) return ret;

    // Allocate buffers
    cam_buffer_left = memalign(0x80, CAM_BUFFER_SIZE);
    cam_buffer_right = memalign(0x80, CAM_BUFFER_SIZE);
    rgb_buffer = malloc(RGB_BUFFER_SIZE);

    if (!cam_buffer_left || !cam_buffer_right || !rgb_buffer) {
        camera_shutdown();
        return -1;
    }

    return 0;
}

void camera_shutdown(void) {
    if (cameras_active) {
        camera_stop();
    }

    if (cam_buffer_left) {
        free(cam_buffer_left);
        cam_buffer_left = NULL;
    }
    if (cam_buffer_right) {
        free(cam_buffer_right);
        cam_buffer_right = NULL;
    }
    if (rgb_buffer) {
        free(rgb_buffer);
        rgb_buffer = NULL;
    }

    camExit();
}

Result camera_start(CameraMode mode) {
    Result ret;

    if (cameras_active) {
        camera_stop();
    }

    // Select camera(s)
    u32 select;
    switch (mode) {
        case CAM_MODE_INNER:
            select = SELECT_IN1;
            break;
        case CAM_MODE_OUTER_MONO:
        case CAM_MODE_OUTER_STEREO:
            select = SELECT_OUT1 | SELECT_OUT2;
            break;
        default:
            return -1;
    }

    // Set camera parameters
    ret = CAMU_SetSize(select, SIZE_CTR_TOP_LCD, CONTEXT_A);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetOutputFormat(select, OUTPUT_YUV_422, CONTEXT_A);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetFrameRate(select, FRAME_RATE_15);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetNoiseFilter(select, true);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetAutoExposure(select, true);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetAutoWhiteBalance(select, true);
    if (R_FAILED(ret)) return ret;

    ret = CAMU_SetTrimming(select, false);
    if (R_FAILED(ret)) return ret;

    // Activate cameras
    ret = CAMU_Activate(select);
    if (R_FAILED(ret)) return ret;

    cameras_active = true;
    return 0;
}

void camera_stop(void) {
    if (cameras_active) {
        CAMU_Activate(SELECT_NONE);
        cameras_active = false;
    }
}

void yuv422_to_rgb24(const uint16_t* yuv, uint8_t* rgb, int width, int height) {
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x += 2) {
            int idx = y * width + x;
            uint16_t px1 = yuv[idx];
            uint16_t px2 = yuv[idx + 1];

            // YUV422: [Y0 U Y1 V] packed in 16-bit values
            int y0 = (px1 >> 8) & 0xFF;
            int u  = px1 & 0xFF;
            int y1 = (px2 >> 8) & 0xFF;
            int v  = px2 & 0xFF;

            // YUV to RGB conversion
            int c0 = y0 - 16;
            int c1 = y1 - 16;
            int d = u - 128;
            int e = v - 128;

            // Pixel 0
            int r0 = (298 * c0 + 409 * e + 128) >> 8;
            int g0 = (298 * c0 - 100 * d - 208 * e + 128) >> 8;
            int b0 = (298 * c0 + 516 * d + 128) >> 8;

            // Pixel 1
            int r1 = (298 * c1 + 409 * e + 128) >> 8;
            int g1 = (298 * c1 - 100 * d - 208 * e + 128) >> 8;
            int b1 = (298 * c1 + 516 * d + 128) >> 8;

            // Clamp
            r0 = r0 < 0 ? 0 : (r0 > 255 ? 255 : r0);
            g0 = g0 < 0 ? 0 : (g0 > 255 ? 255 : g0);
            b0 = b0 < 0 ? 0 : (b0 > 255 ? 255 : b0);
            r1 = r1 < 0 ? 0 : (r1 > 255 ? 255 : r1);
            g1 = g1 < 0 ? 0 : (g1 > 255 ? 255 : g1);
            b1 = b1 < 0 ? 0 : (b1 > 255 ? 255 : b1);

            // Write RGB
            int out_idx = (y * width + x) * 3;
            rgb[out_idx + 0] = r0;
            rgb[out_idx + 1] = g0;
            rgb[out_idx + 2] = b0;
            rgb[out_idx + 3] = r1;
            rgb[out_idx + 4] = g1;
            rgb[out_idx + 5] = b1;
        }
    }
}

Result camera_capture_frame(CameraMode mode, JpegBuffer* left, JpegBuffer* right) {
    Result ret;
    u32 transfer_size = 0;

    // Reset JPEG buffer sizes
    if (left) left->size = 0;
    if (right) right->size = 0;

    switch (mode) {
        case CAM_MODE_INNER:
        case CAM_MODE_OUTER_MONO: {
            // Capture left/main camera only
            u32 cam_select = (mode == CAM_MODE_INNER) ? SELECT_IN1 : SELECT_OUT1;

            ret = CAMU_GetMaxBytes(&transfer_size, CAM_WIDTH, CAM_HEIGHT);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_SetTransferBytes(cam_select, transfer_size, CAM_WIDTH, CAM_HEIGHT);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_ClearBuffer(PORT_CAM1);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_StartCapture(cam_select);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_SetReceiving(&cam_left, cam_buffer_left, cam_select, transfer_size, 0);
            if (R_FAILED(ret)) return ret;

            // Wait for transfer
            svcWaitSynchronization(cam_left, U64_MAX);
            svcCloseHandle(cam_left);

            ret = CAMU_StopCapture(cam_select);
            if (R_FAILED(ret)) return ret;

            // Convert to RGB
            yuv422_to_rgb24(cam_buffer_left, rgb_buffer, CAM_WIDTH, CAM_HEIGHT);

            // Encode JPEG
            if (left) {
                stbi_write_jpg_to_func(stb_write_callback, left, CAM_WIDTH, CAM_HEIGHT, 3,
                                       rgb_buffer, JPEG_QUALITY);
            }
            break;
        }

        case CAM_MODE_OUTER_STEREO: {
            // Capture both outer cameras
            ret = CAMU_GetMaxBytes(&transfer_size, CAM_WIDTH, CAM_HEIGHT);
            if (R_FAILED(ret)) return ret;

            // Left camera (OUT1)
            ret = CAMU_SetTransferBytes(SELECT_OUT1, transfer_size, CAM_WIDTH, CAM_HEIGHT);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_ClearBuffer(PORT_CAM1);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_StartCapture(SELECT_OUT1);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_SetReceiving(&cam_left, cam_buffer_left, SELECT_OUT1, transfer_size, 0);
            if (R_FAILED(ret)) return ret;

            // Right camera (OUT2)
            ret = CAMU_SetTransferBytes(SELECT_OUT2, transfer_size, CAM_WIDTH, CAM_HEIGHT);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_ClearBuffer(PORT_CAM2);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_StartCapture(SELECT_OUT2);
            if (R_FAILED(ret)) return ret;

            ret = CAMU_SetReceiving(&cam_right, cam_buffer_right, SELECT_OUT2, transfer_size, 0);
            if (R_FAILED(ret)) return ret;

            // Wait for both transfers
            svcWaitSynchronization(cam_left, U64_MAX);
            svcWaitSynchronization(cam_right, U64_MAX);
            svcCloseHandle(cam_left);
            svcCloseHandle(cam_right);

            ret = CAMU_StopCapture(SELECT_OUT1 | SELECT_OUT2);
            if (R_FAILED(ret)) return ret;

            // Convert left to RGB
            yuv422_to_rgb24(cam_buffer_left, rgb_buffer, CAM_WIDTH, CAM_HEIGHT);
            if (left) {
                stbi_write_jpg_to_func(stb_write_callback, left, CAM_WIDTH, CAM_HEIGHT, 3,
                                       rgb_buffer, JPEG_QUALITY);
            }

            // Convert right to RGB
            yuv422_to_rgb24(cam_buffer_right, rgb_buffer, CAM_WIDTH, CAM_HEIGHT);
            if (right) {
                stbi_write_jpg_to_func(stb_write_callback, right, CAM_WIDTH, CAM_HEIGHT, 3,
                                       rgb_buffer, JPEG_QUALITY);
            }
            break;
        }
    }

    return 0;
}

int sendall(int sock, const void* buf, size_t len) {
    const uint8_t* ptr = buf;
    size_t sent = 0;

    while (sent < len) {
        int n = send(sock, ptr + sent, len - sent, 0);
        if (n < 0) return -1;
        if (n == 0) return -2; // Connection closed
        sent += n;
    }

    return 0;
}

Result send_frame_mono(int sock, JpegBuffer* jpeg) {
    uint8_t header[6];

    // Header: [flags][version][length]
    header[0] = 0x00; // No stereo flag
    header[1] = PROTO_VERSION;
    uint32_t len = htonl(jpeg->size);
    memcpy(&header[2], &len, 4);

    if (sendall(sock, header, 6) < 0) return -1;
    if (sendall(sock, jpeg->data, jpeg->size) < 0) return -1;

    return 0;
}

Result send_frame_stereo(int sock, JpegBuffer* left, JpegBuffer* right,
                         uint16_t wL, uint16_t hL, uint16_t wR, uint16_t hR) {
    uint8_t header[18];

    // Header: [flags][version][wL][hL][wR][hR][left_len][right_len]
    header[0] = PROTO_FLAG_STEREO;
    header[1] = PROTO_VERSION;

    uint16_t wL_be = htons(wL);
    uint16_t hL_be = htons(hL);
    uint16_t wR_be = htons(wR);
    uint16_t hR_be = htons(hR);
    memcpy(&header[2], &wL_be, 2);
    memcpy(&header[4], &hL_be, 2);
    memcpy(&header[6], &wR_be, 2);
    memcpy(&header[8], &hR_be, 2);

    uint32_t left_len = htonl(left->size);
    uint32_t right_len = htonl(right->size);
    memcpy(&header[10], &left_len, 4);
    memcpy(&header[14], &right_len, 4);

    if (sendall(sock, header, 18) < 0) return -1;
    if (sendall(sock, left->data, left->size) < 0) return -1;
    if (sendall(sock, right->data, right->size) < 0) return -1;

    return 0;
}
