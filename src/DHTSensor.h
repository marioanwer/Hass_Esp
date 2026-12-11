#ifndef DHTSENSOR_H
#define DHTSENSOR_H

void dhtInit();
void dhtUpdate();          // لازم تتنادي في كل loop

float getTemperature();    // آخر حرارة سليمة (°C)
float getHumidity();       // آخر رطوبة سليمة (%)
bool  dhtIsValid();        // true لو في قراءة سليمة موجودة

#endif