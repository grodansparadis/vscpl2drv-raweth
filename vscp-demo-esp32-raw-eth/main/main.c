#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "demo_frame.h"

static const char *TAG = "vscp-raweth";
static esp_eth_handle_t ethernet;
static EventGroupHandle_t link_events;
static uint8_t mac_address[6];

enum { LINK_UP = BIT0 };

static void ethernet_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    if (id == ETHERNET_EVENT_CONNECTED) {
        xEventGroupSetBits(link_events, LINK_UP);
        ESP_LOGI(TAG, "Ethernet link up");
    } else if (id == ETHERNET_EVENT_DISCONNECTED || id == ETHERNET_EVENT_STOP) {
        xEventGroupClearBits(link_events, LINK_UP);
        ESP_LOGW(TAG, "Ethernet link down");
    }
}

static esp_err_t receive_frame(esp_eth_handle_t handle, uint8_t *buffer,
                               uint32_t length, void *priv)
{
    (void)handle;
    (void)priv;
    bool on;
    if (length >= 12 && memcmp(buffer + 6, mac_address, 6) != 0 &&
        demo_led_command(buffer, length, CONFIG_DEMO_ZONE, CONFIG_DEMO_SUBZONE, &on)) {
        esp_err_t err = gpio_set_level(CONFIG_DEMO_LED_GPIO, on ? CONFIG_DEMO_LED_ON_LEVEL : !CONFIG_DEMO_LED_ON_LEVEL);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "LED update failed: %s", esp_err_to_name(err));
        } else {
            ESP_LOGI(TAG, "LED %s", on ? "on" : "off");
        }
    }
    free(buffer);
    return ESP_OK;
}

static void send_button(void)
{
    if (!(xEventGroupGetBits(link_events) & LINK_UP)) {
        ESP_LOGW(TAG, "Button event not sent: Ethernet link is down");
        return;
    }
    uint8_t frame[DEMO_FRAME_SIZE];
    demo_button_frame(frame, mac_address, (uint32_t)esp_timer_get_time(),
                      CONFIG_DEMO_ZONE, CONFIG_DEMO_SUBZONE);
    esp_err_t err = esp_eth_transmit(ethernet, frame, sizeof(frame));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Button event send failed: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "Button event sent");
    }
}

void app_main(void)
{
    gpio_config_t led = {
        .pin_bit_mask = 1ULL << CONFIG_DEMO_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config_t button = {
        .pin_bit_mask = 1ULL << CONFIG_DEMO_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&led));
    ESP_ERROR_CHECK(gpio_set_level(CONFIG_DEMO_LED_GPIO, !CONFIG_DEMO_LED_ON_LEVEL));
    ESP_ERROR_CHECK(gpio_config(&button));

    link_events = xEventGroupCreate();
    if (!link_events) {
        ESP_LOGE(TAG, "Could not create Ethernet link event group");
        abort();
    }
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, ethernet_event, NULL));

#if CONFIG_DEMO_OSC_ENABLE_GPIO >= 0
    /* Enable the external 50 MHz RMII clock (e.g. WT32-ETH01 GPIO16) and
     * let it stabilize before the EMAC is initialized. */
    gpio_config_t osc_enable = {
        .pin_bit_mask = 1ULL << CONFIG_DEMO_OSC_ENABLE_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&osc_enable));
    ESP_ERROR_CHECK(gpio_set_level(CONFIG_DEMO_OSC_ENABLE_GPIO, 0));
    vTaskDelay(pdMS_TO_TICKS(50));
    ESP_ERROR_CHECK(gpio_set_level(CONFIG_DEMO_OSC_ENABLE_GPIO, 1));
    vTaskDelay(pdMS_TO_TICKS(300));
#endif

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_esp32_emac_config_t emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac_config.smi_gpio.mdc_num = 23;
    emac_config.smi_gpio.mdio_num = 18;
    emac_config.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    emac_config.clock_config.rmii.clock_gpio = 0;
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = CONFIG_DEMO_PHY_ADDR;
    phy_config.reset_gpio_num = CONFIG_DEMO_PHY_RESET_GPIO;

    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac_config, &mac_config);
    esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phy_config);
    if (!mac || !phy) {
        ESP_LOGE(TAG, "Could not create Ethernet MAC or LAN8720A PHY");
        abort();
    }
    esp_eth_config_t config = ETH_DEFAULT_CONFIG(mac, phy);
    ESP_ERROR_CHECK(esp_eth_driver_install(&config, &ethernet));
    ESP_ERROR_CHECK(esp_read_mac(mac_address, ESP_MAC_ETH));
    ESP_ERROR_CHECK(esp_eth_ioctl(ethernet, ETH_CMD_S_MAC_ADDR, mac_address));
    ESP_ERROR_CHECK(esp_eth_update_input_path(ethernet, receive_frame, NULL));
#if CONFIG_DEMO_LIMIT_10M
    /* Advertise only 10BASE-T (ANAR, register 4) so auto-negotiation
     * settles on a link that tolerates marginal RMII wiring. */
    uint32_t anar = 0x0061;
    esp_eth_phy_reg_rw_data_t anar_reg = { .reg_addr = 4, .reg_value_p = &anar };
    ESP_ERROR_CHECK(esp_eth_ioctl(ethernet, ETH_CMD_WRITE_PHY_REG, &anar_reg));
#endif
    ESP_ERROR_CHECK(esp_eth_start(ethernet));
    ESP_LOGI(TAG, "MAC " MACSTR ", zone %d, subzone %d",
             MAC2STR(mac_address), CONFIG_DEMO_ZONE, CONFIG_DEMO_SUBZONE);

    bool stable_pressed = false;
    bool last_pressed = false;
    unsigned stable_samples = 0;
    for (;;) {
        bool pressed = gpio_get_level(CONFIG_DEMO_BUTTON_GPIO) == 0;
        if (pressed != last_pressed) {
            last_pressed = pressed;
            stable_samples = 0;
        } else if (stable_samples < 3) {
            ++stable_samples;
        }
        if (stable_samples == 3 && pressed != stable_pressed) {
            stable_pressed = pressed;
            if (pressed) {
                send_button();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
