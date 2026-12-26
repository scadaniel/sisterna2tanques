#pragma once
#include <stdint.h>

#define ESPNOW_CHANNEL   1
#define TX_INTERVAL_MS   2000
#define LINK_TIMEOUT_MS  30000

typedef enum {
    NIVEL_MIN = 0,
    NIVEL_MAX = 1
} nivel_t;

typedef struct __attribute__((packed)) {
    uint8_t  nivel_arriba; // NIVEL_MIN (0) o NIVEL_MAX (1)
    uint32_t seq;          // Contador incremental
} tank_packet_t;