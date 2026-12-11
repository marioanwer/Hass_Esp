#ifndef CONFIG_H
#define CONFIG_H

#define PIN_BUZZER     19
#define PIN_BTN_NEXT   17   // assumption
#define PIN_BTN_PREV   16

#define PIN_DHT        23

#define PIN_LCD_SDA    21
#define PIN_LCD_SCL    22

// Relays
#define PIN_RELAY_1    26
#define PIN_RELAY_2    27
#define PIN_RELAY_3    14
#define PIN_RELAY_4    13

#define RELAY_COUNT       4
#define RELAY_ACTIVE_LOW  true   // Low level trigger (LOW = ON)

// ===== ACS712 =====
#define PIN_ACS_1      33
#define PIN_ACS_2      32
#define PIN_ACS_3      35
#define PIN_ACS_4      34

#define ACS_COUNT              4
#define ACS_SENSITIVITY_MV_A   66.0f    // ACS712-30A = 66 mV/A
#define ACS_DIVIDER_RATIO      0.6667f  // R1=10k, R2=20k → divider ratio = 20/(10+20) = 0.6667
#define ACS_NOISE_FLOOR_A      0.10f    // أقل من كده = صفر

// ===== Power estimate (no voltage sensor, so this is an ASSUMPTION) =====
#define MAINS_VOLTAGE_V        220.0f   // watts shown = amps x this value

// ===== Time zone (Egypt: EET, with summer time) =====
#define TZ_EGYPT               "EET-2EEST,M4.5.5/0,M10.5.4/24"

#endif