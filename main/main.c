#include <stdio.h>
#include <string.h>
#include "esp_camera.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "img_converters.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "esp_http_client.h"
#include "esp_event.h"
#include "esp_crt_bundle.h"   
void camera_stop(void);
void camera_start(void);
esp_err_t send_image(camera_fb_t *fb);
#define TAG "MOTION"
#define WIFI_SSID     "Acme system"
#define WIFI_PASS     "Acme@wwifi"
#define CAMERA_ID "001"
#define UPLOAD_URL    "https://briefly-occasional-worker-treating.trycloudflare.com/upload"
// ================= SYSTEM PARAMETERS =================
#define WARMUP_FRAMES          30
#define BACKGROUND_UPDATE_RATE 20
#define MOTION_COOLDOWN_MS     2000


static int warmup_count = 0;
static uint32_t last_motion_time = 0;
static uint8_t *background_frame = NULL;
static uint8_t *gray_frame = NULL;
static uint8_t *rgb_frame = NULL;
volatile bool uploading = false;
static bool motion_active = false;
static int stable_frames = 0;

#define STABLE_THRESHOLD 15
// ================= CAMERA PINS (AI THINKER) =================
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ================= MOTION PARAMETERS =================
#define PIXEL_DIFF_THRESHOLD   25
#define MOTION_PERCENTAGE      8
#define FRAME_WIDTH            160
#define FRAME_HEIGHT           120
#define FRAME_STEP             8

// ======================================================
// CAMERA INITIALIZATION
// ======================================================
// ================= CAMERA CONTROL =================
static esp_err_t camera_init(void)
{
    camera_config_t config = {
        .pin_pwdn = PWDN_GPIO_NUM,
        .pin_reset = RESET_GPIO_NUM,
        .pin_xclk = XCLK_GPIO_NUM,
        .pin_sscb_sda = SIOD_GPIO_NUM,
        .pin_sscb_scl = SIOC_GPIO_NUM,

        .pin_d7 = Y9_GPIO_NUM,
        .pin_d6 = Y8_GPIO_NUM,
        .pin_d5 = Y7_GPIO_NUM,
        .pin_d4 = Y6_GPIO_NUM,
        .pin_d3 = Y5_GPIO_NUM,
        .pin_d2 = Y4_GPIO_NUM,
        .pin_d1 = Y3_GPIO_NUM,
        .pin_d0 = Y2_GPIO_NUM,

        .pin_vsync = VSYNC_GPIO_NUM,
        .pin_href = HREF_GPIO_NUM,
        .pin_pclk = PCLK_GPIO_NUM,

        .xclk_freq_hz = 10000000,
        .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0,

        .pixel_format = PIXFORMAT_JPEG,
        .frame_size = FRAMESIZE_QQVGA,
        .jpeg_quality = 12,
        .fb_count = 2,
        .grab_mode = CAMERA_GRAB_LATEST,
    };

    return esp_camera_init(&config);
}

void camera_stop(void)
{
    ESP_LOGI(TAG, "Stopping camera");
    esp_camera_deinit();
}

void camera_start(void)
{
    ESP_LOGI(TAG, "Starting camera");
    camera_init();
}

// ======================================================
// MOTION DETECTION USING BACKGROUND MODEL
// ======================================================

bool detect_motion(uint8_t *current)
{
    int changed_pixels = 0;
    int checked_pixels = 0;
    int total_pixels = FRAME_WIDTH * FRAME_HEIGHT;

    for(int i = 0; i < total_pixels; i += FRAME_STEP)
    {
        int diff = abs(current[i] - background_frame[i]);

        if(diff > PIXEL_DIFF_THRESHOLD)
            changed_pixels++;

        checked_pixels++;

    
        
    }

    int percent = (changed_pixels * 100) / checked_pixels;

    return (percent > MOTION_PERCENTAGE);
}

// ======================================================
// MOTION TASK
// ======================================================

void motion_task(void *arg)
{
    while(1)
    {
        if(uploading)
{
    // keep camera alive while uploading
    camera_fb_t *fb = esp_camera_fb_get();
    if(fb) esp_camera_fb_return(fb);

    vTaskDelay(pdMS_TO_TICKS(30));
    continue;
}
        camera_fb_t *fb = esp_camera_fb_get();
        if(!fb)
            continue;

        // Warmup frames
        if(warmup_count < WARMUP_FRAMES)
        {
            warmup_count++;
            esp_camera_fb_return(fb);
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if(gray_frame == NULL)
{
    gray_frame = heap_caps_malloc(
        FRAME_WIDTH * FRAME_HEIGHT,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    if(!gray_frame)
    {
        ESP_LOGE(TAG,"Gray alloc failed");
        esp_camera_fb_return(fb);
        continue;
    }
}
       if(rgb_frame == NULL)
{
    rgb_frame = heap_caps_malloc(
        FRAME_WIDTH * FRAME_HEIGHT * 3,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    if(!rgb_frame)
    {
        ESP_LOGE(TAG,"RGB alloc failed");
        esp_camera_fb_return(fb);
        continue;
    }
}
        // Create background frame
        

// ===== Convert JPEG → GRAYSCALE =====
// ===== Convert JPEG → RGB888 =====
bool converted = fmt2rgb888(
        fb->buf,
        fb->len,
        fb->format,
        rgb_frame);

if(!converted)
{
    ESP_LOGE(TAG, "RGB conversion failed");
    esp_camera_fb_return(fb);
    continue;
}

// ===== RGB888 → GRAYSCALE =====
for(int i = 0, j = 0;
    i < FRAME_WIDTH * FRAME_HEIGHT * 3;
    i += 3, j++)
{
    uint8_t r = rgb_frame[i];
    uint8_t g = rgb_frame[i+1];
    uint8_t b = rgb_frame[i+2];

    gray_frame[j] = (r*30 + g*59 + b*11) / 100;
}

// Initialize background once
// Initialize background once
if(background_frame == NULL)
{
    background_frame = heap_caps_malloc(
        FRAME_WIDTH * FRAME_HEIGHT,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    // ✅ NEW SAFETY CHECK (Improvement 1)
    if(!background_frame)
    {
        ESP_LOGE(TAG, "Background alloc failed");
        esp_camera_fb_return(fb);
        continue;
    }

    memcpy(background_frame,
           gray_frame,
           FRAME_WIDTH * FRAME_HEIGHT);

    esp_camera_fb_return(fb);
    continue;
}
        // Detect motion
       // ===== NEW EDGE-TRIGGERED MOTION SYSTEM =====

   bool motion_now = detect_motion(gray_frame);

if(motion_now)
{
    stable_frames = 0;

    if(!motion_active)
    {
        motion_active = true;

        ESP_LOGI(TAG, "🚨 MOTION STARTED");

        uploading = true;
 camera_fb_t *jpg_fb = NULL;
        esp_camera_fb_return(fb);
        jpg_fb = esp_camera_fb_get();
if(jpg_fb && jpg_fb->format == PIXFORMAT_JPEG)
        {
            ESP_LOGI(TAG, "Uploading image...");
            send_image(jpg_fb);
        }
   if(jpg_fb)
            esp_camera_fb_return(jpg_fb);

        

       
        uploading = false;
    }
}
else
{
    stable_frames++;

    if(stable_frames > STABLE_THRESHOLD)
    {
        motion_active = false;

        for(int i = 0; i < FRAME_WIDTH*FRAME_HEIGHT; i += FRAME_STEP)
        {
            background_frame[i] =
                (background_frame[i]*(BACKGROUND_UPDATE_RATE-1)
                + gray_frame[i]) / BACKGROUND_UPDATE_RATE;
        }
    }
}

        // Slowly update background ONLY when stable
                // Slowly update background
        for(int i = 0; i < FRAME_WIDTH*FRAME_HEIGHT; i += FRAME_STEP)
        {
            background_frame[i] =
                (background_frame[i]*(BACKGROUND_UPDATE_RATE-1)
                + gray_frame[i]) / BACKGROUND_UPDATE_RATE;
        }

        esp_camera_fb_return(fb);

        vTaskDelay(pdMS_TO_TICKS(150));
    }
}
void wifi_init()
{
    nvs_flash_init();
    esp_netif_init();
    esp_event_loop_create_default();

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    wifi_config_t wifi_config = {};
    strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char*)wifi_config.sta.password, WIFI_PASS);

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();

    esp_wifi_connect();
    esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_LOGI(TAG, "Connecting to WiFi...");
}
esp_err_t send_image(camera_fb_t *fb)
{
   esp_http_client_config_t config = {
    .url = UPLOAD_URL,
    .method = HTTP_METHOD_POST,
    .transport_type = HTTP_TRANSPORT_OVER_SSL,
    .crt_bundle_attach = esp_crt_bundle_attach,

    // ✅ REQUIRED FOR CLOUD FLARE HTTPS
    .skip_cert_common_name_check = true,
};
    esp_http_client_handle_t client =
        esp_http_client_init(&config);

    esp_http_client_set_header(client,
        "Content-Type",
        "image/jpeg");
    // Attach Camera ID
    esp_http_client_set_header(client,
        "Camera-ID",
        CAMERA_ID);
    esp_http_client_set_post_field(client,
        (const char *)fb->buf,
        fb->len);

    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK)
        ESP_LOGI(TAG, "Image uploaded successfully");
    else
        ESP_LOGE(TAG, "Upload failed");

    esp_http_client_cleanup(client);
    return err;
}
// ======================================================
// MAIN APPLICATION
// ======================================================

    // warmup again
void app_main(void)
{
    ESP_LOGI(TAG, "Initializing Camera...");
    wifi_init();
 
{
    vTaskDelay(pdMS_TO_TICKS(500));
}
    if(camera_init() != ESP_OK)
    {
        ESP_LOGE(TAG, "Camera Init Failed");
        return;
    }

    ESP_LOGI(TAG, "Camera Ready");
    // ===== CAMERA WARMUP (VERY IMPORTANT) =====
ESP_LOGI(TAG, "Warming up camera...");

for(int i = 0; i < 10; i++)
{
    camera_fb_t *fb = esp_camera_fb_get();
    if(fb)
        esp_camera_fb_return(fb);

    vTaskDelay(pdMS_TO_TICKS(30));
}

ESP_LOGI(TAG, "Camera warmup done");
    // Disable auto adjustments (reduce false motion)
    sensor_t *s = esp_camera_sensor_get();
    s->set_gain_ctrl(s, 0);
    s->set_exposure_ctrl(s, 0);
    s->set_whitebal(s, 0);

    xTaskCreate(motion_task,
                "motion_task",
                8192,
                NULL,
                5,
                NULL);
}