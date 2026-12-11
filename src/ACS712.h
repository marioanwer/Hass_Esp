#ifndef ACS712_H
#define ACS712_H

#include <stdint.h>

void acsInit();                    // مرة واحدة في setup
void acsUpdate();                  // نادي عليها كل loop (non-blocking)
float acsGetCurrent(uint8_t ch);   // التيار RMS بالأمبير، ch من 0 لـ 3
float acsGetOffsetMv(uint8_t ch);  // نقطة الصفر المتعايرة (mV على الـ pin)
bool acsIsReady();                 // true بعد ما المعايرة تخلص

#endif