#ifndef OSC_PATHS_H
#define OSC_PATHS_H

// Stream types
typedef enum {
  STREAM_ERROR,
  STREAM_MPU,
  STREAM_TOF1,
  STREAM_TOF2,
  STREAM_APDS,
  STREAM_COUNT
} StreamType;

// Declare the function — only declaration here
void buildOscPaths(int playerId);
const char* getOscPath(StreamType stream);

// Declare storage as extern — no memory allocated here
#define OSC_PATH_LEN 32
extern char oscPath[STREAM_COUNT][OSC_PATH_LEN];

#endif


