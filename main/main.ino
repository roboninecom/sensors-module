#include "drivers/force_sensor/force_sensor.h"
#include "drivers/force_sensor/force_sensor.c"

#define SENSOR_LOW_FORCE   A2   // GPIO3 – high-force channel (small R_ref)
#define SENSOR_HIGH_FORCE  A3   // GPIO4 – low-force channel  (large R_ref)

void setup() {
  Serial.begin(115200);
  force_sensor_init(SENSOR_HIGH_FORCE, SENSOR_LOW_FORCE);
}

void loop() {
  float force_n = force_sensor_read();
  Serial.printf("%.3f\n", force_n);
  delay(500);
}
