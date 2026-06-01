/*
------------------------
TOY 11.2.1 DEBUG FILE
------------------------
*/

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>
#include <WiFiS3.h>
#include "secrets.h" 
#include <OSCMessage.h>
#include <OSCBoards.h>
#include <vl53l4cd_class.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <Adafruit_APDS9960.h>
#include "osc_paths.h"
#include <SLIPEncodedSerial.h>
#include "osc_management.h"


/* Globals ------------------------------------------------------------------*/

// Communication Globals
#define DEV_I2C Wire1
// #define SerialPort Serial
#define TCAADDR 0x70

// WIFI Globals
char ssid[] = SECRET_SSID;          // your network SSID (name)
char pass[] = SECRET_PASS;          // your network password (use for WPA, or use as key for WEP)
int playerNo = PLAYER_NO;  // Allocated some memory and add your player osc root to it.
WiFiUDP Udp;                        // WiFi UDP Object
IPAddress IP;                       // Construct IP Object
int status = WL_NO_MODULE;

// Adafruit MPU6050 Accelerometer
Adafruit_MPU6050 mpu;
int mpu_TCA_ADDR = MPU6050_TCA_ADDR;
sensors_event_t a, rot, temp;

// Accelerometer Storage vars
float Ax, Ay, Az, Gx, Gy, Gz;

float rollA = 0;
float pitchA = 0;
float rollG = 0;
float pitchG = 0;
float yawG = 0;

// Lowpass filter Variables
float AxRaw, AyRaw, AzRaw, rollRaw, pitchRaw, pitchComp, rollComp, yawComp;

// MPU Accelerometer Callibration
float xMax = X_MAX;
float xMin = X_MIN;
float yMax = Y_MAX;
float yMin = Y_MIN;
float zMax = Z_MAX;
float zMin = Z_MIN;

float xOffset = (xMax + xMin)/2;
float yOffset = (yMax + yMin)/2;
float zOffset = (zMax + zMin)/2;

float xScale = 2/(xMax - xMin);
float yScale = 2/(yMax - yMin);
float zScale = 2/(zMax - zMin);

float deltaRoll = 0;
float deltaPitch = 0;
float deltaYaw = 0;

// MPU Gyroscope Callibration
float gXOffset, gYOffset, gZOffset;

// MPU Gyroscope Filter Info
int tStart = millis();

// APDS9960 Light Sensor
Adafruit_APDS9960 apds;
int apds_TCA_ADDR = APDS_TCA_ADDR;
uint16_t r, g, b, c;

// VL53L4CD Proximity Sensor
VL53L4CD sensor_vl53l4cd_sat_1(&DEV_I2C, 0);
int tof1_TCA_ADDR = TOF1_TCA_ADDR;
float tof1Alpha = 0.9;
int tof1FilteredValue = 0;
VL53L4CD sensor_vl53l4cd_sat_2(&DEV_I2C, 0);
int tof2_TCA_ADDR = TOF2_TCA_ADDR;
float tof2Alpha = 0.9;
int tof2FilteredValue = 0;

// Global TOF DData Storage
VL53L4CD_Result_t results1, results2;
uint8_t status1, status2;

/* Setup ------------------------------------------------------------------*/

void setup() {
  // put your setup code here, to run once:
  DEV_I2C.begin();
  Serial.begin(115200);
  DEV_I2C.setClock(100000);
  DEV_I2C.setWireTimeout(3000, true);

  // Build all the OSC paths according to which player is selected.
  buildOscPaths(PLAYER_NO);

  while (!Serial) {
    delay(20); // wait for serial port to connect. Needed for native USB port only
  }

  initOSCSerial(115200); // Initialize the SLIPSerial to send OSC over
  IP.fromString(DESTINATION_IP); // IP Address of data destination

  // Start up WiFi
  Udp = bootWiFi(status, SECRET_SSID, SECRET_PASS, Udp, LOCALPORT);

  // OSC Messages
  OSCMessage error_msg(getOscPath(STREAM_ERROR));

  // Select the MPU 6050 and Boot
  tcaselect(mpu_TCA_ADDR);
  delay(10);
  if (!mpu.begin(MPU6050_I2CADDR_DEFAULT, &DEV_I2C)) {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Failed to find MPU6050 chip");
    while (1) {
      delay(10);
    }
  } else {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "MPU6050 Found!");
  }

  // MPU 6050 Settings
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_2000_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "MPU6050 Booted!");
  
  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Callibrating Gyro, keep the gyro stationary");

  calibrateGyro();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Gyro callibrated");

  // Select the APDS9960 and Boot
  tcaselect(apds_TCA_ADDR);
  delay(10);
  if(!apds.begin(5, APDS9960_AGAIN_4X, APDS9960_ADDRESS, &DEV_I2C)) {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Failed to initialize APDS!");
  } else {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "APDS initialized!");
  }

  //enable color sensing mode
  apds.enableColor(true);

  tcaselect(tof1_TCA_ADDR);
  delay(10);
  sensor_vl53l4cd_sat_1.begin();
  sensor_vl53l4cd_sat_1.VL53L4CD_Off();
  sensor_vl53l4cd_sat_1.InitSensor();
  sensor_vl53l4cd_sat_1.VL53L4CD_SetRangeTiming(10, 0);
  sensor_vl53l4cd_sat_1.VL53L4CD_StartRanging();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "TOF Sensor 1 initialized!");

  tcaselect(tof2_TCA_ADDR);
  delay(10);
  sensor_vl53l4cd_sat_2.begin();
  sensor_vl53l4cd_sat_2.VL53L4CD_Off();
  sensor_vl53l4cd_sat_2.InitSensor();
  sensor_vl53l4cd_sat_2.VL53L4CD_SetRangeTiming(10, 0);
  sensor_vl53l4cd_sat_2.VL53L4CD_StartRanging();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "TOF Sensor 2 initialized!");

  delay(100);
}

/* Main Loop ------------------------------------------------------------------*/

void loop() {
  uint8_t NewDataReady = 0;

  tcaselect(mpu_TCA_ADDR);
  mpu.getEvent(&a, &rot, &temp);

  if (DEBUG_MODE) {
    Serial.print("accel: ");
    Serial.println(a.acceleration.x);
    Serial.print("rotation: ");
    Serial.println(rot.gyro.x);
  }

  Ax = a.acceleration.x / 9.81;
  Ay = a.acceleration.y / 9.81;
  Az = a.acceleration.z / 9.81;
 
  Gx = rot.gyro.x - gXOffset;
  Gy = (rot.gyro.y - gYOffset);
  Gz = rot.gyro.z - gZOffset;
 
  rollG = rollG + (millis() - tStart) / 1000. * Gy * 360. / 2. / 3.14159;
  pitchG = pitchG + (millis() - tStart) / 1000. * Gx * 360. / 2. / 3.14159;
  yawG = yawG + (millis() - tStart) / 1000. * Gz * 360. /2. / 3.14159;
  deltaRoll = (millis() - tStart) / 1000. * Gy * 360. /2. / 3.14159;
  deltaPitch = (millis() - tStart) / 1000. * Gx * 360. /2. / 3.14159;
  tStart = millis();
 
  Ax = xScale * (Ax - xOffset);
  Ay = yScale * (Ay - yOffset);
  Az = zScale * (Az - zOffset);
 
  pitchRaw = atan2(Ay, sqrt(Az * Az + Ax * Ax)) * 360 / (2 * 3.14159);
  rollRaw = atan2(Ax, sqrt(Az * Az + Ay * Ay)) * 360 / (2 * 3.14159);
 
  rollComp = .25 * rollRaw + .75 * (rollComp + deltaRoll);
  pitchComp = .25 * pitchRaw + .75 * (pitchComp + deltaPitch);

  tcaselect(apds_TCA_ADDR);
  apds.getColorData(&r, &g, &b, &c);

  if (DEBUG_MODE) {
    Serial.print("Clear Color Data: ");
    Serial.println(c);
  }

  tcaselect(tof1_TCA_ADDR);
  uint32_t t0 = millis();
  NewDataReady = 0;
  status1 = 0;

  while (!NewDataReady) {
    status1 = sensor_vl53l4cd_sat_1.VL53L4CD_CheckForDataReady(&NewDataReady);

    // Bail if sensor errors
    if (status1 != 0) {
      break;
    }

    // Bail if sensor takes too long
    if (millis() - t0 > 50) {   // 50 ms is conservative
      Serial.println("VL53 #1 timeout");
      break;
    }

    delay(1);
  }

  if ((status1 == 0) && (NewDataReady != 0)) {
    sensor_vl53l4cd_sat_1.VL53L4CD_ClearInterrupt();
    sensor_vl53l4cd_sat_1.VL53L4CD_GetResult(&results1);
  } else {
    // Recovery path
    sensor_vl53l4cd_sat_1.VL53L4CD_StopRanging();
    delay(2);
    sensor_vl53l4cd_sat_1.VL53L4CD_StartRanging();
  }

  // Lowpass filter for TOF
  tof1FilteredValue = tof1Alpha * results1.distance_mm + (1 - tof1Alpha) * tof1FilteredValue;

  if (DEBUG_MODE) {
    Serial.print("tof1: ");
    Serial.println(tof1FilteredValue);
  }

  tcaselect(tof2_TCA_ADDR);

  t0 = millis();
  NewDataReady = 0;
  status2 = 0;

  while (!NewDataReady) {
    status2 = sensor_vl53l4cd_sat_2.VL53L4CD_CheckForDataReady(&NewDataReady);

    // Bail if sensor errors
    if (status2 != 0) {
      break;
    }

    // Bail if sensor takes too long
    if (millis() - t0 > 50) {   // 50 ms is conservative
      Serial.println("VL53 #2 timeout");
      break;
    }

    delay(1);
  }

  if ((status2 == 0) && (NewDataReady != 0)) {
    sensor_vl53l4cd_sat_2.VL53L4CD_ClearInterrupt();
    sensor_vl53l4cd_sat_2.VL53L4CD_GetResult(&results2);
  } else {
    // Recovery path
    sensor_vl53l4cd_sat_2.VL53L4CD_StopRanging();
    delay(2);
    sensor_vl53l4cd_sat_2.VL53L4CD_StartRanging();
  }

  // Lowpass filter for TOF
  tof2FilteredValue = tof2Alpha * results2.distance_mm + (1 - tof2Alpha) * tof2FilteredValue;
  if (DEBUG_MODE) {
    Serial.print("tof2: ");
    Serial.println(tof2FilteredValue);
  }

  // // Dispatch data to Max
  float mpuVals[] = {Ax, Ay, Az, rollComp, pitchComp, Gx, Gy, Gz};
  float apdsVals[] = {r, g, b, c};
  float tof1Vals[] = {results1.range_status, tof1FilteredValue};
  float tof2Vals[] = {results2.range_status, tof2FilteredValue};


  if (SERIAL_MODE) {
    sendOSCSerial_MPU(mpuVals, 8);
    sendOSCSerial_APDS(apdsVals, 4);
    sendOSCSerial_TOF1(tof1Vals, 2);
    sendOSCSerial_TOF2(tof2Vals, 2);
  } else {
    beginOSCBundle();
    addOSC_MPU(mpuVals, 8);
    addOSC_APDS(apdsVals, 4);
    addOSC_TOF1(tof1Vals, 2);
    addOSC_TOF2(tof2Vals, 2);
    flushOSCBundle_WiFi(Udp, IP, LOCALPORT);
  }

}

