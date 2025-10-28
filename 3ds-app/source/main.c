#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <errno.h>
#include <time.h>

#include "camera_stream.h"

#define SOC_BUFFER_SIZE 0x100000
#define SERVER_PORT 9000
#define RECONNECT_DELAY_MS 3000
#define CONFIG_PATH "/3ds/3ds-webcam-bridge/config.txt"

// Application state
typedef struct {
    char server_ip[32];
    int server_port;
    CameraMode camera_mode;
    bool stereo_enabled;
    bool streaming;
    bool should_exit;

    // Stats
    u64 frames_sent;
    u64 bytes_sent;
    float fps;
    bool connected;

    // Threading
    Thread stream_thread;
    LightLock state_lock;
} AppState;

static AppState g_state;
static u32* soc_buffer = NULL;
static PrintConsole topScreen, bottomScreen;

// Forward declarations
static void stream_thread_func(void* arg);
static void draw_ui(void);
static void handle_input(void);
static void load_config(void);
static void save_config(void);
static bool input_ip_address(void);
static bool input_port(void);

int main(int argc, char** argv) {
    Result ret;

    // Initialize services
    gfxInitDefault();
    consoleInit(GFX_TOP, &topScreen);
    consoleInit(GFX_BOTTOM, &bottomScreen);

    // Initialize SOC (sockets)
    soc_buffer = memalign(0x1000, SOC_BUFFER_SIZE);
    if (!soc_buffer) {
        printf("Failed to allocate SOC buffer\n");
        goto cleanup;
    }

    ret = socInit(soc_buffer, SOC_BUFFER_SIZE);
    if (R_FAILED(ret)) {
        printf("socInit failed: 0x%08lX\n", ret);
        goto cleanup;
    }

    // Initialize camera
    ret = camera_init();
    if (R_FAILED(ret)) {
        printf("camera_init failed: 0x%08lX\n", ret);
        goto cleanup;
    }

    // Initialize application state
    memset(&g_state, 0, sizeof(AppState));
    strcpy(g_state.server_ip, "192.168.1.100"); // Default IP
    g_state.server_port = SERVER_PORT;
    g_state.camera_mode = CAM_MODE_OUTER_STEREO;
    g_state.stereo_enabled = true;
    g_state.streaming = false;
    g_state.should_exit = false;
    LightLock_Init(&g_state.state_lock);

    // Load config from SD card
    load_config();

    printf("3DS Webcam Bridge v1.0\n");
    printf("======================\n\n");
    printf("Press START to exit\n");
    printf("Press A to toggle streaming\n");
    printf("Press SELECT to change camera\n");
    printf("Press Y to edit IP/Port\n");
    printf("Press X to toggle 3D\n\n");

    // Main loop
    while (aptMainLoop() && !g_state.should_exit) {
        handle_input();
        draw_ui();

        gspWaitForVBlank();
    }

    // Cleanup
    if (g_state.streaming) {
        g_state.should_exit = true;
        threadJoin(g_state.stream_thread, U64_MAX);
        threadFree(g_state.stream_thread);
    }

cleanup:
    camera_shutdown();
    socExit();

    if (soc_buffer) {
        free(soc_buffer);
    }

    gfxExit();
    return 0;
}

static void handle_input(void) {
    hidScanInput();
    u32 kDown = hidKeysDown();

    // Exit
    if (kDown & KEY_START) {
        g_state.should_exit = true;
        return;
    }

    // Toggle streaming
    if (kDown & KEY_A) {
        LightLock_Lock(&g_state.state_lock);
        if (g_state.streaming) {
            g_state.should_exit = true;
            LightLock_Unlock(&g_state.state_lock);
            threadJoin(g_state.stream_thread, U64_MAX);
            threadFree(g_state.stream_thread);
            LightLock_Lock(&g_state.state_lock);
            g_state.streaming = false;
            g_state.should_exit = false;
            g_state.connected = false;
        } else {
            // Determine camera mode
            if (g_state.camera_mode == CAM_MODE_INNER) {
                // Inner camera - always mono
                g_state.camera_mode = CAM_MODE_INNER;
            } else {
                // Outer cameras - check stereo flag
                if (g_state.stereo_enabled) {
                    g_state.camera_mode = CAM_MODE_OUTER_STEREO;
                } else {
                    g_state.camera_mode = CAM_MODE_OUTER_MONO;
                }
            }

            g_state.streaming = true;
            g_state.frames_sent = 0;
            g_state.bytes_sent = 0;

            s32 prio = 0;
            svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
            g_state.stream_thread = threadCreate(stream_thread_func, NULL, 8*1024, prio-1, -2, false);
        }
        LightLock_Unlock(&g_state.state_lock);
    }

    // Change camera mode
    if (kDown & KEY_SELECT) {
        LightLock_Lock(&g_state.state_lock);
        if (!g_state.streaming) {
            if (g_state.camera_mode == CAM_MODE_INNER ||
                g_state.camera_mode == CAM_MODE_OUTER_MONO ||
                g_state.camera_mode == CAM_MODE_OUTER_STEREO) {
                // Toggle between inner and outer
                if (g_state.camera_mode == CAM_MODE_INNER) {
                    g_state.camera_mode = g_state.stereo_enabled ?
                                          CAM_MODE_OUTER_STEREO : CAM_MODE_OUTER_MONO;
                } else {
                    g_state.camera_mode = CAM_MODE_INNER;
                    g_state.stereo_enabled = false; // Inner doesn't support stereo
                }
            }
        }
        LightLock_Unlock(&g_state.state_lock);
    }

    // Toggle stereo (only for outer cameras)
    if (kDown & KEY_X) {
        LightLock_Lock(&g_state.state_lock);
        if (!g_state.streaming &&
            (g_state.camera_mode == CAM_MODE_OUTER_MONO ||
             g_state.camera_mode == CAM_MODE_OUTER_STEREO)) {
            g_state.stereo_enabled = !g_state.stereo_enabled;
        }
        LightLock_Unlock(&g_state.state_lock);
    }

    // Edit IP/Port (only when not streaming)
    if (kDown & KEY_Y) {
        LightLock_Lock(&g_state.state_lock);
        if (!g_state.streaming) {
            LightLock_Unlock(&g_state.state_lock);

            // Show menu on bottom screen
            consoleSelect(&bottomScreen);
            printf("\x1b[2J");
            printf("\x1b[0;0H");
            printf("=== Configuration ===\n\n");
            printf("A: Edit IP Address\n");
            printf("B: Edit Port\n");
            printf("X: Cancel\n\n");
            printf("Current:\n");
            printf("IP: %s\n", g_state.server_ip);
            printf("Port: %d\n", g_state.server_port);
            gfxFlushBuffers();
            gfxSwapBuffers();

            // Wait for choice
            while (aptMainLoop()) {
                hidScanInput();
                u32 kPressed = hidKeysDown();

                if (kPressed & KEY_A) {
                    if (input_ip_address()) {
                        save_config();
                    }
                    break;
                } else if (kPressed & KEY_B) {
                    if (input_port()) {
                        save_config();
                    }
                    break;
                } else if (kPressed & KEY_X) {
                    break;
                }
                gspWaitForVBlank();
            }
        } else {
            LightLock_Unlock(&g_state.state_lock);
        }
    }
}

static void draw_ui(void) {
    LightLock_Lock(&g_state.state_lock);

    // Top screen - Status
    consoleSelect(&topScreen);
    printf("\x1b[2J"); // Clear screen
    printf("\x1b[0;0H"); // Home cursor

    printf("=== 3DS Webcam Bridge ===\n\n");

    printf("Server: %s:%d\n", g_state.server_ip, g_state.server_port);
    printf("Status: %s\n", g_state.streaming ?
           (g_state.connected ? "STREAMING" : "CONNECTING...") : "STOPPED");

    const char* cam_str = "Unknown";
    switch (g_state.camera_mode) {
        case CAM_MODE_INNER:
            cam_str = "Inner (Mono)";
            break;
        case CAM_MODE_OUTER_MONO:
            cam_str = "Outer (Mono)";
            break;
        case CAM_MODE_OUTER_STEREO:
            cam_str = "Outer (Stereo)";
            break;
    }
    printf("Camera: %s\n", cam_str);
    printf("3D Mode: %s\n", g_state.stereo_enabled ? "Enabled" : "Disabled");

    printf("\n--- Statistics ---\n");
    printf("Frames: %llu\n", g_state.frames_sent);
    printf("Data: %.2f MB\n", g_state.bytes_sent / (1024.0 * 1024.0));
    printf("FPS: %.1f\n", g_state.fps);

    printf("\n--- Controls ---\n");
    printf("A: Start/Stop\n");
    printf("SELECT: Change Camera\n");
    printf("X: Toggle 3D%s\n",
           (g_state.camera_mode == CAM_MODE_INNER) ? " (Outer only!)" : "");
    printf("Y: Edit IP/Port\n");
    printf("START: Exit\n");

    // Bottom screen - Settings
    consoleSelect(&bottomScreen);
    printf("\x1b[2J");
    printf("\x1b[0;0H");

    printf("=== Settings ===\n\n");

    printf("Network Configuration:\n");
    printf("IP: %s\n", g_state.server_ip);
    printf("Port: %d\n", g_state.server_port);
    printf("-> Press Y to edit\n");

    printf("\nCamera Selection:\n");
    printf("%s Inner (single lens)\n",
           (g_state.camera_mode == CAM_MODE_INNER) ? ">" : " ");
    printf("%s Outer (dual lens)\n",
           (g_state.camera_mode != CAM_MODE_INNER) ? ">" : " ");

    printf("\n3D Stereo Mode:\n");
    if (g_state.camera_mode == CAM_MODE_INNER) {
        printf("  (Requires outer cameras)\n");
    } else {
        printf("[%c] Enable 3D (stereo)\n", g_state.stereo_enabled ? 'X' : ' ');
        printf("Press X to toggle\n");
    }

    printf("\nResolution: %dx%d\n", CAM_WIDTH, CAM_HEIGHT);
    printf("JPEG Quality: %d\n", JPEG_QUALITY);

    LightLock_Unlock(&g_state.state_lock);
    gfxFlushBuffers();
    gfxSwapBuffers();
}

static void stream_thread_func(void* arg) {
    (void)arg;

    int sock = -1;
    JpegBuffer* jpeg_left = NULL;
    JpegBuffer* jpeg_right = NULL;
    u64 last_time = 0;
    u32 frame_count = 0;

    jpeg_left = jpeg_buffer_create(CAM_WIDTH * CAM_HEIGHT);
    jpeg_right = jpeg_buffer_create(CAM_WIDTH * CAM_HEIGHT);

    if (!jpeg_left || !jpeg_right) {
        goto thread_cleanup;
    }

    while (!g_state.should_exit) {
        // Connect to server
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            svcSleepThread(RECONNECT_DELAY_MS * 1000000ULL);
            continue;
        }

        // Set socket options
        int flag = 1;
        setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

        struct sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(g_state.server_port);
        inet_aton(g_state.server_ip, &server_addr.sin_addr);

        if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            close(sock);
            sock = -1;
            svcSleepThread(RECONNECT_DELAY_MS * 1000000ULL);
            continue;
        }

        // Connected
        LightLock_Lock(&g_state.state_lock);
        g_state.connected = true;
        CameraMode mode = g_state.camera_mode;
        LightLock_Unlock(&g_state.state_lock);

        // Start camera
        if (R_FAILED(camera_start(mode))) {
            close(sock);
            sock = -1;
            continue;
        }

        // Streaming loop
        last_time = svcGetSystemTick();
        frame_count = 0;

        while (!g_state.should_exit) {
            // Capture frame
            Result ret = camera_capture_frame(mode, jpeg_left,
                                              (mode == CAM_MODE_OUTER_STEREO) ? jpeg_right : NULL);

            if (R_FAILED(ret)) {
                break;
            }

            // Send frame
            if (mode == CAM_MODE_OUTER_STEREO) {
                ret = send_frame_stereo(sock, jpeg_left, jpeg_right,
                                       CAM_WIDTH, CAM_HEIGHT, CAM_WIDTH, CAM_HEIGHT);
            } else {
                ret = send_frame_mono(sock, jpeg_left);
            }

            if (R_FAILED(ret)) {
                break; // Connection lost
            }

            // Update stats
            LightLock_Lock(&g_state.state_lock);
            g_state.frames_sent++;
            g_state.bytes_sent += jpeg_left->size;
            if (mode == CAM_MODE_OUTER_STEREO) {
                g_state.bytes_sent += jpeg_right->size;
            }

            frame_count++;
            u64 current_time = svcGetSystemTick();
            u64 elapsed_ms = (current_time - last_time) * 1000 / CPU_TICKS_PER_MSEC;
            if (elapsed_ms >= 1000) {
                g_state.fps = (float)frame_count * 1000.0f / elapsed_ms;
                frame_count = 0;
                last_time = current_time;
            }
            LightLock_Unlock(&g_state.state_lock);

            // Frame rate limiting (target ~15 FPS)
            svcSleepThread(33 * 1000000ULL); // ~30ms
        }

        // Cleanup connection
        camera_stop();
        close(sock);
        sock = -1;

        LightLock_Lock(&g_state.state_lock);
        g_state.connected = false;
        LightLock_Unlock(&g_state.state_lock);

        if (g_state.should_exit) break;

        // Wait before reconnecting
        svcSleepThread(RECONNECT_DELAY_MS * 1000000ULL);
    }

thread_cleanup:
    if (sock >= 0) {
        close(sock);
    }
    if (jpeg_left) {
        jpeg_buffer_free(jpeg_left);
    }
    if (jpeg_right) {
        jpeg_buffer_free(jpeg_right);
    }
}

// Configuration file loading
static void load_config(void) {
    FILE* f = fopen(CONFIG_PATH, "r");
    if (!f) {
        return; // Use defaults if file doesn't exist
    }

    char line[128];
    while (fgets(line, sizeof(line), f)) {
        // Remove newline
        line[strcspn(line, "\r\n")] = 0;

        // Parse key=value
        char* equals = strchr(line, '=');
        if (!equals) continue;

        *equals = '\0';
        char* key = line;
        char* value = equals + 1;

        if (strcmp(key, "ip") == 0) {
            strncpy(g_state.server_ip, value, sizeof(g_state.server_ip) - 1);
            g_state.server_ip[sizeof(g_state.server_ip) - 1] = '\0';
        } else if (strcmp(key, "port") == 0) {
            int port = atoi(value);
            if (port > 0 && port < 65536) {
                g_state.server_port = port;
            }
        }
    }

    fclose(f);
}

// Configuration file saving
static void save_config(void) {
    // Create directory if it doesn't exist
    mkdir("/3ds", 0777);
    mkdir("/3ds/3ds-webcam-bridge", 0777);

    FILE* f = fopen(CONFIG_PATH, "w");
    if (!f) {
        return;
    }

    fprintf(f, "ip=%s\n", g_state.server_ip);
    fprintf(f, "port=%d\n", g_state.server_port);

    fclose(f);
}

// Input IP address using software keyboard
static bool input_ip_address(void) {
    SwkbdState swkbd;
    char mybuf[32];
    SwkbdButton button = SWKBD_BUTTON_NONE;

    swkbdInit(&swkbd, SWKBD_TYPE_NORMAL, 2, -1);
    swkbdSetHintText(&swkbd, "Enter IP address");
    swkbdSetInitialText(&swkbd, g_state.server_ip);
    swkbdSetFeatures(&swkbd, SWKBD_MULTILINE);

    button = swkbdInputText(&swkbd, mybuf, sizeof(mybuf));

    if (button == SWKBD_BUTTON_CONFIRM) {
        // Basic validation
        if (strlen(mybuf) > 0) {
            strncpy(g_state.server_ip, mybuf, sizeof(g_state.server_ip) - 1);
            g_state.server_ip[sizeof(g_state.server_ip) - 1] = '\0';
            return true;
        }
    }

    return false;
}

// Input port using software keyboard
static bool input_port(void) {
    SwkbdState swkbd;
    char mybuf[16];
    char portstr[16];
    SwkbdButton button = SWKBD_BUTTON_NONE;

    snprintf(portstr, sizeof(portstr), "%d", g_state.server_port);

    swkbdInit(&swkbd, SWKBD_TYPE_NUMPAD, 2, -1);
    swkbdSetHintText(&swkbd, "Enter port (1-65535)");
    swkbdSetInitialText(&swkbd, portstr);
    swkbdSetFeatures(&swkbd, SWKBD_FIXED_WIDTH);

    button = swkbdInputText(&swkbd, mybuf, sizeof(mybuf));

    if (button == SWKBD_BUTTON_CONFIRM) {
        int port = atoi(mybuf);
        if (port > 0 && port < 65536) {
            g_state.server_port = port;
            return true;
        }
    }

    return false;
}
