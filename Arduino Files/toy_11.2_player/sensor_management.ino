/**
 * @brief Initialise and configure an MPU6050 IMU sensor.
 *
 * Attempts to start the sensor and applies fixed range and filter settings.
 * If initialisation fails, a diagnostic message is printed to Serial.
 * On success the sensor is configured with:
 *   - Accelerometer range: ±2 g
 *   - Gyroscope range:     ±1000 °/s
 *   - DLPF bandwidth:      21 Hz
 *
 * @param sensor    MPU6050 driver instance to initialise.
 * @param Udp       WiFiUDP socket (reserved for future OSC error dispatch).
 * @param ipaddress Destination IP (reserved for future OSC error dispatch).
 * @param localPort Destination port (reserved for future OSC error dispatch).
 * @return The configured sensor instance.
 *
 * @warning The function configures the global @p mpu instance rather than
 *          @p sensor for the range/filter calls. These should be unified
 *          once the OSC error path is reinstated.
 */
Adafruit_MPU6050 mpu6050_setup(Adafruit_MPU6050 sensor, WiFiUDP Udp, IPAddress ipaddress, int localPort) {
  if (!sensor.begin()) {
    Serial.println("booted mpu6050");
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_1000_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  return sensor;
}

/**
 * @brief Initialise an APDS9960 sensor and enable colour sensing mode.
 *
 * Prints initialisation status to Serial. Colour sensing is enabled with
 * default gain and integration time settings.
 *
 * @param apds      APDS9960 driver instance to initialise.
 * @param Udp       WiFiUDP socket (reserved for future OSC error dispatch).
 * @param ipaddress Destination IP (reserved for future OSC error dispatch).
 * @param localPort Destination port (reserved for future OSC error dispatch).
 *
 * @note @p apds is passed by value, so the enabled state is not visible to
 *       the caller. Consider passing by reference.
 */
void apds_setup(Adafruit_APDS9960 apds, WiFiUDP Udp, IPAddress ipaddress, int localPort) {
  if (!apds.begin()) {
    Serial.println("failed to initialize device! Please check your wiring.");
  } else {
    Serial.println("Device initialized!");
  }
  apds.enableColor(true);
}

/**
 * @brief Block until RGBC colour data is ready, then read and print it.
 *
 * Polls colorDataReady() in a 5 ms delay loop before reading. Results are
 * printed to Serial but not returned; the output parameters are populated
 * locally only.
 *
 * @param apds APDS9960 driver instance to read from.
 * @param r    Output: red channel value.
 * @param g    Output: green channel value.
 * @param b    Output: blue channel value.
 * @param c    Output: clear (unfiltered) channel value.
 *
 * @warning @p apds and the output parameters are passed by value, so
 *          neither the caller's driver state nor its RGBC variables are
 *          updated. Pass all five arguments by reference for this function
 *          to be useful outside of Serial debug output.
 */
void get_color_data(Adafruit_APDS9960 apds, uint16_t r, uint16_t g, uint16_t b, uint16_t c) {
  while (!apds.colorDataReady()) {
    delay(5);
  }
  apds.getColorData(&r, &g, &b, &c);
  Serial.print("red: ");   Serial.print(r);
  Serial.print(" green: "); Serial.print(g);
  Serial.print(" blue: ");  Serial.print(b);
  Serial.print(" clear: "); Serial.println(c);
  Serial.println();
}

/**
 * @brief Select a channel on the TCA9548A I2C multiplexer.
 *
 * Writes the channel select bitmask to the multiplexer over I2C, routing
 * subsequent I2C traffic on @p DEV_I2C to the chosen downstream bus.
 *
 * @param i Channel index (0–7). Values greater than 7 are silently ignored.
 *
 * @note Only one channel is active at a time. Call tcaselect() again before
 *       addressing a sensor on a different channel.
 */
void tcaselect(uint8_t i) {
  if (i > 7) return;
  DEV_I2C.beginTransmission(TCAADDR);
  DEV_I2C.write(1 << i);
  DEV_I2C.endTransmission();
}

/**
 * @brief Compute and store gyroscope zero-rate offsets via static averaging.
 *
 * Collects 1000 gyroscope samples at 10 ms intervals (~10 seconds total)
 * with the sensor stationary, then stores the per-axis means in the global
 * offset variables @p gXOffset, @p gYOffset, @p gZOffset. These are
 * subtracted from raw readings each loop to remove bias drift.
 *
 * @note The sensor must remain completely still for the duration of this
 *       call. Any movement will corrupt the offset estimates.
 * @note Blocks for approximately 10 seconds. Call during setup() only.
 */
void calibrateGyro() {
  float sumX = 0, sumY = 0, sumZ = 0;
  const int numPoints = 1000;

  for (int i = 0; i < numPoints; i++) {
    mpu.getEvent(&a, &rot, &temp);
    sumX += rot.gyro.x;
    sumY += rot.gyro.y;
    sumZ += rot.gyro.z;
    delay(10);
  }

  gXOffset = sumX / numPoints;
  gYOffset = sumY / numPoints;
  gZOffset = sumZ / numPoints;
}