#include "drivers/force_sensor/force_sensor.h"
#include "drivers/force_sensor/force_sensor.c"
#include "drivers/feetech/feetech_responder.h"
#include "drivers/feetech/feetech_responder.c"

#define SENSOR_HIGH_FORCE  A3   // GPIO4 – high-force channel (large R_ref)
#define SENSOR_LOW_FORCE   A2   // GPIO3 – low-force channel  (small R_ref)
#define FEETECH_DATA_PIN   D2   // GPIO5 – servo bus DATA wire (connect here)

void setup() {
  Serial.begin(115200);
  force_sensor_init(SENSOR_HIGH_FORCE, SENSOR_LOW_FORCE);
  feetech_responder_init(FEETECH_DATA_PIN);
}

void loop() {
  static uint32_t last_read_ms = 0;
  uint32_t now = millis();
  if (now - last_read_ms >= 50) {   // ~20 Hz
    last_read_ms = now;
    float force_n = force_sensor_read();
    feetech_responder_update(force_n);
    Serial.printf("%.3f\n", force_n);
  }
  feetech_responder_poll();
}
