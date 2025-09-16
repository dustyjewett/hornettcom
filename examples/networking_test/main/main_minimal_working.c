/**
 * Minimal main.c for debugging boot loop
 */

#include <string.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_efuse.h"
#include "esp_mac.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "led_strip.h"

static const char* TAG = "MINIMAL_TEST";

// LED configuration
#define LED_PIN 21
#define HAS_RGB_LED 1

// RGB color structure
typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} rgb_color_t;

// Predefined colors (adjusted for GRB LED - swap red and green values)
static const rgb_color_t COLOR_RED = {0, 255, 0};    // GRB: Green=255 shows as Red
static const rgb_color_t COLOR_GREEN = {255, 0, 0};  // GRB: Red=255 shows as Green
static const rgb_color_t COLOR_BLUE = {0, 0, 255};   // Blue stays the same
static const rgb_color_t COLOR_OFF = {0, 0, 0};

#if HAS_RGB_LED
static led_strip_handle_t led_strip = NULL;
#endif

// RGB LED control functions
static void set_led_color(const rgb_color_t* color)
{
#if HAS_RGB_LED
    if (led_strip) {
        ESP_LOGI(TAG, "🔧 Setting LED: R=%d G=%d B=%d", color->red, color->green, color->blue);
        ESP_ERROR_CHECK(led_strip_set_pixel(led_strip, 0, color->red, color->green, color->blue));
        ESP_ERROR_CHECK(led_strip_refresh(led_strip));
    } else {
        ESP_LOGE(TAG, "❌ LED strip not initialized!");
    }
#endif
}

static void led_off(void)
{
    set_led_color(&COLOR_OFF);
}

// Status LED blink with actual colors
static void blink_color(const rgb_color_t* color, int duration_ms)
{
    set_led_color(color);
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    led_off();
}

// Initialize RGB LED strip
static void init_rgb_led(void)
{
#if HAS_RGB_LED
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_PIN,
        .max_leds = 1, // Only one LED on ESP32-S3-Zero
    };

    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    led_off(); // Start with LED off
    ESP_LOGI(TAG, "🌈 WS2812B RGB LED initialized on GPIO%d", LED_PIN);

    // Test LED colors explicitly
    ESP_LOGI(TAG, "Testing RED");
    set_led_color(&COLOR_RED);
    vTaskDelay(pdMS_TO_TICKS(1000));

    ESP_LOGI(TAG, "Testing GREEN");
    set_led_color(&COLOR_GREEN);
    vTaskDelay(pdMS_TO_TICKS(1000));

    ESP_LOGI(TAG, "Testing BLUE");
    set_led_color(&COLOR_BLUE);
    vTaskDelay(pdMS_TO_TICKS(1000));

    led_off();
#endif
}

// MAC address detection function
static bool is_designated_root_device(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    // Designate cu.usbmodem2101 (MAC: 50:78:7d:18:eb:20) as the fixed root
    // We'll use a simple rule: devices with MAC ending in :eb:20 are root
    if (mac[4] == 0xeb && mac[5] == 0x20) {
        ESP_LOGI(TAG, "👑 Device MAC %02x:%02x:%02x:%02x:%02x:%02x designated as ROOT",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        return true;
    }

    ESP_LOGI(TAG, "🗳️ Device MAC %02x:%02x:%02x:%02x:%02x:%02x configured as CHILD",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return false;
}

void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Minimal Test - Starting");

    // Initialize NVS - absolutely required
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "✅ NVS initialized");

    // Initialize RGB LED
    init_rgb_led();
    ESP_LOGI(TAG, "✅ LED initialized");

    // Simple startup sequence - just 3 colors
    ESP_LOGI(TAG, "🌈 Starting LED test sequence");
    const rgb_color_t startup_colors[] = {COLOR_RED, COLOR_GREEN, COLOR_BLUE};
    for (int i = 0; i < 3; i++) {
        blink_color(&startup_colors[i], 200);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    // Add WiFi initialization
    ESP_LOGI(TAG, "🔧 Initializing WiFi...");

    // Initialize ESP netif (required for mesh)
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_LOGI(TAG, "✅ ESP netif initialized");

    // Initialize event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_LOGI(TAG, "✅ Event loop initialized");

    // Initialize WiFi
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "✅ WiFi initialized and started");

    // Add mesh initialization
    ESP_LOGI(TAG, "🔧 Initializing mesh...");
    ESP_ERROR_CHECK(esp_mesh_init());
    ESP_ERROR_CHECK(esp_mesh_set_max_layer(6));
    ESP_ERROR_CHECK(esp_mesh_set_vote_percentage(1));

    // Configure mesh network ID (required before start)
    mesh_cfg_t cfg = MESH_INIT_CONFIG_DEFAULT();

    // Set mesh network ID (HORNET in hex)
    cfg.mesh_id.addr[0] = 0x48; // 'H'
    cfg.mesh_id.addr[1] = 0x4F; // 'O'
    cfg.mesh_id.addr[2] = 0x52; // 'R'
    cfg.mesh_id.addr[3] = 0x4E; // 'N'
    cfg.mesh_id.addr[4] = 0x45; // 'E'
    cfg.mesh_id.addr[5] = 0x54; // 'T'

    // Configure channel and settings
    cfg.channel = 1;  // Use channel 1 instead of 0
    cfg.allow_channel_switch = true;

    // Configure dummy router settings (required even for standalone mesh)
    memcpy(cfg.router.ssid, "HORNETT_ROUTER", 14);
    cfg.router.ssid_len = 14;
    memcpy(cfg.router.password, "hornett123", 10);
    // Note: router doesn't have password_len field, password is null-terminated

    cfg.mesh_ap.max_connection = 6;
    memset(cfg.mesh_ap.password, 0, sizeof(cfg.mesh_ap.password));  // No password for mesh AP

    ESP_ERROR_CHECK(esp_mesh_set_config(&cfg));
    ESP_LOGI(TAG, "✅ Mesh configuration set");

    ESP_LOGI(TAG, "✅ Mesh initialized");

    // Test MAC address detection
    ESP_LOGI(TAG, "🔧 Testing MAC address detection...");
    bool is_root = is_designated_root_device();
    ESP_LOGI(TAG, "✅ MAC detection complete - device role: %s", is_root ? "ROOT" : "CHILD");

    // Configure device role based on MAC address
    ESP_LOGI(TAG, "🔧 Configuring mesh device role...");
    if (is_root) {
        ESP_LOGI(TAG, "👑 Configuring as FIXED ROOT - this device will always be mesh leader");
        ESP_ERROR_CHECK(esp_mesh_set_type(MESH_ROOT)); // Set as permanent root node
        ESP_ERROR_CHECK(esp_mesh_fix_root(true)); // Prevent root switching
        ESP_ERROR_CHECK(esp_mesh_set_self_organized(false, false)); // Disable self-organization for fixed root
    } else {
        ESP_LOGI(TAG, "🗳️  Configuring for AUTOMATIC ROOT ELECTION - will join existing mesh");
        ESP_ERROR_CHECK(esp_mesh_fix_root(false));
        ESP_ERROR_CHECK(esp_mesh_set_self_organized(true, false)); // Enable self-organization for child nodes
    }
    ESP_LOGI(TAG, "✅ Mesh device role configured");

    // Start mesh network
    ESP_LOGI(TAG, "🔧 Starting mesh network...");
    ESP_ERROR_CHECK(esp_mesh_start());
    ESP_LOGI(TAG, "✅ Mesh network started");

    ESP_LOGI(TAG, "✅ Startup complete - entering main loop");

    // Simple main loop - blink green every 2 seconds
    while (1) {
        ESP_LOGI(TAG, "💚 Attempting GREEN blink: R=%d G=%d B=%d", COLOR_GREEN.red, COLOR_GREEN.green, COLOR_GREEN.blue);
        blink_color(&COLOR_GREEN, 500);
        ESP_LOGI(TAG, "💚 Main loop heartbeat completed");
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}