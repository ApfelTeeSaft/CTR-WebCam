#ifndef CAMERA_STREAM_H
#define CAMERA_STREAM_H

#include <3ds.h>
#include <stdint.h>
#include <stdbool.h>

// Camera configuration
#define CAM_WIDTH 400
#define CAM_HEIGHT 240
#define CAM_BUFFER_SIZE (CAM_WIDTH * CAM_HEIGHT * 2)
#define RGB_BUFFER_SIZE (CAM_WIDTH * CAM_HEIGHT * 3)

// JPEG quality (0-100)
#define JPEG_QUALITY 65

// Protocol constants
#define PROTO_VERSION 0x01
#define PROTO_FLAG_STEREO 0x01

// Camera mode
typedef enum {
    CAM_MODE_INNER,
    CAM_MODE_OUTER_MONO,
    CAM_MODE_OUTER_STEREO
} CameraMode;

// JPEG encoded buffer
typedef struct {
    uint8_t* data;
    size_t size;
    size_t capacity;
} JpegBuffer;

// Initialize camera subsystem
Result camera_init(void);

// Shutdown camera subsystem
void camera_shutdown(void);

// Start camera capture
Result camera_start(CameraMode mode);

// Stop camera capture
void camera_stop(void);

// Capture and encode frame(s)
Result camera_capture_frame(CameraMode mode, JpegBuffer* left, JpegBuffer* right);

// Send mono frame over socket
Result send_frame_mono(int sock, JpegBuffer* jpeg);

// Send stereo frame over socket
Result send_frame_stereo(int sock, JpegBuffer* left, JpegBuffer* right,
                         uint16_t wL, uint16_t hL, uint16_t wR, uint16_t hR);

// Helper: convert YUV422 to RGB24
void yuv422_to_rgb24(const uint16_t* yuv, uint8_t* rgb, int width, int height);

// Helper: send all data
int sendall(int sock, const void* buf, size_t len);

// Helper: allocate JPEG buffer
JpegBuffer* jpeg_buffer_create(size_t initial_capacity);

// Helper: free JPEG buffer
void jpeg_buffer_free(JpegBuffer* buf);

#endif // CAMERA_STREAM_H
