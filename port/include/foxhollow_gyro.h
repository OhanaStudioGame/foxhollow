#ifndef FOXHOLLOW_GYRO_H_
#define FOXHOLLOW_GYRO_H_

#ifdef __cplusplus
extern "C" {
#endif

void fhGyroConfigure(int enabled, float sensitivity, int invertY);
int fhGyroRead(float frames, float* right, float* up);
void fhGyroResetAim(void);
void fhGyroAim(float frames, float* x, float* z);

#ifdef __cplusplus
}
#endif

#endif
