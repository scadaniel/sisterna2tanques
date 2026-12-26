#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "protocol.h"

#define TAG "TANQUE_TX"

#define PIN_BOYA_ARRIBA  GPIO_NUM_4
#define PIN_LED_TX       GPIO_NUM_3

static const uint8_t BROADCAST_MAC[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

static void gpio_init_tx(void) {
    gpio_config_t in_conf = {
        .pin_bit_mask = (1ULL << PIN_BOYA_ARRIBA),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&in_conf));

    gpio_config_t out_conf = {
        .pin_bit_mask = (1ULL << PIN_LED_TX),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&out_conf));
    gpio_set_level(PIN_LED_TX, 0);
}

static void wifi_espnow_init_tx(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE));

    ESP_ERROR_CHECK(esp_now_init());

    esp_now_peer_info_t peer = {0};
    memcpy(peer.peer_addr, BROADCAST_MAC, 6);
    peer.channel = ESPNOW_CHANNEL;
    peer.encrypt = false;
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));
}

static void task_espnow_tx(void *pv) {
    uint32_t seq = 0;
    tank_packet_t pkt;

    while (1) {
        // Antirrebote simple (3 muestras separadas 50 ms)
        int acc = 0;
        for (int i = 0; i < 3; i++) {
            acc += gpio_get_level(PIN_BOYA_ARRIBA);
            vTaskDelay(pdMS_TO_TICKS(50));
        }
        // Con pull-up: cerrado a GND (0) = MAX. Invertir si usás el otro contacto del inversor.
        int level = (acc <= 1) ? 0 : 1;
        pkt.nivel_arriba = (level == 0) ? NIVEL_MAX : NIVEL_MIN;
        pkt.seq = seq++;

        gpio_set_level(PIN_LED_TX, 1);
        esp_err_t err = esp_now_send(BROADCAST_MAC, (uint8_t *)&pkt, sizeof(pkt));
        ESP_LOGI(TAG, "TX seq=%lu nivel=%s err=%s",
                 (unsigned long)pkt.seq,
                 pkt.nivel_arriba == NIVEL_MAX ? "MAX" : "MIN",
                 esp_err_to_name(err));

        vTaskDelay(pdMS_TO_TICKS(80));
        gpio_set_level(PIN_LED_TX, 0);

        vTaskDelay(pdMS_TO_TICKS(TX_INTERVAL_MS - 230));
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    gpio_init_tx();
    wifi_espnow_init_tx();

    xTaskCreate(task_espnow_tx, "task_espnow_tx", 4096, NULL, 5, NULL);
}