#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// Maximum bytes buffered from a single browser write.
#define BT_RX_BUF_SIZE  512

// Initialize BLE, create the Nordic UART Service, and start advertising.
// Call once from setup().  device_name is what appears in the browser's
// device-picker dialog.
void bluetooth_init(const char *device_name);

// Returns true while a browser is connected.
bool bluetooth_connected(void);

// Send bytes to the connected browser via BLE notification.
// Silently drops data when no browser is connected.
void bluetooth_send(const uint8_t *data, size_t len);

// Copy the most-recently-received bytes into buf (up to max_len).
// Returns the number of bytes copied, or 0 if nothing has arrived since the
// last call.  Not thread-safe — call from the main loop only.
size_t bluetooth_recv(uint8_t *buf, size_t max_len);
